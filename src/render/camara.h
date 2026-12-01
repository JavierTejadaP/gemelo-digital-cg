// Sistema de cámaras: cada tipo calcula (ojo, centro, up) y TODAS arman V con miLookAt.
#pragma once
#include <glm/glm.hpp>

enum class TipoCamara { Libre, Orbital, Cenital, Inspeccion, Seguimiento, Personaje };

struct Camara {
    TipoCamara tipo = TipoCamara::Libre;  // empieza dentro del edificio, en el vestíbulo
    bool perspectiva = true;  // false = ortográfica

    // Parámetros de P (editables en vivo desde el inspector).
    float fovY = 45.0f;    // apertura vertical, en GRADOS
    float cerca = 0.1f;    // near: distancia al plano cercano (> 0)
    float lejos = 100.0f;  // far: distancia al plano lejano (> near)

    // Libre: posición + base PROPIA de la cámara (en mundo, unitarios y perpendiculares).
    // f = hacia dónde mira, u = su "arriba"; r = f × u se calcula cuando hace falta.
    // Al inicio: al empezar el pasillo del piso 3 (piso en y = 7.2; ojos a 1.6 m), mirando a +X.
    glm::vec3 posLibre{4.5f, 8.8f, 0.0f};
    glm::vec3 fLibre{1.0f, 0.0f, 0.0f};
    glm::vec3 uLibre{0.0f, 1.0f, 0.0f};
    // Enderezado automático del horizonte (1/s): fuerte mirando al frente y nulo mirando
    // vertical, para que al mirar hacia abajo los giros sigan desplazando la vista.
    float enderezado = 8.0f;
    // Máximo ángulo de f sobre/bajo el horizonte: no se pasa "por encima de la cabeza".
    float limiteInclinacion = 1.48f;  // radianes (≈ 85°)

    // Orbital: coordenadas esféricas alrededor de un centro.
    glm::vec3 centroOrbital{0.0f, 0.0f, 0.0f};
    float azimut = 0.0f;      // ángulo en el plano XZ
    float elevacion = 0.4f;   // ángulo sobre el plano XZ
    float radio = 6.0f;

    // Cenital: altura sobre el centro de la escena.
    float alturaCenital = 15.0f;

    // Inspección: ojo y centro fijos, apuntando a un objeto concreto.
    glm::vec3 ojoInspeccion{4.5f, 1.5f, 0.0f};
    glm::vec3 centroInspeccion{3.0f, 0.0f, -1.5f};  // = posición del cubo 1

    // Seguimiento: va detrás y encima de un objeto en movimiento.
    float distanciaSeguimiento = 4.0f;  // cuánto atrás del objeto
    float alturaSeguimiento = 2.0f;     // cuánto encima del objeto
    float suavidad = 4.0f;              // mayor = alcanza el objetivo más rápido (1/s)
    // Valores YA suavizados (en mundo); los actualiza actualizarSeguimiento cada cuadro.
    glm::vec3 ojoSeguimiento{0.0f, 2.0f, 8.0f};
    glm::vec3 centroSeguimiento{0.0f, 0.0f, 0.0f};
};

// Los tres datos que necesita lookAt (en coordenadas de MUNDO).
struct OjoCentroUp {
    glm::vec3 ojo, centro, up;
};

// Cámara libre: gira 'angGiro' alrededor de su propio u (mouse horizontal) y
// 'angInclinacion' alrededor de su propio r (mouse vertical). Ángulos en radianes.
void rotarLibre(Camara& c, float angGiro, float angInclinacion);

// Cámara libre: endereza el horizonte (deja u lo más cerca posible de +Y sin cambiar f).
void enderezarHorizonte(Camara& c);

// Cámara libre: endereza el horizonte poco a poco, cada cuadro. dt en segundos.
void enderezarSuave(Camara& c, float dt);

// Seguimiento: calcula el ojo y centro "ideales" a partir del objeto y acerca
// los suavizados hacia ellos. posObjeto y dirAvance están en MUNDO; dirAvance unitario.
void actualizarSeguimiento(Camara& c, const glm::vec3& posObjeto, const glm::vec3& dirAvance, float dt);

// Calcula ojo, centro y up según el tipo de cámara.
OjoCentroUp calcularOjoCentroUp(const Camara& c);

// V: mundo -> vista (convención f, r, u del curso).
glm::mat4 miLookAt(const glm::vec3& ojo, const glm::vec3& centro, const glm::vec3& up);

// P: vista -> recorte. Perspectiva u ortográfica según c.perspectiva.
// 'distancia' = distancia ojo-centro; la ortográfica la usa para mostrar el mismo
// alto visible que tendría la perspectiva a esa distancia.
glm::mat4 matrizProyeccion(const Camara& c, float aspecto, float distancia);

const char* nombreCamara(TipoCamara t);
