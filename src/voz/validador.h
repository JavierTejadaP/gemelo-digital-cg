// VALIDADOR de órdenes (9.1 del enunciado): lo que devuelva el intérprete (de prueba o la IA) es
// solo TEXTO JSON; aquí se revisa y, si todo está bien, se convierte en Comandos. Nunca se ejecuta
// código que venga de la IA, y la IA no da posiciones ni rutas: solo nombres, que se buscan aquí.
//
// Revisa, en este orden: (1) esquema (claves, tipos, valores permitidos), (2) confianza mínima,
// (3) que los ambientes, aberturas y agentes existan en el grafo (y no sean ambiguos),
// (4) precondiciones (hay ruta, no hay ya un escenario, el agente sigue en el piso...) y
// (5) órdenes peligrosas (dejar el piso sin salidas). Si UNA orden falla, no se ejecuta ninguna.
#pragma once
#include <string>

#include "navegacion/grafo_nav.h"
#include "simulacion/simulacion.h"
#include "voz/orden.h"

const float CONFIANZA_MINIMA = 0.6f;  // por debajo, se pide repetir la orden
const int MAX_ORDENES = 5;            // una frase con más órdenes se rechaza (demasiado larga)

// hayRespuestaPrevia: para RepetirUltimaRespuesta (si no hay nada que repetir, se rechaza).
ResultadoValidacion validarOrdenes(const std::string& textoJson, const Simulacion& s, const GrafoNav& g,
                                   bool hayRespuestaPrevia);
