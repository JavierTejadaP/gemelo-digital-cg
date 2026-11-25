// Text-to-Speech (TTS). Interfaz con versión real (Piper, local) y versión de prueba (sin voz: la
// respuesta queda en texto). Piper es un programa existente: recibe texto y escribe un WAV en
// español. Lo nuestro: qué texto se lee (la respuesta armada con datos del motor), cuándo, y la
// reproducción/cancelación con miniaudio (src/audio).
#pragma once
#include <string>

class ITTS {
public:
    virtual ~ITTS() = default;
    // Escribe 'texto' hablado en 'rutaWav'. false + error si no pudo.
    virtual bool sintetizar(const std::string& texto, const std::string& rutaWav, std::string& error) = 0;
    virtual std::string nombre() const = 0;
};

// Piper como proceso aparte (piper.exe): el texto entra por un archivo y sale un WAV.
class TTSPiper : public ITTS {
public:
    TTSPiper(const std::string& exe, const std::string& voz, const std::string& carpetaTemporal)
        : exe_(exe), voz_(voz), carpeta_(carpetaTemporal) {}
    bool sintetizar(const std::string& texto, const std::string& rutaWav, std::string& error) override;
    std::string nombre() const override { return "Piper"; }
private:
    std::string exe_, voz_, carpeta_;
};

class TTSPrueba : public ITTS {
public:
    bool sintetizar(const std::string&, const std::string&, std::string& error) override
    {
        error = "TTS no disponible (sin Piper): la respuesta queda en texto";
        return false;
    }
    std::string nombre() const override { return "prueba (sin TTS)"; }
};
