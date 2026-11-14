// Luces de la escena (Blinn-Phong): 1 direccional, 2 puntuales, 1 focal, y los modos de
// escena "apagón" y "luces de emergencia". Todo en coordenadas de MUNDO.
#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>

struct LuzDireccional {  // como el sol: solo dirección (hacia donde viaja la luz)
    bool encendida = true;
    glm::vec3 direccion{-0.4f, -1.0f, -0.3f};
    glm::vec3 color{1.0f, 0.97f, 0.9f};
    float intensidad = 0.6f;
};

struct LuzPuntual {  // como un foco de techo: posición y atenuación 1 / (kc + kl·d + kq·d²)
    bool encendida = true;
    glm::vec3 posicion{0.0f, 1.5f, 0.0f};
    glm::vec3 color{1.0f};
    float intensidad = 1.0f;
    float kc = 1.0f, kl = 0.14f, kq = 0.07f;
};

struct LuzFocal {  // linterna/reflector: puntual limitada a un cono
    bool encendida = true;
    glm::vec3 posicion{0.0f, 4.0f, 3.0f};
    glm::vec3 direccion{0.0f, -4.0f, -3.0f};  // eje del cono (hacia donde apunta)
    glm::vec3 color{1.0f};
    float intensidad = 1.5f;
    float kc = 1.0f, kl = 0.09f, kq = 0.032f;
    float anguloInterno = 12.0f;  // grados: hasta aquí, intensidad completa
    float anguloExterno = 18.0f;  // grados: desde aquí, nada
};

struct Iluminacion {
    glm::vec3 ambiente{0.15f};
    float brillo = 32.0f;      // exponente especular
    float especular = 0.5f;    // fuerza de la especular
    LuzDireccional direccional;
    LuzPuntual puntuales[2];
    LuzFocal focal;
    bool emergencia = false;   // luces rojas que parpadean

    Iluminacion();  // valores iniciales de las dos puntuales (cálida y fría)
};

static const int N_EMERGENCIA = 4;

// Atenuación de una luz a distancia d: 1 / (kc + kl·d + kq·d²).
float atenuacion(float kc, float kl, float kq, float d);

// Apagón: apaga todas las luces (también las de emergencia) y deja un ambiente mínimo.
void aplicarApagon(Iluminacion& il);

// Luz de emergencia i (0..3) en el instante t: roja, en las esquinas del recorrido;
// parpadean de a pares alternados, 1 vez por segundo.
LuzPuntual luzEmergencia(int i, float t);

// Envía todas las luces al shader de iluminación (programa ya en uso con glUseProgram).
void enviarLuces(GLuint programa, const Iluminacion& il, const glm::vec3& ojo, float t);
