// Grafo de escena cargado desde un modelo (.glb) con Assimp.
// Cada nodo tiene su M_local (sistema del padre <- sistema del nodo) y se cumple
//   M_mundo(nodo) = M_mundo(padre) · M_local(nodo)
// que se calcula con un recorrido recursivo desde la raíz.
#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "escena/aabb.h"
#include "interfaz/gizmo.h"
#include "render/luces.h"

// Malla: triángulos sueltos (sin índices) en coordenadas LOCALES del nodo que la dibuja.
struct Malla {
    std::string nombre;
    std::vector<glm::vec3> posiciones;  // 3 por triángulo (las usa el picking)
    GLuint vao = 0, vbo = 0;            // x,y,z, r,g,b, nx,ny,nz, u,v (como los cubos) + tx,ty,tz,w
    std::vector<glm::vec4> tangentes;   // 1 por triángulo, LOCAL (para verlas en el inspector)
    int nVertices = 0;
    Material material;                  // convertido del material glTF (ver grafo.cpp)
    std::string nombreMaterial;
    bool transparente = false;          // vidrio, reja: se dibujan al final con blending
    GLuint textura = 0;                 // color base embebido en el .glb (0 = sin textura)
    GLuint mapaNormales = 0;            // normal map embebido (0 = superficie lisa)
    AABB cajaLocal;
};

struct Nodo {
    std::string nombre;
    int padre = -1;
    std::vector<int> hijos;
    std::vector<int> mallas;     // índices en GrafoEscena::mallas
    glm::mat4 Marchivo{1.0f};    // M_local como viene en el .glb
    float giroBisagra = 0.0f;   // radianes de la hoja abierta hacia la cerrada
    Transformacion edicion;      // lo que cambia el gizmo (inicia en identidad)
    glm::vec3 pivote{0.0f};      // centro de su geometría, en su sistema: rota/escala en su lugar
    glm::mat4 Mlocal{1.0f};      // = Marchivo · R_bisagra · M_edicion
    glm::mat4 Mmundo{1.0f};      // = Mmundo(padre) · Mlocal
};

// Una malla dibujada por un nodo, ya en MUNDO (para el picking y la BVH).
struct Instancia {
    int nodo = -1, malla = -1;
    AABB cajaMundo;
    std::vector<glm::vec3> triMundo;  // 3 vértices por triángulo, en mundo
};

struct GrafoEscena {
    std::vector<Nodo> nodos;  // nodos[0] = raíz
    std::vector<Malla> mallas;
    std::vector<Instancia> instancias;
    std::vector<GLuint> texturas;  // una por material del archivo (0 = ese material no tiene)
    std::vector<GLuint> mapasNormales;  // ídem, el mapa de normales de cada material
    int totalTriangulos = 0;
};

// Lee el archivo con Assimp y arma nodos, mallas (VAO/VBO) y materiales.
bool cargarModelo(const std::string& ruta, GrafoEscena& g);

// M_edicion = T(posición + pivote) · R · S · T(−pivote): con edición nula da la identidad.
glm::mat4 matrizEdicion(const Nodo& n);

// Recorrido recursivo: Mlocal = Marchivo · R_bisagra · M_edicion y Mmundo = Mpadre · Mlocal.
void actualizarTransformaciones(GrafoEscena& g, int nodo, const glm::mat4& Mpadre);

// Recalcula los triángulos y la AABB en mundo de cada instancia (después de mover nodos).
void actualizarInstancias(GrafoEscena& g);
void actualizarInstancia(const GrafoEscena& g, Instancia& ins);

// "Edificio > Piso3 > Muros > ..." desde la raíz hasta el nodo.
std::string rutaNodo(const GrafoEscena& g, int nodo);

void liberarModelo(GrafoEscena& g);
