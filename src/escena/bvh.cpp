#include "bvh.h"

#include <algorithm>

static const int MAX_EN_HOJA = 2;

// Arma el nodo que envuelve items[inicio .. fin) y, si son muchos, lo parte en dos.
static int construir(BVH& bvh, const GrafoEscena& g, int inicio, int fin)
{
    int id = (int)bvh.nodos.size();
    bvh.nodos.push_back(NodoBVH());
    AABB caja, centros;
    for (int i = inicio; i < fin; i++) {
        const AABB& c = g.instancias[bvh.items[i]].cajaMundo;
        caja.agregar(c);
        centros.agregar(c.centro());
    }
    bvh.nodos[id].caja = caja;
    if (fin - inicio <= MAX_EN_HOJA) {  // hoja
        bvh.nodos[id].inicio = inicio;
        bvh.nodos[id].cuenta = fin - inicio;
        return id;
    }
    // Partir por el eje donde más se separan los centros, en la mediana (mitad y mitad).
    glm::vec3 ext = centros.max - centros.min;
    int eje = (ext.x >= ext.y && ext.x >= ext.z) ? 0 : (ext.y >= ext.z ? 1 : 2);
    int medio = (inicio + fin) / 2;
    std::nth_element(bvh.items.begin() + inicio, bvh.items.begin() + medio, bvh.items.begin() + fin,
                     [&](int a, int b) {
                         return g.instancias[a].cajaMundo.centro()[eje] < g.instancias[b].cajaMundo.centro()[eje];
                     });
    int izq = construir(bvh, g, inicio, medio);
    int der = construir(bvh, g, medio, fin);
    bvh.nodos[id].izq = izq;  // (se asigna después: push_back pudo mover el vector)
    bvh.nodos[id].der = der;
    return id;
}

void construirBVH(BVH& bvh, const GrafoEscena& g)
{
    bvh.nodos.clear();
    bvh.items.clear();
    for (int i = 0; i < (int)g.instancias.size(); i++)
        if (g.instancias[i].cajaMundo.valida()) bvh.items.push_back(i);
    if (!bvh.items.empty()) construir(bvh, g, 0, (int)bvh.items.size());
}

void reajustarBVH(BVH& bvh, const GrafoEscena& g)
{
    // Los hijos están después del padre en el vector, así sus cajas ya están al día.
    for (auto it = bvh.nodos.rbegin(); it != bvh.nodos.rend(); ++it) {
        NodoBVH& n = *it;
        n.caja = AABB();
        if (n.izq < 0) {
            for (int i = n.inicio; i < n.inicio + n.cuenta; i++)
                n.caja.agregar(g.instancias[bvh.items[i]].cajaMundo);
        } else {
            n.caja.agregar(bvh.nodos[n.izq].caja);
            n.caja.agregar(bvh.nodos[n.der].caja);
        }
    }
}

// Prueba los triángulos de una instancia y actualiza el mejor impacto.
static void probarInstancia(const GrafoEscena& g, int ins, const Rayo& r, ResultadoPicking& res)
{
    const std::vector<glm::vec3>& t = g.instancias[ins].triMundo;
    for (int k = 0; k + 2 < (int)t.size(); k += 3) {
        res.triangulosProbados++;
        float dist;
        if (intersecarTriangulo(r, t[k], t[k + 1], t[k + 2], dist) && (!res.hay || dist < res.t)) {
            res.hay = true;
            res.instancia = ins;
            res.triangulo = k / 3;
            res.t = dist;
            res.punto = r.origen + dist * r.dir;
        }
    }
}

ResultadoPicking pickingBVH(const BVH& bvh, const GrafoEscena& g, const Rayo& r)
{
    ResultadoPicking res;
    if (bvh.nodos.empty()) return res;
    std::vector<int> pila = { 0 };
    while (!pila.empty()) {
        const NodoBVH& n = bvh.nodos[pila.back()];
        pila.pop_back();
        res.cajasProbadas++;
        float tEntrada;
        // Si no toca la caja, o la toca más lejos que el mejor impacto ya hallado: descartar.
        if (!rayoCaja(r, n.caja, res.hay ? res.t : 1e30f, tEntrada)) continue;
        if (n.izq < 0) {
            for (int i = n.inicio; i < n.inicio + n.cuenta; i++) probarInstancia(g, bvh.items[i], r, res);
        } else {
            pila.push_back(n.izq);
            pila.push_back(n.der);
        }
    }
    return res;
}

ResultadoPicking pickingFuerzaBruta(const GrafoEscena& g, const Rayo& r)
{
    ResultadoPicking res;
    for (int i = 0; i < (int)g.instancias.size(); i++) probarInstancia(g, i, r, res);
    return res;
}
