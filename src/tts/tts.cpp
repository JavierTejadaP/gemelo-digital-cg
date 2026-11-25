#include "tts/tts.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>

bool TTSPiper::sintetizar(const std::string& texto, const std::string& rutaWav, std::string& error)
{
    // 1) El texto a un archivo (UTF-8): así no hay problemas de comillas en la línea de comandos.
    std::string rutaTexto = carpeta_ + "tts_texto.txt";
    {
        std::ofstream f(rutaTexto, std::ios::binary);
        if (!f) { error = "no se pudo escribir " + rutaTexto; return false; }
        f << texto << "\n";
    }
    std::filesystem::remove(rutaWav);
    // 2) piper.exe --model voz.onnx --output_file salida.wav < texto.txt
    //    (cmd /c pide comillas EXTRA alrededor de todo cuando las rutas tienen espacios).
    std::string comando = "\"\"" + exe_ + "\" --model \"" + voz_ + "\" --output_file \"" + rutaWav + "\" < \"" +
                          rutaTexto + "\" > nul 2> nul\"";  // Piper escribe la ruta del WAV: se calla
    int codigo = std::system(comando.c_str());
    if (codigo != 0 || !std::filesystem::exists(rutaWav)) {
        error = "Piper fallo (codigo " + std::to_string(codigo) + ")";
        return false;
    }
    return true;
}
