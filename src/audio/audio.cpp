#define MINIAUDIO_IMPLEMENTATION  // el código de miniaudio se compila UNA vez, aquí
#include "audio/audio.h"

#include <algorithm>
#include <cmath>

const char* nombreEstadoMicro(EstadoMicro e)
{
    switch (e) {
    case EstadoMicro::Calibrando:   return "Calibrando ruido...";
    case EstadoMicro::EsperandoVoz: return "Escuchando: habla ahora";
    case EstadoMicro::Hablando:     return "Hablando...";
    case EstadoMicro::Terminado:    return "Fin de turno";
    case EstadoMicro::Silencio:     return "No escuche nada";
    case EstadoMicro::Ruido:        return "Solo ruido";
    default:                        return "Apagado";
    }
}

// Detección de turno por energía sobre un bloque de audio. No dibuja ni simula nada: solo
// guarda y decide.
void procesarBloque(Microfono& m, const float* x, unsigned n)
{
    float suma = 0.0f;
    for (unsigned i = 0; i < n; i++) suma += x[i] * x[i];
    float rms = n > 0 ? std::sqrt(suma / n) : 0.0f;
    float dt = (float)n / FRECUENCIA_MIC;
    m.nivel = rms;

    std::lock_guard<std::mutex> c(m.candado);
    switch (m.estado.load()) {
    case EstadoMicro::Calibrando:  // ruido de fondo = promedio del RMS en 0.3 s
        m.ruido += rms * dt;
        m.tCalibrando += dt;
        if (m.tCalibrando >= CALIBRACION) {
            m.ruido /= m.tCalibrando;
            m.umbral = 3.0f * m.ruido > UMBRAL_MIN ? 3.0f * m.ruido : UMBRAL_MIN;  // max (windows.h tapa std::max)
            m.estado = EstadoMicro::EsperandoVoz;
        }
        break;
    case EstadoMicro::EsperandoVoz:
        // Se guardan los últimos 0.3 s, para no cortar el comienzo de la primera palabra.
        m.audio.insert(m.audio.end(), x, x + n);
        if (m.audio.size() > (size_t)(0.3f * FRECUENCIA_MIC))
            m.audio.erase(m.audio.begin(), m.audio.end() - (size_t)(0.3f * FRECUENCIA_MIC));
        m.tEspera += dt;
        if (rms > m.umbral) m.estado = EstadoMicro::Hablando;  // INICIO de turno
        else if (m.tEspera > ESPERA_MAX) m.estado = EstadoMicro::Silencio;
        break;
    case EstadoMicro::Hablando:
        m.audio.insert(m.audio.end(), x, x + n);
        m.tVoz += dt;
        m.tSilencio = rms < m.umbral ? m.tSilencio + dt : 0.0f;
        if (m.tSilencio >= SILENCIO_FIN || m.tVoz >= DURACION_MAX) {  // FIN de turno
            m.finHabla = std::chrono::steady_clock::now() -
                         std::chrono::milliseconds((int)(1000.0f * m.tSilencio));
            m.estado = (m.tVoz - m.tSilencio < VOZ_MIN) ? EstadoMicro::Ruido : EstadoMicro::Terminado;
        }
        break;
    default:
        break;
    }
}

// Lo llama el HILO DE AUDIO de miniaudio con cada bloque del micrófono (unos 10 ms).
static void alRecibirAudio(ma_device* d, void*, const void* entrada, ma_uint32 n)
{
    procesarBloque(*(Microfono*)d->pUserData, (const float*)entrada, n);
}

bool abrirMicrofono(Microfono& m, std::string& error)
{
    ma_device_config cfg = ma_device_config_init(ma_device_type_capture);
    cfg.capture.format = ma_format_f32;   // miniaudio convierte a esto lo que dé la tarjeta
    cfg.capture.channels = 1;
    cfg.sampleRate = FRECUENCIA_MIC;
    cfg.dataCallback = alRecibirAudio;
    cfg.pUserData = &m;
    if (ma_device_init(nullptr, &cfg, &m.dispositivo) != MA_SUCCESS) { error = "no se pudo abrir el microfono"; return false; }
    if (ma_device_start(&m.dispositivo) != MA_SUCCESS) {
        ma_device_uninit(&m.dispositivo);
        error = "no se pudo iniciar el microfono";
        return false;
    }
    m.abierto = true;
    return true;
}

void escuchar(Microfono& m)
{
    std::lock_guard<std::mutex> c(m.candado);
    m.audio.clear();
    m.ruido = m.tCalibrando = m.tEspera = m.tVoz = m.tSilencio = 0.0f;
    m.estado = EstadoMicro::Calibrando;
}

void cancelarMicrofono(Microfono& m)
{
    std::lock_guard<std::mutex> c(m.candado);
    m.audio.clear();
    m.estado = EstadoMicro::Apagado;
}

std::vector<float> tomarAudio(Microfono& m)
{
    std::lock_guard<std::mutex> c(m.candado);
    std::vector<float> r;
    r.swap(m.audio);
    m.estado = EstadoMicro::Apagado;
    return r;
}

void cerrarMicrofono(Microfono& m)
{
    if (m.abierto) ma_device_uninit(&m.dispositivo);
    m.abierto = false;
}

bool abrirAltavoz(Altavoz& a, std::string& error)
{
    if (ma_engine_init(nullptr, &a.motor) != MA_SUCCESS) { error = "no se pudo abrir la salida de audio"; return false; }
    a.abierto = true;
    return true;
}

bool reproducirWav(Altavoz& a, const std::string& ruta, std::string& error)
{
    if (!a.abierto) { error = "sin salida de audio"; return false; }
    detenerAudio(a);
    // DECODE: se carga entero en memoria (así el archivo se puede reescribir mientras suena).
    if (ma_sound_init_from_file(&a.motor, ruta.c_str(), MA_SOUND_FLAG_DECODE, nullptr, nullptr, &a.sonido) != MA_SUCCESS) {
        error = "no se pudo leer " + ruta;
        return false;
    }
    a.haySonido = true;
    ma_sound_start(&a.sonido);
    return true;
}

void detenerAudio(Altavoz& a)
{
    if (!a.haySonido) return;
    ma_sound_stop(&a.sonido);
    ma_sound_uninit(&a.sonido);
    a.haySonido = false;
}

bool sonando(Altavoz& a) { return a.haySonido && ma_sound_is_playing(&a.sonido); }

float segundosReproducidos(Altavoz& a)
{
    float s = 0.0f;
    if (a.haySonido) ma_sound_get_cursor_in_seconds(&a.sonido, &s);
    return s;
}

void cerrarAltavoz(Altavoz& a)
{
    detenerAudio(a);
    if (a.abierto) ma_engine_uninit(&a.motor);
    a.abierto = false;
}

bool leerWav16k(const std::string& ruta, std::vector<float>& muestras, std::string& error)
{
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, FRECUENCIA_MIC);
    ma_decoder dec;
    if (ma_decoder_init_file(ruta.c_str(), &cfg, &dec) != MA_SUCCESS) { error = "no se pudo leer " + ruta; return false; }
    float bloque[4096];
    ma_uint64 leidos = 0;
    muestras.clear();
    while (ma_decoder_read_pcm_frames(&dec, bloque, 4096, &leidos) == MA_SUCCESS && leidos > 0)
        muestras.insert(muestras.end(), bloque, bloque + leidos);
    ma_decoder_uninit(&dec);
    return true;
}
