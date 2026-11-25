// Intérprete LOCAL de prueba (modalidad sin servicios externos, sección 1 y 9.5 del enunciado):
// reconoce las intenciones por palabras clave y sinónimos y devuelve el MISMO JSON que devolverá
// la IA (docs/esquema_comandos.json). No resuelve nombres ni calcula nada: eso lo hacen el
// validador y el motor. Si la IA falla o no hay internet, la app usa este.
#pragma once
#include <string>

// Texto de la orden (lo que se escribió o lo que reconozca el STT) -> JSON en texto.
std::string interpretarPrueba(const std::string& texto);
