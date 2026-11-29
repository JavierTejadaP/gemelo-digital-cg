#include "textura.h"

#include <algorithm>
#include <iostream>

#define STB_IMAGE_IMPLEMENTATION  // el código de stb_image se compila SOLO en este archivo
#include <stb_image.h>

GLuint cargarTextura(const std::string& ruta)
{
    // La imagen se guarda de ARRIBA hacia abajo, pero en OpenGL la fila v = 0 es la de ABAJO:
    // se voltea al cargar para que (0,0) sea la esquina inferior izquierda de la imagen.
    stbi_set_flip_vertically_on_load(true);
    int ancho = 0, alto = 0, canales = 0;
    unsigned char* pixeles = stbi_load(ruta.c_str(), &ancho, &alto, &canales, 4);  // forzar RGBA

    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    if (pixeles) {
        // Sube el nivel 0 (la imagen completa) a la GPU.
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ancho, alto, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixeles);
        // Mipmaps: niveles 1, 2, 3... cada uno de la mitad de lado (256, 128, 64, ..., 1),
        // promediando grupos de 2x2 píxeles del nivel anterior.
        glGenerateMipmap(GL_TEXTURE_2D);
        std::cout << "Textura " << ruta << ": " << ancho << "x" << alto << " px\n";
        stbi_image_free(pixeles);
    } else {
        std::cerr << "No se pudo cargar la textura " << ruta << ": " << stbi_failure_reason() << "\n";
        const unsigned char blanco[4] = { 255, 255, 255, 255 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, blanco);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    aplicarOpciones(id, OpcionesTextura());
    return id;
}

GLuint cargarTexturaMemoria(const unsigned char* datos, int bytes, const std::string& nombre)
{
    stbi_set_flip_vertically_on_load(true);  // igual que cargarTextura: (0,0) abajo a la izquierda
    int ancho = 0, alto = 0, canales = 0;
    unsigned char* pixeles = stbi_load_from_memory(datos, bytes, &ancho, &alto, &canales, 4);
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    if (pixeles) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ancho, alto, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixeles);
        glGenerateMipmap(GL_TEXTURE_2D);
        std::cout << "Textura embebida de " << nombre << ": " << ancho << "x" << alto << " px\n";
        stbi_image_free(pixeles);
    } else {
        std::cerr << "No se pudo leer la textura embebida de " << nombre << "\n";
        const unsigned char blanco[4] = { 255, 255, 255, 255 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, blanco);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    aplicarOpciones(id, OpcionesTextura());
    return id;
}

void aplicarOpciones(GLuint textura, const OpcionesTextura& op)
{
    glBindTexture(GL_TEXTURE_2D, textura);

    // Wrap: qué pasa con u, v fuera de [0, 1].
    GLint wrap = op.repetir ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);  // S = eje u
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);  // T = eje v

    // Magnificación (un texel ocupa varios píxeles): el más cercano o mezcla de los 4 vecinos.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, op.lineal ? GL_LINEAR : GL_NEAREST);

    // Minificación (muchos texels caen en un píxel): con mipmaps se lee del nivel adecuado.
    GLint min;
    if (op.mipmaps) min = op.lineal ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST;
    else            min = op.lineal ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min);

    // Filtrado anisotrópico (OpenGL 4.6): un píxel de un piso visto de costado cubre una zona
    // ALARGADA de la textura; el mipmap la toma como un cuadrado grande y se ve borrosa. Con
    // anisotropía la GPU toma varias muestras a lo largo de esa zona: el piso se ve nítido a lo lejos.
    GLfloat maximo = 1.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maximo);
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY, std::min(op.anisotropia, maximo));
}
