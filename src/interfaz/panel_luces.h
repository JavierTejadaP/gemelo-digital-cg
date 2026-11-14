// Panel "Iluminacion": por cada luz La, Ld, Ls (y posición, dirección, atenuación),
// el material Ka, Kd, Ks y brillo del cubo seleccionado, y los botones de escena.
#pragma once
#include "render/luces.h"

// materialSel = material del cubo seleccionado (nullptr si no hay); nombreSel = su nombre.
void dibujarPanelLuces(Iluminacion& il, Material* materialSel, const char* nombreSel);
