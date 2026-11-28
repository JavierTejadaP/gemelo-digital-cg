#include "escenarios.h"

#include <algorithm>
#include <cmath>

// ---- Parámetros del humo (valores de demostración; declarados en el README) ----
static const float K_PRODUCCION = 0.05f;   // 1/s: una celda ardiendo al 100 % se llena de humo en 20 s
static const float K_DIFUSION = 0.02f;     // 1/s por cada conexión: el humo pasa a la vecina más limpia
static const float K_VENTILACION = 0.2f;   // 1/s: en las terrazas (aire libre) el humo se va

// ======================= INCENDIO =======================
//
// Celdas: cada habitación del JSON es una celda; el Pasillo (43 m) se parte en tramos de ~5 m a
// lo largo de X. Vecinos = dos celdas que comparten una puerta, vano, reja o paso (una habitación
// es vecina del TRAMO donde está su puerta) y dos tramos contiguos del pasillo.
//
// Fuego: una celda que se enciende en t_ign arde con intensidad
//     I(t) = min(1, (t − t_ign) / T_prop)
// y cuando llega a 1 (en t_ign + T_prop) enciende a todas sus vecinas en ese instante exacto.
// Así el frente avanza una celda cada T_prop segundos: t_ign = T_prop · (saltos desde el foco).
//
// Humo (Euler explícito, mismo dt de la simulación), para cada celda i:
//     H_i ← H_i + dt · ( K_PRODUCCION·I_i + K_DIFUSION·Σ_vecinas (H_j − H_i) − K_VENTILACION·H_i·[terraza] )
// y se recorta a [0, 1]. Se calcula con los H del paso anterior para todas (no depende del orden).
//
// Bloqueo: si I_i ≥ umbral, se bloquean las puertas, pasos y escaleras DE ESA CELDA (en un tramo
// del pasillo, solo las puertas de ese tramo).

static const float LARGO_TRAMO = 5.0f;  // m: largo aproximado de cada tramo del pasillo

static bool esAbertura(TipoNodoNav t)
{
    return t == TipoNodoNav::Puerta || t == TipoNodoNav::Paso || t == TipoNodoNav::Escalera;
}

// Arma las celdas de fuego a partir de los ambientes del JSON.
static std::vector<CeldaFuego> construirCeldas(const GrafoNav& g)
{
    std::vector<CeldaFuego> celdas;
    for (int a = 0; a < (int)g.ambientes.size(); a++) {
        const AmbienteNav& amb = g.ambientes[a];
        bool partir = amb.nombre == "Pasillo";
        int n = partir ? std::max(1, (int)std::lround((amb.x1 - amb.x0) / LARGO_TRAMO)) : 1;
        float largo = (amb.x1 - amb.x0) / n;
        for (int k = 0; k < n; k++) {
            CeldaFuego c;
            c.nombre = partir ? amb.nombre + "[" + std::to_string(k) + "]" : amb.nombre;
            c.ambiente = a;
            c.x0 = amb.x0 + k * largo;
            c.x1 = (k == n - 1) ? amb.x1 : amb.x0 + (k + 1) * largo;
            c.z0 = amb.z0;
            c.z1 = amb.z1;
            // Aberturas del ambiente que caen en este tramo (por su x; la última toma el borde final).
            for (int nodo : amb.nodos) {
                if (!esAbertura(g.nodos[nodo].tipo)) continue;
                float x = g.nodos[nodo].pos.x;
                if (!partir || (x >= c.x0 - 1e-3f && (x < c.x1 - 1e-3f || k == n - 1))) c.aberturas.push_back(nodo);
            }
            celdas.push_back(c);
        }
    }
    return celdas;
}

static int celdaEn(const Incendio& f, glm::vec2 p)
{
    for (int i = 0; i < (int)f.celdas.size(); i++) {
        const CeldaFuego& c = f.celdas[i];
        if (p.x >= c.x0 && p.x <= c.x1 && p.y >= c.z0 && p.y <= c.z1) return i;
    }
    return -1;
}

void iniciarIncendio(Simulacion& s, const GrafoNav& g, int foco, float tPropagacion, float umbral)
{
    Incendio& f = s.incendio;
    f = Incendio();
    f.activo = true;
    f.tPropagacion = std::clamp(tPropagacion, 5.0f, 600.0f);
    f.umbral = std::clamp(umbral, 0.05f, 1.0f);
    f.celdas = construirCeldas(g);
    const int C = (int)f.celdas.size();
    f.encendido.assign(C, 0);
    f.tIgnicion.assign(C, 0.0);
    f.intensidad.assign(C, 0.0f);
    f.humo.assign(C, 0.0f);
    f.exterior.assign(C, 0);
    f.vecinos.assign(C, {});
    for (int i = 0; i < C; i++) {
        const CeldaFuego& ci = f.celdas[i];
        f.exterior[i] = g.ambientes[ci.ambiente].nombre.rfind("Terraza", 0) == 0;
        for (int j = i + 1; j < C; j++) {
            const CeldaFuego& cj = f.celdas[j];
            // Tramos contiguos del mismo ambiente partido (comparten el borde x1 = x0).
            bool vecinas = ci.ambiente == cj.ambiente && std::fabs(ci.x1 - cj.x0) < 1e-3f;
            // O comparten una puerta, vano, reja o paso (las escaleras no comunican celdas).
            for (int n : ci.aberturas) {
                if (vecinas) break;
                if (g.nodos[n].tipo == TipoNodoNav::Escalera) continue;
                vecinas = std::find(cj.aberturas.begin(), cj.aberturas.end(), n) != cj.aberturas.end();
            }
            if (vecinas) {
                f.vecinos[i].push_back(j);
                f.vecinos[j].push_back(i);
            }
        }
    }
    // Foco: el ambiente elegido (si es el pasillo, su tramo del medio) o una sala al azar con la
    // semilla del escenario.
    if (foco < 0 || foco >= (int)g.ambientes.size()) {
        std::vector<int> salas;
        for (int a = 0; a < (int)g.ambientes.size(); a++)
            if (esOcupable(g.ambientes[a].nombre)) salas.push_back(a);
        if (salas.empty()) { f.activo = false; return; }
        int k = std::min((int)azar(s.rngEscenario, 0.0f, (float)salas.size()), (int)salas.size() - 1);
        foco = salas[k];
    }
    std::vector<int> delAmbiente;
    for (int i = 0; i < C; i++)
        if (f.celdas[i].ambiente == foco) delAmbiente.push_back(i);
    f.foco = delAmbiente[delAmbiente.size() / 2];
    f.encendido[f.foco] = 1;
    f.tIgnicion[f.foco] = s.tiempo;
}

void actualizarIncendio(Simulacion& s, GrafoNav& g, float dt)
{
    Incendio& f = s.incendio;
    if (!f.activo) return;
    const int C = (int)f.celdas.size();

    // 1) Contagio: una celda que ya ardió T_prop enciende a sus vecinas en t_ign + T_prop.
    //    Se repite por si en un mismo paso caben dos saltos (T_prop muy chico).
    bool cambio = true;
    while (cambio) {
        cambio = false;
        for (int a = 0; a < C; a++) {
            if (!f.encendido[a] || s.tiempo - f.tIgnicion[a] < f.tPropagacion) continue;
            for (int b : f.vecinos[a]) {
                if (f.encendido[b]) continue;
                f.encendido[b] = 1;
                f.tIgnicion[b] = f.tIgnicion[a] + f.tPropagacion;
                cambio = true;
            }
        }
    }
    // 2) Intensidad: I = min(1, (t − t_ign) / T_prop).
    for (int a = 0; a < C; a++)
        f.intensidad[a] = f.encendido[a] ? (float)std::min(1.0, (s.tiempo - f.tIgnicion[a]) / f.tPropagacion) : 0.0f;

    // 3) Humo: producción + difusión entre vecinas − ventilación en terrazas.
    std::vector<float> nuevo(C);
    for (int i = 0; i < C; i++) {
        float cambioH = K_PRODUCCION * f.intensidad[i];
        for (int j : f.vecinos[i]) cambioH += K_DIFUSION * (f.humo[j] - f.humo[i]);
        if (f.exterior[i]) cambioH -= K_VENTILACION * f.humo[i];
        nuevo[i] = std::clamp(f.humo[i] + dt * cambioH, 0.0f, 1.0f);
    }
    f.humo = nuevo;

    // 4) Bloqueo de las aberturas de las celdas que pasan el umbral.
    for (int a = 0; a < C; a++) {
        if (f.intensidad[a] < f.umbral) continue;
        for (int n : f.celdas[a].aberturas) {
            if (g.nodos[n].bloqueado) continue;
            aplicarBloqueo(s, g, n, true);
            if (std::find(s.bloqueosEscenario.begin(), s.bloqueosEscenario.end(), n) == s.bloqueosEscenario.end())
                s.bloqueosEscenario.push_back(n);
            if (f.tPrimerBloqueo < 0.0f) f.tPrimerBloqueo = (float)(s.tiempo - s.tAlarma);
        }
    }
}

float humoEn(const Simulacion& s, const GrafoNav&, glm::vec2 p)
{
    if (!s.incendio.activo) return 0.0f;
    int c = celdaEn(s.incendio, p);
    return c >= 0 ? s.incendio.humo[c] : 0.0f;
}

// ======================= SISMO =======================

void iniciarSismo(Simulacion& s, GrafoNav& g, float duracion, int nPuertas, int nEscombros)
{
    Sismo& q = s.sismo;
    q = Sismo();
    q.activo = true;
    q.duracion = std::clamp(duracion, 1.0f, 120.0f);

    // Puertas bloqueadas: se sortean nPuertas distintas (Fisher–Yates parcial).
    std::vector<int> puertas;
    for (int n = 0; n < (int)g.nodos.size(); n++) {
        if (g.nodos[n].bloqueado) continue;
        if (g.nodos[n].tipo == TipoNodoNav::Puerta) puertas.push_back(n);
    }
    nPuertas = std::clamp(nPuertas, 0, (int)puertas.size());
    for (int k = 0; k < nPuertas; k++) {
        int j = std::min(k + (int)azar(s.rngEscenario, 0.0f, (float)(puertas.size() - k)), (int)puertas.size() - 1);
        std::swap(puertas[k], puertas[j]);
        aplicarBloqueo(s, g, puertas[k], true);
        s.bloqueosEscenario.push_back(puertas[k]);
    }
    // Una salida del edificio bloqueada (el paso justo antes de una Salida: puerta principal,
    // mampara de la pasarela o vidriera del hall lateral). Con una sola escalera, bloquearla
    // dejaría a todos sin ruta; así el sismo obliga a usar una ruta alternativa.
    std::vector<int> salidasEdificio;
    for (int n = 0; n < (int)g.nodos.size(); n++) {
        if (g.nodos[n].tipo != TipoNodoNav::Paso || g.nodos[n].bloqueado) continue;
        for (const AristaNav& ar : g.vecinos[n])
            if (g.nodos[ar.destino].tipo == TipoNodoNav::Salida) { salidasEdificio.push_back(n); break; }
    }
    if (!salidasEdificio.empty()) {
        int k = std::min((int)azar(s.rngEscenario, 0.0f, (float)salidasEdificio.size()), (int)salidasEdificio.size() - 1);
        aplicarBloqueo(s, g, salidasEdificio[k], true);
        s.bloqueosEscenario.push_back(salidasEdificio[k]);
    }

    // Escombros caídos contra uno de los dos muros del pasillo, lejos de las puertas y entre sí.
    int pasillo = -1;
    for (int a = 0; a < (int)g.ambientes.size(); a++)
        if (g.ambientes[a].nombre == "Pasillo") pasillo = a;
    if (pasillo < 0) return;
    const AmbienteNav& p = g.ambientes[pasillo];
    const float medioMuro = 0.075f;  // medio espesor del muro
    for (int k = 0; k < nEscombros; k++) {
        for (int intento = 0; intento < 50; intento++) {
            Escombro e;
            e.radio = azar(s.rngEscenario, 0.35f, 0.6f);
            float lado = azar(s.rngEscenario, 0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;  // muro z0 o z1
            float zMuro = lado > 0 ? p.z1 : p.z0;
            e.centro = { azar(s.rngEscenario, p.x0 + 1.5f, p.x1 - 1.5f), zMuro - lado * (medioMuro + e.radio) };
            e.libre = { 0.0f, -lado };
            bool valido = true;
            for (const NodoNav& n : g.nodos)  // no tapar una puerta de ese muro
                if (n.tipo == TipoNodoNav::Puerta && std::fabs(n.pos.z - zMuro) < 0.05f &&
                    std::fabs(n.pos.x - e.centro.x) < e.radio + n.ancho / 2.0f + 0.6f) valido = false;
            for (const Escombro& o : q.escombros)
                if (std::fabs(o.centro.x - e.centro.x) < o.radio + e.radio + 1.0f) valido = false;
            if (valido) { q.escombros.push_back(e); break; }
        }
    }
}
