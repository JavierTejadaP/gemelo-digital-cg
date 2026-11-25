// Panel "Ordenes": caja de texto para escribir una orden (modo de prueba, sin voz ni IA) y todo
// lo que pasó con ella: texto reconocido, intención, parámetros, resultado del validador,
// latencia y la respuesta armada con datos del motor.
#pragma once
#include "voz/ordenes.h"

void dibujarPanelOrdenes(EstadoOrdenes& e, const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                         ColaComandos& cola, float t);
