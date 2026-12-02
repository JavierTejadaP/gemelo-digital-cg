#include "voz/validador.h"

#include <cctype>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

// ---- Esquema: parámetros permitidos por intención (igual que docs/esquema_comandos.json) ----
// También arma el formato que se le pide a Ollama (src/ia/ia.cpp): una sola fuente.
const std::map<std::string, std::map<std::string, Param>> ESQUEMA = {
    { "moverse",          { { "destino", { 's', true } }, { "explicar", { 'b', false } } } },
    { "detenerse",        {} },
    { "seguir",           { { "agente", { 'x', true } }, { "explicar", { 'b', false } } } },
    { "inspeccionar",     { { "objeto", { 's', true } } } },
    { "localizar",        { { "objetivo", { 's', true } } } },
    { "evacuar",          { { "escenario", { 's', true } }, { "lugar", { 's', false } } } },
    { "abrir_puerta",     { { "puerta", { 's', true } } } },
    { "bloquear_ruta",    { { "nodo", { 's', true } }, { "bloquear", { 'b', false } } } },
    { "activar_luces",    { { "grupo", { 's', true } }, { "encender", { 'b', true } } } },
    { "consultar_estado", { { "dato", { 's', false } } } },
    { "comparar_rutas",   { { "origen", { 's', false } }, { "destino", { 's', false } }, { "alternativa", { 'b', false } } } },
    { "cancelar",         {} },
    { "repetir_ultima_respuesta", {} },
};

// Lo que el validador va suponiendo mientras recorre la frase: "ve a Info3 y busca otra ruta"
// busca la ruta desde Info3, no desde donde está el avatar ahora.
struct Contexto {
    glm::vec2 pos;       // dónde estará el avatar
    int ambiente;        // en qué ambiente (-1 = el actual del avatar)
    bool alarma;         // ¿habrá un escenario en curso?
};

// Un lugar encontrado: un ambiente o una abertura (puerta, paso o escalera) del grafo.
struct Lugar {
    int ambiente = -1, nodo = -1;
    std::string nombre;
    glm::vec2 pos{ 0.0f };
};

static std::string formato(const char* f, double a, double b = 0.0)
{
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, a, b);
    return buf;
}

// Los números cortos también pueden llegar escritos como palabras desde Whisper.
static std::string numeroHablado(const std::string& palabra)
{
    static const char* numeros[] = { "cero", "uno", "dos", "tres", "cuatro", "cinco", "seis", "siete", "ocho", "nueve" };
    for (int i = 0; i < 10; i++)
        if (palabra == numeros[i]) return std::to_string(i);
    return palabra;
}

// Sin espacios ni signos y sin "de"/"del": "Puerta de Info3" -> "puertainfo3", "Aula3_Info3" -> "aula3info3".
static std::string compactar(const std::string& texto)
{
    std::istringstream in(normalizar(texto));
    std::string palabra, r;
    while (in >> palabra) {
        if (palabra == "de" || palabra == "del" || palabra == "la" || palabra == "el") continue;
        std::string limpia;
        for (char c : palabra)
            if (std::isalnum((unsigned char)c)) limpia += c;
        if (r.size() >= 4 && r.compare(r.size() - 4, 4, "info") == 0)
            limpia = numeroHablado(limpia);
        r += limpia;
    }
    return r;
}

static bool esAbertura(const NodoNav& n)
{
    return n.tipo == TipoNodoNav::Puerta || n.tipo == TipoNodoNav::Paso || n.tipo == TipoNodoNav::Escalera;
}

static glm::vec2 posDeNodo(const GrafoNav& g, int n) { return { g.nodos[n].pos.x, g.nodos[n].pos.z }; }

// Busca 'texto' entre los ambientes y aberturas del grafo. Palabras genéricas ("la salida", "el
// laboratorio") con varias opciones: si se permite, se toma la más cercana a ctx.pos (y se avisa
// en 'nota'); si no, se rechaza como ambigua. Un nombre parcial ("info") con varias opciones
// siempre es ambiguo.
static bool resolverLugar(const std::string& texto, const GrafoNav& g, const Contexto& ctx, bool permitirCercano,
                          Lugar& lugar, std::string& nota, std::string& motivo, bool soloPuertas = false)
{
    std::string c = compactar(texto);
    if (c.empty()) { motivo = "falta decir el lugar"; return false; }
    // Nombre de uso diario: el "Lab B" del piso 3 es el Laboratorio de Cómputo.
    if (c == "laboratoriob" || c == "labb") c = "laboratoriocomputo";
    // El acceso principal del 3er piso es el saliente del ingreso (terraza junto a la Escalera 01).
    if (c == "accesoprincipal" || c == "acceso" || c == "ingreso" || c == "ingresoprincipal" ||
        c == "entrada" || c == "entradaprincipal")
        c = "terrazaingreso";
    std::vector<Lugar> opciones;
    auto agregarAmbiente = [&](int a) {
        Lugar l;
        l.ambiente = a;
        l.nombre = g.ambientes[a].nombre;
        int n = nodoRepresentativo(g, a);
        l.pos = n >= 0 ? posDeNodo(g, n)
                       : glm::vec2((g.ambientes[a].x0 + g.ambientes[a].x1) / 2, (g.ambientes[a].z0 + g.ambientes[a].z1) / 2);
        opciones.push_back(l);
    };
    auto agregarNodo = [&](int n) {
        Lugar l;
        l.nodo = n;
        l.nombre = g.nodos[n].nombre;
        l.pos = posDeNodo(g, n);
        l.ambiente = ambienteCercano(g, l.pos);
        opciones.push_back(l);
    };
    bool generico = false;
    if (c == "salida" || c == "salidas" || c == "escalera" || c == "escaleras" || c == "escaleradesalida") {
        generico = true;
        for (int n = 0; n < (int)g.nodos.size(); n++)
            if (g.nodos[n].tipo == TipoNodoNav::Escalera) agregarNodo(n);
    } else if (c.rfind("puerta", 0) == 0 && c.size() > 6) {  // "puerta de X": las puertas del ambiente X
        Lugar amb;
        std::string notaAmb;
        std::string nombre = normalizar(texto);
        if (!resolverLugar(nombre.substr(nombre.find("puerta") + 6), g, ctx, false, amb, notaAmb, motivo)) return false;
        if (amb.ambiente < 0) { motivo = "'" + texto + "' no es una puerta de un ambiente"; return false; }
        generico = true;
        for (int n : g.ambientes[amb.ambiente].nodos)
            if (g.nodos[n].tipo == TipoNodoNav::Puerta && (!soloPuertas || g.nodos[n].tieneHoja)) agregarNodo(n);
    } else {
        generico = c == "laboratorio" || c == "aula" || c == "oficina" || c == "cubiculo" || c == "terraza";
        for (int a = 0; a < (int)g.ambientes.size(); a++) {
            std::string nombre = compactar(g.ambientes[a].nombre);
            if (nombre == c) { opciones.clear(); agregarAmbiente(a); break; }  // nombre exacto: gana
            // Palabra genérica: los que EMPIEZAN así ("laboratorio" no incluye OfLaboratorioComputo).
            if (generico ? nombre.rfind(c, 0) == 0 : nombre.find(c) != std::string::npos) agregarAmbiente(a);
        }
        for (int n = 0; n < (int)g.nodos.size() && opciones.size() != 1; n++) {
            if (!esAbertura(g.nodos[n])) continue;
            std::string nombre = compactar(g.nodos[n].nombre);
            if (nombre == c) { opciones.clear(); agregarNodo(n); break; }
            if (nombre.find(c) != std::string::npos) agregarNodo(n);
        }
    }
    if (opciones.empty()) { motivo = "no encontre '" + texto + "' en el edificio"; return false; }
    if (opciones.size() == 1) { lugar = opciones[0]; return true; }
    std::string lista;
    for (const Lugar& l : opciones) lista += (lista.empty() ? "" : ", ") + l.nombre;
    if (!generico || !permitirCercano) {
        motivo = "'" + texto + "' es ambiguo: puede ser " + lista + ". Di cual";
        return false;
    }
    float mejor = 1e9f;
    for (const Lugar& l : opciones) {
        float d = glm::length(l.pos - ctx.pos);
        if (d < mejor) { mejor = d; lugar = l; }
    }
    nota = "Hay " + std::to_string(opciones.size()) + " opciones para '" + texto + "' (" + lista +
           "); tome la mas cercana en linea recta: " + lugar.nombre + formato(" (%.1f m).", mejor);
    return true;
}

// "mas_alejado" (de la salida, por ruta A*), "mas_cercano" (al avatar, en línea recta) o un número.
static bool resolverAgente(const json& valor, const Simulacion& s, const GrafoNav& g, const Contexto& ctx,
                           int& agente, std::string& nota, std::string& motivo)
{
    std::string t = valor.is_number_integer() ? std::to_string(valor.get<int>()) : normalizar(valor.get<std::string>());
    agente = -1;
    if (t == "mas_alejado") {
        float mayor = -1.0f;
        for (int i = 0; i < (int)s.agentes.size(); i++) {
            const Agente& a = s.agentes[i];
            if (!enPisoInicial(a.estado)) continue;
            ResultadoRuta r = buscarRuta(g, glm::vec3(a.pos.x, 0.0f, a.pos.y), ambienteCercano(g, a.pos), true);
            if (r.hay && r.longitud > mayor) { mayor = r.longitud; agente = i; }
        }
        if (agente < 0) { motivo = "no queda ningun agente con ruta a una salida"; return false; }
        nota = "El agente mas alejado de la salida es el " + std::to_string(agente) +
               formato(": su ruta A* a la salida mas cercana mide %.1f m, la mas larga del piso.", mayor);
        return true;
    }
    if (t == "mas_cercano") {
        float menor = 1e9f;
        for (int i = 0; i < (int)s.agentes.size(); i++) {
            if (!enPisoInicial(s.agentes[i].estado)) continue;
            float d = glm::length(s.agentes[i].pos - ctx.pos);
            if (d < menor) { menor = d; agente = i; }
        }
        if (agente < 0) { motivo = "no queda ningun agente en el piso"; return false; }
        nota = "El agente mas cercano a mi es el " + std::to_string(agente) + formato(" (%.1f m en linea recta).", menor);
        return true;
    }
    std::string digitos;
    for (char c : t)
        if (std::isdigit((unsigned char)c)) digitos += c;
    if (digitos.empty()) {
        std::istringstream in(t);
        std::string numero;
        in >> numero;
        if (numero == "agente") in >> numero;
        std::string resto;
        std::string valor = numeroHablado(numero);
        if (valor != numero && !(in >> resto)) digitos = valor;
    }
    if (digitos.empty() || digitos.size() > 4) { motivo = "no se a que agente te refieres ('" + t + "')"; return false; }
    agente = std::stoi(digitos);
    if (agente >= (int)s.agentes.size()) { motivo = "no existe el agente " + digitos; return false; }
    if (!enPisoInicial(s.agentes[agente].estado)) { motivo = "el agente " + digitos + " ya salio del piso"; return false; }
    return true;
}

// Revisa una orden y arma su Comando. Devuelve false con 'motivo' si no pasa.
static bool validarUna(const json& o, const Simulacion& s, const GrafoNav& g, Contexto& ctx, bool hayRespuestaPrevia,
                       OrdenValidada& v, std::string& motivo)
{
    // (1) Esquema de la orden.
    if (!o.is_object() || !o.contains("intencion") || !o.contains("parametros") || !o.contains("confianza") || o.size() != 3) {
        motivo = "cada orden debe tener exactamente intencion, parametros y confianza";
        return false;
    }
    if (!o["intencion"].is_string() || !o["parametros"].is_object() || !o["confianza"].is_number()) {
        motivo = "tipos incorrectos (intencion: texto, parametros: objeto, confianza: numero)";
        return false;
    }
    v.intencion = o["intencion"].get<std::string>();
    const json& p = o["parametros"];
    v.parametros = p.dump();
    float confianza = o["confianza"].get<float>();
    auto it = ESQUEMA.find(v.intencion);
    if (it == ESQUEMA.end()) { motivo = "no reconoci ninguna intencion ('" + v.intencion + "')"; return false; }
    for (auto& [clave, valor] : p.items()) {
        auto q = it->second.find(clave);
        if (q == it->second.end()) { motivo = "parametro no permitido '" + clave + "' en " + v.intencion; return false; }
        bool tipoOk = q->second.tipo == 's' ? valor.is_string()
                    : q->second.tipo == 'b' ? valor.is_boolean() : (valor.is_string() || valor.is_number_integer());
        if (!tipoOk) { motivo = "tipo incorrecto en '" + clave + "'"; return false; }
    }
    for (auto& [clave, regla] : it->second)
        if (regla.obligatorio && (!p.contains(clave) || (p[clave].is_string() && p[clave].get<std::string>().empty()))) {
            motivo = "falta el parametro '" + clave + "' en " + v.intencion;
            return false;
        }
    // (2) Confianza.
    if (confianza < 0.0f || confianza > 1.0f) { motivo = "confianza fuera de [0, 1]"; return false; }
    if (confianza < CONFIANZA_MINIMA) {
        motivo = formato("confianza baja (%.2f < %.2f): repite la orden", confianza, CONFIANZA_MINIMA);
        return false;
    }

    // (3)-(5) Nombres, precondiciones y peligro, según la intención.
    Comando& c = v.cmd;
    auto texto = [&](const char* k, const char* porDefecto) {
        return p.contains(k) ? normalizar(p[k].get<std::string>()) : std::string(porDefecto);
    };
    auto bandera = [&](const char* k, bool porDefecto) { return p.contains(k) ? p[k].get<bool>() : porDefecto; };
    v.explicar = bandera("explicar", false);
    Lugar lugar;

    if (v.intencion == "moverse") {
        if (!resolverLugar(p["destino"].get<std::string>(), g, ctx, true, lugar, v.nota, motivo)) return false;
        int nodo = lugar.nodo >= 0 ? lugar.nodo : nodoRepresentativo(g, lugar.ambiente);
        if (nodo < 0) { motivo = "no tengo un punto al que ir en " + lugar.nombre; return false; }
        if (g.nodos[nodo].bloqueado) { motivo = lugar.nombre + " esta bloqueado"; return false; }
        std::vector<glm::vec2> puntos;
        std::vector<int> nodos;
        float largo;
        if (!rutaAPunto(g, ctx.pos, posDeNodo(g, nodo), puntos, nodos, largo)) {
            motivo = "no hay ruta disponible hasta " + lugar.nombre;
            return false;
        }
        c = Comando{ TipoComando::Moverse };
        c.entero = nodo;
        ctx.pos = posDeNodo(g, nodo);
        ctx.ambiente = lugar.ambiente;
    } else if (v.intencion == "detenerse") {
        c = Comando{ TipoComando::Detenerse };
    } else if (v.intencion == "seguir") {
        int a;
        if (!resolverAgente(p["agente"], s, g, ctx, a, v.nota, motivo)) return false;
        std::vector<glm::vec2> puntos;
        std::vector<int> nodos;
        float largo;
        if (!rutaAPunto(g, ctx.pos, s.agentes[a].pos, puntos, nodos, largo)) {
            motivo = "no hay ruta disponible hasta el agente " + std::to_string(a);
            return false;
        }
        c = Comando{ TipoComando::Seguir };
        c.entero = a;
        ctx.pos = s.agentes[a].pos;
        ctx.ambiente = ambienteCercano(g, ctx.pos);
    } else if (v.intencion == "inspeccionar") {
        if (!resolverLugar(p["objeto"].get<std::string>(), g, ctx, true, lugar, v.nota, motivo)) return false;
        c = Comando{ TipoComando::Inspeccionar };
        c.entero = lugar.nodo;
        c.entero2 = lugar.nodo >= 0 ? -1 : lugar.ambiente;
    } else if (v.intencion == "localizar") {
        std::string obj = texto("objetivo", "avatar");
        c = Comando{ TipoComando::Localizar };
        c.entero = -1;
        c.entero2 = -1;
        if (obj == "avatar" || obj == "tu" || obj == "ti" || obj == "yo" || obj == "te") {
            // el avatar
        } else if (obj.find_first_of("0123456789") != std::string::npos && obj.find("agente") != std::string::npos) {
            if (!resolverAgente(p["objetivo"], s, g, ctx, c.entero, v.nota, motivo)) return false;
        } else {
            if (!resolverLugar(p["objetivo"].get<std::string>(), g, ctx, true, lugar, v.nota, motivo)) return false;
            c.entero2 = lugar.ambiente;
        }
    } else if (v.intencion == "evacuar") {
        std::string esc = texto("escenario", "general");
        if (esc != "general" && esc != "incendio" && esc != "sismo") {
            motivo = "escenario desconocido '" + esc + "' (general, incendio o sismo)";
            return false;
        }
        int pedido = esc == "incendio" ? 1 : esc == "sismo" ? 2 : 0;
        if (ctx.alarma && pedido == (int)s.escenario) {
            // "Se ha producido un incendio en X" con el incendio YA corriendo: no se inicia otro; se
            // responde con lo que registra el motor (el foco real, aunque el usuario diga otro lugar).
            c = Comando{ TipoComando::ConsultarEstado };
            c.entero = (int)DatoEstado::EscenarioEnCurso;
            c.entero2 = -1;
            if (p.contains("lugar") && resolverLugar(p["lugar"].get<std::string>(), g, ctx, true, lugar, v.nota, motivo))
                c.entero2 = lugar.ambiente;
            motivo.clear();
            return true;
        }
        if (ctx.alarma) {
            motivo = std::string("ya hay un escenario en curso (") + nombreEscenario(s.escenario) +
                     "); reinicia la simulacion desde el panel antes de otro";
            return false;
        }
        c = Comando{ TipoComando::Evacuar };
        c.entero = esc == "incendio" ? 1 : esc == "sismo" ? 2 : 0;
        c.entero2 = -1;  // foco al azar
        if (p.contains("lugar")) {
            if (c.entero != 1) {
                v.nota = "El lugar solo se usa en el incendio; lo ignore.";
            } else {
                if (!resolverLugar(p["lugar"].get<std::string>(), g, ctx, true, lugar, v.nota, motivo)) return false;
                if (lugar.ambiente < 0) { motivo = "'" + lugar.nombre + "' no esta dentro de un ambiente"; return false; }
                c.entero2 = lugar.ambiente;
            }
        }
        ctx.alarma = true;
    } else if (v.intencion == "bloquear_ruta" || v.intencion == "abrir_puerta") {
        // Una acción sobre la escena exige una abertura identificada sin ambigüedad.
        bool abrir = v.intencion == "abrir_puerta";
        std::string objetivo = p[abrir ? "puerta" : "nodo"].get<std::string>();
        if (abrir && compactar(objetivo) == "puerta") {
            motivo = "indica que puerta quieres abrir (por ejemplo, la de Info 2)";
            return false;
        }
        if (!resolverLugar(objetivo, g, ctx, false, lugar, v.nota, motivo, abrir)) return false;
        int nodo = lugar.nodo;
        if (nodo < 0) {  // se acepta el nombre de un ambiente si la abertura es única
            for (int n : g.ambientes[lugar.ambiente].nodos) {
                if (!(abrir ? g.nodos[n].tieneHoja : esAbertura(g.nodos[n]))) continue;
                if (nodo >= 0) { motivo = lugar.nombre + " tiene varias aberturas: di cual"; return false; }
                nodo = n;
            }
            if (nodo < 0) {
                motivo = lugar.nombre + (abrir ? " no tiene puerta para abrir" : " no tiene puertas que bloquear");
                return false;
            }
        }
        if (abrir && !g.nodos[nodo].tieneHoja) {
            motivo = lugar.nombre + " no corresponde a una puerta con hoja";
            return false;
        }
        bool bloquear = !abrir && bandera("bloquear", true);
        if (bloquear && g.nodos[nodo].tipo == TipoNodoNav::Escalera) {
            int libres = 0;
            for (int n = 0; n < (int)g.nodos.size(); n++)
                libres += n != nodo && g.nodos[n].tipo == TipoNodoNav::Escalera && !g.nodos[n].bloqueado;
            if (libres == 0) {
                motivo = "orden peligrosa: bloquear " + g.nodos[nodo].nombre + " dejaria el piso sin ninguna salida "
                         "(si es parte de la prueba, usa el panel de navegacion)";
                return false;
            }
        }
        if (!abrir && g.nodos[nodo].bloqueado == bloquear) v.nota = g.nodos[nodo].nombre + (bloquear ? " ya estaba bloqueada." : " ya estaba libre.");
        c = Comando{ TipoComando::BloquearRuta };
        c.entero = nodo;
        c.bandera = bloquear;
    } else if (v.intencion == "activar_luces") {
        std::string grupo = texto("grupo", "");
        if (grupo != "principales" && grupo != "emergencia") { motivo = "grupo de luces desconocido '" + grupo + "'"; return false; }
        c = Comando{ TipoComando::ActivarLuces };
        c.entero = grupo == "principales" ? 0 : 1;
        c.bandera = bandera("encender", true);
    } else if (v.intencion == "consultar_estado") {
        std::string dato = texto("dato", "general");
        c = Comando{ TipoComando::ConsultarEstado };
        if (dato == "general") c.entero = (int)DatoEstado::General;
        else if (dato == "atrapados") c.entero = (int)DatoEstado::Atrapados;
        else if (dato == "evacuados") c.entero = (int)DatoEstado::Evacuados;
        else if (dato == "visibilidad") c.entero = (int)DatoEstado::Visibilidad;
        else if (dato == "riesgo") c.entero = (int)DatoEstado::Riesgo;
        else { motivo = "dato desconocido '" + dato + "'"; return false; }
    } else if (v.intencion == "comparar_rutas") {
        c = Comando{ TipoComando::CompararRutas };
        c.entero = -1;          // usa la posición real del avatar al responder
        c.entero2 = -1;           // por defecto: hasta la salida más cercana
        c.bandera = bandera("alternativa", false);
        std::string notaO, notaD;
        std::string origen = texto("origen", "avatar");
        if (origen != "avatar" && origen != "aqui" && origen != "tu posicion") {
            if (!resolverLugar(p["origen"].get<std::string>(), g, ctx, true, lugar, notaO, motivo)) return false;
            c.entero = lugar.ambiente;
        }
        if (p.contains("destino") && texto("destino", "") != "salida") {
            if (!resolverLugar(p["destino"].get<std::string>(), g, ctx, true, lugar, notaD, motivo)) return false;
            c.entero2 = lugar.nodo >= 0 ? lugar.nodo : nodoRepresentativo(g, lugar.ambiente);
        }
        v.nota = notaO + (notaO.empty() || notaD.empty() ? "" : " ") + notaD;
    } else if (v.intencion == "cancelar") {
        c = Comando{ TipoComando::Cancelar };
    } else if (v.intencion == "repetir_ultima_respuesta") {
        if (!hayRespuestaPrevia) { motivo = "todavia no hay una respuesta que repetir"; return false; }
        c = Comando{ TipoComando::RepetirUltimaRespuesta };
    }
    return true;
}

// (6) ¿El usuario dijo el verbo de esta acción? Solo para las que CAMBIAN el escenario. Se compara
// palabra por palabra: "bloqueada" (de "verifica si está bloqueada") NO cuenta como "bloquea".
static bool accionDicha(const std::string& intencion, const std::string& textoUsuario)
{
    static const std::map<std::string, std::set<std::string>> VERBOS = {
        { "abrir_puerta", { "abre", "abra", "abrir", "abran", "abreme", "abres" } },
        { "bloquear_ruta", { "bloquea", "bloquear", "bloqueen", "cierra", "cierre", "cerrar", "cierren", "obstruye", "obstruir",
                             "tapa", "desbloquea", "desbloquee", "desbloquear", "libera", "libere", "liberar" } },
        { "evacuar", { "evacua", "evacuar", "evacuen", "desaloja", "desalojar", "simula", "simular", "incendio", "inseno", "insendio", "incendios", "fuego",
                       "sismo", "terremoto", "temblor", "alarma" } },
        { "activar_luces", { "luz", "luces", "emergencia", "ilumina", "iluminacion" } },
    };
    auto it = VERBOS.find(intencion);
    if (it == VERBOS.end()) return true;  // las demás no cambian el escenario
    std::istringstream in(normalizar(textoUsuario));
    std::string palabra, anterior;
    while (in >> palabra) {
        std::string limpia;
        for (char c : palabra)
            if (std::isalnum((unsigned char)c)) limpia += c;
        bool negado = (intencion == "abrir_puerta" || intencion == "bloquear_ruta") &&
                      (anterior == "no" || anterior == "sin");
        if (!negado && it->second.count(limpia)) return true;
        anterior = limpia;
    }
    return false;
}

ResultadoValidacion validarOrdenes(const std::string& textoJson, const Simulacion& s, const GrafoNav& g,
                                   bool hayRespuestaPrevia, const std::string& textoUsuario)
{
    ResultadoValidacion r;
    // (1) Esquema general: JSON válido con solo "ordenes": [ 1..MAX_ORDENES órdenes ].
    json d = json::parse(textoJson, nullptr, false);  // false = sin excepciones: si falla, d es "discarded"
    if (d.is_discarded()) { r.motivo = "la respuesta no es JSON valido"; return r; }
    if (!d.is_object() || d.size() != 1 || !d.contains("ordenes") || !d["ordenes"].is_array()) {
        r.motivo = "el JSON debe ser { \"ordenes\": [ ... ] }";
        return r;
    }
    const json& lista = d["ordenes"];
    if (lista.empty()) { r.motivo = "no hay ninguna orden"; return r; }
    if ((int)lista.size() > MAX_ORDENES) {
        r.motivo = "demasiadas ordenes en una frase (" + std::to_string(lista.size()) + " > " + std::to_string(MAX_ORDENES) + ")";
        return r;
    }
    Contexto ctx{ s.avatar.pos, -1, s.alarma };
    for (size_t i = 0; i < lista.size(); i++) {
        OrdenValidada v;
        std::string motivo;
        bool ok = validarUna(lista[i], s, g, ctx, hayRespuestaPrevia, v, motivo);
        if (ok && !accionDicha(v.intencion, textoUsuario)) {
            ok = false;
            motivo = "orden peligrosa: '" + v.intencion + "' cambia el escenario y no se dijo ese verbo";
        }
        if (!ok) {
            std::string intencion = lista[i].is_object() && lista[i].contains("intencion") && lista[i]["intencion"].is_string()
                                  ? lista[i]["intencion"].get<std::string>() : "?";
            r.motivo = "orden " + std::to_string(i + 1) + " (" + intencion + "): " + motivo;
            r.ordenes.clear();
            return r;
        }
        r.ordenes.push_back(v);
    }
    r.ok = true;
    return r;
}
