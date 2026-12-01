// Aceleración del picking: jerarquía de volúmenes envolventes (BVH) sobre las AABB de las
// instancias (cada malla de cada nodo). Un nodo de la BVH envuelve a sus dos hijos; las hojas
// guardan pocas instancias. Si el rayo no toca la caja de un nodo, se descarta todo lo de adentro.
#pragma once
#include <vector>

#include "escena/grafo.h"

struct NodoBVH {
    AABB caja;
    int izq = -1, der = -1;    // hijos (-1 en las hojas)
    int inicio = 0, cuenta = 0; // hoja: instancias items[inicio .. inicio+cuenta)
};

struct BVH {
    std::vector<NodoBVH> nodos;  // nodos[0] = raíz
    std::vector<int> items;      // índices de GrafoEscena::instancias, ordenados por hoja
};

struct ResultadoPicking {
    bool hay = false;
    int instancia = -1, triangulo = -1;
    float t = 0.0f;
    glm::vec3 punto{0.0f};
    int triangulosProbados = 0;  // cuántas veces se llamó a Möller–Trumbore
    int cajasProbadas = 0;       // cuántas AABB se probaron (solo con BVH)
};

// Construye la BVH partiendo por la mediana en el eje más largo (se rehace si algo se mueve).
void construirBVH(BVH& bvh, const GrafoEscena& g);

// Ajusta las cajas a las instancias movidas y conserva la jerarquía.
void reajustarBVH(BVH& bvh, const GrafoEscena& g);

// Picking recorriendo la BVH: solo prueba triángulos de las hojas cuya caja toca el rayo.
ResultadoPicking pickingBVH(const BVH& bvh, const GrafoEscena& g, const Rayo& r);

// Picking sin aceleración: prueba TODOS los triángulos (para comparar).
ResultadoPicking pickingFuerzaBruta(const GrafoEscena& g, const Rayo& r);
