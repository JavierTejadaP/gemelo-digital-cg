// Texturas 2D: carga con stb_image, subida a la GPU con mipmaps y opciones de wrap/filtrado.
#pragma once
#include <glad/glad.h>
#include <string>

// Opciones elegidas en el panel (se aplican a todas las texturas).
struct OpcionesTextura {
    bool usar = true;      // false: Kd sale solo del material
    bool normales = true;  // normal mapping (relieve de ladrillo, mayólica, madera...); false: superficie lisa
    bool repetir = true;   // true: GL_REPEAT; false: GL_CLAMP_TO_EDGE
    bool lineal = true;    // true: GL_LINEAR; false: GL_NEAREST
    bool mipmaps = true;   // al alejarse, usar las versiones reducidas de la imagen
    float anisotropia = 16.0f;  // muestras extra en superficies muy inclinadas (pisos, pasillos); 1 = apagada
    float tamBaldosa = 0.30f;  // m por baldosa en el mapeo planar del granito (PROVISIONAL: medir)
};

// Carga una imagen y la sube como textura con su cadena de mipmaps.
// Si falla, devuelve una textura blanca de 1x1 (así Kd · 1 = Kd y la escena sigue funcionando).
GLuint cargarTextura(const std::string& ruta);

// Igual, pero desde una imagen comprimida (PNG/JPG) que ya está en memoria (p. ej. embebida en un .glb).
GLuint cargarTexturaMemoria(const unsigned char* datos, int bytes, const std::string& nombre);

// Aplica wrap y filtrado a la textura (glTexParameteri). Se llama cuando cambian las opciones.
void aplicarOpciones(GLuint textura, const OpcionesTextura& op);
