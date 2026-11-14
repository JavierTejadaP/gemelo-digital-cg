// Sistema de cámaras: cada tipo calcula (ojo, centro, up) y TODAS arman V con miLookAt.
#pragma once
#include <glm/glm.hpp>

enum class TipoCamara { Libre, Orbital, Cenital, Inspeccion, Seguimiento };

struct Camara {
    TipoCamara tipo = TipoCamara::Orbital;
    bool perspectiva = true;  // false = ortográfica

    // Libre: posición + ángulos (en radianes). yaw = 0 y pitch = 0 miran a -Z.
    glm::vec3 posLibre{0.0f, 1.0f, 8.0f};
    float yaw = 0.0f;    // giro alrededor del eje Y del mundo
    float pitch = 0.0f;  // inclinación arriba/abajo, limitada a ±89°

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

// Dirección hacia donde mira la cámara libre (vector unitario, en mundo).
glm::vec3 frenteLibre(const Camara& c);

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
