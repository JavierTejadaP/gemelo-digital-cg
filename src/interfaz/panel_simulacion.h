// Panel "Simulacion": escenario (evacuación general, incendio, sismo) y sus parámetros, controles
// (encolan comandos; no tocan la simulación directo), estado de los agentes, métricas y CSV.
#pragma once
#include <string>

#include "simulacion/simulacion.h"

struct EstadoPanelSim {
    int nAgentes = 50;   // para el próximo Reiniciar (30–100)
    int semilla = 1;
    int escenario = 0;   // 0 = evacuación general, 1 = incendio, 2 = sismo
    // Incendio
    bool focoAlAzar = true;
    int foco = -1;               // ambiente elegido con clic (modo "Foco de incendio")
    float tPropagacion = 45.0f;  // s
    float umbral = 0.5f;
    // Sismo
    float duracionSismo = 15.0f; // s
    int puertasSismo = 3;
    int escombrosSismo = 4;
    std::string mensaje;
};

// Comando que inicia el escenario elegido en el panel (lo usan el botón y la tecla I).
Comando comandoIniciarEscenario(const EstadoPanelSim& e);

void dibujarPanelSimulacion(EstadoPanelSim& e, const Simulacion& s, const GrafoNav& g, ColaComandos& cola);
