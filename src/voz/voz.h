// Voz (Bloque 5, paso 2): une micrófono, STT, órdenes y TTS SIN bloquear el render.
//   [V] o botón -> micrófono (turno por energía) -> whisper en OTRO hilo -> si la confianza
//   alcanza: intérprete de prueba -> validador -> cola de comandos (lo mismo que el texto)
//   -> respuesta del motor -> Piper en OTRO hilo -> miniaudio la reproduce.
// Cada cuadro el bucle llama atenderVoz: revisa los futures (resultados de los otros hilos) sin
// esperar. Si falta un modelo o algo falla, queda la versión de prueba y todo sigue por texto.
#pragma once
#include <future>
#include <memory>
#include <string>

#include "audio/audio.h"
#include "stt/stt.h"
#include "tts/tts.h"
#include "visemas/visemas.h"
#include "voz/ordenes.h"

// Rutas de config_local.json -> "voz": { "whisper_modelo", "piper_exe", "piper_voz" }.
// Una ruta relativa se toma desde la carpeta del config (la del proyecto).
struct ConfigVoz {
    std::string modeloWhisper, piperExe, piperVoz;
};
ConfigVoz leerConfigVoz(const std::string& rutaConfig);

struct EstadoVoz {
    // STT (declarado primero: se destruye al final, después de los futures que lo usan)
    std::unique_ptr<ISTT> stt;
    std::unique_ptr<ITTS> tts;
    std::future<std::string> cargaStt;      // carga del modelo en otro hilo: "" = bien, si no el error
    bool sttListo = false;
    std::string estadoStt, estadoTts, mensaje;
    Microfono mic;
    Altavoz altavoz;
    // Turno de voz en curso
    std::future<ResultadoSTT> transcripcion;
    bool transcribiendo = false, descartar = false;
    OrigenOrden turno;
    ResultadoSTT ultimo;                     // última transcripción (para el panel)
    // Lectura en voz alta
    bool leerRespuestas = true;
    std::future<std::string> sintesis;       // "" = WAV listo, si no el error
    bool sintetizando = false, cancelarLectura = false;
    std::string enSintesis, pendiente, textoWav;  // texto del WAV actual (para repetir sin sintetizar)
    std::string carpeta;                     // datos_privados/ (ignorada por git)
    int respuestasLeidas = 0;
    // Sincronización labial del WAV que suena (visemas/visemas.h)
    PistaLabial pista;
    bool sincronizarLabios = true;           // false: boca a 4 Hz fijos (para comparar)
    std::chrono::steady_clock::time_point inicioAudio;  // para medir el desfase reloj - cursor
    int visemaFijo = -1;                     // panel: forzar un visema en el avatar de prueba (-1 = no)
};

// "" si la transcripción se puede pasar al intérprete; si no, por qué se pide repetir
// (error, silencio o confianza baja). La usan el bucle y la prueba --probar-voz.
std::string motivoRechazoStt(const ResultadoSTT& r, float confianzaMin = CONFIANZA_STT_MIN);

// La voz y la prueba con WAV usan el mismo camino. Puede pedir una aclaración sin encolar nada.
void procesarTranscripcionVoz(EstadoOrdenes& e, const ResultadoSTT& r, OrigenOrden origen,
                              const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                              ColaComandos& cola, float t);
void responderAclaracionVoz(EstadoOrdenes& e, const std::string& respuesta, const Simulacion& s,
                            const GrafoNav& g, const Iluminacion& il, ColaComandos& cola, float t);

void iniciarVoz(EstadoVoz& v, const ConfigVoz& c, const std::string& carpetaPrivada);
void pulsarParaHablar(EstadoVoz& v);  // empieza a escuchar (y calla lo que suena); si ya escuchaba, cancela
void cancelarVoz(EstadoVoz& v);       // descarta el turno (escucha o transcripción)
void decir(EstadoVoz& v, const std::string& texto);
void callar(EstadoVoz& v);            // cancela la lectura en voz alta
void repetirUltima(EstadoVoz& v, const EstadoOrdenes& e);
void borrarDatosVoz(EstadoVoz& v);    // borra los WAV y textos de datos_privados/
void atenderVoz(EstadoVoz& v, EstadoOrdenes& e, const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                ColaComandos& cola, float t);
void cerrarVoz(EstadoVoz& v);
// Reproduce respuesta.wav y arma su pista de visemas con el texto que se sintetizó.
bool reproducirRespuesta(EstadoVoz& v, std::string& error);
