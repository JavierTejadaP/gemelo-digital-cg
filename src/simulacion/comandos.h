// Cola de comandos (arquitectura del CLAUDE.md): el teclado, el panel y más adelante la voz
// NO cambian el estado de la simulación directamente. Generan el MISMO tipo de Comando y lo
// encolan; la simulación los aplica al inicio de cada paso, en el orden en que llegaron.
// La cola usa un mutex porque la voz correrá en otro hilo.
#pragma once
#include <deque>
#include <mutex>

enum class TipoComando {
    IniciarEvacuacion,  // escenario general: suena la alarma, todos pasan de Normal a Alerta
    IniciarIncendio,    // entero = ambiente del foco (-1 = al azar), real = T_prop (s), real2 = umbral
    IniciarSismo,       // real = duración (s), entero = puertas a bloquear, entero2 = escombros
    Reiniciar,          // nuevos agentes: entero = N, semilla = semilla aleatoria
    Pausar,
    Reanudar,
    CambiarVelocidad,   // real = factor de tiempo (1, 2 o 4)
    BloquearAbertura,   // entero = nodo del grafo; bandera = true bloquea, false desbloquea

    DireccionAvatar,    // real = X y real2 = Z del teclado (0, 0 al soltar)

    // ---- Órdenes al avatar principal (las 10 intenciones de 9.2 + Cancelar y Repetir) ----
    // Solo las arma el VALIDADOR de órdenes (src/voz/validador.cpp), con nombres ya resueltos
    // a índices del grafo. Las consultas no cambian nada: pasan por la cola para que se lean
    // en orden, después de las acciones que las preceden.
    Moverse,            // entero = nodo destino del grafo de navegación
    Detenerse,          // el avatar se queda quieto (la orden en curso queda guardada)
    Seguir,             // entero = agente a acompañar
    Inspeccionar,       // entero = nodo (puerta/paso/escalera) o -1; entero2 = ambiente o -1
    Localizar,          // entero = agente (-1 = el avatar); entero2 = ambiente o -1
    Evacuar,            // entero = escenario (0 general, 1 incendio, 2 sismo); entero2 = foco (-1 = al azar)
    BloquearRuta,       // como BloquearAbertura (entero = nodo, bandera = bloquear)
    ActivarLuces,       // entero = grupo (0 principales, 1 emergencia); bandera = encender
    ConsultarEstado,    // entero = dato (ver DatoEstado en src/voz/orden.h)
    CompararRutas,      // entero = ambiente origen (-1 = donde está el avatar); entero2 = nodo destino
                        // (-1 = salida más cercana); bandera = buscar también una alternativa
    Cancelar,           // anula la orden de movimiento en curso (ir o seguir)
    RepetirUltimaRespuesta
};

struct Comando {
    TipoComando tipo;
    int entero = 0;
    int entero2 = 0;
    unsigned semilla = 0;
    float real = 1.0f;
    float real2 = 0.0f;
    bool bandera = true;
    int id = 0;  // > 0 en las órdenes de voz/texto: así se sabe cuándo se ejecutó cada una
};

// Atajos para armar cada comando.
inline Comando cmdIniciarEvacuacion() { return { TipoComando::IniciarEvacuacion }; }
inline Comando cmdIniciarIncendio(int foco, float tPropagacion, float umbral)
{
    Comando c{ TipoComando::IniciarIncendio };
    c.entero = foco;
    c.real = tPropagacion;
    c.real2 = umbral;
    return c;
}
inline Comando cmdIniciarSismo(float duracion, int puertas, int escombros)
{
    Comando c{ TipoComando::IniciarSismo };
    c.real = duracion;
    c.entero = puertas;
    c.entero2 = escombros;
    return c;
}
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

inline Comando cmdDireccionAvatar(float x, float z)
{
    Comando c{ TipoComando::DireccionAvatar };
    c.real = x;
    c.real2 = z;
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
