#include "escenarios.h"

#include <algorithm>
#include <cmath>

// ---- Parámetros del humo (valores de demostración; declarados en el README) ----
static const float K_PRODUCCION = 0.05f;   // 1/s: un ambiente ardiendo al 100 % se llena de humo en 20 s
static const float K_DIFUSION = 0.02f;     // 1/s por cada conexión: el humo pasa al vecino más limpio
static const float K_VENTILACION = 0.2f;   // 1/s: en las terrazas (aire libre) el humo se va

// ======================= INCENDIO =======================
//
// Celdas = ambientes del JSON. Vecinos = ambientes que comparten una puerta, vano, reja o paso.
//
// Fuego: un ambiente que se enciende en t_ign arde con intensidad
//     I(t) = min(1, (t − t_ign) / T_prop)
// y cuando llega a 1 (en t_ign + T_prop) enciende a todos sus vecinos en ese instante exacto.
// Así el frente avanza un ambiente cada T_prop segundos: t_ign = T_prop · (saltos desde el foco).
//
// Humo (Euler explícito, mismo dt de la simulación), para cada ambiente i:
//     H_i ← H_i + dt · ( K_PRODUCCION·I_i + K_DIFUSION·Σ_vecinos (H_j − H_i) − K_VENTILACION·H_i·[terraza] )
// y se recorta a [0, 1]. Se calcula con los H del paso anterior para todos (no depende del orden).
//
// Bloqueo: si I_i ≥ umbral, todas las puertas, pasos y escaleras de ese ambiente se bloquean.

void iniciarIncendio(Simulacion& s, const GrafoNav& g, int foco, float tPropagacion, float umbral)
{
    const int A = (int)g.ambientes.size();
    Incendio& f = s.incendio;
    f = Incendio();
    f.activo = true;
    f.tPropagacion = std::clamp(tPropagacion, 5.0f, 600.0f);
    f.umbral = std::clamp(umbral, 0.05f, 1.0f);
    f.encendido.assign(A, 0);
    f.tIgnicion.assign(A, 0.0);
    f.intensidad.assign(A, 0.0f);
    f.humo.assign(A, 0.0f);
    f.exterior.assign(A, 0);
    f.vecinos.assign(A, {});
    for (int a = 0; a < A; a++) {
        f.exterior[a] = g.ambientes[a].nombre.rfind("Terraza", 0) == 0;
        for (int b = a + 1; b < A; b++) {
            bool comparten = false;
            for (int n : g.ambientes[a].nodos) {
                TipoNodoNav t = g.nodos[n].tipo;
                if (t != TipoNodoNav::Puerta && t != TipoNodoNav::Paso) continue;
                const std::vector<int>& nb = g.ambientes[b].nodos;
                if (std::find(nb.begin(), nb.end(), n) != nb.end()) { comparten = true; break; }
            }
            if (comparten) {
                f.vecinos[a].push_back(b);
                f.vecinos[b].push_back(a);
            }
        }
    }
    // Foco al azar (con la semilla del escenario) entre aulas, laboratorios y oficinas.
    if (foco < 0 || foco >= A) {
        std::vector<int> salas;
        for (int a = 0; a < A; a++)
            if (esOcupable(g.ambientes[a].nombre)) salas.push_back(a);
        if (salas.empty()) { f.activo = false; return; }
        int k = std::min((int)azar(s.rngEscenario, 0.0f, (float)salas.size()), (int)salas.size() - 1);
        foco = salas[k];
    }
    f.foco = foco;
    f.encendido[foco] = 1;
    f.tIgnicion[foco] = s.tiempo;
}

void actualizarIncendio(Simulacion& s, GrafoNav& g, float dt)
{
    Incendio& f = s.incendio;
    if (!f.activo) return;
    const int A = (int)g.ambientes.size();

    // 1) Contagio: un ambiente que ya ardió T_prop enciende a sus vecinos en t_ign + T_prop.
    //    Se repite por si en un mismo paso caben dos saltos (T_prop muy chico).
    bool cambio = true;
    while (cambio) {
        cambio = false;
        for (int a = 0; a < A; a++) {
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
    for (int a = 0; a < A; a++)
        f.intensidad[a] = f.encendido[a] ? (float)std::min(1.0, (s.tiempo - f.tIgnicion[a]) / f.tPropagacion) : 0.0f;

    // 3) Humo: producción + difusión entre vecinos − ventilación en terrazas.
    std::vector<float> nuevo(A);
    for (int i = 0; i < A; i++) {
        float cambioH = K_PRODUCCION * f.intensidad[i];
        for (int j : f.vecinos[i]) cambioH += K_DIFUSION * (f.humo[j] - f.humo[i]);
        if (f.exterior[i]) cambioH -= K_VENTILACION * f.humo[i];
        nuevo[i] = std::clamp(f.humo[i] + dt * cambioH, 0.0f, 1.0f);
    }
    f.humo = nuevo;

    // 4) Bloqueo de las aberturas de los ambientes que pasan el umbral.
    for (int a = 0; a < A; a++) {
        if (f.intensidad[a] < f.umbral) continue;
        for (int n : g.ambientes[a].nodos) {
            TipoNodoNav t = g.nodos[n].tipo;
            if (g.nodos[n].bloqueado || (t != TipoNodoNav::Puerta && t != TipoNodoNav::Paso && t != TipoNodoNav::Escalera))
                continue;
            aplicarBloqueo(s, g, n, true);
            if (std::find(s.bloqueosEscenario.begin(), s.bloqueosEscenario.end(), n) == s.bloqueosEscenario.end())
                s.bloqueosEscenario.push_back(n);
            if (f.tPrimerBloqueo < 0.0f) f.tPrimerBloqueo = (float)(s.tiempo - s.tAlarma);
        }
    }
}

float humoEn(const Simulacion& s, const GrafoNav& g, glm::vec2 p)
{
    if (!s.incendio.activo) return 0.0f;
    int a = ambienteEn(g, p.x, p.y);
    return a >= 0 ? s.incendio.humo[a] : 0.0f;
}

// ======================= SISMO =======================

void iniciarSismo(Simulacion& s, GrafoNav& g, float duracion, int nPuertas, int nEscombros)
{
    Sismo& q = s.sismo;
    q = Sismo();
    q.activo = true;
    q.duracion = std::clamp(duracion, 1.0f, 120.0f);

    // Puertas bloqueadas: se sortean nPuertas distintas (Fisher–Yates parcial).
    std::vector<int> puertas, escaleras;
    for (int n = 0; n < (int)g.nodos.size(); n++) {
        if (g.nodos[n].bloqueado) continue;
        if (g.nodos[n].tipo == TipoNodoNav::Puerta) puertas.push_back(n);
        if (g.nodos[n].tipo == TipoNodoNav::Escalera) escaleras.push_back(n);
    }
    nPuertas = std::clamp(nPuertas, 0, (int)puertas.size());
    for (int k = 0; k < nPuertas; k++) {
        int j = std::min(k + (int)azar(s.rngEscenario, 0.0f, (float)(puertas.size() - k)), (int)puertas.size() - 1);
        std::swap(puertas[k], puertas[j]);
        aplicarBloqueo(s, g, puertas[k], true);
        s.bloqueosEscenario.push_back(puertas[k]);
    }
    // Una escalera bloqueada.
    if (!escaleras.empty()) {
        int k = std::min((int)azar(s.rngEscenario, 0.0f, (float)escaleras.size()), (int)escaleras.size() - 1);
        aplicarBloqueo(s, g, escaleras[k], true);
        s.bloqueosEscenario.push_back(escaleras[k]);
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
