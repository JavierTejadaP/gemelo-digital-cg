// Cola de comandos (arquitectura del CLAUDE.md): el teclado, el panel y más adelante la voz
// NO cambian el estado de la simulación directamente. Generan el MISMO tipo de Comando y lo
// encolan; la simulación los aplica al inicio de cada paso, en el orden en que llegaron.
// La cola usa un mutex porque la voz correrá en otro hilo.
#pragma once
#include <deque>
#include <mutex>

enum class TipoComando {
    IniciarEvacuacion,  // suena la alarma: todos los agentes pasan de Normal a Alerta
    Reiniciar,          // nuevos agentes: entero = N, semilla = semilla aleatoria
    Pausar,
    Reanudar,
    CambiarVelocidad,   // real = factor de tiempo (1, 2 o 4)
    BloquearAbertura    // entero = nodo del grafo; bandera = true bloquea, false desbloquea
};

struct Comando {
    TipoComando tipo;
    int entero = 0;
    unsigned semilla = 0;
    float real = 1.0f;
    bool bandera = true;
};

// Atajos para armar cada comando.
inline Comando cmdIniciarEvacuacion() { return { TipoComando::IniciarEvacuacion }; }
inline Comando cmdPausar() { return { TipoComando::Pausar }; }
inline Comando cmdReanudar() { return { TipoComando::Reanudar }; }
inline Comando cmdReiniciar(int n, unsigned semilla)
{
    Comando c{ TipoComando::Reiniciar };
    c.entero = n;
    c.semilla = semilla;
    return c;
}
inline Comando cmdCambiarVelocidad(float factor)
{
    Comando c{ TipoComando::CambiarVelocidad };
    c.real = factor;
    return c;
}
inline Comando cmdBloquearAbertura(int nodo, bool bloquear)
{
    Comando c{ TipoComando::BloquearAbertura };
    c.entero = nodo;
    c.bandera = bloquear;
    return c;
}

class ColaComandos {
public:
    void encolar(const Comando& c)
    {
        std::lock_guard<std::mutex> candado(mutex_);
        cola_.push_back(c);
    }
    // Saca TODOS los comandos pendientes de una vez (la cola queda vacía).
    std::deque<Comando> sacarTodos()
    {
        std::lock_guard<std::mutex> candado(mutex_);
        std::deque<Comando> r;
        r.swap(cola_);
        return r;
    }

private:
    std::mutex mutex_;
    std::deque<Comando> cola_;
};
