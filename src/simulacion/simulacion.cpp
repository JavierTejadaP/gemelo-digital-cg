#include "simulacion.h"
#include "simulacion/escenarios.h"

#include <algorithm>
#include <cmath>

// ---- Parámetros (valores de demostración; declarados en el README) ----
static const float VEL_MIN = 1.1f, VEL_MAX = 1.5f;           // velocidad deseada ~ U(1.1, 1.5) m/s (media 1.3)
static const float REACCION_MIN = 1.0f, REACCION_MAX = 5.0f; // tiempo de reacción ~ U(1, 5) s
static const float D_SEPARACION = 1.0f;   // D: a esta distancia (centro a centro) empieza a apartarse
static const float K_SEPARACION = 1.0f;   // m/s: rapidez con que se aparta si están encima
static const float DIST_MURO = RADIO_AGENTE + 0.075f;  // radio + medio espesor del muro (0.15 m)
static const float RADIO_PUERTA = 0.6f;  // un agente "ocupa" la puerta si su centro está a menos de esto
static const float ANCHO_POR_PERSONA = 0.7f;  // capacidad de una puerta = ancho / 0.7 (mínimo 1)
static const float DIST_COLA = 1.2f;      // a menos de esto de una puerta llena, se detiene a esperar
static const int MAX_PASOS_CUADRO = 20;   // si el render se atrasa mucho, no se intenta alcanzar todo
static const float FRENO_HUMO = 0.6f;     // con humo H la rapidez es v·(1 − 0.6·H): con H = 1, el 40 %
static const float K_ESQUIVAR = 1.0f;     // m/s: cuánto se corre al lado libre ante un escombro adelante
static const float ALCANCE_ESQUIVAR = 2.5f;  // m: empieza a esquivar un escombro a esta distancia

static bool seMueve(EstadoAgente e) { return e == EstadoAgente::Evacuando || e == EstadoAgente::Esperando; }

const char* nombreEstado(EstadoAgente e)
{
    switch (e) {
    case EstadoAgente::Normal:    return "Normal";
    case EstadoAgente::Protegiendose: return "Protegiendose";
    case EstadoAgente::Alerta:    return "Alerta";
    case EstadoAgente::Evacuando: return "Evacuando";
    case EstadoAgente::Esperando: return "Esperando";
    case EstadoAgente::Bajando:   return "Bajando";
    default:                      return "Evacuado";
    }
}

const char* nombreEscenario(Escenario e)
{
    switch (e) {
    case Escenario::Incendio: return "incendio";
    case Escenario::Sismo:    return "sismo";
    default:                  return "evacuacion";
    }
}

// Número al azar en [a, b). Se arma a mano desde mt19937 (cuyo resultado SÍ fija el estándar
// de C++) para que la misma semilla dé los mismos números con cualquier compilador.
float azar(std::mt19937& rng, float a, float b)
{
    return a + (b - a) * (float)(rng() / 4294967296.0);
}

// ---- Geometría 2D en el plano XZ del piso ----
// (cruzaObstaculo y salirDeHuella están en grafo_nav: muros, bordes de tarimas y muebles)

// Mueve p en 'delta' sin atravesar muros ni muebles. Si el tramo directo cruza uno, intenta
// deslizar solo en X o solo en Z (muros y muebles son paralelos a X o a Z); si no, no se mueve.
static void mover(const GrafoNav& g, glm::vec2& p, glm::vec2 delta, bool manual = false)
{
    const glm::vec2 opciones[3] = { delta, { delta.x, 0.0f }, { 0.0f, delta.y } };
    for (const glm::vec2& d : opciones) {
        if (d.x == 0.0f && d.y == 0.0f) continue;
        glm::vec2 siguiente = p + d;
        if (manual && (ambienteCercano(g, siguiente) < 0 || !pasoManualLibre(g, p, siguiente))) continue;
        if (!cruzaObstaculo(g, p, siguiente)) {
            p = siguiente;
            return;
        }
    }
}

// Punto del segmento ab más cercano a p.
static glm::vec2 puntoCercano(glm::vec2 p, glm::vec2 a, glm::vec2 b)
{
    glm::vec2 ab = b - a;
    float largo2 = glm::dot(ab, ab);
    if (largo2 < 1e-8f) return a;
    return a + glm::clamp(glm::dot(p - a, ab) / largo2, 0.0f, 1.0f) * ab;
}

// Ambiente que contiene p; si quedó justo fuera (por centímetros), el más cercano a < 0.5 m.
int ambienteCercano(const GrafoNav& g, glm::vec2 p)
{
    int amb = ambienteEn(g, p.x, p.y);
    float mejor = 0.5f;
    for (int i = 0; amb < 0 && i < (int)g.ambientes.size(); i++) {
        const AmbienteNav& a = g.ambientes[i];
        float dx = std::max({ a.x0 - p.x, 0.0f, p.x - a.x1 });
        float dz = std::max({ a.z0 - p.y, 0.0f, p.y - a.z1 });
        if (std::sqrt(dx * dx + dz * dz) < mejor) amb = i;
    }
    return amb;
}

// Ruta A* desde la posición actual del agente hasta la salida más cercana no bloqueada.
static void calcularRuta(Agente& a, const GrafoNav& g)
{
    a.ruta.clear();
    a.siguiente = 0;
    a.cruzando = false;
    ResultadoRuta r = buscarRuta(g, glm::vec3(a.pos.x, 0.0f, a.pos.y), ambienteCercano(g, a.pos), true);
    a.sinRuta = !r.hay;
    if (r.hay) a.ruta = r.nodos;
}

static glm::vec2 posNodo(const GrafoNav& g, int nodo) { return { g.nodos[nodo].pos.x, g.nodos[nodo].pos.z }; }

// Hacia dónde camina ahora: el punto de cruce de la puerta, o el nodo actual de su ruta.
static glm::vec2 objetivo(const Agente& a, const GrafoNav& g)
{
    return a.cruzando ? a.cruce : posNodo(g, a.ruta[a.siguiente]);
}

static bool puertaLlena(const Simulacion& s, const GrafoNav& g, int i, int nodo, float di);

// Llegó cerca del nodo actual: pasa al siguiente. Si el nodo es una puerta, antes de seguir
// cruza hasta un punto 0.6 m al otro lado, perpendicular al muro (así atraviesa el hueco de
// frente y no roza el marco); empieza a cruzar solo si la puerta no está llena.
// Solo avanza si VE el nuevo objetivo (la recta no cruza muros).
static void avanzar(Simulacion& s, const GrafoNav& g, int i)
{
    Agente& a = s.agentes[i];
    int nodo = a.ruta[a.siguiente];
    const NodoNav& n = g.nodos[nodo];
    glm::vec2 sig = posNodo(g, a.ruta[a.siguiente + 1]);
    if (n.tipo != TipoNodoNav::Puerta) {
        if (cruzaObstaculo(g, a.pos, sig)) return;
        a.siguiente++;
        return;
    }
    // Lado de destino = el del nodo siguiente; si este está sobre el mismo muro, el contrario al agente.
    glm::vec2 c = posNodo(g, nodo);
    float lado = glm::dot(n.normal, sig - c);
    if (std::fabs(lado) < 0.1f) lado = -glm::dot(n.normal, a.pos - c);
    glm::vec2 cruce = c + n.normal * (lado >= 0.0f ? 0.6f : -0.6f);
    if (cruzaObstaculo(g, a.pos, cruce) || puertaLlena(s, g, i, nodo, glm::length(c - a.pos))) return;
    a.siguiente++;
    a.cruzando = true;
    a.cruce = cruce;
}

// ¿Está llena la puerta 'nodo' para el agente i (que está a di de su centro)? Ocupan la puerta:
// los que la están cruzando ahora (tienen prioridad) y los que van a ella, a menos de
// RADIO_PUERTA y más cerca que i (orden de llegada). Llena = ocupan >= capacidad.
static bool puertaLlena(const Simulacion& s, const GrafoNav& g, int i, int nodo, float di)
{
    int capacidad = std::max(1, (int)(g.nodos[nodo].ancho / ANCHO_POR_PERSONA));
    glm::vec2 c = posNodo(g, nodo);
    int ocupan = 0;
    for (int j = 0; j < (int)s.agentes.size(); j++) {
        const Agente& b = s.agentes[j];
        if (j == i || !seMueve(b.estado) || b.sinRuta) continue;
        if (b.cruzando) {
            if (b.ruta[b.siguiente - 1] == nodo) ocupan++;  // la puerta que está cruzando
        } else if (b.ruta[b.siguiente] == nodo) {
            float dj = glm::length(b.pos - c);
            if (dj < RADIO_PUERTA && dj < di) ocupan++;
        }
    }
    return ocupan >= capacidad;
}

static void registrarSalida(Agente& a, float tiempoDesdeAlarma)
{
    a.estado = EstadoAgente::Evacuado;
    a.salida = a.ruta.back();
    a.tiempoEvacuacion = tiempoDesdeAlarma;
}

// Bajo el piso 3 se recorre la ruta 3D. Los contactos y el humo se calculan en el piso de origen.
static void pasoBajada(Agente& a, const GrafoNav& g, float dt, float tiempoDesdeAlarma)
{
    glm::vec3 p = a.posicionEnPiso();
    float disponible = a.velocidadDeseada * dt;
    while (a.siguiente < (int)a.ruta.size()) {
        glm::vec3 destino = g.nodos[a.ruta[a.siguiente]].pos;
        glm::vec3 hacia = destino - p;
        float distancia = glm::length(hacia);
        if (distancia > disponible) {
            p += hacia * (disponible / distancia);
            break;
        }
        p = destino;
        disponible -= distancia;
        a.siguiente++;
    }
    a.pos = {p.x, p.z};
    a.altura = p.y;
    if (a.siguiente == (int)a.ruta.size())
        registrarSalida(a, tiempoDesdeAlarma - disponible / a.velocidadDeseada);
}

// ---- Avatar principal ----

bool rutaAPunto(const GrafoNav& g, glm::vec2 desde, glm::vec2 hasta, std::vector<glm::vec2>& puntos,
                std::vector<int>& nodos, float& longitud)
{
    puntos.clear();
    nodos.clear();
    if (!cruzaObstaculo(g, desde, hasta)) {  // se ven: va recto
        puntos.push_back(hasta);
        longitud = glm::length(hasta - desde);
        return true;
    }
    int ambDesde = ambienteCercano(g, desde), ambHasta = ambienteCercano(g, hasta);
    if (ambDesde < 0 || ambHasta < 0) return false;
    // Candidatos: los nodos libres del ambiente de llegada que ven el punto 'hasta'.
    float mejor = 1e9f;
    ResultadoRuta elegida;
    for (int n : g.ambientes[ambHasta].nodos) {
        glm::vec2 pn(g.nodos[n].pos.x, g.nodos[n].pos.z);
        if (g.nodos[n].bloqueado || cruzaObstaculo(g, pn, hasta)) continue;
        ResultadoRuta r = buscarRutaANodo(g, glm::vec3(desde.x, 0.0f, desde.y), ambDesde, n, true);
        float total = r.longitud + glm::length(hasta - pn);
        if (r.hay && total < mejor) { mejor = total; elegida = r; }
    }
    if (!elegida.hay) return false;
    for (int n : elegida.nodos) puntos.push_back(posNodo(g, n));
    puntos.push_back(hasta);
    nodos = elegida.nodos;
    longitud = mejor;
    return true;
}

// Calcula la ruta del avatar hasta 'hasta' y lo pone en 'modo'. false = no hay ruta (no se mueve).
static bool planificarAvatar(AvatarPrincipal& av, const GrafoNav& g, glm::vec2 hasta, ModoAvatar modo)
{
    std::vector<glm::vec2> puntos;
    std::vector<int> nodos;
    float largo = 0.0f;
    if (!rutaAPunto(g, av.pos, hasta, puntos, nodos, largo)) return false;
    av.puntos = puntos;
    av.nodosRuta = nodos;
    av.siguiente = 0;
    av.longitudRuta = largo;
    av.direccionManual = glm::vec2(0.0f);
    av.modo = modo;
    return true;
}

// Deja al avatar quieto y sin orden de movimiento.
static void anularOrdenAvatar(AvatarPrincipal& av)
{
    av.modo = ModoAvatar::Quieto;
    av.direccionManual = glm::vec2(0.0f);
    av.puntos.clear();
    av.nodosRuta.clear();
    av.agenteSeguido = -1;
    av.orden.clear();
}

// Un paso del avatar: camina hacia el punto actual de su ruta a VEL_AVATAR (sin cruzar muros).
// Al seguir, recalcula la ruta al agente cada 1 s y se queda a 1.5 m de él.
static void pasoAvatar(Simulacion& s, const GrafoNav& g, float dt)
{
    AvatarPrincipal& av = s.avatar;
    if (av.direccionManual != glm::vec2(0.0f)) {
        glm::vec2 delta = glm::normalize(av.direccionManual) * (VEL_AVATAR * dt);
        mover(g, av.pos, delta, true);
        return;
    }
    if (av.modo == ModoAvatar::Siguiendo) {
        const Agente& a = s.agentes[av.agenteSeguido];
        if (!enPisoInicial(a.estado)) {
            av.aviso = "El agente " + std::to_string(av.agenteSeguido) + " ya salio del piso; deje de seguirlo.";
            anularOrdenAvatar(av);
            return;
        }
        av.tReplanificar -= dt;
        if (av.tReplanificar <= 0.0f) {
            av.tReplanificar = 1.0f;
            planificarAvatar(av, g, a.pos, ModoAvatar::Siguiendo);
        }
        if (glm::length(a.pos - av.pos) < 1.5f) return;  // ya está a su lado
    }
    if (av.modo == ModoAvatar::Quieto || av.siguiente >= (int)av.puntos.size()) return;
    glm::vec2 hacia = av.puntos[av.siguiente] - av.pos;
    float d = glm::length(hacia), paso = VEL_AVATAR * dt;
    glm::vec2 antes = av.pos;
    if (d <= paso) {
        mover(g, av.pos, hacia);
        av.siguiente++;
    } else {
        mover(g, av.pos, hacia / d * paso);
    }
    av.recorrido += glm::length(av.pos - antes);
    if (av.modo == ModoAvatar::Yendo && av.siguiente >= (int)av.puntos.size()) {
        av.aviso = "Llegue a destino (" + av.orden + ").";
        anularOrdenAvatar(av);
    }
}

// Aulas, laboratorios y oficinas (por el prefijo del nombre en el JSON).
bool esOcupable(const std::string& nombre)
{
    for (const char* prefijo : { "Aula", "Laboratorio", "Of", "Cubiculo", "Sala", "Direccion" })
        if (nombre.rfind(prefijo, 0) == 0) return true;
    return false;
}

void reiniciarSimulacion(Simulacion& s, GrafoNav& g, int n, unsigned semilla)
{
    // Se liberan las aberturas que bloqueó el escenario anterior (las manuales siguen).
    for (int nodo : s.bloqueosEscenario) g.nodos[nodo].bloqueado = false;
    if (!s.bloqueosEscenario.empty()) s.cambioBloqueos = true;
    s.bloqueosEscenario.clear();
    s.escenario = Escenario::Evacuacion;
    s.incendio = Incendio();
    s.sismo = Sismo();

    if (s.avatar.modo == ModoAvatar::Siguiendo) anularOrdenAvatar(s.avatar);  // los agentes cambian

    s.nAgentes = n;
    s.semilla = semilla;
    s.rng.seed(semilla);
    s.rngEscenario.seed(semilla + 1000003u);  // otra secuencia, derivada de la misma semilla
    s.acumulador = 0.0;
    s.pasos = 0;
    s.tiempo = 0.0;
    s.alarma = false;
    s.tAlarma = 0.0;
    s.tInicioReaccion = 0.0;
    s.contactos = 0;
    s.agentes.clear();
    s.enContacto.assign(n, std::vector<char>(n, 0));
    s.congestion.assign(g.nodos.size(), CongestionPuerta());

    std::vector<int> salas;
    float areaTotal = 0.0f;
    for (int i = 0; i < (int)g.ambientes.size(); i++) {
        if (!esOcupable(g.ambientes[i].nombre)) continue;
        salas.push_back(i);
        areaTotal += (g.ambientes[i].x1 - g.ambientes[i].x0) * (g.ambientes[i].z1 - g.ambientes[i].z0);
    }
    if (salas.empty()) return;

    for (int k = 0; k < n; k++) {
        Agente a;
        // Sala al azar con probabilidad proporcional a su área (más área, más gente).
        float r = azar(s.rng, 0.0f, areaTotal);
        int sala = salas.back();
        for (int i : salas) {
            const AmbienteNav& amb = g.ambientes[i];
            float area = (amb.x1 - amb.x0) * (amb.z1 - amb.z0);
            if (r < area) { sala = i; break; }
            r -= area;
        }
        // Punto al azar dentro de la sala, a 0.4 m de los muros y sin pisar a otro agente.
        const AmbienteNav& amb = g.ambientes[sala];
        const float m = 0.4f;
        for (int intento = 0; intento < 30; intento++) {
            a.pos = { azar(s.rng, amb.x0 + m, amb.x1 - m), azar(s.rng, amb.z0 + m, amb.z1 - m) };
            bool libre = true;
            for (const Agente& b : s.agentes)
                if (glm::length(b.pos - a.pos) < 2.0f * RADIO_AGENTE + 0.1f) { libre = false; break; }
            if (libre) break;
        }
        // En un aula amoblada el punto sorteado se lleva al PUESTO libre más cercano (al costado
        // de un asiento, en el pasillo): así nadie nace dentro de un mueble. No se sortea nada
        // extra, por eso la misma semilla sigue dando el mismo resultado.
        if (amb.amueblado) {
            float mejor = 1e9f;
            glm::vec2 elegido = a.pos;
            for (const PuestoNav& p : g.puestos) {
                if (p.ambiente != sala) continue;
                bool ocupado = false;
                for (const Agente& b : s.agentes)
                    if (glm::length(b.pos - p.pos) < 2.0f * RADIO_AGENTE + 0.1f) { ocupado = true; break; }
                float d = glm::length(p.pos - a.pos);
                if (!ocupado && d < mejor) { mejor = d; elegido = p.pos; }
            }
            a.pos = elegido;
        }
        a.ambienteInicial = sala;
        a.velocidadDeseada = azar(s.rng, VEL_MIN, VEL_MAX);
        a.tiempoReaccion = azar(s.rng, REACCION_MIN, REACCION_MAX);
        s.agentes.push_back(a);
    }
}

void aplicarBloqueo(Simulacion& s, GrafoNav& g, int nodo, bool bloquear)
{
    g.nodos[nodo].bloqueado = bloquear;
    s.cambioBloqueos = true;
    // Recalculan los que tienen un nodo bloqueado en lo que les falta de ruta, y los que no
    // tenían ruta (quizá ahora sí la hay).
    for (Agente& a : s.agentes) {
        if (!seMueve(a.estado)) continue;
        bool afectada = a.sinRuta;
        for (size_t k = a.siguiente; k < a.ruta.size() && !afectada; k++)
            afectada = g.nodos[a.ruta[k]].bloqueado;
        if (afectada) calcularRuta(a, g);
    }
}

// Empieza un escenario: suena la alarma (una sola vez por Reiniciar) y cada agente Normal pasa
// a 'estado' (Alerta; en el sismo, Protegiendose).
static void empezarEscenario(Simulacion& s, Escenario e, EstadoAgente estado)
{
    s.escenario = e;
    s.alarma = true;
    s.tAlarma = s.tInicioReaccion = s.tiempo;
    for (Agente& a : s.agentes)
        if (a.estado == EstadoAgente::Normal) a.estado = estado;
}

// Órdenes al avatar (vienen del validador, con índices ya revisados). Devuelve si se pudo y qué hizo.
static bool aplicarOrden(Simulacion& s, GrafoNav& g, const Comando& c, std::string& nota)
{
    AvatarPrincipal& av = s.avatar;
    switch (c.tipo) {
    case TipoComando::Moverse: {
        const NodoNav& n = g.nodos[c.entero];
        if (!planificarAvatar(av, g, { n.pos.x, n.pos.z }, ModoAvatar::Yendo)) {
            nota = "no hay ruta hasta " + n.nombre;
            return false;
        }
        av.orden = "ir a " + n.nombre;
        av.recorrido = 0.0f;
        nota = av.orden;
        return true;
    }
    case TipoComando::Detenerse:
        nota = av.modo == ModoAvatar::Quieto ? "ya estaba quieto" : "detenido (" + av.orden + ")";
        av.direccionManual = glm::vec2(0.0f);
        av.modo = ModoAvatar::Quieto;  // la orden sigue anotada: Cancelar la anula
        return true;
    case TipoComando::Seguir:
        if (!enPisoInicial(s.agentes[c.entero].estado)) {
            nota = "el agente ya salio del piso";
            return false;
        }
        av.agenteSeguido = c.entero;
        if (!planificarAvatar(av, g, s.agentes[c.entero].pos, ModoAvatar::Siguiendo)) {
            nota = "no hay ruta hasta el agente";
            av.agenteSeguido = -1;
            return false;
        }
        av.tReplanificar = 1.0f;
        av.orden = "seguir al agente " + std::to_string(c.entero);
        av.recorrido = 0.0f;
        nota = av.orden;
        return true;
    case TipoComando::Evacuar: {
        if (s.alarma) {
            nota = std::string("ya hay un escenario en curso (") + nombreEscenario(s.escenario) + ")";
            return false;
        }
        if (c.entero == 1) aplicarComando(s, g, cmdIniciarIncendio(c.entero2, 45.0f, 0.5f));
        else if (c.entero == 2) aplicarComando(s, g, cmdIniciarSismo(15.0f, 3, 4));
        else aplicarComando(s, g, cmdIniciarEvacuacion());
        nota = std::string("escenario ") + nombreEscenario(s.escenario) + " iniciado";
        // El avatar también sale, por la salida más cercana.
        ResultadoRuta r = buscarRuta(g, glm::vec3(av.pos.x, 0.0f, av.pos.y), ambienteCercano(g, av.pos), true);
        if (r.hay) {  // camina la ruta de A* hasta el inicio de la escalera (ahí sale del piso)
            av.puntos.clear();
            av.nodosRuta.clear();
            for (int n : r.nodos) {             // en el piso solo camina hasta la escalera
                if (g.nodos[n].tipo == TipoNodoNav::Salida) break;
                av.puntos.push_back(posNodo(g, n));
                av.nodosRuta.push_back(n);
                if (g.nodos[n].tipo == TipoNodoNav::Escalera) break;
            }
            av.siguiente = 0;
            av.longitudRuta = r.longitud;
            av.direccionManual = glm::vec2(0.0f);
            av.modo = ModoAvatar::Yendo;
            av.orden = "evacuar por " + g.nodos[r.nodos.back()].nombre;
            av.recorrido = 0.0f;
            nota += "; " + av.orden;
        } else {
            nota += "; el avatar no tiene salida disponible";
        }
        return true;
    }
    case TipoComando::BloquearRuta: {
        aplicarBloqueo(s, g, c.entero, c.bandera);
        nota = std::string(c.bandera ? "bloqueado " : "desbloqueado ") + g.nodos[c.entero].nombre;
        // Si la ruta del avatar pasaba por ahí, la recalcula hasta el mismo destino.
        bool corta = false;
        for (int n : av.nodosRuta) corta = corta || g.nodos[n].bloqueado;
        if (corta && av.modo == ModoAvatar::Yendo) {
            if (planificarAvatar(av, g, av.puntos.back(), ModoAvatar::Yendo)) {
                nota += "; recalcule mi ruta";
            } else {
                nota += "; me quede sin ruta y me detuve";
                anularOrdenAvatar(av);
            }
        }
        return true;
    }
    case TipoComando::ActivarLuces:
        s.lucesPendientes.push_back({ c.entero, c.bandera });
        nota = std::string(c.entero == 0 ? "luces principales " : "luces de emergencia ") +
               (c.bandera ? "encendidas" : "apagadas");
        return true;
    case TipoComando::Cancelar:
        nota = av.orden.empty() ? "no habia orden de movimiento en curso" : "anulada la orden: " + av.orden;
        anularOrdenAvatar(av);
        return true;
    default:  // Inspeccionar, Localizar, ConsultarEstado, CompararRutas, Repetir: solo leen
        nota = "consulta";
        return true;
    }
}

void aplicarComando(Simulacion& s, GrafoNav& g, const Comando& c)
{
    if (c.tipo >= TipoComando::Moverse) {  // órdenes al avatar: se anota el resultado
        Ejecucion e{ c.id, c.tipo, false, "" };
        e.ok = aplicarOrden(s, g, c, e.nota);
        if (c.id > 0) s.ejecutados.push_back(e);
        return;
    }
    switch (c.tipo) {
    case TipoComando::IniciarEvacuacion:
        if (s.alarma) break;  // un escenario por Reiniciar
        empezarEscenario(s, Escenario::Evacuacion, EstadoAgente::Alerta);
        break;
    case TipoComando::IniciarIncendio:
        if (s.alarma) break;
        // Validación: el foco debe ser un ambiente del JSON (o -1 = al azar).
        if (c.entero < -1 || c.entero >= (int)g.ambientes.size()) break;
        empezarEscenario(s, Escenario::Incendio, EstadoAgente::Alerta);
        iniciarIncendio(s, g, c.entero, c.real, c.real2);
        break;
    case TipoComando::IniciarSismo:
        if (s.alarma) break;
        empezarEscenario(s, Escenario::Sismo, EstadoAgente::Protegiendose);
        iniciarSismo(s, g, c.real, c.entero, c.entero2);
        s.tInicioReaccion = s.tAlarma + s.sismo.duracion;  // reaccionan cuando deja de temblar
        break;
    case TipoComando::Reiniciar:
        reiniciarSimulacion(s, g, std::clamp(c.entero, 1, 200), c.semilla);
        break;
    case TipoComando::Pausar:
        s.pausa = true;
        break;
    case TipoComando::Reanudar:
        s.pausa = false;
        break;
    case TipoComando::DireccionAvatar:
        if (c.real != 0.0f || c.real2 != 0.0f) {
            anularOrdenAvatar(s.avatar);
            s.avatar.aviso.clear();
        }
        s.avatar.direccionManual = { c.real, c.real2 };
        break;
    case TipoComando::CambiarVelocidad:
        s.velocidad = std::clamp(c.real, 0.25f, 8.0f);
        break;
    case TipoComando::BloquearAbertura: {
        // Validación: solo puertas, pasos y escaleras se pueden bloquear.
        int n = c.entero;
        if (n < 0 || n >= (int)g.nodos.size()) break;
        TipoNodoNav t = g.nodos[n].tipo;
        if (t != TipoNodoNav::Puerta && t != TipoNodoNav::Paso && t != TipoNodoNav::Escalera) break;
        aplicarBloqueo(s, g, n, c.bandera);
        break;
    }
    default:
        break;
    }
}

void actualizarSimulacion(Simulacion& s, GrafoNav& g, ColaComandos& cola, float dtReal)
{
    auto procesarComandos = [&]() {
        for (const Comando& c : cola.sacarTodos()) aplicarComando(s, g, c);
    };
    if (s.pausa) {  // en pausa el tiempo simulado no avanza, pero los comandos se atienden
        procesarComandos();
        return;
    }
    // Acumulador: el tiempo real de este cuadro (por el factor x1/x2/x4) se guarda y se gasta
    // en pasos IGUALES de DT_SIM. Lo que sobra (menos de un paso) queda para el cuadro siguiente.
    s.acumulador += std::min(dtReal, 0.25f) * s.velocidad;
    int n = 0;
    while (s.acumulador >= DT_SIM) {
        procesarComandos();       // al inicio de cada paso
        if (s.pausa) return;      // un Pausar detiene los pasos que faltaban
        if (n == MAX_PASOS_CUADRO) { s.acumulador = 0.0; break; }
        pasoSimulacion(s, g, DT_SIM);
        s.acumulador -= DT_SIM;
        n++;
    }
}

void pasoSimulacion(Simulacion& s, GrafoNav& g, float dt)
{
    s.pasos++;
    s.tiempo += dt;
    const int N = (int)s.agentes.size();

    // 0) Escenario: el incendio avanza (fuego, humo y bloqueos) antes de mover a nadie.
    actualizarIncendio(s, g, dt);
    pasoAvatar(s, g, dt);  // teclado o ruta pedida por voz/texto
    for (Agente& a : s.agentes)
        if (a.estado == EstadoAgente::Bajando) pasoBajada(a, g, dt, (float)(s.tiempo - s.tAlarma));

    // 1) Protegiendose -> Alerta cuando deja de temblar; Alerta -> Evacuando cuando pasa su
    //    tiempo de reacción, contado desde tInicioReaccion (o Esperando si no hay salida).
    for (Agente& a : s.agentes) {
        if (a.estado == EstadoAgente::Protegiendose && s.tiempo >= s.tInicioReaccion)
            a.estado = EstadoAgente::Alerta;
        if (a.estado != EstadoAgente::Alerta || s.tiempo - s.tInicioReaccion < a.tiempoReaccion) continue;
        calcularRuta(a, g);
        a.estado = a.sinRuta ? EstadoAgente::Esperando : EstadoAgente::Evacuando;
    }
    // Exposición al humo de los que siguen en el piso.
    if (s.incendio.activo)
        for (Agente& a : s.agentes)
            if (enPisoInicial(a.estado)) a.exposicionHumo += humoEn(s, g, a.pos) * dt;

    // 2) Velocidad deseada: hacia el siguiente nodo de la ruta a su rapidez, o 0 si espera.
    //    Aquí se decide Evacuando <-> Esperando.
    std::vector<glm::vec2> vel(N, glm::vec2(0.0f));
    std::vector<float> rapidez(N, 0.0f);          // rapidez deseada en este paso (el humo la baja)
    std::vector<int> esperan(g.nodos.size(), 0);  // cuántos esperan cada puerta en este paso
    for (int i = 0; i < N; i++) {
        Agente& a = s.agentes[i];
        if (!seMueve(a.estado)) continue;
        // Si los empujones lo dejaron detrás de un muro (ya no ve su objetivo), recalcula
        // su ruta con A* desde donde está.
        if (!a.sinRuta && cruzaObstaculo(g, a.pos, objetivo(a, g))) calcularRuta(a, g);
        rapidez[i] = a.velocidadDeseada * (1.0f - FRENO_HUMO * humoEn(s, g, a.pos));
        if (a.sinRuta) { a.estado = EstadoAgente::Esperando; continue; }
        int nodo = a.ruta[a.siguiente];
        glm::vec2 hacia = objetivo(a, g) - a.pos;
        float d = glm::length(hacia);
        bool esperar = !a.cruzando && g.nodos[nodo].tipo == TipoNodoNav::Puerta && d < DIST_COLA &&
                       puertaLlena(s, g, i, nodo, d);
        if (esperar) {
            a.estado = EstadoAgente::Esperando;
            esperan[nodo]++;
            s.congestion[nodo].esperaTotal += dt;
        } else {
            a.estado = EstadoAgente::Evacuando;
            if (d > 1e-4f) vel[i] = rapidez[i] * hacia / d;
        }
    }
    for (size_t n = 0; n < esperan.size(); n++)
        s.congestion[n].colaMax = std::max(s.congestion[n].colaMax, esperan[n]);

    // 3) Separación: v_i = v_deseada_i + K · Σ_j max(0, (D − d_ij)/D) · (p_i − p_j)/d_ij,
    //    limitada a la rapidez deseada del agente. Los escombros del sismo empujan igual (con
    //    D = su radio + r + 0.5 m) y, si hay uno ADELANTE en su camino, el agente se corre hacia
    //    el lado libre del pasillo: + K_ESQUIVAR · (1 − adelante/ALCANCE) · libre.
    for (int i = 0; i < N; i++) {
        Agente& a = s.agentes[i];
        if (!seMueve(a.estado)) continue;
        glm::vec2 sep(0.0f), esquivar(0.0f);
        for (int j = 0; j < N; j++) {
            if (j == i || !enPisoInicial(s.agentes[j].estado)) continue;
            glm::vec2 dif = a.pos - s.agentes[j].pos;
            float d = glm::length(dif);
            if (d < D_SEPARACION && d > 1e-6f) sep += (D_SEPARACION - d) / D_SEPARACION * (dif / d);
        }
        float rv = glm::length(vel[i]);
        for (const Escombro& e : s.sismo.escombros) {
            glm::vec2 dif = a.pos - e.centro;
            float d = glm::length(dif), D = e.radio + RADIO_AGENTE + 0.5f;
            if (d < D && d > 1e-6f) sep += (D - d) / D * (dif / d);
            if (rv < 1e-4f) continue;
            glm::vec2 dir = vel[i] / rv;                                // hacia donde quiere ir
            float adelante = glm::dot(-dif, dir);                       // distancia al escombro en esa dirección
            float lateral = std::fabs(dir.x * -dif.y - dir.y * -dif.x); // distancia de su centro a la línea de avance
            if (adelante > 0.0f && adelante < ALCANCE_ESQUIVAR && lateral < e.radio + RADIO_AGENTE + 0.2f)
                esquivar += (1.0f - adelante / ALCANCE_ESQUIVAR) * e.libre;
        }
        glm::vec2 v = vel[i] + K_SEPARACION * sep + K_ESQUIVAR * esquivar;
        float r = glm::length(v);
        if (r > rapidez[i]) v *= rapidez[i] / r;
        vel[i] = v;
    }

    // 4) Integración (Euler): p = p + v·dt, sin cruzar muros.
    for (int i = 0; i < N; i++)
        if (seMueve(s.agentes[i].estado)) mover(g, s.agentes[i].pos, vel[i] * dt);

    // 5) Contactos y solapes: si dos círculos se pisan (d < 2r), se separan lo que se pisan
    //    (mitad cada uno; todo el que se mueve si el otro está quieto). Contacto = el paso en
    //    que empiezan a tocarse; deja de contar cuando se alejan 5 cm.
    for (int i = 0; i < N; i++) {
        Agente& a = s.agentes[i];
        if (!enPisoInicial(a.estado)) continue;
        for (int j = i + 1; j < N; j++) {
            Agente& b = s.agentes[j];
            if (!enPisoInicial(b.estado) || (!seMueve(a.estado) && !seMueve(b.estado))) continue;
            glm::vec2 dif = a.pos - b.pos;
            float d = glm::length(dif);
            if (d >= 2.0f * RADIO_AGENTE) {
                if (d > 2.0f * RADIO_AGENTE + 0.05f) s.enContacto[i][j] = 0;
                continue;
            }
            if (!s.enContacto[i][j]) {
                s.enContacto[i][j] = 1;
                s.contactos++;
                a.contactos++;
                b.contactos++;
            }
            glm::vec2 n = d > 1e-6f ? dif / d : glm::vec2(1.0f, 0.0f);
            float pisan = 2.0f * RADIO_AGENTE - d;
            if (seMueve(a.estado) && seMueve(b.estado)) {
                mover(g, a.pos, n * (pisan / 2.0f));
                mover(g, b.pos, -n * (pisan / 2.0f));
            } else if (seMueve(a.estado)) {
                mover(g, a.pos, n * pisan);
            } else {
                mover(g, b.pos, -n * pisan);
            }
        }
    }

    // 6) Muros (y bordes de tarimas): si el centro quedó a menos de DIST_MURO de un tramo sólido,
    //    se empuja hacia afuera.
    //    Escombros: si el círculo del agente pisa el del escombro, sale lo que pisa.
    for (Agente& a : s.agentes) {
        if (!seMueve(a.estado)) continue;
        for (const Escombro& e : s.sismo.escombros) {
            glm::vec2 dif = a.pos - e.centro;
            float d = glm::length(dif);
            if (d < e.radio + RADIO_AGENTE && d > 1e-6f) mover(g, a.pos, dif / d * (e.radio + RADIO_AGENTE - d));
        }
        for (const SegmentoMuro& m : g.muros) {
            glm::vec2 dif = a.pos - puntoCercano(a.pos, m.a, m.b);
            float d = glm::length(dif);
            if (d < DIST_MURO && d > 1e-6f) mover(g, a.pos, dif / d * (DIST_MURO - d));
        }
        // Muebles: si el círculo del agente pisa una huella, sale lo que pisa.
        for (const Huella& h : g.huellas) {
            glm::vec2 e = salirDeHuella(h, a.pos, RADIO_AGENTE);
            if (e != glm::vec2(0.0f)) mover(g, a.pos, e);
        }
    }

    // 7) Llegada: al punto de cruce (termina de cruzar la puerta) o al nodo actual (pasa al
    //    siguiente de la ruta). En la escalera empieza el recorrido en 3D. Basta estar a 0.6 m
    //    de una puerta: si varios se agolpan, nadie lograría pisar su centro.
    for (int i = 0; i < N; i++) {
        Agente& a = s.agentes[i];
        if (!seMueve(a.estado) || a.sinRuta) continue;
        if (a.cruzando) {
            if (glm::length(a.cruce - a.pos) < 0.3f) a.cruzando = false;
            continue;
        }
        int nodo = a.ruta[a.siguiente];
        TipoNodoNav t = g.nodos[nodo].tipo;
        float umbral = (t == TipoNodoNav::Ambiente) ? 0.5f : 0.6f;
        if (glm::length(posNodo(g, nodo) - a.pos) >= umbral) continue;
        if (t == TipoNodoNav::Escalera) {
            a.estado = EstadoAgente::Bajando;
        } else if (a.siguiente + 1 >= (int)a.ruta.size()) {
            registrarSalida(a, (float)(s.tiempo - s.tAlarma));
        } else {
            avanzar(s, g, i);
        }
    }
}
