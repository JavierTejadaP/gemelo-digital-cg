// Panel "Ordenes": voz (pulsar para hablar, nivel del micrófono, transcripción y confianza, leer
// en voz alta, repetir, cancelar) y caja de texto (modo de prueba). Debajo, todo lo que pasó con
// la última orden: texto reconocido, intención, parámetros, validador, latencia y respuesta.
#pragma once
#include "voz/ordenes.h"
#include "voz/voz.h"

void dibujarPanelOrdenes(EstadoOrdenes& e, EstadoVoz& v, const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                         ColaComandos& cola, float t);
