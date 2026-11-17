// Cilindro para dibujar a los agentes: radio 1, alto 1, base en y = 0 (coordenadas LOCALES).
// Con M = T(p_mundo) · S(r, alto, r) queda un cilindro de radio r parado sobre el suelo.
// Formato de vértice igual al de la geometría iluminada: x, y, z, r, g, b, nx, ny, nz, u, v.
#pragma once
#include <glad/glad.h>

// Crea el VAO del cilindro (costado + tapa de arriba) y devuelve cuántos vértices dibujar.
GLuint crearCilindro(int lados, GLsizei& nVertices);
