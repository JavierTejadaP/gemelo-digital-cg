#include "gizmo.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>  // glm::translate, glm::rotate, glm::scale

static const glm::vec3 EX(1, 0, 0), EY(0, 1, 0), EZ(0, 0, 1);

glm::mat4 matrizRotacion(const glm::vec3& a)
{
    // R = R_y(a.y) · R_x(a.x) · R_z(a.z)  (cada glm::rotate multiplica por la derecha)
    glm::mat4 R(1.0f);
    R = glm::rotate(R, a.y, EY);
    R = glm::rotate(R, a.x, EX);
    R = glm::rotate(R, a.z, EZ);
    return R;
}

glm::mat4 matrizModelo(const Transformacion& tr)
{
    // M = T · R · S: primero escala (en local), luego rota, luego traslada.
    return glm::translate(glm::mat4(1.0f), tr.posicion) * matrizRotacion(tr.angulos) *
           glm::scale(glm::mat4(1.0f), tr.escala);
}

void ejesGizmo(ModoGizmo modo, const Transformacion& tr, glm::vec3 ejes[3])
{
    if (modo == ModoGizmo::Trasladar) {
        ejes[0] = EX; ejes[1] = EY; ejes[2] = EZ;
    } else if (modo == ModoGizmo::Escalar) {
        glm::mat3 R = glm::mat3(matrizRotacion(tr.angulos));
        ejes[0] = R[0]; ejes[1] = R[1]; ejes[2] = R[2];  // columnas de R = ejes locales en mundo
    } else {
        // Con R = Ry·Rx·Rz, sumar d a un ángulo equivale a girar d alrededor de:
        //   ángulo y: Ry(y+d)·Rx·Rz = Ry(d)·R           -> eje Y del mundo
        //   ángulo x: Ry·Rx(x+d)·Rz = (Ry·Rx(d)·Ry^-1)·R -> eje Ry·X
        //   ángulo z: Ry·Rx·Rz(z+d)                       -> eje Ry·Rx·Z
        glm::mat3 Ry = glm::mat3(glm::rotate(glm::mat4(1.0f), tr.angulos.y, EY));
        glm::mat3 Rx = glm::mat3(glm::rotate(glm::mat4(1.0f), tr.angulos.x, EX));
        ejes[0] = Ry * EX;
        ejes[1] = EY;
        ejes[2] = Ry * Rx * EZ;
    }
}

bool aVentana(const glm::vec3& p, const glm::mat4& V, const glm::mat4& P, int ancho, int alto,
              glm::vec2& salida)
{
    glm::vec4 clip = P * V * glm::vec4(p, 1.0f);  // mundo -> vista -> recorte
    if (clip.w <= 1e-6f) return false;             // detrás de la cámara
    glm::vec2 ndc = glm::vec2(clip) / clip.w;      // recorte -> NDC
    // viewport, con y medida desde ARRIBA como el mouse: y = (1 - y_ndc)/2 · alto
    salida = glm::vec2((ndc.x + 1.0f) * 0.5f * ancho, (1.0f - ndc.y) * 0.5f * alto);
    return true;
}

// Distancia del punto q al segmento a-b (en píxeles).
static float distanciaSegmento(const glm::vec2& q, const glm::vec2& a, const glm::vec2& b)
{
    glm::vec2 ab = b - a;
    float l2 = glm::dot(ab, ab);
    float s = l2 > 0.0f ? glm::clamp(glm::dot(q - a, ab) / l2, 0.0f, 1.0f) : 0.0f;
    return glm::length(q - (a + s * ab));
}

int ejeBajoMouse(const glm::vec2& mouse, const glm::vec3& centro, const glm::vec3 ejes[3], float largo,
                 const glm::mat4& V, const glm::mat4& P, int ancho, int alto)
{
    const float TOLERANCIA_PX = 8.0f;
    glm::vec2 a, b;
    if (!aVentana(centro, V, P, ancho, alto, a)) return -1;
    int mejor = -1;
    float mejorDist = TOLERANCIA_PX;
    for (int i = 0; i < 3; i++) {
        if (!aVentana(centro + largo * ejes[i], V, P, ancho, alto, b)) continue;
        float d = distanciaSegmento(mouse, a, b);
        if (d < mejorDist) { mejorDist = d; mejor = i; }
    }
    return mejor;
}

void arrastrarGizmo(ModoGizmo modo, int eje, Transformacion& tr, float largo,
                    const glm::vec2& antes, const glm::vec2& ahora, const glm::vec3& ojo,
                    const glm::mat4& V, const glm::mat4& P, int ancho, int alto)
{
    glm::vec3 ejes[3];
    ejesGizmo(modo, tr, ejes);
    glm::vec3 centro = tr.posicion;

    glm::vec2 a;  // centro del objeto en la ventana
    if (!aVentana(centro, V, P, ancho, alto, a)) return;
    glm::vec2 m = ahora - antes;  // movimiento del mouse en píxeles

    if (modo == ModoGizmo::Rotar) {
        // Ángulo que barre el mouse alrededor del centro en pantalla:
        // atan2(p0 × p1, p0 · p1). Con y hacia abajo, cruz > 0 = sentido horario,
        // por eso se cambia de signo para tener el ángulo antihorario.
        glm::vec2 p0 = antes - a, p1 = ahora - a;
        if (glm::length(p0) < 5.0f || glm::length(p1) < 5.0f) return;  // muy cerca del centro: inestable
        float cruz = p0.x * p1.y - p0.y * p1.x;
        float antihorario = std::atan2(-cruz, glm::dot(p0, p1));
        // Regla de la mano derecha: si el eje apunta HACIA la cámara, girar antihorario en
        // pantalla es un ángulo positivo; si apunta hacia el fondo, es negativo.
        float signo = glm::dot(ejes[eje], ojo - centro) >= 0.0f ? 1.0f : -1.0f;
        tr.angulos[eje] += signo * antihorario;
        return;
    }

    // Traslación y escala: el eje en pantalla es el segmento de a a b (lo que mide 'largo' en mundo).
    glm::vec2 b;
    if (!aVentana(centro + largo * ejes[eje], V, P, ancho, alto, b)) return;
    glm::vec2 s = b - a;
    float s2 = glm::dot(s, s);
    if (s2 < 16.0f) return;  // eje casi de frente a la cámara (< 4 px): no se puede arrastrar

    // Proyección del movimiento sobre el eje en pantalla, como fracción del eje:
    // k = (m · s) / |s|²  ->  k = 1 significa "el mouse recorrió todo el eje dibujado".
    float k = glm::dot(m, s) / s2;

    if (modo == ModoGizmo::Trasladar) {
        tr.posicion += (k * largo) * ejes[eje];  // k·largo unidades de mundo a lo largo del eje
    } else {
        // Escala: factor multiplicativo 1 + k (recorrer todo el eje hacia afuera = duplicar).
        tr.escala[eje] = std::max(0.05f, tr.escala[eje] * (1.0f + k));
    }
}
