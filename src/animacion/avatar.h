// Avatar con esqueleto (skinning): carga del .glb con Assimp, muestreo de animaciones por
// keyframes (lerp / slerp), mezcla de poses y matrices de piel para el vertex shader.
//
// Sistemas: el modelo está en su sistema LOCAL (Y arriba, mirando a +Z, pies en y = 0, metros).
// Cada nodo del esqueleto tiene una transformación LOCAL (respecto de su padre); su GLOBAL (del
// nodo al sistema del modelo) es M_global = M_padre_global · M_local.
// Matriz de piel de un hueso i: P_i = M_global_i (pose actual) · B_i^-1, donde B_i^-1 (la
// "inverse bind matrix") lleva del modelo en reposo al sistema del hueso en reposo.
#pragma once
#include <string>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

const int MAX_HUESOS_PIEL = 32;   // igual que MAX_HUESOS de shaders/piel.vert (hoy se usan 25)
const float T_MEZCLA = 0.2f;      // s de transición suave entre dos animaciones

// Transformación local de un nodo separada en traslación, rotación y escala: M = T · R · S.
struct TRS {
    glm::vec3 t{ 0.0f };
    glm::quat r{ 1.0f, 0.0f, 0.0f, 0.0f };
    glm::vec3 s{ 1.0f };
    glm::mat4 matriz() const;
};

struct NodoAvatar {
    std::string nombre;
    int padre = -1;
    std::vector<int> hijos;
    TRS reposo;        // transformación local del archivo (pose de reposo)
    int hueso = -1;    // índice en huesoNodo/invBind si este nodo es un hueso; -1 si no
};

// Keyframes de un nodo: tiempos (s) y valores. Cada propiedad tiene sus propios tiempos.
struct Canal {
    int nodo = -1;
    std::vector<float> tPos, tRot, tEsc;
    std::vector<glm::vec3> pos, esc;
    std::vector<glm::quat> rot;
};

struct Clip {
    std::string nombre;
    float duracion = 0.0f;  // s
    std::vector<Canal> canales;
};

struct ModeloAvatar {
    bool cargado = false;
    std::string ruta, mensaje;
    std::vector<NodoAvatar> nodos;
    int raiz = 0;
    std::vector<int> huesoNodo;         // hueso i -> nodo
    std::vector<glm::mat4> invBind;     // B_i^-1 de cada hueso
    std::vector<Clip> clips;
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei nIndices = 0;
    GLuint textura = 0;
    int vertices = 0, triangulos = 0;
};

// Lee la ruta del rig de config_local.json (avatares.<avatar_motor>.rig). "" si no hay.
// Rutas de los .glb con esqueleto de los avatares de "avatar_motor" (un nombre o una lista; el
// primero es el avatar principal). Vacía si no hay config: la app sigue sin avatar.
std::vector<std::string> rutasRigDesdeConfig(const std::string& rutaConfig, std::string& mensaje);

// Ruta del .glb con esqueleto de UN avatar por su nombre en config_local.json ("" si no está).
std::string rutaRigDe(const std::string& rutaConfig, const std::string& nombre);

// Persona fija del edificio (JSON del edificio, "personas"): un avatar que está siempre en su
// lugar, p. ej. la secretaria en su oficina. pos = (x, z) del piso; rumbo en grados (R_y).
struct PersonaFija {
    std::string avatar, animacion;
    glm::vec2 pos{ 0.0f };
    float rumbo = 0.0f;
};
std::vector<PersonaFija> leerPersonas(const std::string& rutaJsonEdificio);

// Carga malla, piel, esqueleto, textura y animaciones. Si falla, m.cargado = false y m.mensaje dice por qué.
bool cargarAvatar(const std::string& ruta, ModeloAvatar& m);
void liberarAvatar(ModeloAvatar& m);
int buscarClip(const ModeloAvatar& m, const std::string& nombre);

// Slerp escrito a mano (interpolación esférica de cuaterniones unitarios).
glm::quat miSlerp(glm::quat a, glm::quat b, float u);

// Pose LOCAL de cada nodo en el instante t del clip (bucle: t se envuelve; si no, se detiene al final).
std::vector<TRS> muestrearClip(const ModeloAvatar& m, int clip, float t, bool bucle);
// Mezcla de dos poses: f = 0 -> a, f = 1 -> b (lerp de t y s, slerp de r).
std::vector<TRS> mezclarPoses(const std::vector<TRS>& a, const std::vector<TRS>& b, float f);
// Recorrido recursivo desde la raíz: M_global = M_padre_global · M_local.
void posesGlobales(const ModeloAvatar& m, const std::vector<TRS>& local, std::vector<glm::mat4>& global);
// P_i = M_global(hueso i) · B_i^-1
void matricesPiel(const ModeloAvatar& m, const std::vector<glm::mat4>& global, std::vector<glm::mat4>& piel);

// Para el panel: cómo se interpoló la rotación de un nodo en el instante t.
struct InfoKeyframe {
    bool hay = false;
    int k = 0;              // keyframe anterior (el siguiente es k + 1)
    float t0 = 0, t1 = 0, u = 0;
    glm::quat q0, q1, q;
};
InfoKeyframe infoRotacion(const ModeloAvatar& m, int clip, int nodo, float t, bool bucle);

// Reproductor de animaciones de UN avatar, con transición suave al cambiar de clip.
struct Animador {
    int clip = -1;
    float t = 0.0f;
    bool bucle = true;
    int clipPrevio = -1;
    float tPrevio = 0.0f;
    bool buclePrevio = true;
    float tMezcla = 1e9f;   // s desde el último cambio de clip

    void reproducir(int nuevoClip, bool enBucle);  // no hace nada si ya es el clip actual
    void avanzar(float dt);
    bool termino(const ModeloAvatar& m) const;     // clip sin bucle que llegó al final
    std::vector<TRS> pose(const ModeloAvatar& m) const;
};
