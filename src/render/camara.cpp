#include "camara.h"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>  // glm::perspective, glm::ortho

// Rota el vector v un ángulo 'ang' alrededor del eje unitario 'eje' (fórmula de Rodrigues):
// v' = v·cos + (eje × v)·sen + eje·(eje · v)·(1 − cos). Regla de la mano derecha.
static glm::vec3 rotarAlrededor(const glm::vec3& v, const glm::vec3& eje, float ang)
{
    float co = std::cos(ang), se = std::sin(ang);
    return v * co + glm::cross(eje, v) * se + eje * glm::dot(eje, v) * (1.0f - co);
}

// Gram-Schmidt: vuelve a dejar f, u (y r) unitarios y perpendiculares.
// Hace falta porque los redondeos de float, cuadro tras cuadro, los van torciendo.
static void ortonormalizar(Camara& c)
{
    c.fLibre = glm::normalize(c.fLibre);
    glm::vec3 r = glm::normalize(glm::cross(c.fLibre, c.uLibre));
    c.uLibre = glm::cross(r, c.fLibre);  // ya unitario: r y f son unitarios y perpendiculares
}

void rotarLibre(Camara& c, float angGiro, float angInclinacion)
{
    glm::vec3 r = glm::cross(c.fLibre, c.uLibre);  // derecha de la cámara

    // Girar a los lados: eje = u de la cámara. f cambia, u se queda igual.
    c.fLibre = rotarAlrededor(c.fLibre, c.uLibre, angGiro);

    // Inclinar arriba/abajo: eje = r de la cámara. Giran f y u juntos; r se queda igual.
    // Límite: si f pasaría de ±limiteInclinacion respecto al horizonte y se está alejando
    // más de él, no se inclina (así la cámara nunca queda de cabeza).
    glm::vec3 fNueva = rotarAlrededor(c.fLibre, r, angInclinacion);
    float limite = std::sin(c.limiteInclinacion);
    bool seAleja = std::fabs(fNueva.y) > std::fabs(c.fLibre.y);
    if (!(std::fabs(fNueva.y) > limite && seAleja)) {
        c.fLibre = fNueva;
        c.uLibre = rotarAlrededor(c.uLibre, r, angInclinacion);
    }

    ortonormalizar(c);
}

void enderezarHorizonte(Camara& c)
{
    const glm::vec3 Y(0.0f, 1.0f, 0.0f);
    glm::vec3 r = glm::cross(c.fLibre, Y);
    // Si f es casi vertical, f × Y ≈ 0 y no define r: se usa la r actual aplanada al piso.
    if (glm::length(r) < 1e-3f) {
        r = glm::cross(c.fLibre, c.uLibre);
        r.y = 0.0f;
    }
    r = glm::normalize(r);           // r horizontal (sin componente en Y)
    c.uLibre = glm::cross(r, c.fLibre);  // u ⟂ f y lo más parecido posible a +Y
}

void enderezarSuave(Camara& c, float dt)
{
    // u objetivo: el de enderezarHorizonte (u ⟂ f y lo más parecido posible a +Y).
    Camara nivelada = c;
    enderezarHorizonte(nivelada);

    // Peso según hacia dónde se mira: f.y = 0 (al frente) -> 1; |f.y| = 1 (vertical) -> 0.
    // Al cuadrado, para que al mirar hacia abajo casi no actúe (lo que pidió el profesor).
    float peso = 1.0f - std::fabs(c.fLibre.y);
    peso *= peso;

    // Igual que en el seguimiento: alfa = 1 - e^(-k·dt), no depende de los FPS.
    float alfa = 1.0f - std::exp(-c.enderezado * peso * dt);
    c.uLibre = glm::mix(c.uLibre, nivelada.uLibre, alfa);  // sigue ⟂ f: mezcla de dos vectores ⟂ f
    ortonormalizar(c);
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
        // El ojo es la posición; el centro es "un paso" hacia adelante (ojo + f).
        // El up es el u PROPIO de la cámara, no (0,1,0): así lookAt no vuelve a calcular
        // r a partir del eje Y del mundo y la imagen no gira al mirar hacia abajo.
        return { c.posLibre, c.posLibre + c.fLibre, c.uLibre };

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
    case TipoCamara::Personaje:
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
    const float fov = glm::radians(c.fovY);
    if (c.perspectiva) {
        // P: vista -> recorte. w_clip = -z_vista (habrá división de perspectiva).
        return glm::perspective(fov, aspecto, c.cerca, c.lejos);
    }
    // P: vista -> recorte. Ortográfica: caja [-ancho,ancho] x [-alto,alto] x [-near,-far].
    // w_clip = 1 (sin efecto de perspectiva). Alto elegido para ver lo mismo que la
    // perspectiva a la distancia del objetivo: alto = distancia · tan(fov/2).
    float alto = distancia * std::tan(fov / 2.0f);
    float ancho = alto * aspecto;
    return glm::ortho(-ancho, ancho, -alto, alto, c.cerca, c.lejos);
}

const char* nombreCamara(TipoCamara t)
{
    switch (t) {
    case TipoCamara::Libre:      return "Libre (WASD + mouse)";
    case TipoCamara::Orbital:    return "Orbital (flechas)";
    case TipoCamara::Cenital:    return "Cenital";
    case TipoCamara::Inspeccion: return "Inspeccion (fija)";
    case TipoCamara::Seguimiento: return "Seguimiento (cubo en recorrido)";
    case TipoCamara::Personaje:   return "Personaje (WASD)";
    }
    return "?";
}
