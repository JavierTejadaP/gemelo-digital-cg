#include "render/sombras.h"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "render/camara.h"  // miLookAt: la misma V del curso (filas r, u, −f)

MapaSombras crearMapaSombras(int tam)
{
    MapaSombras m;
    m.tam = tam;
    glGenTextures(1, &m.textura);
    glBindTexture(GL_TEXTURE_2D, m.textura);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, tam, tam, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    // Fuera del mapa: profundidad 1 (lo más lejos posible) = nunca en sombra.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borde[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borde);

    glGenFramebuffers(1, &m.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m.textura, 0);
    glDrawBuffer(GL_NONE);  // sin color: solo profundidad
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return m;
}

glm::mat4 matrizLuzSol(const glm::vec3& dir, const glm::vec3& centro, float radio)
{
    glm::vec3 d = glm::normalize(dir);
    glm::vec3 ojo = centro - d * (2.0f * radio);            // el "sol" detrás del edificio
    glm::vec3 up = std::fabs(d.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    glm::mat4 V = miLookAt(ojo, centro, up);                 // mundo -> vista del sol
    glm::mat4 P = glm::ortho(-radio, radio, -radio, radio, 0.1f, 4.0f * radio);  // vista -> recorte
    return P * V;
}
