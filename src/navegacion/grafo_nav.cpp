#include "grafo_nav.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <queue>

#include <nlohmann/json.hpp>
using json = nlohmann::json;

glm::vec3 pisoAMundo(const GrafoNav& g, const glm::vec3& p) { return p + glm::vec3(0.0f, g.elevacion, 0.0f); }
glm::vec3 mundoAPiso(const GrafoNav& g, const glm::vec3& p) { return p - glm::vec3(0.0f, g.elevacion, 0.0f); }

static bool dentro(const AmbienteNav& a, float x, float z, float tolerancia)
{
    return x >= a.x0 - tolerancia && x <= a.x1 + tolerancia && z >= a.z0 - tolerancia && z <= a.z1 + tolerancia;
}

int ambienteEn(const GrafoNav& g, float x, float z)
{
    for (int i = 0; i < (int)g.ambientes.size(); i++)
        if (dentro(g.ambientes[i], x, z, 0.0f)) return i;
    return -1;
}

static int agregarNodo(GrafoNav& g, const std::string& nombre, const glm::vec3& pos, TipoNodoNav tipo)
{
    NodoNav n;
    n.nombre = nombre;
    n.pos = pos;
    n.tipo = tipo;
    g.nodos.push_back(n);
    g.vecinos.emplace_back();
    return (int)g.nodos.size() - 1;
}

// Arista en los dos sentidos (se camina igual de ida y de vuelta), peso = distancia euclidiana.
static void unir(GrafoNav& g, int a, int b)
{
    if (a == b) return;
    for (const AristaNav& e : g.vecinos[a])
        if (e.destino == b) return;  // ya estaban unidos
    float peso = glm::length(g.nodos[a].pos - g.nodos[b].pos);
    g.vecinos[a].push_back({ b, peso });
    g.vecinos[b].push_back({ a, peso });
    g.nAristas++;
}

static void meterEnAmbiente(GrafoNav& g, int ambiente, int nodo)
{
    if (ambiente < 0) return;
    std::vector<int>& v = g.ambientes[ambiente].nodos;
    if (std::find(v.begin(), v.end(), nodo) == v.end()) v.push_back(nodo);
}

// ¿Hay algún muro que pase por (x, z)? Todos los muros del borrador son paralelos a X o a Z.
static bool hayMuroEn(const json& muros, float x, float z)
{
    const float tolerancia = 0.1f;
    for (const json& m : muros) {
        float ax = m["desde"][0], az = m["desde"][1], bx = m["hasta"][0], bz = m["hasta"][1];
        if (std::fabs(ax - bx) < 1e-3f) {         // muro a lo largo de Z (x constante)
            if (std::fabs(x - ax) < tolerancia && z >= std::min(az, bz) && z <= std::max(az, bz)) return true;
        } else if (std::fabs(az - bz) < 1e-3f) {  // muro a lo largo de X (z constante)
            if (std::fabs(z - az) < tolerancia && x >= std::min(ax, bx) && x <= std::max(ax, bx)) return true;
        }
    }
    return false;
}

bool cargarGrafoNav(const std::string& ruta, GrafoNav& g)
{
    std::ifstream archivo(ruta);
    if (!archivo) {
        std::cerr << "No se pudo abrir " << ruta << "\n";
        return false;
    }
    json d = json::parse(archivo, nullptr, false);  // false: sin excepciones
    if (d.is_discarded()) {
        std::cerr << "JSON mal formado: " << ruta << "\n";
        return false;
    }
    g = GrafoNav();
    g.elevacion = d["piso"]["elevacion"].get<float>();
    const json& muros = d["muros"];

    // 1) Un nodo en el centro de cada ambiente (rectángulo).
    for (const json& a : d["ambientes"]) {
        AmbienteNav amb;
        amb.nombre = a["nombre"].get<std::string>();
        float x0 = a["rect"][0], z0 = a["rect"][1], x1 = a["rect"][2], z1 = a["rect"][3];
        amb.x0 = std::min(x0, x1); amb.x1 = std::max(x0, x1);
        amb.z0 = std::min(z0, z1); amb.z1 = std::max(z0, z1);
        g.ambientes.push_back(amb);
        int id = agregarNodo(g, amb.nombre, { (amb.x0 + amb.x1) / 2, 0.0f, (amb.z0 + amb.z1) / 2 },
                             TipoNodoNav::Ambiente);
        g.ambientes.back().nodos.push_back(id);
    }

    // 2) Un nodo en el centro de cada puerta, vano o reja que llega al suelo (y0 = 0).
    //    Las ventanas y las rejas altas no se pueden cruzar caminando.
    for (const json& m : muros) {
        glm::vec2 a(m["desde"][0].get<float>(), m["desde"][1].get<float>());
        glm::vec2 b(m["hasta"][0].get<float>(), m["hasta"][1].get<float>());
        glm::vec2 u = glm::normalize(b - a);  // dirección del muro
        glm::vec2 n(-u.y, u.x);              // perpendicular al muro, en el plano XZ
        int k = 0;
        std::vector<glm::vec2> huecos;  // [inicio, fin] de cada abertura transitable, a lo largo del muro
        for (const json& ab : m["aberturas"]) {
            std::string tipo = ab["tipo"].get<std::string>();
            bool alSuelo = ab["y0"].get<float>() < 0.05f;
            if (!alSuelo || (tipo != "puerta" && tipo != "vano" && tipo != "reja")) continue;
            float pos = ab["pos"].get<float>(), ancho = ab["ancho"].get<float>();
            huecos.push_back({ pos, pos + ancho });
            glm::vec2 c = a + u * (pos + ancho / 2.0f);
            int id = agregarNodo(g, m["nombre"].get<std::string>() + "/" + tipo + std::to_string(++k),
                                 { c.x, 0.0f, c.y }, TipoNodoNav::Puerta);
            g.nodos[id].ancho = ancho;
            g.nodos[id].normal = n;
            // Ambientes a cada lado: 0.4 m hacia un lado del muro y 0.4 m hacia el otro.
            for (float lado : { 0.4f, -0.4f }) {
                glm::vec2 q = c + lado * n;
                meterEnAmbiente(g, ambienteEn(g, q.x, q.y), id);
            }
        }
        // Tramos sólidos = el muro menos sus huecos. En el JSON las aberturas no vienen
        // ordenadas por 'pos': se ordenan y se recorre el muro de 'a' (0) a 'b' (largo).
        std::sort(huecos.begin(), huecos.end(), [](const glm::vec2& p, const glm::vec2& q) { return p.x < q.x; });
        float largo = glm::length(b - a), desde = 0.0f;
        for (const glm::vec2& h : huecos) {
            if (h.x > desde) g.muros.push_back({ a + u * desde, a + u * h.x });
            desde = std::max(desde, h.y);
        }
        if (largo > desde) g.muros.push_back({ a + u * desde, b });
    }
    // Las barandas (terraza) también son sólidas para los agentes.
    for (const json& m : d["barandas"])
        g.muros.push_back({ { m["desde"][0].get<float>(), m["desde"][1].get<float>() },
                            { m["hasta"][0].get<float>(), m["hasta"][1].get<float>() } });

    // 3) Pasos abiertos: dos ambientes que comparten un borde de más de 0.6 m sin muro en medio.
    for (int i = 0; i < (int)g.ambientes.size(); i++) {
        for (int j = i + 1; j < (int)g.ambientes.size(); j++) {
            const AmbienteNav& A = g.ambientes[i];
            const AmbienteNav& B = g.ambientes[j];
            glm::vec3 medio;
            bool comparten = false;
            if (std::fabs(A.x1 - B.x0) < 0.05f || std::fabs(A.x0 - B.x1) < 0.05f) {  // borde con x constante
                float x = std::fabs(A.x1 - B.x0) < 0.05f ? A.x1 : A.x0;
                float za = std::max(A.z0, B.z0), zb = std::min(A.z1, B.z1);
                if (zb - za > 0.6f) { medio = { x, 0.0f, (za + zb) / 2 }; comparten = true; }
            } else if (std::fabs(A.z1 - B.z0) < 0.05f || std::fabs(A.z0 - B.z1) < 0.05f) {  // z constante
                float z = std::fabs(A.z1 - B.z0) < 0.05f ? A.z1 : A.z0;
                float xa = std::max(A.x0, B.x0), xb = std::min(A.x1, B.x1);
                if (xb - xa > 0.6f) { medio = { (xa + xb) / 2, 0.0f, z }; comparten = true; }
            }
            if (comparten && !hayMuroEn(muros, medio.x, medio.z)) {
                int id = agregarNodo(g, "Paso " + A.nombre + "-" + B.nombre, medio, TipoNodoNav::Paso);
                meterEnAmbiente(g, i, id);
                meterEnAmbiente(g, j, id);
            }
        }
    }

    // 4) Escaleras de salida: nodo donde empieza a bajar y nodo donde termina (la salida).
    //    Bajar n peldaños: avanza n·huella en su dirección y baja n·contrahuella.
    for (const json& e : d["escaleras"]) {
        if (!e.value("salida", false)) continue;
        glm::vec3 inicio(e["inicio"][0].get<float>(), 0.0f, e["inicio"][1].get<float>());
        glm::vec3 dir(e["direccion"][0].get<float>(), 0.0f, e["direccion"][1].get<float>());
        int n = e["peldanos"].get<int>();
        float huella = e["huella"].get<float>(), contrahuella = e["contrahuella"].get<float>();
        glm::vec3 fin = inicio + dir * (n * huella) + glm::vec3(0.0f, -n * contrahuella, 0.0f);
        std::string nombre = e["nombre"].get<std::string>();
        int a = agregarNodo(g, nombre, inicio, TipoNodoNav::Escalera);
        int b = agregarNodo(g, nombre + " (salida)", fin, TipoNodoNav::Salida);
        unir(g, a, b);
        // Ambiente donde empieza: primero el que la contiene; si queda justo en un borde
        // (fuera por centímetros), el más cercano con 0.3 m de tolerancia.
        int amb = ambienteEn(g, inicio.x, inicio.z);
        for (int i = 0; amb < 0 && i < (int)g.ambientes.size(); i++)
            if (dentro(g.ambientes[i], inicio.x, inicio.z, 0.3f)) amb = i;
        meterEnAmbiente(g, amb, a);
    }

    // 5) Dentro de cada ambiente se unen todos sus nodos entre sí. Vale porque cada ambiente es
    //    un rectángulo (convexo): el segmento entre dos puntos suyos no sale de él ni cruza muros.
    for (const AmbienteNav& amb : g.ambientes)
        for (size_t i = 0; i < amb.nodos.size(); i++)
            for (size_t j = i + 1; j < amb.nodos.size(); j++) unir(g, amb.nodos[i], amb.nodos[j]);

    int salidas = 0;
    for (const NodoNav& n : g.nodos) salidas += n.tipo == TipoNodoNav::Salida;
    std::cout << "Navegacion: " << g.nodos.size() << " nodos, " << g.nAristas << " aristas, "
              << salidas << " salidas\n";
    return true;
}

int nodoBloqueableCercano(const GrafoNav& g, const glm::vec3& p, float radioMax)
{
    int mejor = -1;
    float mejorDist = radioMax;
    for (int i = 0; i < (int)g.nodos.size(); i++) {
        TipoNodoNav t = g.nodos[i].tipo;
        if (t != TipoNodoNav::Puerta && t != TipoNodoNav::Paso && t != TipoNodoNav::Escalera) continue;
        float d = glm::length(g.nodos[i].pos - p);
        if (d < mejorDist) { mejorDist = d; mejor = i; }
    }
    return mejor;
}

ResultadoRuta buscarRuta(const GrafoNav& g, const glm::vec3& origen, int ambiente, bool aEstrella)
{
    ResultadoRuta r;
    if (ambiente < 0) return r;
    const int N = (int)g.nodos.size();
    const float INF = std::numeric_limits<float>::infinity();

    // h(n) = distancia en línea recta de n a la salida más cercana (A*). En Dijkstra h = 0.
    std::vector<int> salidas;
    for (int i = 0; i < N; i++)
        if (g.nodos[i].tipo == TipoNodoNav::Salida) salidas.push_back(i);
    auto h = [&](int n) {
        if (!aEstrella) return 0.0f;
        float minimo = INF;
        for (int s : salidas) minimo = std::min(minimo, glm::length(g.nodos[s].pos - g.nodos[n].pos));
        return minimo;
    };

    std::vector<float> costo(N, INF);    // g(n): mejor distancia conocida desde el origen
    std::vector<int> padre(N, -1);       // de dónde se llegó a n por el mejor camino
    std::vector<bool> cerrado(N, false); // ya procesado: su g(n) es definitiva
    using Par = std::pair<float, int>;   // (f, nodo)
    std::priority_queue<Par, std::vector<Par>, std::greater<Par>> abiertos;  // saca el f más chico

    // El origen no es un nodo del grafo: actúa como un nodo extra unido a todos los nodos de su
    // ambiente (en línea recta, porque el ambiente es convexo).
    for (int n : g.ambientes[ambiente].nodos) {
        if (g.nodos[n].bloqueado) continue;
        float d = glm::length(g.nodos[n].pos - origen);
        if (d < costo[n]) {
            costo[n] = d;
            abiertos.push({ d + h(n), n });  // f = g + h
        }
    }

    while (!abiertos.empty()) {
        int n = abiertos.top().second;
        abiertos.pop();
        if (cerrado[n]) continue;  // copia vieja de n con un f mayor: se ignora
        cerrado[n] = true;
        r.expandidos++;

        if (g.nodos[n].tipo == TipoNodoNav::Salida) {  // la primera salida que sale es la mejor
            r.hay = true;
            r.longitud = costo[n];
            for (int k = n; k >= 0; k = padre[k]) r.nodos.insert(r.nodos.begin(), k);
            return r;
        }
        for (const AristaNav& e : g.vecinos[n]) {
            int m = e.destino;
            if (cerrado[m] || g.nodos[m].bloqueado) continue;
            float nuevo = costo[n] + e.peso;
            if (nuevo < costo[m]) {  // se encontró un camino más corto hasta m
                costo[m] = nuevo;
                padre[m] = n;
                abiertos.push({ nuevo + h(m), m });
            }
        }
    }
    return r;  // ninguna salida alcanzable (todas bloqueadas o aisladas)
}
