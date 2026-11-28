// Interpretación con IA (enunciado 9.1): transcripción + estado de la escena -> JSON de órdenes.
// Interfaz con versión real (Ollama, local) y versión de prueba (intérprete por palabras clave).
// La IA SOLO devuelve texto JSON: no ejecuta nada, no da posiciones, rutas ni tiempos. Lo que
// devuelva pasa siempre por el validador (src/voz/validador.cpp), igual que el de prueba.
#pragma once
#include <string>

#include "navegacion/grafo_nav.h"
#include "render/luces.h"
#include "simulacion/simulacion.h"

struct ResultadoIA {
    bool ok = false;
    std::string json;    // lo que devolvió, tal cual (el "JSON crudo")
    std::string error;
    double ms = 0.0;
};

class IIA {
public:
    virtual ~IIA() = default;
    virtual ResultadoIA interpretar(const std::string& texto, const std::string& contexto) = 0;
    virtual std::string nombre() const = 0;
};

// Ollama por HTTP en esta PC (por defecto http://127.0.0.1:11434), con el esquema de las órdenes
// como formato de salida (JSON estructurado) y un tiempo máximo de espera.
class IAOllama : public IIA {
public:
    IAOllama(const std::string& url, const std::string& modelo, int timeoutSeg)
        : url_(url), modelo_(modelo), timeout_(timeoutSeg) {}
    ResultadoIA interpretar(const std::string& texto, const std::string& contexto) override;
    std::string nombre() const override { return "IA (" + modelo_ + ")"; }
    // Carga el modelo en memoria antes de la primera orden (si no, la primera pasa del timeout).
    // Devuelve "" si quedó listo, o el error.
    std::string precalentar();
private:
    std::string url_, modelo_;
    int timeout_;
};

// Versión de prueba: el intérprete local del paso 1 (no necesita nada externo).
class IAPrueba : public IIA {
public:
    ResultadoIA interpretar(const std::string& texto, const std::string& contexto) override;
    std::string nombre() const override { return "prueba"; }
};

// ¿Tiene al menos la FORMA pedida? (JSON válido, objeto con "ordenes": lista no vacía de objetos
// con "intencion"). Si no, se usa el intérprete de prueba. El resto lo revisa el validador.
bool formaValida(const std::string& json);

// ¿La IA fue FIEL a lo que se dijo? "" si sí; si no, por qué (y se usa el intérprete de prueba):
//  1) cada lugar del JSON sale de lo dicho: puede completar un nombre que se dijo ("Info3" ->
//     "Aula3_Info3"), pero no elegir uno cuando se dijo algo general ("la escalera" -> "Escalera01_325");
//  2) no omite órdenes: si el intérprete local reconoce más intenciones, la IA se saltó alguna.
std::string revisarFidelidad(const std::string& jsonIA, const std::string& textoUsuario);

// Estado relevante de la escena en texto corto (ambientes, salidas, bloqueos, avatar, agentes,
// luces, escenario). Solo NOMBRES y estados: las coordenadas las sigue calculando el motor.
std::string contextoEscena(const Simulacion& s, const GrafoNav& g, const Iluminacion& il);

// config_local.json -> "ia": { "url", "modelo", "timeout_s" }. modelo vacío = sin IA.
struct ConfigIA {
    std::string url = "http://127.0.0.1:11434", modelo;
    int timeoutSeg = 5;
};
ConfigIA leerConfigIA(const std::string& rutaConfig);
