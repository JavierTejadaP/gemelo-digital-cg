#include "picking.h"

#include <cmath>

Rayo rayoDesdeVentana(float xMouse, float yMouse, int ancho, int alto,
                      const glm::mat4& V, const glm::mat4& P, PasosRayo* pasos)
{
    // 1) Ventana -> NDC. Es el viewport al revés: x_ndc = 2·x/ancho − 1.
    //    El mouse cuenta y desde ARRIBA y NDC desde ABAJO: por eso y_ndc = 1 − 2·y/alto.
    float xNdc = 2.0f * xMouse / ancho - 1.0f;
    float yNdc = 1.0f - 2.0f * yMouse / alto;

    // 2) NDC -> recorte. El clic es una línea, no un punto: tomamos sus dos extremos,
    //    en el plano cercano (z_ndc = −1) y en el lejano (z_ndc = +1), con w = 1.
    glm::vec4 recorteCerca(xNdc, yNdc, -1.0f, 1.0f);
    glm::vec4 recorteLejos(xNdc, yNdc, 1.0f, 1.0f);

    // 3) Recorte -> vista con P^-1. El resultado es homogéneo: hay que dividir entre w
    //    (deshace la división de perspectiva). En la ortográfica w sale 1 y no cambia nada.
    glm::mat4 Pinv = glm::inverse(P);
    glm::vec4 vistaCerca = Pinv * recorteCerca;
    glm::vec4 vistaLejos = Pinv * recorteLejos;
    vistaCerca /= vistaCerca.w;
    vistaLejos /= vistaLejos.w;

    // 4) Vista -> mundo con V^-1 (= la matriz de la cámara). w ya es 1: son puntos.
    glm::mat4 Vinv = glm::inverse(V);
    glm::vec3 mundoCerca = glm::vec3(Vinv * vistaCerca);
    glm::vec3 mundoLejos = glm::vec3(Vinv * vistaLejos);

    // 5) Rayo: sale del punto cercano y va hacia el lejano.
    //    Perspectiva: todos los rayos salen "del ojo" (se abren). Ortográfica: son paralelos.
    Rayo r;
    r.origen = mundoCerca;
    r.dir = glm::normalize(mundoLejos - mundoCerca);
    r.lejos = mundoLejos;

    if (pasos) {
        pasos->ventana = glm::vec2(xMouse, yMouse);
        pasos->ndc = glm::vec2(xNdc, yNdc);
        pasos->recorteCerca = recorteCerca;
        pasos->recorteLejos = recorteLejos;
        pasos->vistaCerca = vistaCerca;
        pasos->vistaLejos = vistaLejos;
        pasos->mundoCerca = mundoCerca;
        pasos->mundoLejos = mundoLejos;
    }
    return r;
}

// Möller–Trumbore. Un punto del triángulo es v0 + u·e1 + v·e2 (u, v >= 0, u + v <= 1).
// Igualarlo al rayo O + t·d da el sistema  [−d  e1  e2] · (t, u, v) = O − v0,
// que se resuelve con la regla de Cramer usando productos cruz y punto.
bool intersecarTriangulo(const Rayo& rayo, const glm::vec3& v0, const glm::vec3& v1,
                         const glm::vec3& v2, float& t)
{
    const float EPS = 1e-7f;
    // Tolerancia para u, v: si el rayo cae JUSTO en la arista que comparten dos triángulos
    // (la diagonal de una cara), el redondeo de float puede dejarlo "fuera" de ambos y el
    // rayo atravesaría la cara. Aceptar un poquito de más lo evita.
    const float TOL = 1e-5f;
    glm::vec3 e1 = v1 - v0;  // aristas que salen de v0
    glm::vec3 e2 = v2 - v0;

    glm::vec3 p = glm::cross(rayo.dir, e2);
    float det = glm::dot(e1, p);           // determinante del sistema
    if (std::fabs(det) < EPS) return false;  // rayo paralelo al plano del triángulo
    float invDet = 1.0f / det;

    glm::vec3 s = rayo.origen - v0;        // de v0 al origen del rayo
    float u = glm::dot(s, p) * invDet;     // 1.ª coordenada baricéntrica
    if (u < -TOL || u > 1.0f + TOL) return false;

    glm::vec3 q = glm::cross(s, e1);
    float v = glm::dot(rayo.dir, q) * invDet;  // 2.ª coordenada baricéntrica
    if (v < -TOL || u + v > 1.0f + TOL) return false;

    t = glm::dot(e2, q) * invDet;          // distancia a lo largo del rayo
    return t > EPS;                        // t <= 0: el triángulo está detrás del origen
}

Impacto lanzarRayo(const Rayo& rayo, const glm::mat4 modelos[], int nObjetos,
                   const float* verticesLocales, int nTriangulos)
{
    Impacto mejor;
    for (int obj = 0; obj < nObjetos; obj++) {
        for (int tri = 0; tri < nTriangulos; tri++) {
            // Los 3 vértices del triángulo: local -> mundo con la M del objeto.
            glm::vec3 v[3];
            for (int k = 0; k < 3; k++) {
                const float* a = verticesLocales + (tri * 3 + k) * 6;  // 6 floats por vértice
                v[k] = glm::vec3(modelos[obj] * glm::vec4(a[0], a[1], a[2], 1.0f));
            }
            float t;
            if (intersecarTriangulo(rayo, v[0], v[1], v[2], t) && (!mejor.hay || t < mejor.distancia)) {
                mejor.hay = true;
                mejor.objeto = obj;
                mejor.triangulo = tri;
                mejor.distancia = t;
                mejor.punto = rayo.origen + t * rayo.dir;
            }
        }
    }
    return mejor;
}
