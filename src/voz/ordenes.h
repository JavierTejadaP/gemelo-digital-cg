// Camino completo de UNA orden (escrita o hablada), sin bloquear el render:
//   enviarOrden:    texto + estado de la escena -> IA en otro hilo (o intérprete de prueba)
//   atenderOrdenes: JSON -> validador -> Comandos con id -> cola
//   atenderOrdenes: (cada cuadro, después de la simulación) cuando el motor ya ejecutó todos los
//                   ids -> respuesta con datos del motor -> latencia -> fila en pruebas/ordenes.csv
// Una orden a la vez: mientras una espera al motor, la siguiente se rechaza con un aviso.
#pragma once
#include <chrono>
#include <future>
#include <string>
#include <vector>

#include "ia/ia.h"
#include "render/luces.h"
#include "voz/respuesta.h"

// De dónde vino el texto. Si vino de la voz, la latencia se mide desde el FIN DEL HABLA.
struct OrigenOrden {
    bool voz = false;
    std::chrono::steady_clock::time_point finHabla;
    float confianzaStt = -1.0f;   // -1 = escrita
    std::string textoOriginal;  // si una aclaracion cambia lo que se envia al validador
    double msStt = 0.0;           // lo que tardó whisper
};

struct AclaracionVoz {
    std::string propuesta;             // la frase completa que se confirmara
    bool destino = false;              // espera el nombre del lugar
    bool activa() const { return destino || !propuesta.empty(); }
};

struct EstadoOrdenes {
    int siguienteId = 1;
    bool esperando = false;            // hay una orden en curso (interpretándose o en el motor)
    // Intérprete: la IA (si hay y está activada) en OTRO hilo; si falla, el de prueba.
    IIA* ia = nullptr;                 // IAOllama, o nullptr = solo prueba
    bool usarIA = true;
    // Primero el intérprete local: si su JSON pasa el validador, se usa ese y no se espera a la IA
    // (que con salida estructurada tarda de 3 a más de 8 s). La IA queda para lo que el local no entiende.
    bool iaSoloSiHaceFalta = true;
    std::future<std::string> cargaIA;  // precalentar el modelo al abrir ("" = listo)
    std::string estadoIA = "sin IA (config_local.json -> ia.modelo): interprete de prueba";
    bool interpretando = false;
    std::future<ResultadoIA> interpretacion;
    std::string interprete;            // el que se usó: "IA (qwen2.5:3b)" o "prueba"
    std::string motivoRespaldo;        // por qué se usó el de prueba (Ollama no responde, JSON inválido...)
    std::string jsonCrudo;             // lo que devolvió la IA, tal cual
    double msIA = 0.0;                 // lo que tardó la IA (aunque luego se descarte)
    // Si la IA no respondió (Ollama caído o desconectado), por 30 s ni se intenta: así cada orden no
    // espera el timeout y la simulación sigue con el intérprete de prueba sin pausas.
    std::chrono::steady_clock::time_point iaCaidaHasta;
    // Última orden (lo que muestra el panel)
    std::string texto;                 // texto reconocido (hoy: el escrito)
    std::string json;                  // salida del intérprete
    ResultadoValidacion validacion;
    std::vector<Ejecucion> ejecuciones;
    std::string respuesta;
    std::optional<ComparacionRutas> rutas;  // última consulta para dibujar en la escena
    std::string ultimaRespuesta;       // para "repite"
    double msValidar = 0.0;            // validar (+ interpretar, si fue el de prueba)
    double msAccion = 0.0;             // latencia: desde el fin del habla (o el Enter) hasta que el motor ejecutó
    double msTotal = 0.0;              // ... hasta tener la respuesta en texto
    OrigenOrden origen;
    AclaracionVoz aclaracion;
    int nRespuestas = 0;               // sube cada vez que hay una respuesta nueva (la voz la lee)
    std::string aviso;                 // lo que el motor hizo solo (el avatar llegó, etc.)
    // Interno
    std::vector<int> ids;
    std::chrono::steady_clock::time_point t0;
    float visibilidadAntes = -1.0f;
    bool pidePronostico = false;
    std::future<Pronostico> pronostico;  // se calcula en otro hilo con COPIAS del estado
    Pronostico pronosticoListo;
    Simulacion simEjecutada;             // foto del estado al terminar de ejecutar (si hay pronóstico,
    GrafoNav grafoEjecutado;             // la respuesta se arma con esto y no con el estado de después)
    std::string rutaCSV;               // pruebas/ordenes.csv
};

// Interpreta, valida y (si pasa) encola. Si se rechaza, la respuesta queda lista de inmediato.
void enviarOrden(EstadoOrdenes& e, const std::string& texto, const Simulacion& s, const GrafoNav& g,
                 const Iluminacion& il, ColaComandos& cola, float t, const OrigenOrden& origen = {});

// El STT no entendió (silencio, ruido o confianza baja): no pasa al intérprete; se pide repetir
// y queda una fila en el CSV (sirve para la tabla de errores de reconocimiento).
void registrarRechazoVoz(EstadoOrdenes& e, const std::string& texto, const std::string& motivo, const OrigenOrden& origen);

// La aclaración usa la transcripción original y espera otro turno antes de validar y encolar.
void pedirAclaracionVoz(EstadoOrdenes& e, const std::string& texto, const OrigenOrden& origen,
                       AclaracionVoz aclaracion, const std::string& pregunta);
void cancelarAclaracionVoz(EstadoOrdenes& e);

// Cada cuadro, después de actualizarSimulacion: si la IA terminó, valida y encola; recoge lo
// ejecutado y, cuando está todo, responde. Nunca espera: si algo no está listo, sigue al otro cuadro.
void atenderOrdenes(EstadoOrdenes& e, Simulacion& s, const GrafoNav& g, const Iluminacion& il, ColaComandos& cola, float t);

// Aplica a la Iluminacion del render las luces que pidieron las órdenes (Simulacion::lucesPendientes).
void sincronizarLuces(Simulacion& s, Iluminacion& il);
