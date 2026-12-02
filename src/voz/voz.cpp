#include "voz/voz.h"
#include "voz/interprete_prueba.h"
#include "voz/validador.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

namespace fs = std::filesystem;

const float NO_HABLA_MAX = 0.6f;  // whisper cree que no hubo habla: se pide repetir

static bool listo(const std::future<std::string>& f) { return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }

ConfigVoz leerConfigVoz(const std::string& rutaConfig)
{
    ConfigVoz c;
    std::ifstream f(rutaConfig);
    nlohmann::json d = nlohmann::json::parse(f, nullptr, false);
    if (d.is_discarded() || !d.contains("voz")) return c;
    fs::path base = fs::path(rutaConfig).parent_path();
    auto ruta = [&](const char* clave) {
        std::string r = d["voz"].value(clave, "");
        return r.empty() || fs::path(r).is_absolute() ? r : (base / r).string();
    };
    c.modeloWhisper = ruta("whisper_modelo");
    c.piperExe = ruta("piper_exe");
    c.piperVoz = ruta("piper_voz");
    return c;
}

std::string motivoRechazoStt(const ResultadoSTT& r, float confianzaMin)
{
    if (!r.ok) return r.error;
    if (r.texto.empty() || r.noHabla > NO_HABLA_MAX) return "no se escucho habla";
    if (r.confianza < confianzaMin) {
        char m[48];
        std::snprintf(m, sizeof(m), "confianza baja: %.2f < %.2f", r.confianza, confianzaMin);
        return m;
    }
    return "";
}

// Solo proponemos cambios concretos observados en pruebas, al inicio de la frase.
static std::string sugerirFrase(const std::string& texto)
{
    std::istringstream in(texto);
    std::string verbo, resto;
    if (!(in >> verbo)) return "";
    std::getline(in, resto);
    if (resto.empty()) return "";
    verbo = normalizar(verbo);
    std::string contexto = normalizar(resto);
    if (verbo == "digete") return "dirígete" + resto;
    if (verbo == "acompane" || verbo == "accompane") return "acompaña" + resto;
    if (verbo == "caminaste" && contexto.rfind(" el laboratorio ", 0) == 0) return "camina a" + resto;
    if ((verbo == "apare" || verbo == "apara") &&
        (contexto.rfind(" las luces principales", 0) == 0 || contexto.rfind(" las luces de emergencia", 0) == 0))
        return "apaga" + resto;
    return "";
}

static std::string respuestaBreve(const std::string& texto)
{
    std::string normal = normalizar(texto);
    for (char& c : normal) if (c == ',' || c == '.' || c == '!' || c == '?') c = ' ';
    std::istringstream in(normal);
    std::string palabra, respuesta;
    while (in >> palabra) respuesta += (respuesta.empty() ? "" : " ") + palabra;
    return respuesta;
}

static bool soloMovimiento(const ResultadoValidacion& r)
{
    return r.ok && r.ordenes.size() == 1 && r.ordenes[0].cmd.tipo == TipoComando::Moverse;
}

void responderAclaracionVoz(EstadoOrdenes& e, const std::string& respuesta, const Simulacion& s,
                            const GrafoNav& g, const Iluminacion& il, ColaComandos& cola, float t)
{
    if (!e.aclaracion.activa() || e.esperando) return;
    std::string breve = respuestaBreve(respuesta);
    if (breve == "no" || breve == "no gracias" || breve == "cancelar" || breve == "cancela") {
        cancelarAclaracionVoz(e);
        return;
    }

    // Si en vez de aclarar dice una orden completa y válida ("simula un incendio..."), se toma como
    // orden NUEVA: se olvida la aclaración pendiente y la frase sigue el camino de siempre.
    if (breve != "si" && breve != "confirmo" && breve != "si confirmo" &&
        validarOrdenes(interpretarPrueba(respuesta), s, g, !e.ultimaRespuesta.empty(), respuesta).ok) {
        e.aclaracion = {};
        enviarOrden(e, respuesta, s, g, il, cola, t, e.origen);
        return;
    }

    std::string frase = e.aclaracion.propuesta;
    if (e.aclaracion.destino) {
        frase = "ve a " + respuesta;
        if (!soloMovimiento(validarOrdenes(interpretarPrueba(frase), s, g, false, frase))) {
            e.respuesta = "Indica solo un destino disponible, por ejemplo Info 2, o di cancelar.";
            e.nRespuestas++;
            return;
        }
    } else if (breve != "si" && breve != "confirmo" && breve != "si confirmo") {
        e.respuesta = "Responde si para confirmar la orden mostrada, o no para descartarla.";
        e.nRespuestas++;
        return;
    }
    OrigenOrden origen = e.origen;
    origen.textoOriginal = e.texto;
    if (e.aclaracion.destino) origen.textoOriginal += " | destino: " + respuesta;
    enviarOrden(e, frase, s, g, il, cola, t, origen);
}

void procesarTranscripcionVoz(EstadoOrdenes& e, const ResultadoSTT& r, OrigenOrden origen,
                              const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                              ColaComandos& cola, float t)
{
    if (e.esperando) {
        e.aviso = "Espera: la orden anterior todavia no termina.";
        return;
    }
    origen.confianzaStt = r.confianza;
    origen.msStt = r.ms;
    std::string motivo = motivoRechazoStt(r);
    if (e.aclaracion.activa()) {
        motivo = motivoRechazoStt(r, CONFIANZA_ACLARACION_MIN);
        if (motivo.empty()) responderAclaracionVoz(e, r.texto, s, g, il, cola, t);
        else {
            e.respuesta = "No entendi la aclaracion. Vuelve a decirla o usa el panel.";
            e.nRespuestas++;
        }
        return;
    }

    if (r.ok && !r.texto.empty() && r.noHabla <= NO_HABLA_MAX) {
        std::string propuesta = sugerirFrase(r.texto);
        if (!propuesta.empty() &&
            validarOrdenes(interpretarPrueba(propuesta), s, g, !e.ultimaRespuesta.empty(), propuesta).ok) {
            std::string leida = propuesta.substr(0, propuesta.find_last_not_of(" .!?") + 1);
            pedirAclaracionVoz(e, r.texto, origen, { propuesta, false },
                               "¿Quisiste decir «" + leida + "»? Responde sí o no.");
            return;
        }
    }
    // Confianza baja pero la frase ES una orden válida: no se ejecuta sola, se pide confirmar con "sí".
    if (!motivo.empty() && r.ok && !r.texto.empty() && r.noHabla <= NO_HABLA_MAX && r.confianza >= 0.5f &&
        validarOrdenes(interpretarPrueba(r.texto), s, g, !e.ultimaRespuesta.empty(), r.texto).ok) {
        std::string leida = r.texto.substr(0, r.texto.find_last_not_of(" .!?") + 1);
        pedirAclaracionVoz(e, r.texto, origen, { r.texto, false },
                           "¿Quisiste decir «" + leida + "»? Responde sí o no.");
        return;
    }
    if (!motivo.empty()) {
        registrarRechazoVoz(e, r.texto, motivo, origen);
        return;
    }

    // Pide solo el lugar si la frase tenía un único movimiento y el destino no se pudo resolver.
    const std::string json = interpretarPrueba(r.texto);
    const auto lista = nlohmann::json::parse(json)["ordenes"];
    if (lista.size() == 1 && lista[0]["intencion"] == "moverse") {
        auto valido = validarOrdenes(json, s, g, false, r.texto);
        if (!valido.ok && (valido.motivo.find("falta decir el lugar") != std::string::npos ||
                           valido.motivo.find("no encontre") != std::string::npos ||
                           valido.motivo.find("es ambiguo") != std::string::npos)) {
            pedirAclaracionVoz(e, r.texto, origen, { "", true },
                               "A que lugar quieres que vaya? Di solo el nombre, por ejemplo Info 2.");
            return;
        }
    }
    enviarOrden(e, r.texto, s, g, il, cola, t, origen);
}

void iniciarVoz(EstadoVoz& v, const ConfigVoz& c, const std::string& carpetaPrivada)
{
    v.carpeta = carpetaPrivada;
    fs::create_directories(v.carpeta);
    // Micrófono y altavoz: si no hay, la voz no se usa pero la app sigue.
    std::string error;
    if (!abrirMicrofono(v.mic, error)) v.mensaje = error;
    if (!abrirAltavoz(v.altavoz, error)) v.estadoTts = error;
    // STT: el modelo tarda en cargar; se carga en otro hilo para que la ventana abra ya.
    if (!c.modeloWhisper.empty() && fs::exists(c.modeloWhisper)) {
        auto w = std::make_unique<STTWhisper>();
        STTWhisper* p = w.get();
        v.stt = std::move(w);
        std::string ruta = c.modeloWhisper;
        v.cargaStt = std::async(std::launch::async, [p, ruta]() {
            std::string err;
            return p->cargar(ruta, err) ? std::string() : err;
        });
        v.estadoStt = "cargando " + fs::path(ruta).filename().string() + "...";
    } else {
        v.stt = std::make_unique<STTPrueba>();
        v.estadoStt = "sin modelo de whisper (config_local.json -> voz.whisper_modelo): ordenes solo por texto";
    }
    // TTS
    if (!c.piperExe.empty() && fs::exists(c.piperExe) && fs::exists(c.piperVoz)) {
        v.tts = std::make_unique<TTSPiper>(c.piperExe, c.piperVoz, v.carpeta);
        if (v.estadoTts.empty()) v.estadoTts = "Piper listo (" + fs::path(c.piperVoz).filename().string() + ")";
    } else {
        v.tts = std::make_unique<TTSPrueba>();
        v.estadoTts = "sin Piper (config_local.json -> voz.piper_exe / piper_voz): respuestas solo en texto";
    }
}

void pulsarParaHablar(EstadoVoz& v)
{
    callar(v);  // interrupción: si el avatar estaba hablando, se calla para escuchar
    EstadoMicro e = v.mic.estado;
    if (e == EstadoMicro::Calibrando || e == EstadoMicro::EsperandoVoz || e == EstadoMicro::Hablando || v.transcribiendo) {
        cancelarVoz(v);
        return;
    }
    if (!v.mic.abierto) { v.mensaje = "No hay microfono: escribe la orden."; return; }
    if (!v.sttListo) { v.mensaje = "STT no disponible: " + v.estadoStt; return; }
    v.mensaje.clear();
    escuchar(v.mic);
}

void cancelarVoz(EstadoVoz& v)
{
    cancelarMicrofono(v.mic);
    if (v.transcribiendo) v.descartar = true;  // whisper termina en su hilo; el resultado se ignora
    v.mensaje = "Turno cancelado.";
}

static void empezarSintesis(EstadoVoz& v, const std::string& texto)
{
    ITTS* p = v.tts.get();
    std::string wav = v.carpeta + "respuesta.wav";
    v.enSintesis = texto;
    v.sintetizando = true;
    v.cancelarLectura = false;
    v.sintesis = std::async(std::launch::async, [p, texto, wav]() {
        std::string err;
        return p->sintetizar(texto, wav, err) ? std::string() : err;
    });
}

void decir(EstadoVoz& v, const std::string& texto)
{
    if (texto.empty() || dynamic_cast<TTSPrueba*>(v.tts.get())) return;  // sin TTS: queda en texto
    if (v.sintetizando) { v.pendiente = texto; return; }                 // se dice al terminar la actual
    empezarSintesis(v, texto);
}

void callar(EstadoVoz& v)
{
    detenerAudio(v.altavoz);
    v.pendiente.clear();
    if (v.sintetizando) v.cancelarLectura = true;
}

void repetirUltima(EstadoVoz& v, const EstadoOrdenes& e)
{
    std::string error;
    if (!e.ultimaRespuesta.empty() && e.ultimaRespuesta == v.textoWav)  // ya está en el WAV: no se sintetiza
        reproducirRespuesta(v, error);
    else
        decir(v, e.ultimaRespuesta);
}

void borrarDatosVoz(EstadoVoz& v)
{
    callar(v);
    std::error_code ec;
    for (const char* f : { "respuesta.wav", "tts_texto.txt" }) fs::remove(v.carpeta + f, ec);
    v.textoWav.clear();
    v.mensaje = "Datos de voz borrados (el audio del microfono nunca se guarda en disco).";
}

void atenderVoz(EstadoVoz& v, EstadoOrdenes& e, const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                ColaComandos& cola, float t)
{
    // 1) ¿Terminó de cargar el modelo?
    if (listo(v.cargaStt)) {
        std::string err = v.cargaStt.get();
        v.sttListo = err.empty();
        if (v.sttListo) {
            v.estadoStt = "whisper.cpp listo. [V] o boton para hablar";
        } else {
            v.estadoStt = err + ": ordenes solo por texto";
            v.stt = std::make_unique<STTPrueba>();
        }
    }
    // 2) Micrófono: fin de turno -> a transcribir en otro hilo. Silencio o ruido -> repetir.
    EstadoMicro em = v.mic.estado;
    if (em == EstadoMicro::Terminado && !v.transcribiendo) {
        v.turno = OrigenOrden();
        v.turno.voz = true;
        v.turno.finHabla = v.mic.finHabla;
        std::vector<float> audio = tomarAudio(v.mic);
        ISTT* p = v.stt.get();
        bool soloDestino = e.aclaracion.destino;
        v.transcripcion = std::async(std::launch::async, [p, audio, soloDestino]() {
            return p->transcribir(audio, soloDestino);
        });
        v.transcribiendo = true;
        v.descartar = false;
        v.mensaje = "Transcribiendo...";
    } else if (em == EstadoMicro::Silencio || em == EstadoMicro::Ruido) {
        tomarAudio(v.mic);  // vuelve a Apagado
        OrigenOrden o;
        o.voz = true;
        o.finHabla = std::chrono::steady_clock::now();
        if (e.aclaracion.activa()) v.mensaje = "No se escucho la aclaracion. Pulsa V para repetirla.";
        else {
            registrarRechazoVoz(e, "", em == EstadoMicro::Silencio ? "silencio" : "solo ruido", o);
            v.mensaje = e.respuesta;
        }
    }
    // 3) ¿Terminó whisper?
    if (v.transcribiendo && v.transcripcion.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        ResultadoSTT r = v.transcripcion.get();
        v.transcribiendo = false;
        if (!v.descartar) {
            v.ultimo = r;
            procesarTranscripcionVoz(e, r, v.turno, s, g, il, cola, t);
            v.mensaje.clear();
        }
    }
    // 4) Respuesta nueva -> en voz alta.
    if (e.nRespuestas != v.respuestasLeidas && !e.esperando) {
        v.respuestasLeidas = e.nRespuestas;
        if (v.leerRespuestas) decir(v, e.respuesta);
    }
    // 5) ¿Terminó Piper? -> reproducir (salvo que se haya cancelado), y seguir con lo pendiente.
    if (v.sintetizando && listo(v.sintesis)) {
        std::string err = v.sintesis.get();
        v.sintetizando = false;
        if (!err.empty()) {
            v.estadoTts = err + " (la respuesta queda en texto)";
        } else {
            v.textoWav = v.enSintesis;
            if (!v.cancelarLectura && !reproducirRespuesta(v, err)) v.estadoTts = err;
        }
        if (!v.pendiente.empty()) {
            std::string siguiente = v.pendiente;
            v.pendiente.clear();
            empezarSintesis(v, siguiente);
        }
    }
}

bool reproducirRespuesta(EstadoVoz& v, std::string& error)
{
    std::string wav = v.carpeta + "respuesta.wav";
    if (!prepararPista(v.textoWav, wav, v.pista, error)) v.pista = PistaLabial();  // sin pista: boca quieta
    if (!reproducirWav(v.altavoz, wav, error)) return false;
    v.inicioAudio = std::chrono::steady_clock::now();
    return true;
}

void cerrarVoz(EstadoVoz& v)
{
    cerrarMicrofono(v.mic);
    cerrarAltavoz(v.altavoz);
}
