// Panel "Iluminacion": por cada luz La, Ld, Ls (y posición, dirección, atenuación),
// el material Ka, Kd, Ks y brillo del cubo seleccionado, y los botones de escena.
#pragma once
#include "render/luces.h"
#include "render/textura.h"

// tex = opciones de textura (usar, wrap, filtro, mipmaps).
// materialSel = material del cubo seleccionado (nullptr si no hay); nombreSel = su nombre.
void dibujarPanelLuces(Iluminacion& il, OpcionesTextura& tex, Material* materialSel, const char* nombreSel);
