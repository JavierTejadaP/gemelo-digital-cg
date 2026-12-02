#include "grafo_nav.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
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

// ---- Geometría 2D en el plano XZ del piso ----

// Producto cruz 2D: > 0 si o→a→b gira a la izquierda, < 0 si a la derecha.
static float cruz(glm::vec2 o, glm::vec2 a, glm::vec2 b)
{
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

// ¿Se cortan los segmentos pq y ab? Sí, si p y q quedan a lados distintos de la recta ab
// Y a y b quedan a lados distintos de la recta pq.
static bool seCortan(glm::vec2 p, glm::vec2 q, glm::vec2 a, glm::vec2 b)
{
    return ((cruz(a, b, p) > 0) != (cruz(a, b, q) > 0)) && ((cruz(p, q, a) > 0) != (cruz(p, q, b) > 0));
}

// Esquina de la huella: centro ± medioAncho·u ± medioFondo·v (de local del mueble al piso).
static glm::vec2 esquina(const Huella& h, float sx, float sz)
{
    return h.centro + sx * h.medioAncho * h.u + sz * h.medioFondo * h.v;
}

// ¿El segmento pq cruza alguno de los 4 lados de la huella? Antes, descarte rápido: si la caja
// del segmento queda lejos del círculo que envuelve a la huella, no puede tocarla.
static bool cruzaHuella(const Huella& h, glm::vec2 p, glm::vec2 q, float margen)
{
    // Las filas de carpetas tienen nodos de pasillo propios y usan la separación de agentes.
    if (h.esCarpeta) margen = 0.0f;
    float r = h.medioAncho + h.medioFondo + margen;
    if (std::max(p.x, q.x) < h.centro.x - r || std::min(p.x, q.x) > h.centro.x + r ||
        std::max(p.y, q.y) < h.centro.y - r || std::min(p.y, q.y) > h.centro.y + r) return false;
    glm::vec2 e[4] = { esquina(h, -1, -1), esquina(h, 1, -1), esquina(h, 1, 1), esquina(h, -1, 1) };
    for (int i = 0; i < 4; i++)
        if (seCortan(p, q, e[i], e[(i + 1) % 4])) return true;
    if (margen <= 0.0f) return false;
    if (salirDeHuella(h, p, margen) != glm::vec2(0.0f) ||
        salirDeHuella(h, q, margen) != glm::vec2(0.0f)) return true;
    // Sin cruce, el mínimo queda en un extremo del tramo o en una esquina de la huella.
    glm::vec2 pq = q - p;
    float largo2 = glm::dot(pq, pq);
    if (largo2 < 1e-8f) return false;
    for (glm::vec2 esquina : e) {
        glm::vec2 dif = esquina - p;
        dif -= pq * glm::clamp(glm::dot(dif, pq) / largo2, 0.0f, 1.0f);
        if (glm::dot(dif, dif) < margen * margen) return true;
    }
    return false;
}

bool cruzaObstaculo(const GrafoNav& g, glm::vec2 p, glm::vec2 q, float margenMueble)
{
    for (const SegmentoMuro& m : g.muros)
        if (seCortan(p, q, m.a, m.b)) return true;
    for (const Huella& h : g.huellas)
        if (cruzaHuella(h, p, q, margenMueble)) return true;
    return false;
}

bool pasoManualLibre(const GrafoNav& g, glm::vec2 p, glm::vec2 q)
{
    for (const glm::vec4& h : g.huecosPiso)
        if (q.x > h.x && q.x < h.z && q.y > h.y && q.y < h.w) return false;

    for (const NodoNav& n : g.nodos) {
        if (!n.bloqueado || n.tipo != TipoNodoNav::Puerta) continue;
        glm::vec2 centro(n.pos.x, n.pos.z);
        glm::vec2 semiVano = glm::vec2(n.normal.y, -n.normal.x) * (n.ancho / 2.0f);
        if (seCortan(p, q, centro - semiVano, centro + semiVano)) return false;
    }
    return true;
}

// Se trabaja en el sistema LOCAL del mueble, donde la huella es un rectángulo alineado:
// q = R^T·(p − c) (piso -> local; R^-1 = R^T por ser rotación). Se recorta q al rectángulo para
// hallar su punto más cercano; lo que falta para llegar a 'margen' se devuelve al piso con R.
glm::vec2 salirDeHuella(const Huella& h, glm::vec2 p, float margen)
{
    glm::vec2 d = p - h.centro;
    glm::vec2 q(glm::dot(d, h.u), glm::dot(d, h.v));               // piso -> local
    glm::vec2 medio(h.medioAncho, h.medioFondo);
    glm::vec2 dif = q - glm::clamp(q, -medio, medio);              // desde el punto más cercano
    float dist = glm::length(dif);
    if (dist >= margen) return glm::vec2(0.0f);
    glm::vec2 salida;
    if (dist > 1e-6f) {
        salida = dif / dist * (margen - dist);
    } else {  // el centro quedó dentro: sale por la cara más cercana
        float ex = medio.x - std::fabs(q.x), ez = medio.y - std::fabs(q.y);
        salida = ex < ez ? glm::vec2((q.x < 0 ? -1.0f : 1.0f) * (ex + margen), 0.0f)
                         : glm::vec2(0.0f, (q.y < 0 ? -1.0f : 1.0f) * (ez + margen));
    }
    return salida.x * h.u + salida.y * h.v;                        // local -> piso
}

// ¿p está dentro del polígono? Regla del rayo: desde p se traza una semirrecta hacia +x y se
// cuentan los lados que cruza; si son impares, p está dentro.
static bool dentroDePoligono(const std::vector<glm::vec2>& pol, glm::vec2 p)
{
    bool dentro = false;
    for (size_t i = 0, j = pol.size() - 1; i < pol.size(); j = i++) {
        const glm::vec2& a = pol[i];
        const glm::vec2& b = pol[j];
        if ((a.y > p.y) != (b.y > p.y)) {                          // el lado cruza la altura de p
            float xCruce = a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y);
            if (p.x < xCruce) dentro = !dentro;
        }
    }
    return dentro;
}

static bool puntoLibre(const GrafoNav& g, glm::vec2 p, float margen)
{
    for (const Huella& h : g.huellas)
        if (salirDeHuella(h, p, margen) != glm::vec2(0.0f)) return false;
    return true;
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

    // 1b) Tarimas: sus bordes se vuelven tramos sólidos (no se sube el escalón).
    for (const json& t : d.value("tarimas", json::array())) {
        const json& pol = t["poligono"];
        std::vector<glm::vec2> poligono;
        for (size_t i = 0; i < pol.size(); i++) {
            const json& a = pol[i];
            const json& b = pol[(i + 1) % pol.size()];
            g.muros.push_back({ { a[0].get<float>(), a[1].get<float>() }, { b[0].get<float>(), b[1].get<float>() } });
            poligono.push_back({ a[0].get<float>(), a[1].get<float>() });
        }
        g.tarimas.push_back(poligono);
    }
    // Pilares y otros volúmenes sólidos del edificio, alineados con los ejes del piso.
    auto huellaEstructura = [&](const json& pieza, float ancho, float fondo) {
        const json& c = pieza["centro"];
        Huella h{pieza["nombre"].get<std::string>(), {c[0].get<float>(), c[1].get<float>()},
                 {1, 0}, {0, 1}, ancho / 2.0f, fondo / 2.0f, false};
        g.huellas.push_back(h);
        int amb = ambienteEn(g, h.centro.x, h.centro.y);
        if (amb >= 0) g.ambientes[amb].amueblado = true;
    };
    for (const json& c : d.value("columnas", json::array())) {
        float lado = c["lado"].get<float>() + 0.024f;  // incluye el zócalo que rodea la columna
        huellaEstructura(c, lado, lado);
    }
    for (const json& o : d.value("obstaculos", json::array()))
        huellaEstructura(o, o["tam"][0].get<float>(), o["tam"][2].get<float>());

    // 1c) Muebles: una huella por mueble, con M = T(pos)·R_y(rumbo) como en generar_edificio.py.
    //     Cada carpeta deja dos puestos, uno a cada costado del asiento (en el pasillo).
    for (const json& m : d.value("mobiliario", json::array())) {
        std::string tipo = m["tipo"].get<std::string>();
        bool esCarpeta = tipo == "carpeta";
        bool propia = m.contains("huella");  // [ancho, fondo, corrimiento del centro en z local]
        if (!esCarpeta && tipo != "escritorio_profesor" && !propia) {
            std::cerr << "Mueble de tipo desconocido (sin huella): " << tipo << "\n";
            continue;
        }
        float t = glm::radians(m["rumbo"].get<float>());
        Huella h;
        h.nombre = m["nombre"].get<std::string>();
        h.u = { std::cos(t), -std::sin(t) };  // R_y·(1, 0, 0), en (x, z)
        h.v = { std::sin(t), std::cos(t) };   // R_y·(0, 0, 1), en (x, z)
        glm::vec2 pos(m["pos"][0].get<float>(), m["pos"][1].get<float>());
        h.medioAncho = (esCarpeta ? CARPETA_ANCHO : ESCRITORIO_ANCHO) / 2.0f;
        h.medioFondo = (esCarpeta ? CARPETA_FONDO : ESCRITORIO_FONDO) / 2.0f;
        h.centro = pos + (esCarpeta ? CARPETA_CENTRO_Z : ESCRITORIO_CENTRO_Z) * h.v;
        if (propia) {
            const json& hj = m["huella"];
            h.medioAncho = hj[0].get<float>() / 2.0f;
            h.medioFondo = hj[1].get<float>() / 2.0f;
            h.centro = pos + hj[2].get<float>() * h.v;
        }
        h.esCarpeta = esCarpeta;
        g.huellas.push_back(h);
        int amb = ambienteEn(g, h.centro.x, h.centro.y);
        if (amb < 0) continue;
        g.ambientes[amb].amueblado = true;
        if (!esCarpeta) continue;
        glm::vec2 asiento = pos + CARPETA_ASIENTO_Z * h.v;
        for (float lado : { -1.0f, 1.0f })
            g.puestos.push_back({ asiento + lado * (h.medioAncho + MARGEN_LIBRE + HOLGURA) * h.u, amb });
    }
    // Se descartan los puestos que pisan otro mueble.
    std::vector<PuestoNav> libres;
    for (const PuestoNav& p : g.puestos)
        if (puntoLibre(g, p.pos, MARGEN_LIBRE)) libres.push_back(p);
    g.puestos = libres;
    // 1d) Nodos de pasillo: por cada puesto, uno delante de la primera fila y otro detrás de la
    //     última, sobre la recta del pasillo (eje v de las carpetas). Se omiten si caen sobre un
    //     mueble, fuera del aula (a menos de 0.3 m de sus muros) o a menos de 0.2 m de otro.
    for (int a = 0; a < (int)g.ambientes.size(); a++) {
        float vMin = 1e9f, vMax = -1e9f;  // extremos de las carpetas a lo largo de v
        glm::vec2 v(0.0f);
        for (const Huella& h : g.huellas) {
            if (!h.esCarpeta || ambienteEn(g, h.centro.x, h.centro.y) != a) continue;
            v = h.v;
            vMin = std::min(vMin, glm::dot(h.centro, v) - h.medioFondo);
            vMax = std::max(vMax, glm::dot(h.centro, v) + h.medioFondo);
        }
        if (vMin > vMax) continue;  // aula sin carpetas
        AmbienteNav& amb = g.ambientes[a];
        int k = 0;
        for (const PuestoNav& p : g.puestos) {
            if (p.ambiente != a) continue;
            float s = glm::dot(p.pos, v);
            for (float destino : { vMin - MARGEN_FILA, vMax + MARGEN_FILA }) {
                glm::vec2 q = p.pos + (destino - s) * v;
                bool dentroAula = q.x > amb.x0 + 0.3f && q.x < amb.x1 - 0.3f && q.y > amb.z0 + 0.3f && q.y < amb.z1 - 0.3f;
                bool repetido = false;
                for (int n : amb.nodos)
                    if (glm::length(glm::vec2(g.nodos[n].pos.x, g.nodos[n].pos.z) - q) < 0.2f) repetido = true;
                if (!dentroAula || repetido || !puntoLibre(g, q, MARGEN_LIBRE)) continue;
                int id = agregarNodo(g, amb.nombre + " pasillo " + std::to_string(++k), { q.x, 0.0f, q.y },
                                     TipoNodoNav::Ambiente);
                amb.nodos.push_back(id);
            }
        }
    }

    // 1e) Salas con muebles pero SIN carpetas (laboratorio de cómputo, oficinas): una rejilla de
    //     puntos libres cada 1 m (a 0.5 m de los muros, sin pisar muebles). Cada punto es un nodo
    //     (para rodear los muebles) y un puesto (donde puede estar alguien al empezar). Sin esto,
    //     quien empezaba entre dos filas de escritorios no veía ningún nodo y quedaba sin ruta.
    for (int a = 0; a < (int)g.ambientes.size(); a++) {
        AmbienteNav& amb = g.ambientes[a];
        bool conPuestos = false;
        for (const PuestoNav& p : g.puestos) conPuestos |= p.ambiente == a;
        if (!amb.amueblado || conPuestos) continue;
        // Nodos cada 0.5 m: con 1 m, un paso angosto entre dos muebles (p. ej. 0.55 m en la Secretaría)
        // podía no tener ningún nodo que "viera" a ambos lados y esa parte quedaba sin ruta. Los
        // puestos (donde empieza un agente) siguen cada 1 m: el reparto de la gente no cambia.
        int k = 0, ix = 0;
        for (float x = amb.x0 + 0.5f; x <= amb.x1 - 0.5f; x += 0.5f, ix++)
            for (float z = amb.z0 + 0.5f, iz = 0; z <= amb.z1 - 0.5f; z += 0.5f, iz++) {
                glm::vec2 q(x, z);
                if (!puntoLibre(g, q, MARGEN_LIBRE)) continue;
                // Encima de una tarima no: sus bordes son "muros" y quien empieza ahí queda encerrado.
                bool sobreTarima = false;
                for (const auto& t : g.tarimas) sobreTarima |= dentroDePoligono(t, q);
                if (sobreTarima) continue;
                amb.nodos.push_back(agregarNodo(g, amb.nombre + " rejilla " + std::to_string(++k), { x, 0.0f, z },
                                                TipoNodoNav::Ambiente));
                if (ix % 2 == 0 && (int)iz % 2 == 0) g.puestos.push_back({ q, a });
            }
    }

    // Puntos medidos del plano para los pasos que caen entre dos filas de la rejilla.
    for (int a = 0; a < (int)g.ambientes.size(); a++) {
        AmbienteNav& amb = g.ambientes[a];
        for (const json& p : d["ambientes"][a].value("puntos_paso", json::array())) {
            glm::vec2 q(p[0].get<float>(), p[1].get<float>());
            if (!dentro(amb, q.x, q.y, 0.0f) || !puntoLibre(g, q, MARGEN_LIBRE)) continue;
            amb.nodos.push_back(agregarNodo(g, amb.nombre + " paso entre muebles", {q.x, 0.0f, q.y},
                                            TipoNodoNav::Ambiente));
        }
    }

    std::set<int> conAcercamiento;   // puertas que se unen solo con sus nodos de acercamiento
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
            if (ab.contains("direccion_abierta")) {
                const json& dir = ab["direccion_abierta"];
                glm::vec2 bisagra = a + u * pos;
                glm::vec2 canto = bisagra + ancho * glm::vec2(dir[0].get<float>(), dir[1].get<float>());
                g.muros.push_back({bisagra, canto});
            }
            glm::vec2 c = a + u * (pos + ancho / 2.0f);
            ++k;
            // Una abertura que no da a NINGÚN ambiente navegable (p. ej. la reja de la Escalera 02 a la
            // azotea oeste, fuera de Informática) no es parte de la red: no se crea su nodo. Si se
            // creara, quedaría suelto y el sismo podría "bloquearlo" en vez de una puerta real.
            glm::vec2 lado1 = c + 0.4f * n, lado2 = c - 0.4f * n;
            if (ambienteEn(g, lado1.x, lado1.y) < 0 && ambienteEn(g, lado2.x, lado2.y) < 0) continue;
            int id = agregarNodo(g, m["nombre"].get<std::string>() + "/" + tipo + std::to_string(k),
                                 { c.x, 0.0f, c.y }, TipoNodoNav::Puerta);
            g.nodos[id].ancho = ancho;
            g.nodos[id].tieneHoja = tipo == "puerta";
            g.nodos[id].normal = n;
            // Ambientes a cada lado: 0.4 m hacia un lado del muro y 0.4 m hacia el otro. La puerta sigue
            // perteneciendo a esos ambientes (el incendio y el sismo bloquean "las puertas de una celda").
            for (float lado : { 0.4f, -0.4f }) {
                glm::vec2 q = c + lado * n;
                meterEnAmbiente(g, ambienteEn(g, q.x, q.y), id);
            }
            // NODOS DE ACERCAMIENTO: el nodo de la puerta está sobre la línea del muro; si se uniera
            // directo con otra puerta de la MISMA pared, la ruta correría pegada al muro (atravesando
            // vitrinas y placas). Por eso, a cada lado, un nodo a 0.6 m de la pared (o 0.9 / 0.4 si ahí
            // hay un mueble): la puerta solo se une con ellos y las rutas del ambiente pasan por ellos.
            // Si de algún lado (con ambiente) no cupo el acercamiento, la puerta se une como antes.
            bool todos = true;
            std::vector<std::pair<int, glm::vec2>> acerc;   // (ambiente, punto)
            for (float sentido : { 1.0f, -1.0f }) {
                glm::vec2 q0 = c + sentido * 0.4f * n;
                if (ambienteEn(g, q0.x, q0.y) < 0) continue;     // de ese lado no hay ambiente
                bool puesto = false;
                for (float dist : { 0.6f, 0.9f, 0.4f }) {
                    glm::vec2 q = c + sentido * dist * n;
                    int amb = ambienteEn(g, q.x, q.y);
                    if (amb < 0 || !puntoLibre(g, q, 0.15f)) continue;
                    acerc.push_back({ amb, q });
                    puesto = true;
                    break;
                }
                todos = todos && puesto;
            }
            if (todos && !acerc.empty()) {
                for (const auto& [amb, q] : acerc) {
                    int ac = agregarNodo(g, m["nombre"].get<std::string>() + "/acercamiento", { q.x, 0.0f, q.y },
                                         TipoNodoNav::Ambiente);
                    meterEnAmbiente(g, amb, ac);
                    unir(g, id, ac);
                }
                conAcercamiento.insert(id);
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

    std::vector<std::pair<int, std::string>> descansos;  // (nodo del descanso, nodo de bajada al que llega)
    // 4) Escaleras de salida: nodo donde empieza a bajar y nodo donde termina (la salida).
    //    Bajar n peldaños: avanza n·huella en su dirección y baja n·contrahuella.
    for (const json& e : d["escaleras"]) {
        if (e.contains("hueco")) {
            const json& h = e["hueco"];
            g.huecosPiso.emplace_back(h[0].get<float>(), h[1].get<float>(), h[2].get<float>(), h[3].get<float>());
        }
        if (!e.value("salida", false)) continue;
        glm::vec3 inicio(e["inicio"][0].get<float>(), 0.0f, e["inicio"][1].get<float>());
        glm::vec3 dir(e["direccion"][0].get<float>(), 0.0f, e["direccion"][1].get<float>());
        int n = e["peldanos"].get<int>();
        float huella = e["huella"].get<float>(), contrahuella = e["contrahuella"].get<float>();
        glm::vec3 fin = inicio + dir * (n * huella) + glm::vec3(0.0f, -n * contrahuella, 0.0f);
        std::string nombre = e["nombre"].get<std::string>();
        int a = agregarNodo(g, nombre, inicio, TipoNodoNav::Escalera);
        // Si la escalera sigue hacia abajo ("baja_a"), su descanso es un paso más de la ruta de
        // bajada (paso 4b); si no, es la salida.
        bool baja = e.contains("baja_a");
        int b = agregarNodo(g, nombre + (baja ? " (descanso)" : " (salida)"), fin,
                            baja ? TipoNodoNav::Paso : TipoNodoNav::Salida);
        unir(g, a, b);
        if (baja) descansos.push_back({ b, e["baja_a"].get<std::string>() });
        // Ambiente donde empieza: primero el que la contiene; si queda justo en un borde
        // (fuera por centímetros), el más cercano con 0.3 m de tolerancia.
        int amb = ambienteEn(g, inicio.x, inicio.z);
        for (int i = 0; amb < 0 && i < (int)g.ambientes.size(); i++)
            if (dentro(g.ambientes[i], inicio.x, inicio.z, 0.3f)) amb = i;
        meterEnAmbiente(g, amb, a);
    }

    // 4b) Ruta de BAJADA por los pisos 2 y 1 (JSON "bajada"): nodos con su posición en el sistema
    //     del 3er piso (y = -H en el 2do, -2H en el 1ro) y aristas entre ellos; el peso de cada arista
    //     es la distancia 3D, así A* y Dijkstra comparan rutas completas hasta las salidas reales.
    if (d.contains("bajada")) {
        std::map<std::string, int> indice;
        for (const json& nb : d["bajada"]["nodos"]) {
            std::string tipo = nb["tipo"].get<std::string>();
            TipoNodoNav t = tipo == "salida" ? TipoNodoNav::Salida : tipo == "paso" ? TipoNodoNav::Paso
                                                                                     : TipoNodoNav::Ambiente;
            glm::vec3 p(nb["pos"][0].get<float>(), nb["pos"][1].get<float>(), nb["pos"][2].get<float>());
            indice[nb["nombre"].get<std::string>()] = agregarNodo(g, nb["nombre"].get<std::string>(), p, t);
        }
        for (const json& ar : d["bajada"]["aristas"])
            unir(g, indice.at(ar[0].get<std::string>()), indice.at(ar[1].get<std::string>()));
        for (const auto& [desc, destino] : descansos) unir(g, desc, indice.at(destino));
    }

    // 5) Dentro de cada ambiente se unen dos nodos si el segmento deja libre el paso.
    //    También se revisan muros interiores, por ejemplo la hoja abierta de la reja.
    for (const AmbienteNav& amb : g.ambientes)
        for (size_t i = 0; i < amb.nodos.size(); i++)
            for (size_t j = i + 1; j < amb.nodos.size(); j++) {
                if (conAcercamiento.count(amb.nodos[i]) || conAcercamiento.count(amb.nodos[j])) continue;
                glm::vec3 a = g.nodos[amb.nodos[i]].pos, b = g.nodos[amb.nodos[j]].pos;
                if (cruzaObstaculo(g, { a.x, a.z }, { b.x, b.z }, MARGEN_LIBRE - 0.005f)) continue;
                unir(g, amb.nodos[i], amb.nodos[j]);
            }

    // Un rincón puede estar libre en planta pero aislado entre mesas y muros.
    // Marcamos la componente de cada salida para elegir puestos que permitan empezar una ruta.
    std::vector<bool> conectado(g.nodos.size(), false);
    std::vector<int> pendientes;
    for (int i = 0; i < (int)g.nodos.size(); i++)
        if (g.nodos[i].tipo == TipoNodoNav::Salida) {
            conectado[i] = true;
            pendientes.push_back(i);
        }
    int salidas = (int)pendientes.size();
    for (size_t i = 0; i < pendientes.size(); i++)
        for (const AristaNav& ar : g.vecinos[pendientes[i]]) {
            if (conectado[ar.destino]) continue;
            conectado[ar.destino] = true;
            pendientes.push_back(ar.destino);
        }
    g.puestos.erase(std::remove_if(g.puestos.begin(), g.puestos.end(), [&](const PuestoNav& p) {
        for (int n : g.ambientes[p.ambiente].nodos) {
            const glm::vec3& q = g.nodos[n].pos;
            if (conectado[n] && !cruzaObstaculo(g, p.pos, {q.x, q.z}, MARGEN_LIBRE - 0.005f)) return false;
        }
        return true;
    }), g.puestos.end());
    std::cout << "Navegacion: " << g.nodos.size() << " nodos, " << g.nAristas << " aristas, "
              << salidas << " salidas, " << g.huellas.size() << " muebles, " << g.puestos.size() << " puestos\n";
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

// Núcleo de A*/Dijkstra. Objetivo: el nodo 'destino', o (destino < 0) la salida más cercana.
static ResultadoRuta buscarHacia(const GrafoNav& g, const glm::vec3& origen, int ambiente, int destino, bool aEstrella, int evitar)
{
    ResultadoRuta r;
    if (ambiente < 0) return r;
    const int N = (int)g.nodos.size();
    const float INF = std::numeric_limits<float>::infinity();

    // h(n) = distancia en línea recta de n al objetivo (A*); con varias salidas, a la más cercana.
    // En Dijkstra h = 0.
    std::vector<int> salidas;
    for (int i = 0; i < N; i++)
        if (i != evitar && !g.nodos[i].bloqueado && (destino >= 0 ? i == destino : g.nodos[i].tipo == TipoNodoNav::Salida))
            salidas.push_back(i);
    if (salidas.empty()) return r;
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

    // El origen actúa como un nodo temporal. Se une a los nodos visibles desde su ambiente.
    const AmbienteNav& amb = g.ambientes[ambiente];
    // Al recalcular tras un empujón puede empezar rozando un mueble. Permite salir de ese
    // contacto sin que el origen invalide todos los segmentos.
    float margen = MARGEN_LIBRE - 0.005f;
    if (!puntoLibre(g, {origen.x, origen.z}, margen)) margen = 0.0f;
    for (int n : amb.nodos) {
        if (n == evitar || g.nodos[n].bloqueado) continue;
        if (cruzaObstaculo(g, { origen.x, origen.z }, { g.nodos[n].pos.x, g.nodos[n].pos.z }, margen))
            continue;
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

        bool llego = destino >= 0 ? n == destino : g.nodos[n].tipo == TipoNodoNav::Salida;
        if (llego) {  // el primer objetivo que sale de la lista abierta es el mejor
            r.hay = true;
            r.longitud = costo[n];
            for (int k = n; k >= 0; k = padre[k]) r.nodos.insert(r.nodos.begin(), k);
            return r;
        }
        for (const AristaNav& e : g.vecinos[n]) {
            int m = e.destino;
            if (m == evitar || cerrado[m] || g.nodos[m].bloqueado) continue;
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

ResultadoRuta buscarRuta(const GrafoNav& g, const glm::vec3& origen, int ambiente, bool aEstrella, int evitar)
{
    return buscarHacia(g, origen, ambiente, -1, aEstrella, evitar);
}

ResultadoRuta buscarRutaANodo(const GrafoNav& g, const glm::vec3& origen, int ambiente, int destino, bool aEstrella, int evitar)
{
    return buscarHacia(g, origen, ambiente, destino, aEstrella, evitar);
}

int nodoRepresentativo(const GrafoNav& g, int ambiente)
{
    if (ambiente < 0 || ambiente >= (int)g.ambientes.size()) return -1;
    for (int n : g.ambientes[ambiente].nodos)  // el centro (el primero), si está unido a algo
        if (g.nodos[n].tipo == TipoNodoNav::Ambiente && !g.vecinos[n].empty()) return n;
    return -1;
}
