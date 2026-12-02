// Speech-to-Text (STT). Interfaz con versión real (whisper.cpp, local) y versión de prueba (sin
// modelo: avisa y la orden se escribe a mano). whisper.cpp es una librería existente: convierte
// el audio en texto. Lo nuestro: qué se le pide (español, una frase, vocabulario del edificio) y
// cómo se calcula la confianza que decide si se pide repetir.
#pragma once
#include <string>
#include <vector>

struct whisper_context;

// Por debajo, "no te entendí bien, repite". Elegido con --probar-voz (voz de Piper, modelo base):
// las frases bien transcritas dieron 0.86-0.92 y las malas o el ruido 0.68-0.71. A revisar con
// los voluntarios.
const float CONFIANZA_STT_MIN = 0.8f;
// En una aclaración se acepta un poco menos: la respuesta es corta (un lugar, "sí", "no") y whisper
// le da menos confianza; si se oyó mal, el validador igual exige un lugar que exista.
const float CONFIANZA_ACLARACION_MIN = 0.7f;

struct ResultadoSTT {
    bool ok = false;
    std::string texto;
    float confianza = 0.0f;   // promedio de la probabilidad de cada palabra (token) del texto
    float noHabla = 0.0f;     // probabilidad de que NO haya habla (la da whisper)
    std::string error;
    double ms = 0.0;          // lo que tardó en transcribir
};

class ISTT {
public:
    virtual ~ISTT() = default;
    virtual ResultadoSTT transcribir(const std::vector<float>& audio16k, bool soloDestino = false) = 0;  // mono, 16 kHz
    virtual std::string nombre() const = 0;
};

class STTWhisper : public ISTT {
public:
    bool cargar(const std::string& rutaModelo, std::string& error);
    ~STTWhisper() override;
    ResultadoSTT transcribir(const std::vector<float>& audio16k, bool soloDestino = false) override;
    std::string nombre() const override { return "whisper.cpp"; }
private:
    whisper_context* ctx_ = nullptr;
};

// Modo de prueba: no hay modelo. No inventa texto: devuelve el error.
class STTPrueba : public ISTT {
public:
    ResultadoSTT transcribir(const std::vector<float>&, bool = false) override
    {
        ResultadoSTT r;
        r.error = "STT no disponible (sin modelo): escribe la orden en la caja de texto";
        return r;
    }
    std::string nombre() const override { return "prueba (sin STT)"; }
};
