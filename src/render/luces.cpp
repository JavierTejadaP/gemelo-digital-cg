#include "luces.h"

#include <cmath>
#include <string>
#include <glm/gtc/type_ptr.hpp>

Iluminacion::Iluminacion()
{
    puntuales[0].posicion = {2.0f, 1.5f, 2.0f};
    puntuales[0].color = {1.0f, 0.85f, 0.6f};   // cálida
    puntuales[1].posicion = {-2.0f, 1.5f, -3.0f};
    puntuales[1].color = {0.5f, 0.7f, 1.0f};    // fría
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
    il.ambiente = glm::vec3(0.03f);  // ambiente mínimo: se distinguen las siluetas
}

LuzPuntual luzEmergencia(int i, float t)
{
    static const glm::vec3 pos[N_EMERGENCIA] = {
        {-5.0f, 2.0f, 3.0f}, {5.0f, 2.0f, 3.0f}, {5.0f, 2.0f, -7.0f}, {-5.0f, 2.0f, -7.0f},
    };
    LuzPuntual l;
    l.posicion = pos[i];
    l.color = {1.0f, 0.05f, 0.05f};
    l.kc = 1.0f; l.kl = 0.22f; l.kq = 0.20f;  // alcance corto (unas 20 unidades)
    // Parpadeo: onda cuadrada de 1 Hz; las luces pares y las impares van desfasadas medio ciclo.
    bool primeraMitad = std::fmod(t, 1.0f) < 0.5f;
    l.encendida = (i % 2 == 0) ? primeraMitad : !primeraMitad;
    l.intensidad = 2.0f;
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
    uni(p, b + "color", l.color);
    uni(p, b + "intensidad", l.intensidad);
    uni(p, b + "kc", l.kc);
    uni(p, b + "kl", l.kl);
    uni(p, b + "kq", l.kq);
}

void enviarLuces(GLuint p, const Iluminacion& il, const glm::vec3& ojo, float t)
{
    uni(p, "uOjo", ojo);
    uni(p, "uAmbiente", il.ambiente);
    uni(p, "uBrillo", il.brillo);
    uni(p, "uEspecular", il.especular);

    uni(p, "uDireccional.encendida", (int)il.direccional.encendida);
    uni(p, "uDireccional.direccion", il.direccional.direccion);
    uni(p, "uDireccional.color", il.direccional.color);
    uni(p, "uDireccional.intensidad", il.direccional.intensidad);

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
    uni(p, "uFocal.color", f.color);
    uni(p, "uFocal.intensidad", f.intensidad);
    uni(p, "uFocal.kc", f.kc);
    uni(p, "uFocal.kl", f.kl);
    uni(p, "uFocal.kq", f.kq);
    // El shader compara cosenos (más barato que acos por píxel): cos baja al crecer el ángulo.
    uni(p, "uFocal.cosInterno", std::cos(glm::radians(f.anguloInterno)));
    uni(p, "uFocal.cosExterno", std::cos(glm::radians(f.anguloExterno)));
}
