// Panel de navegación: origen elegido con clic en el piso, ruta a la salida con A* y Dijkstra,
// y bloqueo de puertas/escaleras (tecla B o botón).
#pragma once
#include <string>
#include "navegacion/grafo_nav.h"
#include "simulacion/comandos.h"

// Qué hace el clic izquierdo en la escena.
enum class ModoClic {
    Seleccionar,  // picking: selecciona objeto/elemento y permite arrastrar el gizmo
    Origen,       // fija el origen de la ruta (solo sobre el suelo); no selecciona nada
    Bloquear,     // bloquea/desbloquea la puerta, paso o escalera más cercana; no selecciona nada
    FocoIncendio  // elige el ambiente donde empieza el incendio (lo guarda el panel de simulación)
};

struct EstadoNav {
    ModoClic modoClic = ModoClic::Seleccionar;
    bool verGrafo = false;        // dibujar nodos y aristas (apagado al inicio: se activa en el panel)
    bool hayPunto = false;        // último punto del edificio tocado con un clic (cualquier modo)
    glm::vec3 ultimoPunto{ 0.0f };  // en el sistema del piso (lo usa la tecla B)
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

// Fija el origen en p (sistema del piso) si p está sobre el suelo de un ambiente.
void fijarOrigen(EstadoNav& e, const GrafoNav& g, const glm::vec3& p);

// Pide bloquear/desbloquear la puerta, paso o escalera más cercana a p (a menos de 2.5 m):
// ENCOLA un comando BloquearAbertura; la simulación lo aplica al inicio de su próximo paso.
void alternarBloqueo(EstadoNav& e, const GrafoNav& g, ColaComandos& cola, const glm::vec3& p);

void dibujarPanelNavegacion(EstadoNav& e, const GrafoNav& g, ColaComandos& cola);
