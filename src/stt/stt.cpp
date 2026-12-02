#include "stt/stt.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <whisper.h>

static void sinMensajes(enum ggml_log_level, const char*, void*) {}  // whisper no llena la consola

bool STTWhisper::cargar(const std::string& rutaModelo, std::string& error)
{
    whisper_log_set(sinMensajes, nullptr);
    whisper_context_params p = whisper_context_default_params();
    p.use_gpu = false;  // CPU: igual en cualquier PC
    ctx_ = whisper_init_from_file_with_params(rutaModelo.c_str(), p);
    if (!ctx_) error = "no se pudo cargar el modelo de whisper: " + rutaModelo;
    return ctx_ != nullptr;
}

STTWhisper::~STTWhisper()
{
    if (ctx_) whisper_free(ctx_);
}

ResultadoSTT STTWhisper::transcribir(const std::vector<float>& audio, bool soloDestino)
{
    ResultadoSTT r;
    auto t0 = std::chrono::steady_clock::now();
    whisper_full_params p = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    p.language = "es";
    p.n_threads = (int)std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
    p.no_timestamps = true;
    p.single_segment = true;   // una orden = una frase
    p.no_context = true;       // no arrastra lo de la orden anterior
    p.print_progress = p.print_realtime = p.print_timestamps = p.print_special = false;
    p.suppress_nst = true;     // no escribir "[Música]", "(aplausos)"... (tokens que no son habla)
    // Se conserva el contexto general. Al pedir solo el destino, Whisper recibe nombres de ambientes.
    p.initial_prompt = soloDestino
        ? "Info 2, Info 3, Info 5, Laboratorio A, Laboratorio C, Laboratorio de Cómputo, "
          "Sala de Profesores, Dirección de Informática, Escalera 01, salida principal, pasarela."
        : "Órdenes al avatar: dirígete a Info3, al laboratorio C; verifica la salida; busca una ruta "
          "alternativa; se ha producido un incendio en el acceso principal; identifica a las personas "
          "en mayor riesgo; simula un incendio cerca de la escalera; acompaña al agente más alejado; "
          "apaga las luces; detente; cancela la orden anterior.";
    if (whisper_full(ctx_, p, audio.data(), (int)audio.size()) != 0) {
        r.error = "whisper no pudo procesar el audio";
        return r;
    }
    // Texto y confianza = promedio de p(token) de los tokens de TEXTO (los especiales tienen id >= eot).
    float suma = 0.0f;
    int n = 0;
    for (int s = 0; s < whisper_full_n_segments(ctx_); s++) {
        r.texto += whisper_full_get_segment_text(ctx_, s);
        r.noHabla = std::max(r.noHabla, whisper_full_get_segment_no_speech_prob(ctx_, s));
        for (int k = 0; k < whisper_full_n_tokens(ctx_, s); k++) {
            if (whisper_full_get_token_id(ctx_, s, k) >= whisper_token_eot(ctx_)) continue;
            suma += whisper_full_get_token_p(ctx_, s, k);
            n++;
        }
    }
    // Se quitan las marcas de no-habla que igual aparezcan: "[Música]", "(ruido)".
    for (char abre : { '[', '(' }) {
        char cierra = abre == '[' ? ']' : ')';
        for (size_t a = r.texto.find(abre); a != std::string::npos; a = r.texto.find(abre)) {
            size_t b = r.texto.find(cierra, a);
            r.texto.erase(a, b == std::string::npos ? std::string::npos : b - a + 1);
        }
    }
    r.texto.erase(0, r.texto.find_first_not_of(' '));
    if (r.texto.find_first_not_of(" .,") == std::string::npos) r.texto.clear();  // solo signos: nada
    r.confianza = n > 0 ? suma / n : 0.0f;
    r.ok = true;
    r.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return r;
}
