#include "depuracion.h"

void esquinasFrustum(const glm::mat4& V, const glm::mat4& P, glm::vec3 esquinas[8])
{
    // P·V lleva mundo -> recorte; tras dividir entre w, el frustum se vuelve el cubo NDC [-1, 1]^3.
    // Camino inverso: (P·V)^-1 = V^-1 · P^-1 lleva recorte -> mundo.
    glm::mat4 inversa = glm::inverse(P * V);
    for (int i = 0; i < 8; i++) {
        glm::vec4 ndc((i & 1) ? 1.0f : -1.0f,
                      (i & 2) ? 1.0f : -1.0f,
                      (i & 4) ? 1.0f : -1.0f, 1.0f);  // esquina del cubo NDC, con w = 1
        glm::vec4 h = inversa * ndc;                  // punto homogéneo en mundo
        esquinas[i] = glm::vec3(h) / h.w;             // deshacer la división de perspectiva
    }
}

void normalesCaras(const float* verticesLocales, int nCaras, const glm::mat4& M,
                   glm::vec3 centros[], glm::vec3 normales[])
{
    glm::mat3 N = glm::transpose(glm::inverse(glm::mat3(M)));  // matriz normal: local -> mundo
    for (int c = 0; c < nCaras; c++) {
        // Los 6 vértices de la cara (2 triángulos: A B C y C D A).
        glm::vec3 v[6];
        for (int k = 0; k < 6; k++) {
            const float* a = verticesLocales + (c * 6 + k) * 6;
            v[k] = glm::vec3(a[0], a[1], a[2]);
        }
        // Normal local: (B - A) × (C - A). Con vértices en sentido antihorario mirando la cara
        // desde afuera, apunta hacia afuera (regla de la mano derecha).
        glm::vec3 nLocal = glm::normalize(glm::cross(v[1] - v[0], v[2] - v[0]));
        // Centro local: promedio de los 6 = (2A + B + 2C + D)/6 = centro, porque A+C = B+D.
        glm::vec3 centro(0.0f);
        for (int k = 0; k < 6; k++) centro += v[k];
        centro /= 6.0f;

        centros[c] = glm::vec3(M * glm::vec4(centro, 1.0f));  // punto: w = 1 (le afecta T)
        normales[c] = glm::normalize(N * nLocal);              // dirección: sin traslación
    }
}
