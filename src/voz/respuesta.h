// Respuesta basada en el MOTOR (9.1 "Generación de respuesta"): se arma DESPUÉS de que la
// simulación aplicó los comandos, leyendo su estado real (posición, ruta, distancia, tiempo,
// evacuados). Si el motor dice que algo no se pudo (Ejecucion.ok = false), la respuesta lo dice:
// nunca se afirma una acción que no se ejecutó.
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "navegacion/grafo_nav.h"
#include "render/luces.h"
#include "simulacion/simulacion.h"
#include "voz/orden.h"

// Pronóstico para "¿cuántos no pueden evacuar?": una COPIA de la simulación se adelanta (mismo
// motor, misma semilla, paso fijo) hasta que todos salieron o quedaron sin ruta, o hasta 600 s.
struct Pronostico {
    bool hayEscenario = false;
    int evacuados = 0, atrapados = 0, enPiso = 0;  // al final del adelanto
    float tiempo = 0.0f;                           // s simulados desde la alarma
    bool termino = false;                          // false = se cortó a los 600 s
};
Pronostico pronosticar(Simulacion s, GrafoNav g);  // por valor: trabaja sobre copias (otro hilo)

// Puntos donde se mide la visibilidad: el centro de cada ambiente, en MUNDO.
std::vector<glm::vec3> puntosVisibilidad(const GrafoNav& g);

// La respuesta hablada y el dibujo usan el mismo resultado de la consulta.
struct ComparacionRutas {
    glm::vec3 origen{0.0f};  // sistema del piso inicial
    ResultadoRuta principal, alternativa;
    int evitar = -1;
    float tiempoSimulado = 0.0f;
};

struct DatosRespuesta {
    const std::vector<OrdenValidada>* ordenes;
    const std::vector<Ejecucion>* ejecuciones;  // misma cantidad y orden que 'ordenes'
    const Simulacion* sim;
    const GrafoNav* grafo;
    const Iluminacion* luces;
    float t;                     // tiempo real (para el parpadeo de emergencia)
    float visibilidadAntes;      // antes de la primera orden de luces de esta frase (< 0 = no hubo)
    const Pronostico* pronostico;  // si se pidió "atrapados"
    std::optional<ComparacionRutas>& rutas;
    std::string ultimaRespuesta;   // para RepetirUltimaRespuesta
};

std::string armarRespuesta(const DatosRespuesta& d);
