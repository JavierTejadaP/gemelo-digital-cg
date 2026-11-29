#include "visemas/visemas.h"

#include <algorithm>
#include <cmath>

#include "audio/audio.h"

// Tabla de formas (apertura de mandíbula, ancho de labios, adelantamiento). Valores elegidos
// mirando a una persona hablar: la "a" abre más; "o" y "u" redondean y adelantan; "e" e "i"
// estiran; "m/b/p" cierran; "f" casi cierra (labio inferior contra los dientes).
FormaBoca formaDe(Visema v)
{
    switch (v) {
    case Visema::A:      return { 1.00f, 1.00f, 0.0f };
    case Visema::E:      return { 0.55f, 1.12f, 0.0f };
    case Visema::I:      return { 0.30f, 1.18f, 0.0f };
    case Visema::O:      return { 0.70f, 0.78f, 0.6f };
    case Visema::U:      return { 0.35f, 0.68f, 1.0f };
    case Visema::MBP:    return { 0.00f, 0.95f, 0.0f };
    case Visema::FV:     return { 0.12f, 1.00f, 0.0f };
    case Visema::Dental: return { 0.25f, 1.05f, 0.0f };
    case Visema::CH:     return { 0.20f, 0.85f, 0.5f };
    case Visema::K:      return { 0.35f, 1.00f, 0.0f };
    default:             return { 0.00f, 1.00f, 0.0f };
    }
}

const char* nombreVisema(Visema v)
{
    static const char* n[] = { "reposo", "A", "E", "I", "O", "U", "M/B/P", "F", "T/D/N/L/S/R", "CH/LL/Y/Ñ", "K/G/J" };
    return n[(int)v];
}

// UTF-8 -> letras (códigos Unicode) en minúscula. Solo hace falta para las tildes y la ñ.
static std::vector<char32_t> letras(const std::string& s)
{
    std::vector<char32_t> r;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        char32_t u = c;
        int largo = 1;
        if (c >= 0xC0 && c < 0xE0 && i + 1 < s.size()) { u = ((c & 0x1F) << 6) | (s[i + 1] & 0x3F); largo = 2; }
        else if (c >= 0xE0 && c < 0xF0 && i + 2 < s.size()) { u = ((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F); largo = 3; }
        else if (c >= 0xF0) largo = 4;
        if (u >= 'A' && u <= 'Z') u += 32;
        if (u >= 0xC0 && u <= 0xDE) u += 0x20;   // Á É Í Ó Ú Ñ Ü -> minúscula
        r.push_back(u);
        i += largo;
    }
    return r;
}

static bool esVocalEI(char32_t c) { return c == U'e' || c == U'i' || c == U'\u00E9' || c == U'\u00ED'; }
static bool esVocal(char32_t c)
{
    return esVocalEI(c) || c == U'a' || c == U'o' || c == U'u' || c == U'\u00E1' || c == U'\u00F3' || c == U'\u00FA' || c == U'\u00FC';
}

std::vector<Visema> visemasDeTexto(const std::string& texto)
{
    std::vector<char32_t> s = letras(texto);
    std::vector<Visema> r;
    auto poner = [&](Visema v) { if (r.empty() || r.back() != v) r.push_back(v); };  // sin repetir seguidos
    for (size_t i = 0; i < s.size(); i++) {
        char32_t c = s[i], sig = i + 1 < s.size() ? s[i + 1] : 0, sig2 = i + 2 < s.size() ? s[i + 2] : 0;
        switch (c) {
        case U'a': case U'\u00E1': poner(Visema::A); break;
        case U'e': case U'\u00E9': poner(Visema::E); break;
        case U'i': case U'\u00ED': poner(Visema::I); break;
        case U'o': case U'\u00F3': poner(Visema::O); break;
        case U'u': case U'\u00FA': case U'\u00FC': case U'w': poner(Visema::U); break;
        case U'y': poner(esVocal(sig) ? Visema::CH : Visema::I); break;   // "ya" vs "y", "hoy"
        case U'm': case U'b': case U'p': case U'v': poner(Visema::MBP); break;  // en castellano b = v
        case U'f': poner(Visema::FV); break;
        case U'c':
            if (sig == U'h') { poner(Visema::CH); i++; }
            else poner(esVocalEI(sig) ? Visema::Dental : Visema::K);       // "ce/ci" suena s; "ca" suena k
            break;
        case U'q': poner(Visema::K); if (sig == U'u') i++; break;          // la u de "que" no suena
        case U'g': poner(Visema::K); if (sig == U'u' && esVocalEI(sig2)) i++; break;  // "gue", "gui"
        case U'l': if (sig == U'l') { poner(Visema::CH); i++; } else poner(Visema::Dental); break;
        case U'r': if (sig == U'r') i++; poner(Visema::Dental); break;
        case U'\u00F1': poner(Visema::CH); break;
        case U'j': case U'k': case U'x': poner(Visema::K); break;
        case U't': case U'd': case U'n': case U's': case U'z': poner(Visema::Dental); break;
        case U'.': case U',': case U';': case U':': case U'?': case U'!': poner(Visema::Reposo); break;
        default: break;  // h muda, espacios, números
        }
    }
    return r;
}

void prepararPista(const std::string& texto, const std::vector<float>& x, PistaLabial& p)
{
    p = PistaLabial();
    const size_t n = (size_t)(DT_RMS * FRECUENCIA_MIC);  // 160 muestras = 10 ms
    for (size_t i = 0; i + n <= x.size(); i += n) {
        double s = 0.0;
        for (size_t k = 0; k < n; k++) s += x[i + k] * x[i + k];
        p.rms.push_back((float)std::sqrt(s / n));
    }
    p.duracion = (float)x.size() / FRECUENCIA_MIC;
    for (float r : p.rms) p.rmsMax = std::max(p.rmsMax, r);
    if (p.rmsMax <= 0.0f) return;
    // Tramo con voz: primer y último bloque con más del 6 % de la energía máxima.
    int ini = -1, fin = -1;
    for (int k = 0; k < (int)p.rms.size(); k++)
        if (p.rms[k] > 0.06f * p.rmsMax) { if (ini < 0) ini = k; fin = k + 1; }
    p.inicio = ini * DT_RMS;
    p.fin = fin * DT_RMS;
    // Reparto de los visemas en ese tramo, proporcional a su peso.
    std::vector<Visema> vs = visemasDeTexto(texto);
    auto peso = [](Visema v) {
        if (v == Visema::Reposo) return 1.5f;   // pausa de una coma o un punto
        if (v >= Visema::A && v <= Visema::U) return 1.0f;
        return 0.55f;                           // consonante: más corta que una vocal
    };
    // u = posición de cada visema de 0 a 1 según los pesos acumulados (centro del visema).
    float total = 0.0f;
    for (Visema v : vs) total += peso(v);
    std::vector<float> u;
    float acum = 0.0f;
    for (Visema v : vs) {
        u.push_back((acum + peso(v) / 2) / total);
        acum += peso(v);
    }
    // Silencios REALES del audio: 80 ms o más por debajo del umbral, dentro del tramo con voz.
    std::vector<float> silencios;   // centro de cada silencio (s)
    for (int k = ini, k0 = -1; k < fin; k++) {
        bool bajo = p.rms[k] <= 0.06f * p.rmsMax;
        if (bajo && k0 < 0) k0 = k;
        if (!bajo && k0 >= 0) {
            if (k - k0 >= 8) silencios.push_back((k0 + k) / 2.0f * DT_RMS);
            k0 = -1;
        }
    }
    // Anclas (u, t): el inicio y el fin de la voz, y cada coma o punto enganchado al silencio real más
    // cercano a donde lo puso el reparto (a menos de 0.6 s y siempre hacia adelante).
    std::vector<glm::vec2> anclas = { { 0.0f, p.inicio } };
    for (size_t i = 0; i < vs.size(); i++) {
        if (vs[i] != Visema::Reposo) continue;
        float tEst = p.inicio + u[i] * (p.fin - p.inicio), mejor = 0.6f, tSil = -1.0f;
        for (float c : silencios)
            if (c > anclas.back().y && std::abs(c - tEst) < mejor) { mejor = std::abs(c - tEst); tSil = c; }
        if (tSil > 0.0f) anclas.push_back({ u[i], tSil });
    }
    anclas.push_back({ 1.0f, p.fin });
    // Entre dos anclas el reparto es lineal (u -> t por tramos).
    p.marcas.push_back({ std::max(0.0f, p.inicio - 0.05f), Visema::Reposo });
    size_t a = 0;
    for (size_t i = 0; i < vs.size(); i++) {
        while (a + 2 < anclas.size() && u[i] > anclas[a + 1].x) a++;
        const glm::vec2 &A = anclas[a], &B = anclas[a + 1];
        float t = A.y + (u[i] - A.x) / std::max(1e-6f, B.x - A.x) * (B.y - A.y);
        p.marcas.push_back({ t, vs[i] });
    }
    p.anclas = (int)anclas.size() - 2;
    p.marcas.push_back({ p.fin + 0.05f, Visema::Reposo });
}

bool prepararPista(const std::string& texto, const std::string& rutaWav, PistaLabial& p, std::string& error)
{
    std::vector<float> x;
    if (!leerWav16k(rutaWav, x, error)) return false;
    prepararPista(texto, x, p);
    return true;
}

float energiaEn(const PistaLabial& p, float t)
{
    if (p.rms.empty() || p.rmsMax <= 0.0f) return 0.0f;
    float k = t / DT_RMS - 0.5f;   // cada valor es el centro de su bloque de 10 ms
    int k0 = std::clamp((int)std::floor(k), 0, (int)p.rms.size() - 1);
    int k1 = std::min(k0 + 1, (int)p.rms.size() - 1);
    float u = std::clamp(k - (float)k0, 0.0f, 1.0f);
    return ((1 - u) * p.rms[k0] + u * p.rms[k1]) / p.rmsMax;
}

Visema visemaEn(const PistaLabial& p, float t)
{
    Visema v = Visema::Reposo;
    float mejor = 1e9f;
    for (const MarcaVisema& m : p.marcas)
        if (std::abs(m.t - t) < mejor) { mejor = std::abs(m.t - t); v = m.v; }
    return v;
}

FormaBoca bocaEn(const PistaLabial& p, float t, bool sincronizada, bool usarEnergia)
{
    if (t < 0.0f || t > p.duracion) return {};
    if (!sincronizada)   // abrir y cerrar a intervalos fijos, sin mirar el texto ni el audio
        return { 0.4f * (1.0f - std::cos(6.2831853f * 4.0f * t)), 1.0f, 0.0f };
    if (p.marcas.empty()) return {};
    // Marcas vecinas: a (antes de t) y b (después). u = cuánto se avanzó de a hacia b.
    auto it = std::upper_bound(p.marcas.begin(), p.marcas.end(), t,
                               [](float x, const MarcaVisema& m) { return x < m.t; });
    if (it == p.marcas.begin()) return formaDe(it->v);
    if (it == p.marcas.end()) return formaDe(p.marcas.back().v);
    const MarcaVisema& a = *(it - 1);
    const MarcaVisema& b = *it;
    float u = (t - a.t) / (b.t - a.t);
    float s = u * u * (3.0f - 2.0f * u);     // smoothstep: sale y llega con velocidad 0 (sin saltos)
    FormaBoca fa = formaDe(a.v), fb = formaDe(b.v), f;
    f.apertura = fa.apertura + (fb.apertura - fa.apertura) * s;
    f.ancho = fa.ancho + (fb.ancho - fa.ancho) * s;
    f.adelante = fa.adelante + (fb.adelante - fa.adelante) * s;
    // Energía del audio en t: si calla, la boca vuelve a reposo (e = 1 con 30 % de la energía máxima).
    float e = usarEnergia ? std::clamp(energiaEn(p, t) / 0.3f, 0.0f, 1.0f) : 1.0f;
    f.apertura *= e;
    f.ancho = 1.0f + (f.ancho - 1.0f) * e;
    f.adelante *= e;
    return f;
}

BocaAvatar medirBoca(const ModeloAvatar& m)
{
    BocaAvatar b;
    for (int n = 0; n < (int)m.nodos.size(); n++)
        if (m.nodos[n].nombre == "mandibula" && m.nodos[n].hueso >= 0) b.nodo = n;
    if (b.nodo < 0) return b;
    // B = (B^-1)^-1: del sistema del hueso en reposo al de la malla. Su columna 3 es la
    // articulación (ATM). esqueleto_avatar.py la puso a 0.905·h y la línea de la boca a 0.880·h.
    glm::mat4 B = glm::inverse(m.invBind[m.nodos[b.nodo].hueso]);
    glm::vec3 atm(B[3]);
    float h = atm.y / 0.905f;
    b.centro = glm::vec3(atm.x, atm.y - 0.025f * h, atm.z);
    b.radio = glm::vec2(0.028f * h, 0.020f * h);   // ~5 cm a cada lado, ~3.5 cm arriba y abajo
    b.zCara = atm.z + 0.03f * h;                   // delante del centro de la cabeza
    return b;
}

void abrirMandibula(const ModeloAvatar& m, const BocaAvatar& b, std::vector<TRS>& local, float apertura)
{
    if (b.nodo < 0 || apertura <= 0.0f) return;
    // Orientación de la mandíbula en el MODELO: q = r_raíz · ... · r_padre · r_mandíbula.
    glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
    for (int n = b.nodo; n >= 0; n = m.nodos[n].padre) q = local[n].r * q;
    // El eje X del modelo, escrito en el sistema local del hueso: eje_local = q^-1 · X.
    glm::vec3 eje = glm::normalize(glm::conjugate(q) * glm::vec3(1.0f, 0.0f, 0.0f));
    local[b.nodo].r = local[b.nodo].r * glm::angleAxis(glm::radians(GRADOS_MANDIBULA * apertura), eje);
}
