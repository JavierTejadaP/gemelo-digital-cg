// Gizmos de traslación, rotación y escala hechos a mano (sin ImGuizmo).
// Idea común: proyectar a la ventana el eje del gizmo y comparar con el movimiento del mouse.
#pragma once
#include <glm/glm.hpp>

enum class ModoGizmo { Trasladar, Rotar, Escalar };

// Lo que el usuario puede editar de un objeto. M = T · R · S, con:
//   T = traslación a 'posicion' (en mundo)
//   R = R_y(angulos.y) · R_x(angulos.x) · R_z(angulos.z)   (ángulos en radianes)
//   S = escala por eje LOCAL
struct Transformacion {
    glm::vec3 posicion{0.0f};
    glm::vec3 angulos{0.0f};
    glm::vec3 escala{1.0f};
};

glm::mat4 matrizRotacion(const glm::vec3& angulos);  // R (local -> orientado)
glm::mat4 matrizModelo(const Transformacion& tr);    // M = T · R · S (local -> mundo)

// Los 3 ejes del gizmo (en mundo, unitarios): la dirección en la que actúa cada componente.
//   Trasladar: ejes del mundo (la posición está en mundo).
//   Escalar:   ejes locales del objeto = columnas de R (S se aplica antes de rotar).
//   Rotar:     eje alrededor del cual gira cada ángulo de Euler (ver gizmo.cpp).
void ejesGizmo(ModoGizmo modo, const Transformacion& tr, glm::vec3 ejes[3]);

// Mundo -> ventana en píxeles con origen ARRIBA-izquierda (igual que el mouse).
// Devuelve false si el punto queda detrás de la cámara (w <= 0).
bool aVentana(const glm::vec3& pMundo, const glm::mat4& V, const glm::mat4& P,
              int ancho, int alto, glm::vec2& salida);

// ¿Qué eje está bajo el mouse? (distancia en píxeles al segmento proyectado). -1 = ninguno.
int ejeBajoMouse(const glm::vec2& mouse, const glm::vec3& centro, const glm::vec3 ejes[3], float largo,
                 const glm::mat4& V, const glm::mat4& P, int ancho, int alto);

// Aplica a 'tr' el arrastre del mouse de 'antes' a 'ahora' (píxeles) sobre el eje 'eje' (0, 1, 2).
// centro = dónde está el gizmo en MUNDO (en los cubos es tr.posicion; en un nodo del edificio
// es su pivote llevado a mundo). ojo = posición de la cámara (si el eje de giro mira hacia ella).
void arrastrarGizmo(ModoGizmo modo, int eje, Transformacion& tr, const glm::vec3& centro, float largo,
                    const glm::vec2& antes, const glm::vec2& ahora, const glm::vec3& ojo,
                    const glm::mat4& V, const glm::mat4& P, int ancho, int alto);
