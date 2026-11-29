// Modo captura (para revisar el realismo sin manejar la ventana a mano):
//   gemelo.exe --captura vistas.json carpeta
// Por cada vista del archivo pone la cámara libre en 'ojo' mirando a 'mira', dibuja la escena y
// guarda carpeta/<nombre>.png con lo que quedó en el framebuffer (sin los paneles). Luego se cierra.
// Coordenadas en MUNDO (las del .glb: Y arriba, metros).
#pragma once
#include <string>
#include <vector>
#include <glm/glm.hpp>

struct VistaCaptura {
    std::string nombre;
    glm::vec3 ojo;    // posición de la cámara (mundo)
    glm::vec3 mira;   // punto al que mira (mundo)
    float fovY;       // apertura vertical en grados
    int visema = -1;  // opcional: visema fijo en el avatar de prueba (para fotografiar la boca)
    int normales = -1;  // opcional: 1/0 = con/sin mapa de normales (para comparar); -1 = no cambia
};

// Lee [{"nombre", "ojo": [x,y,z], "mira": [x,y,z], "fov_v": grados}, ...]
std::vector<VistaCaptura> leerVistasCaptura(const std::string& ruta);

// Lee el framebuffer actual (ancho x alto) y lo guarda como PNG. Las filas de OpenGL empiezan
// abajo y las del PNG arriba: se invierten.
bool guardarCapturaPNG(const std::string& ruta, int ancho, int alto);
