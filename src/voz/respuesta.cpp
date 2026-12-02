#include "voz/respuesta.h"
#include "metricas/metricas.h"
#include "simulacion/escenarios.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>

// printf a un std::string (para no armar los números a mano).
static std::string f(const char* formato, ...)
{
    char buf[512];
    va_list args;
    va_start(args, formato);
    std::vsnprintf(buf, sizeof(buf), formato, args);
    va_end(args);
    return buf;
}

static std::string ambienteDe(const GrafoNav& g, glm::vec2 p)
{
    int a = ambienteCercano(g, p);
    return a >= 0 ? g.ambientes[a].nombre : "fuera de los ambientes";
}

static glm::vec2 xz(const glm::vec3& p) { return { p.x, p.z }; }

static bool esAbertura(const NodoNav& n)
{
    return n.tipo == TipoNodoNav::Puerta || n.tipo == TipoNodoNav::Paso || n.tipo == TipoNodoNav::Escalera;
}

Pronostico pronosticar(Simulacion s, GrafoNav g)
{
    Pronostico p;
    p.hayEscenario = s.alarma;
    if (!s.alarma) return p;
    const int MAX_PASOS = (int)(600.0f / DT_SIM);
    for (int k = 0; k < MAX_PASOS; k++) {
        // Terminó si cada agente ya salió o está sin ruta (en el escenario actual no se libera nada).
        bool fin = true;
        for (const Agente& a : s.agentes)
            fin = fin && (a.estado == EstadoAgente::Evacuado ||
                          (a.sinRuta && (a.estado == EstadoAgente::Esperando || a.estado == EstadoAgente::Evacuando)));
        if (fin) { p.termino = true; break; }
        pasoSimulacion(s, g, DT_SIM);
    }
    for (const Agente& a : s.agentes) {
        if (a.estado == EstadoAgente::Evacuado) p.evacuados++;
        else if (enPisoInicial(a.estado)) { p.enPiso++; p.atrapados += a.sinRuta; }
    }
    p.tiempo = (float)(s.tiempo - s.tAlarma);
    return p;
}

std::vector<glm::vec3> puntosVisibilidad(const GrafoNav& g)
{
    std::vector<glm::vec3> r;
    for (const AmbienteNav& a : g.ambientes)
        r.push_back(pisoAMundo(g, glm::vec3((a.x0 + a.x1) / 2, 0.0f, (a.z0 + a.z1) / 2)));
    return r;
}

// Por qué el avatar eligió su ruta: A* y Dijkstra hasta el último nodo de la ruta, y lo que evita.
static std::string explicarRuta(const Simulacion& s, const GrafoNav& g)
{
    const AvatarPrincipal& av = s.avatar;
    if (av.nodosRuta.empty()) return "Voy en linea recta: no hay muros ni muebles en medio.";
    glm::vec3 o(av.pos.x, 0.0f, av.pos.y);
    int amb = ambienteCercano(g, av.pos), destino = av.nodosRuta.back();
    ResultadoRuta a = buscarRutaANodo(g, o, amb, destino, true), d = buscarRutaANodo(g, o, amb, destino, false);
    std::string bloqueadas;
    for (const NodoNav& n : g.nodos)
        if (n.bloqueado) bloqueadas += (bloqueadas.empty() ? "" : ", ") + n.nombre;
    // La ruta = tramo por el grafo (A*) + tramo recto final desde el último nodo hasta el destino.
    float recto = av.longitudRuta - a.longitud;
    std::string r = f("Elegi esa ruta porque es la mas corta del grafo de navegacion: A* (h = distancia en linea recta) "
                      "encontro %.1f m hasta %s expandiendo %d nodos (Dijkstra: %.1f m, %d nodos), y de ahi quedan "
                      "%.1f m en linea recta, sin muros en medio. Pasa por %d nodos",
                      a.longitud, g.nodos[destino].nombre.c_str(), a.expandidos, d.longitud, d.expandidos, recto,
                      (int)av.nodosRuta.size());
    r += bloqueadas.empty() ? " y no hay aberturas bloqueadas que evitar." : " y evita las aberturas bloqueadas: " + bloqueadas + ".";
    return r;
}

// Una orden ya ejecutada -> su frase, con datos leídos del motor.
static std::string responderUna(const OrdenValidada& o, const Ejecucion& e, const DatosRespuesta& d)
{
    const Simulacion& s = *d.sim;
    const GrafoNav& g = *d.grafo;
    const AvatarPrincipal& av = s.avatar;
    const Comando& c = o.cmd;
    if (!e.ok) return "No pude: " + e.nota + ".";  // el motor no lo hizo: se dice tal cual

    switch (c.tipo) {
    case TipoComando::Moverse: {
        std::string r = f("Voy a %s (%s): ruta de %.1f m, unos %.0f s a %.1f m/s.", g.nodos[c.entero].nombre.c_str(),
                          ambienteDe(g, xz(g.nodos[c.entero].pos)).c_str(), av.longitudRuta,
                          av.longitudRuta / VEL_AVATAR, VEL_AVATAR);
        return o.explicar ? r + " " + explicarRuta(s, g) : r;
    }
    case TipoComando::Detenerse:
        return f("Me detuve en (%.1f, %.1f) m, en %s.", av.pos.x, av.pos.y, ambienteDe(g, av.pos).c_str());
    case TipoComando::Seguir: {
        const Agente& a = s.agentes[c.entero];
        std::string r = f("Acompano al agente %d (%s, en %s); mi ruta hasta el mide %.1f m y la recalculo cada segundo.",
                          c.entero, nombreEstado(a.estado), ambienteDe(g, a.pos).c_str(), av.longitudRuta);
        return o.explicar ? r + " " + explicarRuta(s, g) : r;
    }
    case TipoComando::Inspeccionar: {
        if (c.entero >= 0) {
            const NodoNav& n = g.nodos[c.entero];
            std::string r = n.nombre + (n.bloqueado ? " esta BLOQUEADA." : " esta libre.");
            if (n.tipo == TipoNodoNav::Puerta) r += f(" Ancho %.2f m.", n.ancho);
            if (s.incendio.activo) r += f(" Humo en su ambiente: %.0f %%.", 100.0f * humoEn(s, g, xz(n.pos)));
            if (n.tipo == TipoNodoNav::Escalera) {
                std::string otras;
                for (int k = 0; k < (int)g.nodos.size(); k++)
                    if (k != c.entero && g.nodos[k].tipo == TipoNodoNav::Escalera)
                        otras += (otras.empty() ? "" : ", ") + g.nodos[k].nombre + (g.nodos[k].bloqueado ? " (bloqueada)" : " (libre)");
                if (!otras.empty()) r += " Otras salidas: " + otras + ".";
            }
            return r;
        }
        const AmbienteNav& a = g.ambientes[c.entero2];
        int dentro = 0;
        for (const Agente& ag : s.agentes)
            dentro += enPisoInicial(ag.estado) && ambienteCercano(g, ag.pos) == c.entero2;
        std::string bloqueadas;
        for (int n : a.nodos)
            if (g.nodos[n].bloqueado) bloqueadas += (bloqueadas.empty() ? "" : ", ") + g.nodos[n].nombre;
        std::string r = f("%s: %d agentes dentro", a.nombre.c_str(), dentro);
        if (s.incendio.activo) r += f(", humo %.0f %%", 100.0f * humoEn(s, g, { (a.x0 + a.x1) / 2, (a.z0 + a.z1) / 2 }));
        return r + (bloqueadas.empty() ? ", ninguna abertura bloqueada." : ", aberturas bloqueadas: " + bloqueadas + ".");
    }
    case TipoComando::Localizar: {
        if (c.entero2 >= 0) {
            const AmbienteNav& a = g.ambientes[c.entero2];
            glm::vec2 centro((a.x0 + a.x1) / 2, (a.z0 + a.z1) / 2);
            std::vector<glm::vec2> puntos;
            std::vector<int> nodos;
            float largo = 0.0f;
            int n = nodoRepresentativo(g, c.entero2);
            bool hay = n >= 0 && rutaAPunto(g, av.pos, xz(g.nodos[n].pos), puntos, nodos, largo);
            return f("%s esta en (%.1f, %.1f) m del piso; ", a.nombre.c_str(), centro.x, centro.y) +
                   (hay ? f("desde aqui hay %.1f m de ruta.", largo) : std::string("no tengo ruta hasta alla."));
        }
        if (c.entero >= 0) {
            const Agente& a = s.agentes[c.entero];
            return f("El agente %d esta en (%.1f, %.1f) m, en %s (%s).", c.entero, a.pos.x, a.pos.y,
                     ambienteDe(g, a.pos).c_str(), nombreEstado(a.estado));
        }
        std::string r = f("Estoy en (%.1f, %.1f) m del piso 3, en %s", av.pos.x, av.pos.y, ambienteDe(g, av.pos).c_str());
        return r + (av.modo == ModoAvatar::Quieto ? ", quieto." : ", en camino (" + av.orden + ").");
    }
    case TipoComando::Evacuar: {
        int alerta = 0;
        for (const Agente& a : s.agentes) alerta += enPisoInicial(a.estado) && a.estado != EstadoAgente::Normal;
        std::string r = f("Inicie el escenario %s", nombreEscenario(s.escenario));
        if (s.escenario == Escenario::Incendio && s.incendio.foco >= 0)
            r += " con el foco en " + s.incendio.celdas[s.incendio.foco].nombre;
        r += f("; %d agentes reaccionan a la alarma.", alerta);
        r += av.orden.empty() ? " Yo no tengo salida disponible." : f(" Yo tambien salgo, por la salida mas cercana (%s, %.1f m).", av.orden.substr(12).c_str(), av.longitudRuta);
        return r;
    }
    case TipoComando::BloquearRuta: {
        int libres = 0;
        for (const NodoNav& n : g.nodos) libres += n.tipo == TipoNodoNav::Escalera && !n.bloqueado;
        if (o.intencion == "abrir_puerta") return "Deje abierta la puerta " + g.nodos[c.entero].nombre + ".";
        std::string r = std::string(c.bandera ? "Bloquee " : "Desbloquee ") + g.nodos[c.entero].nombre + ".";
        if (e.nota.find(';') != std::string::npos) r += " Ademas" + e.nota.substr(e.nota.find(';') + 1) + ".";
        return r + f(" Los agentes que evacuan recalculan su ruta con A*. Salidas libres: %d.", libres);
    }
    case TipoComando::ActivarLuces:
        return std::string(c.bandera ? "Encendi " : "Apague ") + (c.entero == 0 ? "las luces principales." : "las luces de emergencia.");
    case TipoComando::ConsultarEstado: {
        DatoEstado dato = (DatoEstado)c.entero;
        if (dato == DatoEstado::Visibilidad) {
            float ahora = iluminanciaPiso(*d.luces, puntosVisibilidad(g), d.t);
            if (d.visibilidadAntes < 0.0f) return f("Visibilidad (luz media que llega al suelo): %.3f.", ahora);
            float cambio = d.visibilidadAntes > 1e-6f ? 100.0f * (ahora - d.visibilidadAntes) / d.visibilidadAntes : 0.0f;
            return f("Visibilidad (luz media que llega al suelo, mismo modelo de Phong del shader): antes %.3f, ahora %.3f (%+.0f %%).",
                     d.visibilidadAntes, ahora, cambio);
        }
        if (dato == DatoEstado::Atrapados) {
            const Pronostico& p = *d.pronostico;
            if (!p.hayEscenario) {
                int sinRuta = 0;
                for (const Agente& a : s.agentes)
                    if (enPisoInicial(a.estado) &&
                        !buscarRuta(g, glm::vec3(a.pos.x, 0.0f, a.pos.y), ambienteCercano(g, a.pos), true).hay) sinRuta++;
                return f("No hay escenario en curso; ahora mismo %d agentes no tienen ruta a una salida.", sinRuta);
            }
            return f("Pronostico (adelante una copia de la simulacion con el mismo motor y semilla): %d agentes no "
                     "podrian evacuar y %d saldrian, a los %.0f s de la alarma%s. Ahora mismo hay %d sin ruta.",
                     p.atrapados, p.evacuados, p.tiempo, p.termino ? "" : " (corte a los 600 s)",
                     calcularMetricas(s, g).sinRuta);
        }
        if (dato == DatoEstado::EscenarioEnCurso) {
            // Lo dicho ("incendio en el acceso principal") se contrasta con lo que registra el motor.
            std::string r = f("El escenario %s ya esta en curso desde hace %.0f s; no inicie otro.",
                              nombreEscenario(s.escenario), s.tiempo - s.tAlarma);
            const Incendio& fu = s.incendio;
            if (s.escenario == Escenario::Incendio && fu.foco >= 0) {
                int enLlamas = 0;
                for (char e : fu.encendido) enLlamas += e ? 1 : 0;
                r += " Segun el motor, el foco esta en " + fu.celdas[fu.foco].nombre + f(" (%d celdas en llamas)", enLlamas);
                if (c.entero2 >= 0 && c.entero2 != fu.celdas[fu.foco].ambiente)
                    r += "; dijiste " + g.ambientes[c.entero2].nombre + ", pero uso el dato calculado";
                r += ".";
            }
            return r;
        }
        if (dato == DatoEstado::Riesgo) {
            // Riesgo de cada agente que sigue en el piso, en este orden (de más a menos grave):
            //   1) sin ruta a ninguna salida; 2) más humo donde está (0..1); 3) ruta A* más larga a la salida.
            struct Riesgo { int id; bool sinRuta; float humo, metros; };
            std::vector<Riesgo> lista;
            for (int i = 0; i < (int)s.agentes.size(); i++) {
                const Agente& a = s.agentes[i];
                if (!enPisoInicial(a.estado)) continue;
                ResultadoRuta ruta = buscarRuta(g, glm::vec3(a.pos.x, 0.0f, a.pos.y), ambienteCercano(g, a.pos), true);
                lista.push_back({ i, !ruta.hay, s.incendio.activo ? humoEn(s, g, a.pos) : 0.0f, ruta.longitud });
            }
            if (lista.empty()) return "No quedan agentes en el tercer piso.";
            std::sort(lista.begin(), lista.end(), [](const Riesgo& x, const Riesgo& y) {
                if (x.sinRuta != y.sinRuta) return x.sinRuta;
                if (x.humo != y.humo) return x.humo > y.humo;
                return x.metros > y.metros;
            });
            int sinRuta = 0;
            for (const Riesgo& x : lista) sinRuta += x.sinRuta;
            std::string r = f("Mayor riesgo (calculado: primero sin ruta, luego humo, luego distancia A* a la salida). "
                              "%d en el piso, %d sin ruta.", (int)lista.size(), sinRuta);
            for (int k = 0; k < 3 && k < (int)lista.size(); k++) {
                const Riesgo& x = lista[k];
                r += f(" Agente %d en %s: ", x.id, ambienteDe(g, s.agentes[x.id].pos).c_str());
                r += x.sinRuta ? std::string("sin ruta") : f("%.0f m de ruta", x.metros);
                if (x.humo > 0.05f) r += f(", humo %.2f", x.humo);
                r += ".";
            }
            return r;
        }
        ResumenMetricas m = calcularMetricas(s, g);
        if (!s.alarma) return f("No hay escenario en curso: %d agentes en el piso, en estado normal.", (int)s.agentes.size());
        std::string r = f("Escenario %s, %.0f s desde la alarma: %d de %d evacuados, %d sin ruta", m.escenario.c_str(),
                          s.tiempo - s.tAlarma, m.evacuados, (int)s.agentes.size(), m.sinRuta);
        if (dato == DatoEstado::General) r += f(", %d contactos, tiempo medio %.1f s", m.contactos, m.tiempoMedio);
        return r + ".";
    }
    case TipoComando::CompararRutas: {
        glm::vec3 o(av.pos.x, 0.0f, av.pos.y);
        int amb = ambienteCercano(g, av.pos);
        if (c.entero >= 0) {
            int n = nodoRepresentativo(g, c.entero);
            if (n >= 0) o = g.nodos[n].pos;
            amb = c.entero;
        }
        auto buscar = [&](bool aEstrella, int evitar = -1) {
            return c.entero2 >= 0 ? buscarRutaANodo(g, o, amb, c.entero2, aEstrella, evitar)
                                  : buscarRuta(g, o, amb, aEstrella, evitar);
        };
        std::string desde = amb >= 0 ? g.ambientes[amb].nombre : "aqui";
        d.rutas = ComparacionRutas{o, buscar(true), {}, -1, (float)s.tiempo};
        ComparacionRutas& rutas = *d.rutas;
        const ResultadoRuta& a = rutas.principal;
        ResultadoRuta dj = buscar(false);
        if (!a.hay) return "Desde " + desde + " no hay ninguna ruta disponible.";
        std::string fin = g.nodos[a.nodos.back()].nombre;
        std::string r = f("Desde %s hasta %s: A* %.1f m (expandio %d nodos), Dijkstra %.1f m (expandio %d).", desde.c_str(),
                          fin.c_str(), a.longitud, a.expandidos, dj.longitud, dj.expandidos);
        if (!c.bandera) return r;
        // A otra salida: excluye el destino principal. A un destino concreto: evita la primera
        // abertura intermedia. Es una consulta sobre el grafo, no un bloqueo en la simulación.
        bool haciaSalida = c.entero2 < 0;
        if (haciaSalida) rutas.evitar = a.nodos.back();
        else {
            auto it = std::find_if(a.nodos.begin(), a.nodos.end(), [&](int n) {
                return n != c.entero2 && esAbertura(g.nodos[n]);
            });
            if (it != a.nodos.end()) rutas.evitar = *it;
        }
        if (rutas.evitar < 0) return r + " No hay una abertura intermedia que permita comparar una alternativa.";
        rutas.alternativa = buscar(true, rutas.evitar);
        const ResultadoRuta& alt = rutas.alternativa;
        if (!alt.hay) return r + (haciaSalida ? " No hay otra salida alcanzable con los bloqueos actuales."
                                              : " No hay ruta alternativa sin pasar por " + g.nodos[rutas.evitar].nombre + ".");
        return r + f(" Elegi la ruta principal porque es la mas corta. Alternativa: %.1f m hasta %s (%+.1f m).",
                     alt.longitud, g.nodos[alt.nodos.back()].nombre.c_str(), alt.longitud - a.longitud)
                 + (haciaSalida ? " Las rutas pueden compartir tramos." : " Evita " + g.nodos[rutas.evitar].nombre + ".");
    }
    case TipoComando::Cancelar:
        return e.nota == "no habia orden de movimiento en curso" ? "No habia ninguna orden de movimiento que cancelar."
                                                                 : "Cancele la orden anterior (" + e.nota.substr(e.nota.find(':') + 2) + ").";
    case TipoComando::RepetirUltimaRespuesta:
        return "Repito: " + d.ultimaRespuesta;
    default:
        return "";
    }
}

std::string armarRespuesta(const DatosRespuesta& d)
{
    std::string r;
    for (size_t i = 0; i < d.ordenes->size(); i++) {
        const OrdenValidada& o = (*d.ordenes)[i];
        std::string frase = responderUna(o, (*d.ejecuciones)[i], d);
        if (!o.nota.empty()) frase = o.nota + " " + frase;  // lo que decidió el validador, primero
        r += (r.empty() ? "" : " ") + frase;
    }
    return r;
}
