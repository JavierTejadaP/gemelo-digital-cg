// Métricas de la evacuación (se calculan desde el estado de la simulación) y exportación a CSV.
#pragma once
#include <string>
#include <vector>

#include "simulacion/simulacion.h"

struct FilaPuerta {
    std::string nombre;
    int colaMax;       // máximo de agentes esperándola a la vez
    float espera;      // agente·segundo esperando en ella
};

struct ResumenMetricas {
    int porEstado[5] = {};      // cuántos hay en cada EstadoAgente
    int evacuados = 0;
    int sinRuta = 0;            // agentes sin salida alcanzable
    bool terminada = false;     // todos los que podían salir ya salieron
    float tiempoTotal = 0.0f;   // s desde la alarma hasta el último evacuado (o hasta ahora, si sigue)
    float tiempoMedio = 0.0f;   // promedio del tiempo de evacuación de los evacuados
    float tiempoMax = 0.0f;
    std::vector<std::pair<std::string, int>> porSalida;  // escalera -> evacuados por ella
    int contactos = 0;
    std::vector<FilaPuerta> puertas;  // solo las que tuvieron espera, de mayor a menor
};

ResumenMetricas calcularMetricas(const Simulacion& s, const GrafoNav& g);

// Escribe <base>_resumen.csv y <base>_agentes.csv. Devuelve false si no pudo escribir.
bool exportarCSV(const Simulacion& s, const GrafoNav& g, const std::string& base);
