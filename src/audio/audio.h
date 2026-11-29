// Audio con miniaudio (librería existente: solo abre la tarjeta de sonido y decodifica WAV).
// Lo nuestro: la detección de inicio y fin de turno por ENERGÍA y el manejo de estados.
//
// Micrófono: 16 kHz, mono, float (lo que pide whisper). "Pulsar para hablar":
//   Calibrando (0.3 s: mide el ruido de fondo) -> EsperandoVoz -> Hablando -> Terminado
//   umbral = max(UMBRAL_MIN, 3 · ruido). Energía de cada bloque = RMS = sqrt(Σ x² / n).
//   Hablando termina tras SILENCIO_FIN (0.8 s) seguidos bajo el umbral.
//   Sin voz en ESPERA_MAX (5 s) -> Silencio. Voz de menos de VOZ_MIN (0.3 s) -> Ruido.
// El audio solo vive en memoria (no se guarda en disco: retención mínima).
#pragma once
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

#include <miniaudio.h>

const int FRECUENCIA_MIC = 16000;    // Hz
const float CALIBRACION = 0.3f;      // s
const float SILENCIO_FIN = 0.8f;     // s de silencio que cierran el turno
const float ESPERA_MAX = 5.0f;       // s esperando que empiece a hablar
const float VOZ_MIN = 0.3f;          // s: menos que esto es un ruido, no una orden
const float DURACION_MAX = 15.0f;    // s: corta un turno muy largo
const float UMBRAL_MIN = 0.01f;      // RMS mínimo para considerar voz

enum class EstadoMicro { Apagado, Calibrando, EsperandoVoz, Hablando, Terminado, Silencio, Ruido };

struct Microfono {
    bool abierto = false;
    ma_device dispositivo;
    std::atomic<EstadoMicro> estado{ EstadoMicro::Apagado };
    std::atomic<float> nivel{ 0.0f };      // RMS del último bloque (para la barra del panel)
    float umbral = UMBRAL_MIN;
    std::chrono::steady_clock::time_point finHabla;  // cuando EMPEZÓ el silencio final
    // Interno (los toca el hilo de audio; protegido por 'candado')
    std::mutex candado;
    std::vector<float> audio;
    float ruido = 0.0f, tCalibrando = 0.0f, tEspera = 0.0f, tVoz = 0.0f, tSilencio = 0.0f;
};

bool abrirMicrofono(Microfono& m, std::string& error);  // abre el dispositivo y lo deja corriendo
void escuchar(Microfono& m);                            // pulsar para hablar: empieza a calibrar
void cancelarMicrofono(Microfono& m);                   // descarta el turno
std::vector<float> tomarAudio(Microfono& m);            // tras Terminado: el audio grabado (y vuelve a Apagado)
void cerrarMicrofono(Microfono& m);
// Un bloque de audio al detector de turno (lo usa el hilo de audio; la prueba --probar-voz le pasa un WAV).
void procesarBloque(Microfono& m, const float* x, unsigned n);

// Reproducción de un WAV (respuesta de Piper) con el motor de alto nivel de miniaudio.
struct Altavoz {
    bool abierto = false, haySonido = false;
    ma_engine motor;
    ma_sound sonido;
};
bool abrirAltavoz(Altavoz& a, std::string& error);
bool reproducirWav(Altavoz& a, const std::string& ruta, std::string& error);
void detenerAudio(Altavoz& a);   // cancelar lo que suena
bool sonando(Altavoz& a);
// Segundos ya reproducidos del sonido actual (cursor de miniaudio). Es el reloj de los visemas: si
// el audio se atrasa o se corta, la boca lo sigue.
float segundosReproducidos(Altavoz& a);
void cerrarAltavoz(Altavoz& a);

// Lee un WAV a 16 kHz mono float (miniaudio convierte formato y frecuencia). Para las pruebas.
bool leerWav16k(const std::string& ruta, std::vector<float>& muestras, std::string& error);

const char* nombreEstadoMicro(EstadoMicro e);
