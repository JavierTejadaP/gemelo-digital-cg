// Caja alineada a los ejes (AABB): la envoltura más simple de un objeto. Sirve para descartar
// rápido: si el rayo no toca la caja, no puede tocar ningún triángulo de adentro.
#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

#include "render/picking.h"

struct AABB {
    glm::vec3 min{ 1e30f};
    glm::vec3 max{-1e30f};

    void agregar(const glm::vec3& p) { min = glm::min(min, p); max = glm::max(max, p); }
    void agregar(const AABB& b)      { if (b.valida()) { agregar(b.min); agregar(b.max); } }
    bool valida() const              { return min.x <= max.x; }
    glm::vec3 centro() const         { return 0.5f * (min + max); }

    // Caja de esta caja transformada por M: se transforman sus 8 esquinas y se envuelven.
    AABB transformada(const glm::mat4& M) const
    {
        AABB r;
        if (!valida()) return r;
        for (int i = 0; i < 8; i++) {
            glm::vec3 e((i & 1) ? max.x : min.x, (i & 2) ? max.y : min.y, (i & 4) ? max.z : min.z);
            r.agregar(glm::vec3(M * glm::vec4(e, 1.0f)));
        }
        return r;
    }
};

// Rayo contra AABB, método de las "losas" (slabs): en cada eje el rayo está entre los dos
// planos de la caja para t en [t1, t2]; el rayo toca la caja si los 3 intervalos se cruzan.
// tEntrada = t donde entra (o 0 si el origen ya está adentro).
inline bool rayoCaja(const Rayo& r, const AABB& c, float tMax, float& tEntrada)
{
    float t0 = 0.0f, t1 = tMax;
    for (int eje = 0; eje < 3; eje++) {
        float o = r.origen[eje], d = r.dir[eje];
        if (std::fabs(d) < 1e-12f) {                       // rayo paralelo a estas losas
            if (o < c.min[eje] || o > c.max[eje]) return false;
            continue;
        }
        float a = (c.min[eje] - o) / d, b = (c.max[eje] - o) / d;
        if (a > b) std::swap(a, b);
        t0 = std::max(t0, a);
        t1 = std::min(t1, b);
        if (t0 > t1) return false;                         // los intervalos ya no se cruzan
    }
    tEntrada = t0;
    return true;
}
