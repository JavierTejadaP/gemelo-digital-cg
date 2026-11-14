// Inspector de vértices: sigue UN vértice de un cubo por todas las etapas del pipeline,
// calculado en la CPU con las MISMAS matrices M, V, P que se envían al shader.
#pragma once
#include <glm/glm.hpp>

#include "render/camara.h"
#include "render/picking.h"
#include "interfaz/gizmo.h"

// Un vértice en cada etapa del pipeline.
struct EtapasVertice {
    glm::vec4 local;    // p_local  (w = 1: es un punto)
    glm::vec4 mundo;    // p_mundo  = M · p_local
    glm::vec4 vista;    // p_vista  = V · p_mundo
    glm::vec4 recorte;  // p_clip   = P · p_vista
    glm::vec3 ndc;      // p_ndc    = p_clip.xyz / w_clip   (dentro del cubo [-1, 1]^3 si es visible)
    glm::vec3 ventana;  // viewport: x, y en píxeles (origen abajo-izquierda), z = profundidad [0, 1]
    bool dentro;        // true si -w <= x, y, z <= w (no lo recorta el volumen de visión)
};

// Esquina i (0..7) del cubo de lado 1 en coordenadas LOCALES.
// Bit 0 de i -> x, bit 1 -> y, bit 2 -> z (0 = -0.5, 1 = +0.5).
glm::vec3 verticeCubo(int i);

// Calcula todas las etapas. ancho y alto = tamaño del viewport en píxeles (glViewport(0,0,ancho,alto)).
EtapasVertice calcularEtapas(const glm::vec3& pLocal, const glm::mat4& M, const glm::mat4& V,
                             const glm::mat4& P, int ancho, int alto);

// Qué eligió el usuario en el panel.
struct EstadoInspector {
    int cubo = 2;
    int vertice = 7;  // (+0.5, +0.5, +0.5)

    // Último clic izquierdo (picking). El rayo queda fijo en mundo para verlo desde otra cámara.
    bool hayRayo = false;
    Rayo rayo;
    PasosRayo pasos;
    Impacto impacto;

    int seleccionado = -1;  // cubo elegido con el picking (-1 = ninguno); a él se le pone el gizmo
};

// Dibuja el panel con ImGui (entre ImGui::NewFrame y ImGui::Render).
// modelos[i] = M (local -> mundo) del cubo i en este cuadro; V y P = las que se usaron al dibujar.
// modo = modo del gizmo (el panel puede cambiarlo); trSel = transformación del cubo
// seleccionado o nullptr si no hay uno editable.
// Devuelve true si el usuario cambió la cámara o la proyección (para actualizar el título).
bool dibujarInspector(EstadoInspector& estado, Camara& camara, ModoGizmo& modo,
                      const Transformacion* trSel, const char* const nombresCubos[],
                      const glm::mat4 modelos[], int nCubos, const OjoCentroUp& ocu,
                      const glm::mat4& V, const glm::mat4& P, int ancho, int alto);
