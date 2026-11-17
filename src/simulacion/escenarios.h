// Escenarios de la simulación: incendio y sismo (la evacuación general no necesita nada extra).
// Los inicia un comando (IniciarIncendio / IniciarSismo) y se actualizan en cada paso fijo.
#pragma once
#include "simulacion/simulacion.h"

// Enciende el foco (o uno al azar con la semilla si foco < 0) y prepara las celdas.
void iniciarIncendio(Simulacion& s, const GrafoNav& g, int foco, float tPropagacion, float umbral);

// Un paso del incendio: intensidad, contagio a vecinos, humo y bloqueo de aberturas.
void actualizarIncendio(Simulacion& s, GrafoNav& g, float dt);

// Sortea (con la semilla) las puertas y la escalera bloqueadas y los escombros del pasillo.
void iniciarSismo(Simulacion& s, GrafoNav& g, float duracion, int nPuertas, int nEscombros);

// Humo del ambiente donde está el punto p (0 si no hay incendio o p no está en un ambiente).
float humoEn(const Simulacion& s, const GrafoNav& g, glm::vec2 p);
