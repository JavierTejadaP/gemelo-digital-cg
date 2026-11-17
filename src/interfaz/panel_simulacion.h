// Panel "Simulacion": controles (encolan comandos; no tocan la simulación directo), estado de
// los agentes, métricas y exportación a CSV.
#pragma once
#include <string>

#include "simulacion/simulacion.h"

struct EstadoPanelSim {
    int nAgentes = 50;   // para el próximo Reiniciar (30–100)
    int semilla = 1;
    std::string mensaje;
};

void dibujarPanelSimulacion(EstadoPanelSim& e, const Simulacion& s, const GrafoNav& g, ColaComandos& cola);
