// Simulación de evacuación: agentes con máquina de estados que siguen su ruta A* hasta una
// salida. Corre con PASO FIJO (DT_SIM = 1/60 s) separado del render: el bucle principal le
// pasa el tiempo real de cada cuadro y la simulación lo consume en pasos iguales.
//
// Todas las posiciones son (x, z) en el sistema del PISO (y = 0 = suelo del piso 3).
// Para dibujar: p_mundo = M_piso · p_piso, con M_piso = T(0, elevacion, 0).
#pragma once
#include <random>
#include <string>
#include <vector>
#include <glm/glm.hpp>

#include "navegacion/grafo_nav.h"
#include "simulacion/comandos.h"

const float DT_SIM = 1.0f / 60.0f;  // paso fijo de la simulación: 60 Hz
const float RADIO_AGENTE = 0.25f;   // m (cilindro de 0.5 m de diámetro)
const float ALTO_AGENTE = 1.70f;    // m (solo para dibujar)

// Normal --(alarma)--> Alerta --(pasa su tiempo de reacción)--> Evacuando
// Evacuando <--> Esperando (puerta llena / sin ruta) ; Evacuando --(llega a la escalera)--> Evacuado
enum class EstadoAgente { Normal, Alerta, Evacuando, Esperando, Evacuado };

struct Agente {
    glm::vec2 pos{ 0.0f };          // (x, z) en el sistema del piso
    EstadoAgente estado = EstadoAgente::Normal;
    float velocidadDeseada = 1.3f;  // m/s, sorteada alrededor de 1.3
    float tiempoReaccion = 0.0f;    // s desde la alarma hasta empezar a moverse (sorteado)
    int ambienteInicial = -1;
    std::vector<int> ruta;          // nodos del grafo desde el primero después del origen hasta la salida
    int siguiente = 0;              // índice (en ruta) del nodo al que va ahora
    bool cruzando = false;          // acaba de llegar a una puerta: primero va al punto de cruce
    glm::vec2 cruce{ 0.0f };        // 0.6 m al otro lado de la puerta, perpendicular al muro
    bool sinRuta = false;           // todas las salidas bloqueadas: espera parado
    int salida = -1;                // nodo Escalera por el que salió
    float tiempoEvacuacion = -1.0f; // s desde la alarma hasta salir
    int contactos = 0;              // veces que tocó a otro agente
};

// Congestión de una puerta (una entrada por nodo del grafo; solo se usan las puertas).
struct CongestionPuerta {
    int colaMax = 0;           // máximo de agentes esperándola a la vez
    float esperaTotal = 0.0f;  // suma de lo que esperaron todos (agente·segundo)
};

struct Simulacion {
    // Configuración del último Reiniciar
    int nAgentes = 50;
    unsigned semilla = 1;
    std::mt19937 rng;              // TODO lo aleatorio sale de aquí: misma semilla = misma simulación

    // Reloj
    bool pausa = false;
    float velocidad = 1.0f;        // x1, x2, x4: cuánto tiempo simulado por segundo real
    double acumulador = 0.0;       // tiempo simulado pendiente de consumir en pasos de DT_SIM
    long pasos = 0;
    double tiempo = 0.0;           // tiempo simulado = pasos · DT_SIM
    bool alarma = false;
    double tAlarma = 0.0;

    std::vector<Agente> agentes;
    int contactos = 0;                          // inicios de contacto entre dos agentes
    std::vector<std::vector<char>> enContacto;  // [i][j]: ¿se están tocando ahora?
    std::vector<CongestionPuerta> congestion;   // indexada por nodo del grafo
    bool cambioBloqueos = false;   // se aplicó un bloqueo: el panel de navegación debe recalcular
};

// Crea N agentes repartidos en aulas, laboratorios y oficinas (estado Normal).
void reiniciarSimulacion(Simulacion& s, const GrafoNav& g, int n, unsigned semilla);

// Se llama una vez por cuadro con el tiempo real transcurrido. Suma dtReal·velocidad al
// acumulador y ejecuta tantos pasos de DT_SIM como quepan; al inicio de cada paso se aplican
// los comandos de la cola. En pausa no avanza el tiempo, pero sí atiende los comandos.
void actualizarSimulacion(Simulacion& s, GrafoNav& g, ColaComandos& cola, float dtReal);

// Un paso fijo: estados, velocidad (ruta + separación), movimiento contra muros, contactos.
void pasoSimulacion(Simulacion& s, const GrafoNav& g, float dt);

// Aplica un comando (lo usa actualizarSimulacion; público para las pruebas).
void aplicarComando(Simulacion& s, GrafoNav& g, const Comando& c);

const char* nombreEstado(EstadoAgente e);
