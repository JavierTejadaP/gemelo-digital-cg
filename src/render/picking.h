// Picking con ray casting: del clic en la ventana a un rayo en MUNDO, y del rayo al
// triángulo más cercano que toca (Möller–Trumbore).
#pragma once
#include <glm/glm.hpp>

// Rayo en coordenadas de MUNDO: p(t) = origen + t · dir, con dir unitario y t >= 0.
struct Rayo {
    glm::vec3 origen;  // punto del rayo en el plano cercano (near)
    glm::vec3 dir;     // dirección unitaria hacia el plano lejano (far)
    glm::vec3 lejos;   // punto del rayo en el plano lejano (para dibujarlo)
};

// Pasos intermedios de la reconstrucción (para mostrarlos en el panel).
struct PasosRayo {
    glm::vec2 ventana;               // clic en píxeles del framebuffer (origen arriba-izquierda)
    glm::vec2 ndc;                   // x, y en NDC (y invertida)
    glm::vec4 recorteCerca, recorteLejos;  // (x, y, -1, 1) y (x, y, +1, 1)
    glm::vec4 vistaCerca, vistaLejos;      // P^-1 · recorte, ya divididos entre w
    glm::vec3 mundoCerca, mundoLejos;      // V^-1 · vista
};

// Ventana -> NDC -> recorte -> vista (P^-1) -> mundo (V^-1).
// xMouse, yMouse en píxeles del framebuffer con origen ARRIBA-izquierda (como da GLFW).
Rayo rayoDesdeVentana(float xMouse, float yMouse, int ancho, int alto,
                      const glm::mat4& V, const glm::mat4& P, PasosRayo* pasos = nullptr);

// Möller–Trumbore: ¿el rayo toca el triángulo (v0, v1, v2)? Si sí, t = distancia a lo largo
// del rayo (dir unitario => t está en unidades de mundo). Triángulos de ambas caras.
bool intersecarTriangulo(const Rayo& rayo, const glm::vec3& v0, const glm::vec3& v1,
                         const glm::vec3& v2, float& t);

struct Impacto {
    bool hay = false;
    int objeto = -1;     // índice del cubo
    int triangulo = -1;  // 0..11 dentro del cubo (cara = triangulo / 2)
    glm::vec3 punto{0.0f};  // en mundo
    float distancia = 0.0f; // t: desde el origen del rayo (plano cercano)
};

// Prueba el rayo contra todos los triángulos de todos los objetos y se queda con el más cercano.
// verticesLocales: x, y, z, r, g, b por vértice (como el VBO); nTriangulos por objeto.
// modelos[i] = M (local -> mundo) del objeto i.
Impacto lanzarRayo(const Rayo& rayo, const glm::mat4 modelos[], int nObjetos,
                   const float* verticesLocales, int nTriangulos);
