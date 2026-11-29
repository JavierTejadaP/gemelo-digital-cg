// Tipos comunes del camino de una orden (texto hoy; voz e IA después):
//   texto -> intérprete (de prueba o IA) -> JSON -> VALIDADOR -> Comandos -> cola -> motor -> respuesta
// El JSON es el contrato (docs/esquema_comandos.json):
//   { "ordenes": [ { "intencion": "...", "parametros": { ... }, "confianza": 0.0..1.0 }, ... ] }
// Una frase puede traer varias órdenes ("detente, cancela y dime tu posición"): se ejecutan en orden.
#pragma once
#include <string>
#include <vector>

#include "simulacion/comandos.h"

// Dato que pide ConsultarEstado (Comando::entero).
// Riesgo: quiénes corren más peligro (calculado por el motor). EscenarioEnCurso: se pidió un escenario
// que ya está corriendo (el docente lo activó): se informa el dato real en vez de rechazar la frase.
enum class DatoEstado { General = 0, Atrapados = 1, Evacuados = 2, Visibilidad = 3, Riesgo = 4, EscenarioEnCurso = 5 };

// Una orden que pasó el validador: el Comando listo para la cola y lo que hace falta para responder.
struct OrdenValidada {
    std::string intencion;   // la del JSON ("moverse", "seguir", ...)
    std::string parametros;  // los parámetros del JSON, como texto (para el panel y el CSV)
    Comando cmd;             // con nombres ya convertidos a índices del grafo
    std::string nota;        // decisión del validador que hay que contar (p. ej. "tomé el más cercano")
    bool explicar = false;   // moverse/seguir: explicar por qué esa ruta
};

struct ResultadoValidacion {
    bool ok = false;
    std::string motivo;                 // por qué se rechazó (vacío si ok)
    std::vector<OrdenValidada> ordenes; // solo si ok: TODAS son válidas (no se ejecuta a medias)
};

// Minúsculas y sin tildes (UTF-8): "Dirígete al Laboratorio" -> "dirigete al laboratorio".
std::string normalizar(const std::string& texto);
