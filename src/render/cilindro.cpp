#include "cilindro.h"

#include <cmath>
#include <vector>

// Agrega un vértice: posición, color blanco (no se usa: el color lo da el material), normal, uv = 0.
static void vertice(std::vector<float>& v, float x, float y, float z, float nx, float ny, float nz)
{
    v.insert(v.end(), { x, y, z, 1, 1, 1, nx, ny, nz, 0, 0 });
}

GLuint crearCilindro(int lados, GLsizei& nVertices)
{
    std::vector<float> v;
    const float dos_pi = 6.2831853f;
    for (int i = 0; i < lados; i++) {
        float a0 = dos_pi * i / lados, a1 = dos_pi * (i + 1) / lados;
        float x0 = std::cos(a0), z0 = -std::sin(a0), x1 = std::cos(a1), z1 = -std::sin(a1);
        // Costado: un rectángulo (2 triángulos) por lado. Normal = dirección radial (x, 0, z),
        // por vértice: así la luz varía suave alrededor y se ve redondo.
        // El ángulo crece de +X hacia −Z: visto desde afuera, orden antihorario (cara de frente).
        vertice(v, x0, 0, z0, x0, 0, z0);  vertice(v, x1, 0, z1, x1, 0, z1);  vertice(v, x1, 1, z1, x1, 0, z1);
        vertice(v, x1, 1, z1, x1, 0, z1);  vertice(v, x0, 1, z0, x0, 0, z0);  vertice(v, x0, 0, z0, x0, 0, z0);
        // Tapa de arriba (y = 1): abanico desde el centro, normal +Y.
        vertice(v, 0, 1, 0, 0, 1, 0);      vertice(v, x0, 1, z0, 0, 1, 0);   vertice(v, x1, 1, z1, 0, 1, 0);
    }
    nVertices = (GLsizei)(v.size() / 11);

    GLuint vao = 0, vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    const GLsizei paso = 11 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso, (void*)0);                    // aPos
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, paso, (void*)(3 * sizeof(float)));  // aColor
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, paso, (void*)(6 * sizeof(float)));  // aNormal
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, paso, (void*)(9 * sizeof(float)));  // aUV
    glEnableVertexAttribArray(3);
    glBindVertexArray(0);
    return vao;
}
