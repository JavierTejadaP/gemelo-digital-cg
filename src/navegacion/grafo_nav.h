// Grafo de navegación del piso, armado desde assets/edificio/edificio_borrador.json,
// y búsqueda de la ruta a la salida más cercana con A* o Dijkstra (implementados a mano).
//
// Todas las posiciones están en el sistema del PISO (el nodo Piso3 del grafo de escena):
// y = 0 es el suelo del piso. Para dibujar: p_mundo = M_piso · p_piso, M_piso = T(0, elevacion, 0).
#pragma once
#include <string>
#include <vector>
#include <glm/glm.hpp>

// Huella de cada mueble en el piso (planta XZ), en el sistema LOCAL del mueble: quien lo usa
// mira hacia -Z local. 'CENTRO_Z' = cuánto queda el centro de la huella detrás de 'pos' del JSON
// (pos = poste del tablero en la carpeta, centro del tablero en el escritorio). Medidas de
// generar_edificio.py; el ancho de la carpeta es el del asiento con sus patas (0.46 m), no el del
// tablero (0.55 m), para que entre columnas quede un pasillo de 0.55 m por donde pasa un agente.
const float CARPETA_ANCHO = 0.45f, CARPETA_FONDO = 1.05f, CARPETA_CENTRO_Z = 0.275f;
const float CARPETA_ASIENTO_Z = 0.47f;  // centro del asiento, detrás de pos
const float ESCRITORIO_ANCHO = 1.00f, ESCRITORIO_FONDO = 1.18f, ESCRITORIO_CENTRO_Z = 0.29f;  // con su silla
const float MARGEN_LIBRE = 0.25f;       // = radio de un agente: holgura que pide un punto libre
const float HOLGURA = 0.02f;            // 2 cm extra al ubicar puestos (si no, el redondeo los deja "tocando")
const float MARGEN_FILA = 0.35f;        // nodos de pasillo: a esto delante de la 1.ª fila / detrás de la última

enum class TipoNodoNav {
    Ambiente,  // centro del rectángulo de un ambiente, o punto libre en un pasillo entre carpetas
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
    bool tieneHoja = false; // puerta que gira, entre los nodos que representan una abertura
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
    std::vector<int> nodos;  // nodos en su interior o en su borde (unidos entre sí si se ven)
    bool amueblado = false;  // tiene huellas: ya no es un rectángulo vacío (convexo libre)
};

// Huella de un mueble: rectángulo orientado en el plano XZ del piso. Sale de M = T(pos)·R_y(rumbo):
// u = R·(1, 0) es el eje X local (ancho) y v = R·(0, 1) el eje Z local (fondo), ya en el piso.
struct Huella {
    std::string nombre;
    glm::vec2 centro;               // (x, z) en el sistema del piso
    glm::vec2 u, v;                 // ejes del mueble en el piso (unitarios)
    float medioAncho, medioFondo;   // m
    bool esCarpeta;
};

// Lugar donde puede aparecer un agente en un aula amoblada: al costado del asiento, en el pasillo.
struct PuestoNav {
    glm::vec2 pos;  // (x, z) en el sistema del piso
    int ambiente;
};

struct GrafoNav {
    std::vector<NodoNav> nodos;
    std::vector<std::vector<AristaNav>> vecinos;  // lista de adyacencia: vecinos[n] = aristas de n
    std::vector<AmbienteNav> ambientes;
    std::vector<SegmentoMuro> muros;  // para que los agentes no atraviesen paredes (y bordes de tarimas)
    std::vector<glm::vec4> huecosPiso;  // rectángulos (x0, z0, x1, z1) sin losa, en el piso
    std::vector<Huella> huellas;      // muebles: tampoco se atraviesan
    std::vector<std::vector<glm::vec2>> tarimas;  // polígono (x, z) de cada tarima: nadie empieza encima
    std::vector<PuestoNav> puestos;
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

// ¿El segmento pq (plano XZ del piso) cruza un muro, el borde de una tarima o una huella?
// El control manual se limita a la planta y respeta las puertas cerradas.
bool pasoManualLibre(const GrafoNav& g, glm::vec2 p, glm::vec2 q);
bool cruzaObstaculo(const GrafoNav& g, glm::vec2 p, glm::vec2 q, float margenMueble = 0.0f);

// Desplazamiento mínimo para que p quede a 'margen' o más de la huella h (0 si ya lo está).
glm::vec2 salirDeHuella(const Huella& h, glm::vec2 p, float margen);

// Puerta, paso o escalera más cercana a p (sistema del piso), a menos de radioMax; o -1.
int nodoBloqueableCercano(const GrafoNav& g, const glm::vec3& p, float radioMax);

// Ruta desde 'origen' (punto dentro del ambiente 'ambiente') hasta la salida más cercana.
// aEstrella = true: A* con h = distancia en línea recta a la salida más cercana.
// aEstrella = false: Dijkstra (es A* con h = 0).
ResultadoRuta buscarRuta(const GrafoNav& g, const glm::vec3& origen, int ambiente, bool aEstrella, int evitar = -1);

// Ruta desde 'origen' (dentro de 'ambiente') hasta el nodo 'destino' (el mismo A*/Dijkstra,
// con h = distancia en línea recta a ese nodo). La usan las órdenes "ve a X" y "compara rutas".
ResultadoRuta buscarRutaANodo(const GrafoNav& g, const glm::vec3& origen, int ambiente, int destino, bool aEstrella, int evitar = -1);

// Nodo al que se va cuando la orden es "ve al ambiente X": su centro, si está unido al grafo;
// si no (aula amoblada: el centro cae entre carpetas), su primer nodo de pasillo. -1 si no hay.
int nodoRepresentativo(const GrafoNav& g, int ambiente);

// piso -> mundo y mundo -> piso: M_piso = T(0, elevacion, 0), M_piso^-1 = T(0, -elevacion, 0).
glm::vec3 pisoAMundo(const GrafoNav& g, const glm::vec3& p);
glm::vec3 mundoAPiso(const GrafoNav& g, const glm::vec3& p);
