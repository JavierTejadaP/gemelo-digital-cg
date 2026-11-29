// Visemas (sincronización labial con el audio de Piper).
//
// Un VISEMA es la forma visible de la boca para un grupo de sonidos ("p", "b" y "m" se ven
// iguales: labios cerrados). Pasos:
//   1) texto -> lista de visemas (reglas del castellano escrito: "ch", "ll", "qu", "rr"...).
//   2) WAV -> envolvente de energía (RMS cada 10 ms): dónde hay voz y dónde silencio.
//   3) Alineación ESTIMADA: los visemas se reparten en el tramo con voz según su peso (vocal > consonante;
//      una coma o un punto es una pausa) y cada pausa se engancha al silencio real más cercano del
//      audio; entre esos anclajes el reparto es lineal. Cada visema queda con una marca de tiempo (s).
//   4) En cada cuadro, con el tiempo REAL del audio (cursor de miniaudio): se interpola entre las dos
//      marcas vecinas (suavizado = coarticulación) y se multiplica por la energía de ese instante
//      (si el audio calla, la boca se cierra).
// La forma de la boca mueve: la MANDÍBULA (rotación del hueso "mandibula") y los LABIOS (deformación
// de la malla en shaders/piel.vert: ancho y adelantamiento alrededor de la boca).
#pragma once
#include <string>
#include <vector>
#include <glm/glm.hpp>

#include "animacion/avatar.h"

enum class Visema { Reposo, A, E, I, O, U, MBP, FV, Dental, CH, K, Cantidad };

// apertura: 0 = mandíbula cerrada, 1 = abierta al máximo (GRADOS_MANDIBULA).
// ancho: factor del ancho de los labios (1 = normal; < 1 redondea "o", "u"; > 1 estira "e", "i").
// adelante: 0..1, cuánto se adelantan los labios (máximo ADELANTE_LABIOS_M).
struct FormaBoca {
    float apertura = 0.0f, ancho = 1.0f, adelante = 0.0f;
};
const float GRADOS_MANDIBULA = 18.0f;
const float ADELANTE_LABIOS_M = 0.012f;

FormaBoca formaDe(Visema v);
const char* nombreVisema(Visema v);
std::vector<Visema> visemasDeTexto(const std::string& textoUtf8);

struct MarcaVisema {
    float t = 0.0f;  // s desde el inicio del audio (centro del visema)
    Visema v = Visema::Reposo;
};

struct PistaLabial {
    std::vector<MarcaVisema> marcas;
    std::vector<float> rms;      // envolvente, un valor cada DT_RMS
    float rmsMax = 0.0f;
    float inicio = 0.0f, fin = 0.0f, duracion = 0.0f;  // tramo con voz y largo total (s)
    int anclas = 0;              // comas/puntos que se engancharon a un silencio real del audio
};
const float DT_RMS = 0.01f;

// Lee el WAV (miniaudio, a 16 kHz) y arma la pista para ese texto.
bool prepararPista(const std::string& texto, const std::string& rutaWav, PistaLabial& p, std::string& error);
// Lo mismo, desde las muestras ya leídas (para pruebas).
void prepararPista(const std::string& texto, const std::vector<float>& muestras16k, PistaLabial& p);

// Forma de la boca en el instante t del audio. sincronizada = false: abre y cierra a 4 Hz fijos
// mientras dura el audio (la comparación "sin sincronía" que pide el enunciado).
// usarEnergia = false: solo el texto repartido (para medir cuánto aporta la envolvente).
FormaBoca bocaEn(const PistaLabial& p, float t, bool sincronizada, bool usarEnergia = true);
Visema visemaEn(const PistaLabial& p, float t);  // el de la marca más cercana
float energiaEn(const PistaLabial& p, float t);  // 0..1 (rms / rmsMax)

// Dónde está la boca de un avatar EN REPOSO (sistema de la malla), medido desde su hueso "mandibula"
// con las mismas proporciones que usó esqueleto_avatar.py. nodo = -1 si el avatar no tiene mandíbula.
struct BocaAvatar {
    int nodo = -1;
    glm::vec3 centro{ 0.0f };   // centro de los labios
    glm::vec2 radio{ 0.0f };    // semiejes de la zona que se deforma (x, y)
    float zCara = 0.0f;         // solo se deforma lo que está delante de este z (la cara, no la nuca)
};
BocaAvatar medirBoca(const ModeloAvatar& m);

// Abre la mandíbula: rota el hueso alrededor del eje X del MODELO (el avatar mira a +Z, así que
// un ángulo positivo baja el mentón). La rotación se pasa al sistema local del hueso.
void abrirMandibula(const ModeloAvatar& m, const BocaAvatar& b, std::vector<TRS>& local, float apertura);
