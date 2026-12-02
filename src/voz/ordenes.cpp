#include "voz/ordenes.h"
#include "voz/interprete_prueba.h"
#include "voz/validador.h"

#include <cstdio>
#include <ctime>
#include <fstream>

static double msDesde(std::chrono::steady_clock::time_point t0)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

// Campo CSV entre comillas (las comillas internas se duplican).
static std::string campo(const std::string& s)
{
    std::string r = "\"";
    for (char c : s) r += c == '"' ? std::string("\"\"") : std::string(1, c);
    return r + "\"";
}

// Una fila por orden: fecha, origen, transcripción, confianza del STT, intenciones, parámetros,
// resultado, tiempos (ms) y respuesta.
static void registrarCSV(const EstadoOrdenes& e)
{
    if (e.rutaCSV.empty()) return;
    bool nuevo = !std::ifstream(e.rutaCSV).good();
    std::ofstream f(e.rutaCSV, std::ios::app);
    if (!f) return;
    if (nuevo)
        f << "fecha,origen,transcripcion,confianza_stt,intenciones,parametros,resultado,ms_stt,ms_validar,"
             "ms_fin_a_accion,ms_total,respuesta,interprete,ms_ia,json_crudo\n";
    char fecha[32];
    std::time_t ahora = std::time(nullptr);
    std::strftime(fecha, sizeof(fecha), "%Y-%m-%d %H:%M:%S", std::localtime(&ahora));
    std::string intenciones, parametros;
    for (const OrdenValidada& o : e.validacion.ordenes) {
        intenciones += (intenciones.empty() ? "" : " + ") + o.intencion;
        parametros += (parametros.empty() ? "" : " | ") + o.parametros;
    }
    if (!e.validacion.ok) parametros = e.json;  // rechazada: se guarda el JSON tal cual llegó
    std::string resultado = !e.validacion.ok ? "rechazada: " + e.validacion.motivo : "ejecutada";
    if (e.validacion.motivo.rfind("stt:", 0) == 0) resultado = e.validacion.motivo;  // no llegó al intérprete
    for (const Ejecucion& x : e.ejecuciones)
        if (!x.ok) resultado = "el motor no pudo: " + x.nota;
    char conf[16] = "";
    if (e.origen.confianzaStt >= 0.0f) std::snprintf(conf, sizeof(conf), "%.2f", e.origen.confianzaStt);
    const std::string& transcripcion = e.origen.textoOriginal.empty() ? e.texto : e.origen.textoOriginal;
    f << fecha << "," << (e.origen.voz ? "voz" : "texto") << "," << campo(transcripcion) << "," << conf << ","
      << campo(intenciones) << "," << campo(parametros) << "," << campo(resultado) << "," << (int)(e.origen.msStt + 0.5)
      << "," << (int)(e.msValidar + 0.5) << "," << (int)(e.msAccion + 0.5) << "," << (int)(e.msTotal + 0.5) << ","
      << campo(e.respuesta) << "," << campo(e.interprete + (e.motivoRespaldo.empty() ? "" : " (" + e.motivoRespaldo + ")"))
      << "," << (int)(e.msIA + 0.5) << "," << campo(e.jsonCrudo) << "\n";
}

static void validarYEncolar(EstadoOrdenes& e, const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                            ColaComandos& cola, float t);

void enviarOrden(EstadoOrdenes& e, const std::string& texto, const Simulacion& s, const GrafoNav& g,
                 const Iluminacion& il, ColaComandos& cola, float t, const OrigenOrden& origen)
{
    if (e.esperando) {
        e.aviso = "Espera: la orden anterior todavia no termina.";
        return;
    }
    e.aclaracion = {};
    auto inicio = std::chrono::steady_clock::now();
    e.origen = origen;
    e.t0 = origen.voz ? origen.finHabla : inicio;  // voz: el reloj corre desde que dejó de hablar
    e.msAccion = 0.0;
    e.texto = texto;
    e.ejecuciones.clear();
    e.ids.clear();
    e.respuesta.clear();
    e.aviso.clear();
    e.pidePronostico = false;
    e.visibilidadAntes = -1.0f;
    e.jsonCrudo.clear();
    e.motivoRespaldo.clear();
    e.msIA = 0.0;
    e.validacion = ResultadoValidacion();

    if (!origen.textoOriginal.empty()) {
        // Ejecuta exactamente la frase aclarada. El validador revisa el estado actual otra vez.
        e.json = interpretarPrueba(texto);
        e.interprete = "prueba (aclarada)";
        validarYEncolar(e, s, g, il, cola, t);
        return;
    }
    bool iaCaida = std::chrono::steady_clock::now() < e.iaCaidaHasta;
    if (e.ia && e.usarIA && !iaCaida && e.iaSoloSiHaceFalta) {
        std::string local = interpretarPrueba(texto);
        if (validarOrdenes(local, s, g, !e.ultimaRespuesta.empty(), texto).ok) {
            e.json = local;
            e.interprete = "prueba";
            e.motivoRespaldo = "el interprete local la entendio: no hizo falta la IA";
            validarYEncolar(e, s, g, il, cola, t);
            return;
        }
    }
    if (e.ia && e.usarIA && !iaCaida) {  // la IA piensa en OTRO hilo; atenderOrdenes revisa cada cuadro si terminó
        IIA* ia = e.ia;
        std::string ctx = contextoEscena(s, g, il);
        e.interpretacion = std::async(std::launch::async, [ia, texto, ctx]() { return ia->interpretar(texto, ctx); });
        e.interpretando = true;
        e.esperando = true;
        return;
    }
    e.json = interpretarPrueba(texto);
    e.interprete = "prueba";
    e.motivoRespaldo = !e.ia ? "sin IA configurada" : iaCaida ? "la IA no respondio hace poco (se reintenta en 30 s)"
                                                               : "IA desactivada en el panel";
    validarYEncolar(e, s, g, il, cola, t);
}

// Segunda etapa: el JSON (de la IA o del de prueba) pasa SIEMPRE por el validador; solo si todo
// está bien, los Comandos van a la cola.
static void validarYEncolar(EstadoOrdenes& e, const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                            ColaComandos& cola, float t)
{
    auto inicio = std::chrono::steady_clock::now();
    e.validacion = validarOrdenes(e.json, s, g, !e.ultimaRespuesta.empty(), e.texto);
    e.msValidar = msDesde(inicio);
    if (!e.validacion.ok) {  // no se ejecuta NADA
        e.respuesta = "No ejecute nada: " + e.validacion.motivo + ".";
        e.msTotal = msDesde(e.t0);
        e.esperando = false;
        e.nRespuestas++;
        registrarCSV(e);
        return;
    }
    for (OrdenValidada& o : e.validacion.ordenes) {
        if (o.cmd.tipo == TipoComando::ActivarLuces && e.visibilidadAntes < 0.0f)
            e.visibilidadAntes = iluminanciaPiso(il, puntosVisibilidad(g), t);  // antes de cambiarlas
        o.cmd.id = e.siguienteId++;
        e.ids.push_back(o.cmd.id);
        cola.encolar(o.cmd);
    }
    e.esperando = true;
}

void atenderOrdenes(EstadoOrdenes& e, Simulacion& s, const GrafoNav& g, const Iluminacion& il, ColaComandos& cola, float t)
{
    if (!s.avatar.aviso.empty()) {  // el avatar llegó, o el agente que seguía salió
        e.aviso = s.avatar.aviso;
        s.avatar.aviso.clear();
    }
    if (e.cargaIA.valid() && e.cargaIA.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        std::string err = e.cargaIA.get();
        e.estadoIA = err.empty() ? e.ia->nombre() + " lista" : err + ": se intentara en cada orden; si falla, interprete de prueba";
    }
    if (!e.esperando) return;
    // 0) ¿Terminó la IA? Si no respondió (o pasó el timeout) o su JSON no tiene la forma pedida,
    //    se usa el intérprete de prueba. Lo que sí tenga forma va al validador como cualquier otro.
    if (e.interpretando) {
        if (e.interpretacion.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        ResultadoIA r = e.interpretacion.get();
        e.interpretando = false;
        e.msIA = r.ms;
        e.jsonCrudo = r.json;
        if (!r.ok) e.iaCaidaHasta = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        std::string problema = !r.ok ? r.error
                             : !formaValida(r.json) ? "JSON de la IA sin la forma pedida"
                             : revisarFidelidad(r.json, e.texto);  // ¿respetó lo que se dijo?
        if (problema.empty()) {
            e.json = r.json;
            e.interprete = e.ia->nombre();
        } else {
            e.json = interpretarPrueba(e.texto);
            e.interprete = "prueba";
            e.motivoRespaldo = problema;
        }
        e.esperando = false;
        validarYEncolar(e, s, g, il, cola, t);
        return;
    }
    // 1) Recoger lo que el motor ya aplicó (en el orden de los ids).
    for (size_t k = 0; k < s.ejecutados.size();) {
        bool mio = false;
        for (int id : e.ids) mio = mio || s.ejecutados[k].id == id;
        if (mio) {
            e.ejecuciones.push_back(s.ejecutados[k]);
            s.ejecutados.erase(s.ejecutados.begin() + k);
        } else {
            k++;
        }
    }
    if (e.ejecuciones.size() < e.ids.size()) return;  // el motor todavía no llega a todos
    if (e.msAccion == 0.0) e.msAccion = msDesde(e.t0);  // latencia hasta la ACCIÓN (antes de responder)
    // 2) Pronóstico de atrapados: se lanza en otro hilo con copias y se espera sin bloquear.
    bool necesita = false;
    for (const OrdenValidada& o : e.validacion.ordenes)
        necesita = necesita || (o.cmd.tipo == TipoComando::ConsultarEstado && o.cmd.entero == (int)DatoEstado::Atrapados);
    if (necesita && !e.pidePronostico) {
        e.pidePronostico = true;
        e.simEjecutada = s;  // foto: la respuesta habla del momento en que se ejecutó
        e.grafoEjecutado = g;
        e.pronostico = std::async(std::launch::async, pronosticar, s, g);  // s y g se COPIAN aquí
        return;
    }
    if (necesita) {
        if (e.pronostico.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        e.pronosticoListo = e.pronostico.get();
    }
    // 3) Respuesta con el estado del motor ya actualizado.
    DatosRespuesta d{ &e.validacion.ordenes, &e.ejecuciones, necesita ? &e.simEjecutada : &s,
                      necesita ? &e.grafoEjecutado : &g, &il, t, e.visibilidadAntes,
                      &e.pronosticoListo, e.rutas, e.ultimaRespuesta };
    e.respuesta = armarRespuesta(d);
    bool soloRepetir = e.validacion.ordenes.size() == 1 &&
                       e.validacion.ordenes[0].cmd.tipo == TipoComando::RepetirUltimaRespuesta;
    if (!soloRepetir) e.ultimaRespuesta = e.respuesta;  // "repite" no reemplaza lo que se repite
    e.msTotal = msDesde(e.t0);
    e.esperando = false;
    e.nRespuestas++;
    registrarCSV(e);
}

static void responderSinAccion(EstadoOrdenes& e, const std::string& texto, const std::string& motivo,
                               const std::string& respuesta, const OrigenOrden& origen)
{
    e.origen = origen;
    e.texto = texto;
    e.json.clear();
    e.jsonCrudo.clear();
    e.interprete = "ninguno";
    e.motivoRespaldo.clear();
    e.msIA = 0.0;
    e.ejecuciones.clear();
    e.validacion = ResultadoValidacion();
    e.validacion.motivo = motivo;
    e.respuesta = respuesta;
    e.msValidar = e.msAccion = 0.0;
    e.msTotal = msDesde(origen.finHabla);
    e.nRespuestas++;
}

void registrarRechazoVoz(EstadoOrdenes& e, const std::string& texto, const std::string& motivo, const OrigenOrden& origen)
{
    if (e.esperando || e.aclaracion.activa()) return;
    responderSinAccion(e, texto, "stt: " + motivo,
                       "No te entendi bien (" + motivo + "). Repite la orden, por favor.", origen);
    registrarCSV(e);
}

void pedirAclaracionVoz(EstadoOrdenes& e, const std::string& texto, const OrigenOrden& origen,
                       AclaracionVoz aclaracion, const std::string& pregunta)
{
    if (e.esperando) return;
    responderSinAccion(e, texto, "esperando aclaracion", pregunta, origen);
    e.aclaracion = std::move(aclaracion);
}

void cancelarAclaracionVoz(EstadoOrdenes& e)
{
    if (!e.aclaracion.activa()) return;
    e.aclaracion = {};
    responderSinAccion(e, e.texto, "aclaracion cancelada", "Orden descartada.", e.origen);
    registrarCSV(e);
}

void sincronizarLuces(Simulacion& s, Iluminacion& il)
{
    for (auto [grupo, encender] : s.lucesPendientes) {
        if (grupo == 1) {
            il.emergencia = encender;
            continue;
        }
        il.direccional.encendida = il.puntuales[0].encendida = il.puntuales[1].encendida = il.focal.encendida = encender;
        il.LaEscena = glm::vec3(encender ? 0.10f : 0.03f);  // apagadas: como el apagón, solo siluetas
    }
    s.lucesPendientes.clear();
}
