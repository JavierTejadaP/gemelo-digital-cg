// Cálculos para la visualización de depuración: frustum de una cámara y normales de caras.
#pragma once
#include <glm/glm.hpp>

// Las 8 esquinas del frustum (volumen de visión) de la cámara con matrices V y P, en MUNDO.
// Esquina i: bit 0 -> x, bit 1 -> y, bit 2 -> z del cubo NDC (0 = -1, 1 = +1).
// Por eso las esquinas 0..3 están en el plano cercano (z_ndc = -1) y 4..7 en el lejano (+1).
void esquinasFrustum(const glm::mat4& V, const glm::mat4& P, glm::vec3 esquinas[8]);

// Centro y normal (unitaria) de cada cara de un objeto, en MUNDO.
// Cada cara = 2 triángulos consecutivos del arreglo (x, y, z, r, g, b por vértice).
// La normal local sale del producto cruz de las aristas del 1.er triángulo y pasa a mundo
// con la matriz normal N = (M^-1)^T (no con M: con escala no uniforme M las torcería).
void normalesCaras(const float* verticesLocales, int nCaras, const glm::mat4& M,
                   glm::vec3 centros[], glm::vec3 normales[]);
