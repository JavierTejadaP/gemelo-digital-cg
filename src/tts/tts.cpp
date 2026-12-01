#include "tts/tts.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

bool TTSPiper::sintetizar(const std::string& texto, const std::string& rutaWav, std::string& error)
{
    // Piper lee texto UTF-8 por stdin. Se le pasa un archivo de entrada y se oculta su consola.
    fs::path entradaTexto = fs::path(carpeta_) / "tts_texto.txt";
    {
        std::ofstream f(entradaTexto, std::ios::binary);
        f << texto << "\n";
        if (!f) { error = "No se pudo escribir el texto temporal de Piper."; return false; }
    }
    std::error_code ec;
    fs::path salidaWav(rutaWav);
    fs::remove(salidaWav, ec);
    if (ec) { error = "No se pudo reemplazar el audio anterior."; return false; }

    SECURITY_ATTRIBUTES heredable{ sizeof(heredable), nullptr, TRUE };
    HANDLE entrada = CreateFileW(entradaTexto.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                 &heredable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE salida = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE,
                                &heredable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW inicio{};
    inicio.cb = sizeof(inicio);
    inicio.dwFlags = STARTF_USESTDHANDLES;
    inicio.hStdInput = entrada;
    inicio.hStdOutput = inicio.hStdError = salida;

    // CreateProcess recibe el ejecutable y los argumentos directamente, sin cmd.exe.
    fs::path exe(exe_), modelo(voz_);
    std::wstring args = L"\"" + exe.wstring() + L"\" --model \"" + modelo.wstring() +
                       L"\" --output_file \"" + salidaWav.wstring() + L"\"";
    PROCESS_INFORMATION proceso{};
    bool iniciado = entrada != INVALID_HANDLE_VALUE && salida != INVALID_HANDLE_VALUE &&
                    CreateProcessW(exe.c_str(), args.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                   nullptr, nullptr, &inicio, &proceso);
    DWORD falloInicio = iniciado ? ERROR_SUCCESS : GetLastError();
    if (entrada != INVALID_HANDLE_VALUE) CloseHandle(entrada);
    if (salida != INVALID_HANDLE_VALUE) CloseHandle(salida);

    DWORD codigo = 0;
    if (iniciado) {
        WaitForSingleObject(proceso.hProcess, INFINITE);
        GetExitCodeProcess(proceso.hProcess, &codigo);
        CloseHandle(proceso.hThread);
        CloseHandle(proceso.hProcess);
    }
    fs::remove(entradaTexto, ec);
    if (!iniciado) {
        error = "No se pudo iniciar Piper (Windows " + std::to_string(falloInicio) + ").";
        return false;
    }
    if (codigo != 0 || !fs::is_regular_file(salidaWav, ec)) {
        error = "Piper fallo (codigo " + std::to_string(codigo) + ").";
        return false;
    }
    return true;
}
