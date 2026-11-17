// Grafo de navegación del piso, armado desde assets/edificio/edificio_borrador.json,
// y búsqueda de la ruta a la salida más cercana con A* o Dijkstra (implementados a mano).
//
// Todas las posiciones están en el sistema del PISO (el nodo Piso3 del grafo de escena):
// y = 0 es el suelo del piso. Para dibujar: p_mundo = M_piso · p_piso, M_piso = T(0, elevacion, 0).
#pragma once
#include <string>
#include <vector>
#include <glm/glm.hpp>

enum class TipoNodoNav {
    Ambiente,  // centro del rectángulo de un ambiente
    Puerta,    // centro de una puerta, vano o reja que llega al suelo
    Paso,      // borde compartido por dos ambientes sin muro (p. ej. vestíbulo-pasillo)
    Escalera,  // donde empieza a bajar una escalera de salida
    Salida     // donde termina de bajar esa escalera (objetivo de la búsqueda)
};

struct NodoNav {
    std::string nombre;
    glm::vec3 pos;           // en el sistema del piso
    TipoNodoNav tipo;
    bool bloqueado = false;  // solo puertas, pasos y escaleras (tecla B)
    float ancho = 0.0f;      // solo puertas: ancho del vano en metros (cuántos pasan a la vez)
    glm::vec2 normal{ 0.0f };// solo puertas: perpendicular unitaria a su muro, en el plano XZ
};

// Tramo SÓLIDO de un muro o baranda en el plano XZ del piso (sin las puertas/vanos/rejas
// que llegan al suelo). Los agentes no pueden cruzarlo.
struct SegmentoMuro {
    glm::vec2 a, b;  // (x, z) de los extremos, en el sistema del piso
};

struct AristaNav {
    int destino;
    float peso;  // distancia euclidiana entre los dos nodos, en metros
};

struct AmbienteNav {
    std::string nombre;
    float x0, z0, x1, z1;    // rectángulo en el plano XZ del piso
    std::vector<int> nodos;  // nodos en su interior o en su borde (todos unidos entre sí)
};

struct GrafoNav {
    std::vector<NodoNav> nodos;
    std::vector<std::vector<AristaNav>> vecinos;  // lista de adyacencia: vecinos[n] = aristas de n
    std::vector<AmbienteNav> ambientes;
    std::vector<SegmentoMuro> muros;  // para que los agentes no atraviesen paredes
    float elevacion = 0.0f;
    int nAristas = 0;
};

struct ResultadoRuta {
    bool hay = false;
    std::vector<int> nodos;  // del primero después del origen hasta la salida
    float longitud = 0.0f;   // metros, contando desde el punto de origen
    int expandidos = 0;      // nodos sacados de la lista abierta y procesados
};

bool cargarGrafoNav(const std::string& rutaJson, GrafoNav& g);

// Índice del ambiente que contiene (x, z) del piso, o -1.
int ambienteEn(const GrafoNav& g, float x, float z);

// Puerta, paso o escalera más cercana a p (sistema del piso), a menos de radioMax; o -1.
int nodoBloqueableCercano(const GrafoNav& g, const glm::vec3& p, float radioMax);

// Ruta desde 'origen' (punto dentro del ambiente 'ambiente') hasta la salida más cercana.
// aEstrella = true: A* con h = distancia en línea recta a la salida más cercana.
// aEstrella = false: Dijkstra (es A* con h = 0).
ResultadoRuta buscarRuta(const GrafoNav& g, const glm::vec3& origen, int ambiente, bool aEstrella);

// piso -> mundo y mundo -> piso: M_piso = T(0, elevacion, 0), M_piso^-1 = T(0, -elevacion, 0).
glm::vec3 pisoAMundo(const GrafoNav& g, const glm::vec3& p);
glm::vec3 mundoAPiso(const GrafoNav& g, const glm::vec3& p);
