#include "luces.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <glm/gtc/type_ptr.hpp>

Material materialDeColor(const glm::vec3& color, float ks, float brillo)
{
    Material m;
    m.Ka = color;  // lo usual: el objeto refleja la ambiental con el mismo color que la difusa
    m.Kd = color;
    m.Ks = glm::vec3(ks);
    m.brillo = brillo;
    return m;
}

Iluminacion::Iluminacion()
{
    // Luces dentro del piso 3 del edificio (piso en y = 7.2, techo en y = 10.8).
    LuzPuntual& c = puntuales[0];  // cálida, en el vestíbulo
    c.posicion = {3.0f, 10.3f, 0.0f};
    c.kl = 0.09f; c.kq = 0.032f;
    c.La = {0.05f, 0.04f, 0.03f};
    c.Ld = {1.0f, 0.85f, 0.6f};
    c.Ls = {1.0f, 0.85f, 0.6f};

    LuzPuntual& f = puntuales[1];  // fría, en el pasillo
    f.posicion = {20.0f, 10.3f, 0.0f};
    f.kl = 0.09f; f.kq = 0.032f;
    f.La = {0.02f, 0.03f, 0.05f};
    f.Ld = {0.5f, 0.7f, 1.0f};
    f.Ls = {0.5f, 0.7f, 1.0f};

    // Fluorescentes del 3er piso (fotos y videos: tubos blancos en el pasillo y las aulas), a
    // 0.25 m bajo el techo (y = 10.8). 4 en el pasillo y 1 en el centro de Lab C, Info2, Info3 e Info5.
    const glm::vec3 pos[N_TECHO] = { {8, 10.55f, 0}, {18, 10.55f, 0}, {28, 10.55f, 0}, {40, 10.55f, 0},
                                     {7, 10.55f, -5.7f}, {18.3f, 10.55f, 5.7f}, {26.6f, 10.55f, 5.7f},
                                     {34.6f, 10.55f, 5.7f} };
    for (int i = 0; i < N_TECHO; i++) {
        techo[i].posicion = pos[i];
        techo[i].La = glm::vec3(0.02f);
        techo[i].Ld = techo[i].Ls = glm::vec3(0.75f, 0.73f, 0.68f);
        techo[i].kc = 1.0f; techo[i].kl = 0.25f; techo[i].kq = 0.15f;
    }
}

float atenuacion(float kc, float kl, float kq, float d)
{
    return 1.0f / (kc + kl * d + kq * d * d);
}

void aplicarApagon(Iluminacion& il)
{
    il.direccional.encendida = false;
    il.puntuales[0].encendida = false;
    il.puntuales[1].encendida = false;
    il.lucesTecho = false;
    il.focal.encendida = false;
    il.emergencia = false;
    il.LaEscena = glm::vec3(0.03f);  // ambiental mínimo: se distinguen las siluetas
    il.LaPiso = glm::vec3(0.0f);     // sin luces no hay rebote
}

LuzPuntual luzEmergencia(int i, float t)
{
    static const glm::vec3 pos[N_EMERGENCIA] = {
        {3.0f, 10.4f, 0.0f}, {15.0f, 10.4f, 0.0f}, {30.0f, 10.4f, 0.0f}, {45.0f, 10.4f, 0.0f},  // vestíbulo y pasillo
    };
    LuzPuntual l;
    l.posicion = pos[i];
    l.La = {0.05f, 0.0f, 0.0f};
    l.Ld = {2.0f, 0.1f, 0.1f};
    l.Ls = {2.0f, 0.1f, 0.1f};
    l.kc = 1.0f; l.kl = 0.22f; l.kq = 0.20f;  // alcance corto (unas 20 unidades)
    // Parpadeo: onda cuadrada de 1 Hz; las luces pares y las impares van desfasadas medio ciclo.
    bool primeraMitad = std::fmod(t, 1.0f) < 0.5f;
    l.encendida = (i % 2 == 0) ? primeraMitad : !primeraMitad;
    return l;
}

// Pequeñas ayudas para no repetir glGetUniformLocation en cada línea.
static void uni(GLuint p, const std::string& n, float v)            { glUniform1f(glGetUniformLocation(p, n.c_str()), v); }
static void uni(GLuint p, const std::string& n, int v)              { glUniform1i(glGetUniformLocation(p, n.c_str()), v); }
static void uni(GLuint p, const std::string& n, const glm::vec3& v) { glUniform3fv(glGetUniformLocation(p, n.c_str()), 1, glm::value_ptr(v)); }

static void enviarPuntual(GLuint p, int indice, const LuzPuntual& l)
{
    std::string b = "uPuntuales[" + std::to_string(indice) + "].";
    uni(p, b + "posicion", l.posicion);
    uni(p, b + "La", l.La);
    uni(p, b + "Ld", l.Ld);
    uni(p, b + "Ls", l.Ls);
    uni(p, b + "kc", l.kc);
    uni(p, b + "kl", l.kl);
    uni(p, b + "kq", l.kq);
}

void enviarLuces(GLuint p, const Iluminacion& il, const glm::vec3& ojo, float t)
{
    uni(p, "uOjo", ojo);
    uni(p, "uLaEscena", il.LaEscena);
    uni(p, "uLaPiso", il.LaPiso);

    const LuzDireccional& d = il.direccional;
    uni(p, "uDireccional.encendida", (int)d.encendida);
    uni(p, "uDireccional.direccion", d.direccion);
    uni(p, "uDireccional.La", d.La);
    uni(p, "uDireccional.Ld", d.Ld);
    uni(p, "uDireccional.Ls", d.Ls);

    // Puntuales: solo se envían las encendidas, juntas al inicio del arreglo.
    int n = 0;
    for (const LuzPuntual& l : il.puntuales)
        if (l.encendida) enviarPuntual(p, n++, l);
    if (il.lucesTecho)
        for (const LuzPuntual& l : il.techo) enviarPuntual(p, n++, l);
    if (il.emergencia)
        for (int i = 0; i < N_EMERGENCIA; i++) {
            LuzPuntual l = luzEmergencia(i, t);
            if (l.encendida) enviarPuntual(p, n++, l);
        }
    uni(p, "uNumPuntuales", n);

    const LuzFocal& f = il.focal;
    uni(p, "uFocal.encendida", (int)f.encendida);
    uni(p, "uFocal.posicion", f.posicion);
    uni(p, "uFocal.direccion", f.direccion);
    uni(p, "uFocal.La", f.La);
    uni(p, "uFocal.Ld", f.Ld);
    uni(p, "uFocal.Ls", f.Ls);
    uni(p, "uFocal.kc", f.kc);
    uni(p, "uFocal.kl", f.kl);
    uni(p, "uFocal.kq", f.kq);
    // El shader compara cosenos (más barato que acos por píxel): cos baja al crecer el ángulo.
    uni(p, "uFocal.cosInterno", std::cos(glm::radians(f.anguloInterno)));
    uni(p, "uFocal.cosExterno", std::cos(glm::radians(f.anguloExterno)));
}

void enviarMaterial(GLuint p, const Material& m)
{
    uni(p, "uMaterial.Ka", m.Ka);
    uni(p, "uMaterial.Kd", m.Kd);
    uni(p, "uMaterial.Ks", m.Ks);
    uni(p, "uMaterial.brillo", m.brillo);
    uni(p, "uMaterial.alfa", m.alfa);
}

// Luz que llega a un punto del suelo (normal N = +Y, material blanco Kd = Ka = 1, sin especular):
// lo mismo que calcula el shader, pero solo la parte ambiental y difusa. Se devuelve la luminancia
// (0.2126 R + 0.7152 G + 0.0722 B) promediada en los puntos y en dos instantes medio segundo
// aparte (así el parpadeo de emergencia cuenta las dos mitades del ciclo).
float iluminanciaPiso(const Iluminacion& il, const std::vector<glm::vec3>& puntos, float t)
{
    if (puntos.empty()) return 0.0f;
    const glm::vec3 N(0.0f, 1.0f, 0.0f);
    auto difusa = [&](const glm::vec3& p, const glm::vec3& pos, const glm::vec3& La, const glm::vec3& Ld, float at) {
        glm::vec3 L = glm::normalize(pos - p);
        return La + Ld * std::max(glm::dot(N, L), 0.0f) * at;
    };
    float suma = 0.0f;
    for (float instante : { t, t + 0.5f }) {
        for (const glm::vec3& p : puntos) {
            glm::vec3 E = il.LaEscena;
            const LuzDireccional& d = il.direccional;
            if (d.encendida) E += d.La + d.Ld * std::max(glm::dot(N, -glm::normalize(d.direccion)), 0.0f);
            std::vector<LuzPuntual> puntuales(il.puntuales, il.puntuales + 2);
            if (il.lucesTecho) puntuales.insert(puntuales.end(), il.techo, il.techo + N_TECHO);
            if (il.emergencia)
                for (int i = 0; i < N_EMERGENCIA; i++) puntuales.push_back(luzEmergencia(i, instante));
            for (const LuzPuntual& l : puntuales) {
                if (!l.encendida) continue;
                float dist = glm::length(l.posicion - p);
                E += difusa(p, l.posicion, l.La, l.Ld, atenuacion(l.kc, l.kl, l.kq, dist));
            }
            const LuzFocal& f = il.focal;
            if (f.encendida) {
                glm::vec3 L = glm::normalize(f.posicion - p);
                float cosTheta = glm::dot(-L, glm::normalize(f.direccion));
                float cosI = std::cos(glm::radians(f.anguloInterno)), cosE = std::cos(glm::radians(f.anguloExterno));
                float foco = std::clamp((cosTheta - cosE) / (cosI - cosE), 0.0f, 1.0f);
                float dist = glm::length(f.posicion - p);
                E += difusa(p, f.posicion, f.La, f.Ld, atenuacion(f.kc, f.kl, f.kq, dist) * foco);
            }
            suma += 0.2126f * E.r + 0.7152f * E.g + 0.0722f * E.b;
        }
    }
    return suma / (2.0f * puntos.size());
}
