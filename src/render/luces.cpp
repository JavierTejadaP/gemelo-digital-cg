#include "luces.h"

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
    // Luces dentro del piso 3 del edificio (piso en y = 6, techo en y = 9).
    LuzPuntual& c = puntuales[0];  // cálida, en el vestíbulo
    c.posicion = {3.0f, 8.5f, 0.0f};
    c.kl = 0.09f; c.kq = 0.032f;
    c.La = {0.05f, 0.04f, 0.03f};
    c.Ld = {1.0f, 0.85f, 0.6f};
    c.Ls = {1.0f, 0.85f, 0.6f};

    LuzPuntual& f = puntuales[1];  // fría, en el pasillo
    f.posicion = {20.0f, 8.5f, 0.0f};
    f.kl = 0.09f; f.kq = 0.032f;
    f.La = {0.02f, 0.03f, 0.05f};
    f.Ld = {0.5f, 0.7f, 1.0f};
    f.Ls = {0.5f, 0.7f, 1.0f};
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
    il.focal.encendida = false;
    il.emergencia = false;
    il.LaEscena = glm::vec3(0.03f);  // ambiental mínimo: se distinguen las siluetas
}

LuzPuntual luzEmergencia(int i, float t)
{
    static const glm::vec3 pos[N_EMERGENCIA] = {
        {3.0f, 8.6f, 0.0f}, {15.0f, 8.6f, 0.0f}, {30.0f, 8.6f, 0.0f}, {45.0f, 8.6f, 0.0f},  // vestíbulo y pasillo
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
