// Shadow mapping del sol (luz direccional).
//
// 1) Pasada de sombras: se dibuja la escena con una "cámara" puesta en el sol y se guarda en una
//    textura de profundidad la distancia al primer objeto que ve el sol en cada dirección.
//    Esa cámara es ORTOGRÁFICA porque los rayos del sol son paralelos.
//      V_luz = lookAt(centro − d·dist, centro, up)  (mundo -> vista del sol)
//      P_luz = ortho(−r, r, −r, r, cerca, lejos)    (vista del sol -> recorte)
//      uLuz  = P_luz · V_luz                          (mundo -> recorte del sol)
// 2) Pasada normal: cada fragmento se lleva al sistema del sol, p = uLuz · p_mundo, y de NDC a
//    [0, 1] (·0.5 + 0.5). Si su profundidad es MAYOR que la guardada en el mapa, algo está entre
//    él y el sol: está en sombra y la luz direccional no le llega (la ambiental sí).
#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>

struct MapaSombras {
    GLuint fbo = 0;       // framebuffer donde se dibuja la pasada de sombras
    GLuint textura = 0;   // textura de profundidad (el "mapa")
    int tam = 4096;       // resolución en píxeles (lado)
};

// Crea el framebuffer y la textura de profundidad de tam x tam.
MapaSombras crearMapaSombras(int tam);

// uLuz = P_luz · V_luz para un sol con dirección 'dir' (hacia donde viaja la luz), que cubre una
// esfera de radio 'radio' alrededor de 'centro' (todo el edificio).
glm::mat4 matrizLuzSol(const glm::vec3& dir, const glm::vec3& centro, float radio);
