// Rendimiento del render: FPS y milisegundos por cuadro, promediados en ventanas de 1 s.
// El peor cuadro de la ventana importa tanto como el promedio: un tirón de 80 ms se nota aunque
// el promedio sea de 60 FPS.
#pragma once

struct MedidorFPS {
    float acumulado = 0.0f, peorActual = 0.0f;  // de la ventana en curso
    int cuadros = 0;
    float fps = 0.0f, msMedio = 0.0f, msPeor = 0.0f;  // de la última ventana completa
    bool nuevo = false;                          // true justo en el cuadro en que se cerró una ventana
};

// Suma un cuadro de dt segundos; cada 1 s calcula fps = cuadros / tiempo y ms = 1000 · tiempo / cuadros.
inline void registrarCuadro(MedidorFPS& m, float dt)
{
    m.acumulado += dt;
    m.cuadros++;
    if (dt > m.peorActual) m.peorActual = dt;
    m.nuevo = m.acumulado >= 1.0f;
    if (!m.nuevo) return;
    m.fps = m.cuadros / m.acumulado;
    m.msMedio = 1000.0f * m.acumulado / m.cuadros;
    m.msPeor = 1000.0f * m.peorActual;
    m.acumulado = 0.0f;
    m.peorActual = 0.0f;
    m.cuadros = 0;
}
