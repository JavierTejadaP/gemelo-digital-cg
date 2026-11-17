// Métricas de la evacuación (se calculan desde el estado de la simulación) y exportación a CSV,
// con el nombre del escenario y la semilla.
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
    std::string escenario;      // "evacuacion", "incendio" o "sismo"
    int porEstado[N_ESTADOS] = {};  // cuántos hay en cada EstadoAgente
    int evacuados = 0;
    int sinRuta = 0;            // atrapados: sin salida alcanzable
    bool terminada = false;     // todos los que podían salir ya salieron
    float tiempoTotal = 0.0f;   // s desde el inicio del escenario hasta el último evacuado (o hasta ahora)
    float tiempoMedio = 0.0f;   // promedio del tiempo de evacuación de los evacuados
    float tiempoMax = 0.0f;
    std::vector<std::pair<std::string, int>> porSalida;  // escalera -> evacuados por ella
    int contactos = 0;
    std::vector<FilaPuerta> puertas;  // solo las que tuvieron espera, de mayor a menor
    std::vector<std::string> bloqueos;  // aberturas que bloqueó el escenario (fuego o sismo)
    // Incendio
    std::string foco;           // celda del foco
    int celdasEnLlamas = 0, celdas = 0;
    float tPrimerBloqueo = -1.0f;
    float exposicionMedia = 0.0f, exposicionMax = 0.0f;  // ∫ humo dt por agente
    // Sismo
    int escombros = 0;
};

ResumenMetricas calcularMetricas(const Simulacion& s, const GrafoNav& g);

// Escribe <base>_resumen.csv y <base>_agentes.csv. Devuelve false si no pudo escribir.
bool exportarCSV(const Simulacion& s, const GrafoNav& g, const std::string& base);

// Nombre base sugerido: <carpeta><escenario>_n<N>_s<semilla>
std::string nombreBaseCSV(const Simulacion& s, const std::string& carpeta);
