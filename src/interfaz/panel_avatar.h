// Panel "Avatar": estado de la carga, cuántos agentes usan el avatar, un avatar de prueba con la
// animación elegida a mano, el esqueleto como líneas y la matriz de un hueso (con la interpolación
// de su keyframe de rotación). Solo cambia la VISUALIZACIÓN: no toca la simulación.
#pragma once
#include <vector>
#include <glm/glm.hpp>

#include "animacion/avatar.h"

struct EstadoPanelAvatar {
    int cadaN = 1;            // 1 de cada N agentes usa un avatar (el resto, cápsulas); 1 = todos
    bool verPrueba = true;    // avatar de prueba parado en el pasillo, frente a la cámara inicial
    int clip = 0;             // animación del avatar de prueba
    bool bucle = true;
    bool verEsqueleto = false;
    int hueso = 0;            // hueso cuya matriz se muestra
};

// global / piel: matrices del avatar de prueba en este cuadro (para mostrarlas).
void dibujarPanelAvatar(EstadoPanelAvatar& e, const ModeloAvatar& m, Animador& prueba,
                        const std::vector<glm::mat4>& global, const std::vector<glm::mat4>& piel);
