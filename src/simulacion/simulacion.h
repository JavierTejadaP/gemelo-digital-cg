// Simulación de evacuación: agentes con máquina de estados que siguen su ruta A* hasta una
// salida. Corre con PASO FIJO (DT_SIM = 1/60 s) separado del render: el bucle principal le
// pasa el tiempo real de cada cuadro y la simulación lo consume en pasos iguales.
//
// Las posiciones se expresan en el sistema del piso 3. Su suelo es y = 0.
// Para dibujar: p_mundo = M_piso · p_piso, con M_piso = T(0, elevacion, 0).
#pragma once
#include <random>
#include <string>
#include <vector>
#include <glm/glm.hpp>

#include "navegacion/grafo_nav.h"
#include "simulacion/comandos.h"

const float DT_SIM = 1.0f / 60.0f;  // paso fijo de la simulación: 60 Hz
const float RADIO_AGENTE = 0.25f;   // m (cilindro de 0.5 m de diámetro)
const float ALTO_AGENTE = 1.70f;    // m (solo para dibujar)

// Normal --(alarma)--> Alerta --(pasa su tiempo de reacción)--> Evacuando
// Normal --(sismo)--> Protegiendose --(termina el temblor)--> Alerta
// Evacuando <--> Esperando (puerta llena / sin ruta)
// Evacuando --(escalera)--> Bajando --(salida del edificio)--> Evacuado
enum class EstadoAgente { Normal, Protegiendose, Alerta, Evacuando, Esperando, Bajando, Evacuado };
const int N_ESTADOS = 7;

inline bool enPisoInicial(EstadoAgente e)
{
    return e != EstadoAgente::Bajando && e != EstadoAgente::Evacuado;
}

enum class Escenario { Evacuacion, Incendio, Sismo };

struct Agente {
    glm::vec2 pos{ 0.0f };          // (x, z) en el sistema del piso 3
    float altura = 0.0f;            // y en ese mismo sistema, negativo durante la bajada
    glm::vec3 posicionEnPiso() const { return {pos.x, altura, pos.y}; }
    EstadoAgente estado = EstadoAgente::Normal;
    float velocidadDeseada = 1.3f;  // m/s, sorteada alrededor de 1.3
    float tiempoReaccion = 0.0f;    // s desde la alarma hasta empezar a moverse (sorteado)
    int ambienteInicial = -1;
    std::vector<int> ruta;          // nodos del grafo desde el primero después del origen hasta la salida
    int siguiente = 0;              // índice (en ruta) del nodo al que va ahora
    bool cruzando = false;          // acaba de llegar a una puerta: primero va al punto de cruce
    glm::vec2 cruce{ 0.0f };        // 0.6 m al otro lado de la puerta, perpendicular al muro
    bool sinRuta = false;           // todas las salidas bloqueadas: espera parado
    int salida = -1;                // nodo Salida que alcanzó
    float tiempoEvacuacion = -1.0f; // s desde la alarma hasta salir
    int contactos = 0;              // veces que tocó a otro agente
    float exposicionHumo = 0.0f;    // ∫ humo dt mientras estuvo en el piso (s con humo = 1)
};

// Congestión de una puerta (una entrada por nodo del grafo; solo se usan las puertas).
struct CongestionPuerta {
    int colaMax = 0;           // máximo de agentes esperándola a la vez
    float esperaTotal = 0.0f;  // suma de lo que esperaron todos (agente·segundo)
};

// Celda de fuego/humo: un rectángulo del piso. Cada habitación es una celda; el Pasillo se parte
// en tramos de ~5 m a lo largo de X (SOLO para el fuego: el grafo de navegación no cambia).
struct CeldaFuego {
    std::string nombre;          // "Aula3", "Pasillo[0]", "Pasillo[1]", ...
    int ambiente;                // ambiente del JSON al que pertenece
    float x0, z0, x1, z1;        // rectángulo en el plano XZ del piso
    std::vector<int> aberturas;  // puertas, pasos y escaleras del grafo que están en esta celda
};

// Incendio por celdas. Ver escenarios.cpp para el modelo.
struct Incendio {
    bool activo = false;
    int foco = -1;                   // CELDA donde empieza
    float tPropagacion = 45.0f;      // s: lo que tarda una celda en arder del todo y contagiar
    float umbral = 0.5f;             // intensidad desde la que se bloquean sus aberturas
    std::vector<CeldaFuego> celdas;
    std::vector<std::vector<int>> vecinos;  // celdas que comparten una abertura, o tramos contiguos
    std::vector<char> encendido, exterior;  // exterior = terraza (el humo se ventila)
    std::vector<double> tIgnicion;   // instante en que se encendió cada celda
    std::vector<float> intensidad;   // 0..1, por celda
    std::vector<float> humo;         // 0..1, por celda
    float tPrimerBloqueo = -1.0f;    // s desde la alarma hasta la primera abertura bloqueada
};

// Escombro caído contra un muro del pasillo (círculo en el plano XZ).
struct Escombro {
    glm::vec2 centro;
    float radio;
    glm::vec2 libre;  // dirección unitaria hacia el lado libre del pasillo (para esquivarlo)
};

struct Sismo {
    bool activo = false;
    float duracion = 15.0f;          // s que dura el temblor (los agentes se protegen)
    std::vector<Escombro> escombros;
};

// Avatar principal: el que recibe las órdenes de voz/texto. No es un agente de la evacuación
// (no tiene tiempo de reacción ni empuja a otros: simplificación declarada). Camina por el grafo
// de navegación a VEL_AVATAR sin atravesar muros ni muebles.
const float VEL_AVATAR = 1.3f;  // m/s
enum class ModoAvatar { Quieto, Yendo, Siguiendo };

struct AvatarPrincipal {
    glm::vec2 pos{ 8.0f, 0.0f };      // (x, z) en el sistema del piso: en el pasillo, 3 m más allá
                                      // del avatar de prueba (que está en x = 5)
    glm::vec2 direccionManual{ 0.0f };  // (x, z) en el piso, mientras se mantienen las teclas
    ModoAvatar modo = ModoAvatar::Quieto;
    std::vector<glm::vec2> puntos;    // ruta: nodos del grafo y, al final, el destino exacto
    std::vector<int> nodosRuta;       // los mismos nodos (para saber si un bloqueo la corta)
    int siguiente = 0;                // índice (en puntos) del punto al que va ahora
    int agenteSeguido = -1;
    float tReplanificar = 0.0f;       // al seguir: s que faltan para recalcular la ruta al agente
    float longitudRuta = 0.0f;        // m de la última ruta calculada
    float recorrido = 0.0f;           // m caminados desde la última orden de movimiento
    std::string orden;                // orden de movimiento en curso ("" = ninguna)
    std::string aviso;                // algo que pasó solo (llegó, el seguido salió)
};

// Resultado de aplicar un comando con id > 0 (órdenes de voz/texto): lo lee la respuesta.
struct Ejecucion {
    int id;
    TipoComando tipo;
    bool ok;            // false = el motor no pudo hacerlo (p. ej. ya no hay ruta)
    std::string nota;   // qué hizo o por qué no
};

struct Simulacion {
    // Configuración del último Reiniciar
    int nAgentes = 50;
    unsigned semilla = 1;
    std::mt19937 rng;              // TODO lo aleatorio de los agentes sale de aquí
    std::mt19937 rngEscenario;     // lo aleatorio del escenario (foco, bloqueos, escombros); misma semilla

    // Reloj
    bool pausa = false;
    float velocidad = 1.0f;        // x1, x2, x4: cuánto tiempo simulado por segundo real
    double acumulador = 0.0;       // tiempo simulado pendiente de consumir en pasos de DT_SIM
    long pasos = 0;
    double tiempo = 0.0;           // tiempo simulado = pasos · DT_SIM
    bool alarma = false;
    double tAlarma = 0.0;          // inicio del escenario (las métricas de tiempo se miden desde aquí)
    double tInicioReaccion = 0.0;  // desde aquí corre el tiempo de reacción (en el sismo: al terminar)

    Escenario escenario = Escenario::Evacuacion;
    Incendio incendio;
    Sismo sismo;
    std::vector<int> bloqueosEscenario;  // nodos que bloqueó el escenario (se liberan al Reiniciar)

    std::vector<Agente> agentes;
    int contactos = 0;                          // inicios de contacto entre dos agentes
    std::vector<std::vector<char>> enContacto;  // [i][j]: ¿se están tocando ahora?
    std::vector<CongestionPuerta> congestion;   // indexada por nodo del grafo
    bool cambioBloqueos = false;   // se aplicó un bloqueo: el panel de navegación debe recalcular

    AvatarPrincipal avatar;
    std::vector<Ejecucion> ejecutados;  // órdenes ya aplicadas (las saca el módulo de órdenes)
    // Luces pedidas por orden (grupo 0 = principales, 1 = emergencia; encender): el render (main)
    // las aplica a su Iluminacion y vacía la lista. La simulación no sabe dibujar luces.
    std::vector<std::pair<int, bool>> lucesPendientes;
};

// Crea N agentes repartidos en aulas, laboratorios y oficinas (estado Normal). Libera los
// bloqueos que puso el escenario anterior (los manuales se mantienen).
void reiniciarSimulacion(Simulacion& s, GrafoNav& g, int n, unsigned semilla);

// Se llama una vez por cuadro con el tiempo real transcurrido. Suma dtReal·velocidad al
// acumulador y ejecuta tantos pasos de DT_SIM como quepan; al inicio de cada paso se aplican
// los comandos de la cola. En pausa no avanza el tiempo, pero sí atiende los comandos.
void actualizarSimulacion(Simulacion& s, GrafoNav& g, ColaComandos& cola, float dtReal);

// Un paso fijo: estados, velocidad (ruta + separación), movimiento contra muros, contactos.
void pasoSimulacion(Simulacion& s, GrafoNav& g, float dt);

// Aplica un comando (lo usa actualizarSimulacion; público para las pruebas).
void aplicarComando(Simulacion& s, GrafoNav& g, const Comando& c);

// Bloquea o desbloquea una abertura y hace recalcular a los agentes afectados.
void aplicarBloqueo(Simulacion& s, GrafoNav& g, int nodo, bool bloquear);

// Número al azar en [a, b) desde mt19937 (igual con cualquier compilador).
float azar(std::mt19937& rng, float a, float b);

// ¿Es un aula, laboratorio u oficina? (por el prefijo del nombre en el JSON)
bool esOcupable(const std::string& nombreAmbiente);

// Ruta del avatar desde 'desde' hasta el punto 'hasta' (sistema del piso): A* hasta el nodo del
// ambiente de 'hasta' que lo ve y deja el camino más corto, y luego recto hasta 'hasta'.
// Devuelve false si no hay ruta. Sirve también para planificar sin mover a nadie.
bool rutaAPunto(const GrafoNav& g, glm::vec2 desde, glm::vec2 hasta, std::vector<glm::vec2>& puntos,
                std::vector<int>& nodos, float& longitud);

// Ambiente que contiene p; si quedó justo fuera (por centímetros), el más cercano a < 0.5 m.
int ambienteCercano(const GrafoNav& g, glm::vec2 p);

const char* nombreEstado(EstadoAgente e);
const char* nombreEscenario(Escenario e);
