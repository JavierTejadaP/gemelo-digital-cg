#include "camara.h"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>  // glm::perspective, glm::ortho

static const float FOV_Y = glm::radians(45.0f);
static const float NEAR_PLANO = 0.1f;
static const float FAR_PLANO = 100.0f;

glm::vec3 frenteLibre(const Camara& c)
{
    // Esféricas con yaw = 0, pitch = 0 -> (0, 0, -1): la cámara por defecto mira a -Z.
    return glm::vec3(std::cos(c.pitch) * std::sin(c.yaw),
                     std::sin(c.pitch),
                    -std::cos(c.pitch) * std::cos(c.yaw));
}

void actualizarSeguimiento(Camara& c, const glm::vec3& posObjeto, const glm::vec3& dirAvance, float dt)
{
    // Objetivo ideal: atrás del objeto (contra su avance) y arriba; mirando al objeto.
    glm::vec3 ojoIdeal = posObjeto - c.distanciaSeguimiento * dirAvance
                       + c.alturaSeguimiento * glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 centroIdeal = posObjeto;

    // Interpolación lineal: nuevo = actual + alfa · (ideal - actual), con alfa en [0, 1].
    // alfa = 1 - e^(-suavidad·dt) hace que el resultado no dependa de los FPS.
    float alfa = 1.0f - std::exp(-c.suavidad * dt);
    c.ojoSeguimiento    = glm::mix(c.ojoSeguimiento, ojoIdeal, alfa);
    c.centroSeguimiento = glm::mix(c.centroSeguimiento, centroIdeal, alfa);
}

OjoCentroUp calcularOjoCentroUp(const Camara& c)
{
    switch (c.tipo) {
    case TipoCamara::Libre:
        // El ojo es la posición; el centro es "un paso" hacia adelante.
        return { c.posLibre, c.posLibre + frenteLibre(c), {0.0f, 1.0f, 0.0f} };

    case TipoCamara::Orbital: {
        // Ojo sobre una esfera de radio 'radio' alrededor del centro.
        glm::vec3 dir(std::cos(c.elevacion) * std::sin(c.azimut),
                      std::sin(c.elevacion),
                      std::cos(c.elevacion) * std::cos(c.azimut));
        return { c.centroOrbital + c.radio * dir, c.centroOrbital, {0.0f, 1.0f, 0.0f} };
    }

    case TipoCamara::Cenital:
        // Mira hacia abajo: f = (0,-1,0) es paralelo a (0,1,0) y f x up = 0 (r indefinido).
        // Por eso el up es (0,0,-1): -Z del mundo queda hacia arriba en la pantalla.
        return { {0.0f, c.alturaCenital, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f} };

    case TipoCamara::Seguimiento:
        // Ya vienen suavizados por actualizarSeguimiento.
        return { c.ojoSeguimiento, c.centroSeguimiento, {0.0f, 1.0f, 0.0f} };

    case TipoCamara::Inspeccion:
    default:
        return { c.ojoInspeccion, c.centroInspeccion, {0.0f, 1.0f, 0.0f} };
    }
}

// V: mundo -> vista. f = norm(centro - ojo), r = norm(f x up), u = r x f.
// Filas de la parte 3x3: r, u, -f; traslación: -(R · ojo).
// glm guarda por COLUMNAS: V[col][fila].
glm::mat4 miLookAt(const glm::vec3& ojo, const glm::vec3& centro, const glm::vec3& up)
{
    glm::vec3 f = glm::normalize(centro - ojo);
    glm::vec3 r = glm::normalize(glm::cross(f, up));
    glm::vec3 u = glm::cross(r, f);

    glm::mat4 V(1.0f);
    V[0][0] =  r.x;  V[1][0] =  r.y;  V[2][0] =  r.z;   // fila 0 = r
    V[0][1] =  u.x;  V[1][1] =  u.y;  V[2][1] =  u.z;   // fila 1 = u
    V[0][2] = -f.x;  V[1][2] = -f.y;  V[2][2] = -f.z;   // fila 2 = -f
    V[3][0] = -glm::dot(r, ojo);                        // columna 3 = traslación
    V[3][1] = -glm::dot(u, ojo);
    V[3][2] =  glm::dot(f, ojo);
    return V;
}

glm::mat4 matrizProyeccion(const Camara& c, float aspecto, float distancia)
{
    if (c.perspectiva) {
        // P: vista -> recorte. w_clip = -z_vista (habrá división de perspectiva).
        return glm::perspective(FOV_Y, aspecto, NEAR_PLANO, FAR_PLANO);
    }
    // P: vista -> recorte. Ortográfica: caja [-ancho,ancho] x [-alto,alto] x [-near,-far].
    // w_clip = 1 (sin efecto de perspectiva). Alto elegido para ver lo mismo que la
    // perspectiva a la distancia del objetivo: alto = distancia · tan(fov/2).
    float alto = distancia * std::tan(FOV_Y / 2.0f);
    float ancho = alto * aspecto;
    return glm::ortho(-ancho, ancho, -alto, alto, NEAR_PLANO, FAR_PLANO);
}

const char* nombreCamara(TipoCamara t)
{
    switch (t) {
    case TipoCamara::Libre:      return "Libre (WASD + mouse)";
    case TipoCamara::Orbital:    return "Orbital (flechas)";
    case TipoCamara::Cenital:    return "Cenital";
    case TipoCamara::Inspeccion: return "Inspeccion (fija)";
    case TipoCamara::Seguimiento: return "Seguimiento (cubo en recorrido)";
    }
    return "?";
}
