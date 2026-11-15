// Panel de navegación: origen elegido con clic en el piso, ruta a la salida con A* y Dijkstra,
// y bloqueo de puertas/escaleras (tecla B o botón).
#pragma once
#include <string>
#include "navegacion/grafo_nav.h"

struct EstadoNav {
    bool clicEligeOrigen = true;  // un clic en el piso de un ambiente fija el origen
    bool verGrafo = true;         // dibujar nodos y aristas
    bool hayOrigen = false;
    glm::vec3 origen{ 0.0f };     // en el sistema del piso
    int ambienteOrigen = -1;
    ResultadoRuta aEstrella, dijkstra;
    std::string mensaje;
    bool pedirBloqueo = false;    // botón del panel: igual que la tecla B
    bool recalcular = false;      // algo cambió (origen o bloqueos): volver a buscar la ruta
};

// Corre A* y Dijkstra desde el origen actual.
void calcularRutas(EstadoNav& e, const GrafoNav& g);

void dibujarPanelNavegacion(EstadoNav& e, GrafoNav& g);
