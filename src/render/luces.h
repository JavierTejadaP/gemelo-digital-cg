// Luces y materiales del modelo de iluminación del curso (Blinn-Phong). Todo en MUNDO.
// Por cada luz:
//   Ka·La + [ Kd·Ld·max(N·L,0) + Ks·Ls·max(N·H,0)^brillo ] · atenuación · factor_foco
#pragma once
#include <glad/glad.h>
#include <vector>
#include <glm/glm.hpp>

// Material de un objeto: cuánto refleja de cada componente de la luz (RGB, de 0 a 1).
struct Material {
    glm::vec3 Ka{0.5f};    // material ambiental
    glm::vec3 Kd{0.5f};    // material difuso (el "color" del objeto)
    glm::vec3 Ks{0.5f};    // material especular (color del brillo)
    float brillo = 32.0f;  // coeficiente de brillo (exponente): más alto = brillo más pequeño
    float alfa = 1.0f;     // opacidad: 1 = opaco; < 1 = transparente (vidrio, reja)
};

// Material con Ka = Kd = color, Ks gris y el brillo dado.
Material materialDeColor(const glm::vec3& color, float ks, float brillo);

struct LuzDireccional {  // como el sol: solo dirección (hacia donde viaja la luz)
    bool encendida = true;
    // Sol de la tarde desde el frente y el lado suroeste: ilumina la fachada del ingreso (-X),
    // el costado -Z y el techo; así esas caras no quedan grises (fotos de campo).
    glm::vec3 direccion{0.55f, -0.70f, 0.45f};
    glm::vec3 La{0.05f}, Ld{0.95f, 0.90f, 0.80f}, Ls{0.5f};
};

struct LuzPuntual {  // como un foco de techo: posición y atenuación 1 / (kc + kl·d + kq·d²)
    bool encendida = true;
    glm::vec3 posicion{0.0f, 1.5f, 0.0f};
    glm::vec3 La{0.05f}, Ld{1.0f}, Ls{1.0f};
    float kc = 1.0f, kl = 0.14f, kq = 0.07f;
};

struct LuzFocal {  // linterna/reflector: puntual limitada a un cono
    bool encendida = true;
    glm::vec3 posicion{1.0f, 10.7f, 0.0f};    // techo del ingreso (y = 10.8)
    glm::vec3 direccion{1.0f, -1.0f, 0.0f};   // eje del cono: hacia el piso del vestíbulo/pasillo
    glm::vec3 La{0.0f}, Ld{1.5f}, Ls{1.5f};
    float kc = 1.0f, kl = 0.09f, kq = 0.032f;
    float anguloInterno = 12.0f;  // grados: hasta aquí, factor_foco = 1
    float anguloExterno = 18.0f;  // grados: desde aquí, factor_foco = 0
};

static const int N_TECHO = 8;  // fluorescentes del 3er piso (pasillo y aulas)

struct Iluminacion {
    glm::vec3 LaEscena{0.10f};  // ambiental general (no es de ninguna luz); en el shader: Ka·LaEscena
    glm::vec3 LaPiso{0.55f, 0.54f, 0.50f};  // rebote del piso hacia techos y vigas: Ka·LaPiso·max(-N.y, 0)
    LuzDireccional direccional;
    LuzPuntual puntuales[2];
    LuzPuntual techo[N_TECHO];  // fluorescentes: luz blanca de alcance corto (~5 m)
    bool lucesTecho = true;
    LuzFocal focal;
    bool emergencia = false;    // luces rojas que parpadean

    Iluminacion();  // valores iniciales de las dos puntuales (cálida y fría)
};

static const int N_EMERGENCIA = 4;

// Atenuación de una luz a distancia d: 1 / (kc + kl·d + kq·d²).
float atenuacion(float kc, float kl, float kq, float d);

// Apagón: apaga todas las luces (también las de emergencia) y deja un ambiental mínimo.
void aplicarApagon(Iluminacion& il);

// Luz de emergencia i (0..3) en el instante t: roja, en el techo del vestíbulo y del pasillo;
// parpadean de a pares alternados, 1 vez por segundo.
LuzPuntual luzEmergencia(int i, float t);

// Envía todas las luces al shader de iluminación (programa ya en uso con glUseProgram).
void enviarLuces(GLuint programa, const Iluminacion& il, const glm::vec3& ojo, float t);

// Envía el material del objeto que se va a dibujar.
void enviarMaterial(GLuint programa, const Material& m);

// "Visibilidad" para las órdenes: luminancia media que llega al suelo en los puntos dados (MUNDO),
// con la parte ambiental + difusa del mismo modelo del shader (normal +Y, material blanco).
float iluminanciaPiso(const Iluminacion& il, const std::vector<glm::vec3>& puntos, float t);
