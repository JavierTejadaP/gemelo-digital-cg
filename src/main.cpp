// Bloque 1: varios cubos, sistema de cámaras (libre, orbital, cenital, inspección,
// seguimiento) con proyección perspectiva u ortográfica, e inspector de vértices (ImGui).
#include <glad/glad.h>   // SIEMPRE antes de GLFW (define las funciones de OpenGL)
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>  // glm::translate, glm::rotate, glm::scale
#include <glm/gtc/type_ptr.hpp>          // glm::value_ptr

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <imgui.h>
#include <imgui_impl_glfw.h>     // ImGui lee teclado/mouse desde GLFW
#include <imgui_impl_opengl3.h>  // ImGui dibuja sus paneles con OpenGL (el mismo contexto 4.x)

#include "interfaz/inspector.h"
#include "render/camara.h"
#include "render/picking.h"
#include "interfaz/gizmo.h"
#include "render/depuracion.h"
#include "render/luces.h"
#include "interfaz/panel_luces.h"
#include "render/textura.h"
#include "render/captura.h"
#include "render/sombras.h"
#include "escena/grafo.h"
#include "escena/bvh.h"
#include "navegacion/grafo_nav.h"
#include "interfaz/panel_navegacion.h"
#include "simulacion/simulacion.h"
#include "simulacion/comandos.h"
#include "metricas/metricas.h"
#include "metricas/rendimiento.h"
#include "interfaz/panel_simulacion.h"
#include "render/cilindro.h"
#include "animacion/avatar.h"
#include "interfaz/panel_avatar.h"
#include "voz/ordenes.h"
#include "interfaz/panel_ordenes.h"
#include "voz/voz.h"
#include "visemas/visemas.h"

// Lee un archivo de texto completo (el código GLSL) a un string.
static std::string leerArchivo(const std::string& ruta)
{
    std::ifstream archivo(ruta);
    if (!archivo) {
        std::cerr << "No se pudo abrir: " << ruta << "\n";
        return "";
    }
    std::stringstream ss;
    ss << archivo.rdbuf();
    return ss.str();
}

// Compila un shader (vértices o fragmentos) y muestra el error si falla.
static GLuint compilarShader(GLenum tipo, const std::string& ruta)
{
    std::string codigo = leerArchivo(ruta);
    const char* texto = codigo.c_str();

    GLuint shader = glCreateShader(tipo);
    glShaderSource(shader, 1, &texto, nullptr);
    glCompileShader(shader);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "Error compilando " << ruta << ":\n" << log << "\n";
    }
    return shader;
}

// Une vertex + fragment shader en un "programa" que la GPU puede ejecutar.
static GLuint crearPrograma(const std::string& rutaVert, const std::string& rutaFrag)
{
    GLuint vs = compilarShader(GL_VERTEX_SHADER, rutaVert);
    GLuint fs = compilarShader(GL_FRAGMENT_SHADER, rutaFrag);

    GLuint programa = glCreateProgram();
    glAttachShader(programa, vs);
    glAttachShader(programa, fs);
    glLinkProgram(programa);

    GLint ok = 0;
    glGetProgramiv(programa, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(programa, sizeof(log), nullptr, log);
        std::cerr << "Error enlazando programa:\n" << log << "\n";
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return programa;
}

struct HojaPuerta {
    int nodoEscena, nodoNav;
    float giroCerrada;
    std::vector<int> instancias;
};

static std::vector<HojaPuerta> vincularHojas(const GrafoEscena& edificio, const GrafoNav& g)
{
    std::vector<HojaPuerta> hojas;
    for (int i = 0; i < (int)edificio.nodos.size(); i++) {
        const std::string& nombre = edificio.nodos[i].nombre;
        size_t marca = nombre.find("#hoja");
        if (marca == std::string::npos) continue;
        std::string vano = nombre.substr(0, marca);
        auto nav = std::find_if(g.nodos.begin(), g.nodos.end(), [&](const NodoNav& n) {
            return n.tipo == TipoNodoNav::Puerta && n.nombre == vano;
        });
        if (nav == g.nodos.end()) continue;
        size_t separador = nombre.find(':', marca);
        if (separador == std::string::npos) continue;
        std::istringstream grados(nombre.substr(separador + 1));
        float giro;
        if (!(grados >> giro)) continue;
        HojaPuerta hoja{i, (int)(nav - g.nodos.begin()), glm::radians(giro), {}};
        for (int j = 0; j < (int)edificio.instancias.size(); j++)
            if (edificio.nodos[edificio.instancias[j].nodo].padre == i) hoja.instancias.push_back(j);
        hojas.push_back(std::move(hoja));
    }
    return hojas;
}

static void animarPuertas(GrafoEscena& edificio, BVH& bvh, const GrafoNav& g,
                         const std::vector<HojaPuerta>& hojas, float dt)
{
    bool movidas = false;
    for (const HojaPuerta& hoja : hojas) {
        Nodo& n = edificio.nodos[hoja.nodoEscena];
        float meta = g.nodos[hoja.nodoNav].bloqueado ? hoja.giroCerrada : 0.0f;
        float diferencia = meta - n.giroBisagra;
        if (diferencia == 0.0f) continue;
        float paso = std::abs(hoja.giroCerrada) * dt / 0.5f;
        n.giroBisagra = std::abs(diferencia) <= paso ? meta : n.giroBisagra + std::copysign(paso, diferencia);
        actualizarTransformaciones(edificio, hoja.nodoEscena, edificio.nodos[n.padre].Mmundo);
        for (int i : hoja.instancias) actualizarInstancia(edificio, edificio.instancias[i]);
        movidas = true;
    }
    if (movidas) reajustarBVH(bvh, edificio);
}

// ---- Ayudas para la depuración visual ----
static void agregarVertice(std::vector<float>& v, const glm::vec3& p, const glm::vec3& color)
{
    v.insert(v.end(), { p.x, p.y, p.z, color.r, color.g, color.b });
}

// Sube los vértices al buffer y los dibuja (GL_LINES o GL_TRIANGLES).
static void dibujarDepuracion(GLuint vao, GLuint vbo, const std::vector<float>& v, GLenum modo)
{
    if (v.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_DYNAMIC_DRAW);
    glBindVertexArray(vao);
    glDrawArrays(modo, 0, (GLsizei)(v.size() / 6));
}

// (u, v) de los 6 vértices de una cara. Todas las caras están escritas igual: A B C, C D A,
// con A, B, C, D dando la vuelta a la cara => A = (0,0), B = (1,0), C = (1,1), D = (0,1).
static const float UV_CARA[6][2] = { {0, 0}, {1, 0}, {1, 1}, {1, 1}, {0, 1}, {0, 0} };

// Copia 'nTriangulos' triángulos (x, y, z, r, g, b por vértice) agregando a cada vértice la
// normal de su cara, (B − A) × (C − A) normalizada, y su (u, v) multiplicado por 'repeticiones'
// (1 = la imagen una vez por cara; 15 = 15 veces, con GL_REPEAT).
// Queda x, y, z, r, g, b, nx, ny, nz, u, v.
static void agregarConNormales(std::vector<float>& salida, const float* v, int nTriangulos,
                               float repeticiones)
{
    for (int t = 0; t < nTriangulos; t++) {
        const float* a = v + (t * 3 + 0) * 6;
        const float* b = v + (t * 3 + 1) * 6;
        const float* c = v + (t * 3 + 2) * 6;
        glm::vec3 A(a[0], a[1], a[2]), B(b[0], b[1], b[2]), C(c[0], c[1], c[2]);
        glm::vec3 n = glm::normalize(glm::cross(B - A, C - A));
        const float* q[3] = { a, b, c };
        for (int k = 0; k < 3; k++) {
            const float* uv = UV_CARA[(t * 3 + k) % 6];
            salida.insert(salida.end(), { q[k][0], q[k][1], q[k][2], q[k][3], q[k][4], q[k][5],
                                          n.x, n.y, n.z, uv[0] * repeticiones, uv[1] * repeticiones });
        }
    }
}

// Dónde se dibuja el gizmo, en MUNDO. En un cubo: su posición. En un nodo del edificio: el
// centro de su geometría (pivote) más lo trasladado, llevado a mundo con M_mundo(padre) · M_archivo.
static glm::vec3 centroGizmo(const GrafoEscena& g, int nodo, const Transformacion& trCubo)
{
    if (nodo < 0) return trCubo.posicion;
    const Nodo& n = g.nodos[nodo];
    glm::mat4 Mpadre = n.padre >= 0 ? g.nodos[n.padre].Mmundo : glm::mat4(1.0f);
    return glm::vec3(Mpadre * n.Marchivo * glm::vec4(n.pivote + n.edicion.posicion, 1.0f));
}

// Matriz normal: pasa normales de local a mundo. N = (M^-1)^T (solo la parte 3x3).
static glm::mat3 matrizNormal(const glm::mat4& M)
{
    return glm::transpose(glm::inverse(glm::mat3(M)));
}

// ---- Entrada ----
static Camara camara;
static bool cambioCamara = true;  // para actualizar el título solo cuando cambia algo
static ModoGizmo modoGizmo = ModoGizmo::Trasladar;
static bool clicIzqPendiente = false;  // lo pone el callback; el bucle lo consume una vez
static bool teclaBPendiente = false;   // tecla B: bloquear/desbloquear la puerta o escalera del clic
static bool teclaVPendiente = false;   // tecla V: pulsar para hablar (o cancelar el turno)
// Simulación y su cola de comandos: el teclado (aquí), los paneles y luego la voz solo ENCOLAN.
static Simulacion sim;
static ColaComandos colaComandos;
static EstadoPanelSim panelSim;  // escenario elegido en el panel (la tecla I inicia ese mismo)

// Se llama en cada evento del mouse. Leer el botón una vez por cuadro no basta: un clic
// rápido (presionar y soltar entre dos cuadros) se perdería. El evento PRESS no se pierde.
static void alPulsarMouse(GLFWwindow*, int boton, int accion, int)
{
    if (boton == GLFW_MOUSE_BUTTON_LEFT && accion == GLFW_PRESS) clicIzqPendiente = true;
}

static void alternarCamaraPersonaje()
{
    camara.tipo = camara.tipo == TipoCamara::Personaje ? TipoCamara::Libre : TipoCamara::Personaje;
    cambioCamara = true;
}

// Se llama UNA vez por pulsación (no cada cuadro), ideal para alternar modos.
static void alPulsarTecla(GLFWwindow* ventana, int tecla, int, int accion, int)
{
    if (accion != GLFW_PRESS) return;
    if (ImGui::GetIO().WantCaptureKeyboard) return;  // se está escribiendo en el panel

    if (tecla == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(ventana, true);
    } else if (tecla == GLFW_KEY_C) {  // recorre todos los tipos de cámara
        camara.tipo = (TipoCamara)(((int)camara.tipo + 1) % ((int)TipoCamara::Personaje + 1));
        cambioCamara = true;
    } else if (tecla == GLFW_KEY_M) {
        alternarCamaraPersonaje();
    } else if (tecla == GLFW_KEY_H && camara.tipo == TipoCamara::Libre) {  // enderezar horizonte
        enderezarHorizonte(camara);
    } else if (tecla == GLFW_KEY_T) {  // gizmo: trasladar
        modoGizmo = ModoGizmo::Trasladar;
    } else if (tecla == GLFW_KEY_R) {  // gizmo: rotar
        modoGizmo = ModoGizmo::Rotar;
    } else if (tecla == GLFW_KEY_E) {  // gizmo: escalar
        modoGizmo = ModoGizmo::Escalar;
    } else if (tecla == GLFW_KEY_P) {  // alternar perspectiva / ortográfica
        camara.perspectiva = !camara.perspectiva;
        cambioCamara = true;
    } else if (tecla == GLFW_KEY_B) {  // bloquear/desbloquear (lo procesa el bucle)
        teclaBPendiente = true;
    } else if (tecla == GLFW_KEY_V) {  // voz: pulsar para hablar (lo procesa el bucle)
        teclaVPendiente = true;
    } else if (tecla == GLFW_KEY_SPACE) {  // simulación: pausa / play
        colaComandos.encolar(sim.pausa ? cmdReanudar() : cmdPausar());
    } else if (tecla == GLFW_KEY_I) {      // simulación: inicia el escenario elegido en el panel
        colaComandos.encolar(comandoIniciarEscenario(panelSim));
    } else if (tecla == GLFW_KEY_1 || tecla == GLFW_KEY_2 || tecla == GLFW_KEY_4) {  // x1, x2, x4
        colaComandos.encolar(cmdCambiarVelocidad((float)(tecla - GLFW_KEY_0)));
    }
}

static void actualizarTitulo(GLFWwindow* ventana)
{
    std::string texto = std::string("Gemelo digital - Camara: ") + nombreCamara(camara.tipo) +
                        " | Proyeccion: " + (camara.perspectiva ? "Perspectiva" : "Ortografica") +
                        " | [C] camara  [P] proyeccion  [T/R/E] gizmo  [H] enderezar  [B] bloquear  [clic der.] mirar (libre)"
                        "  [M] personaje  [I] evacuar  [Espacio] pausa  [1/2/4] velocidad";
    glfwSetWindowTitle(ventana, texto.c_str());
    std::cout << texto << "\n";
}

// Teclas que se mantienen presionadas: se leen cada cuadro y se multiplican por dt.
// mirando = true mientras se mantiene el clic derecho en la cámara libre.
static void moverCamara(GLFWwindow* ventana, float dt, bool mirando, double dxMouse, double dyMouse)
{
    // Si se está escribiendo en el panel, las teclas no mueven la cámara.
    bool teclado = !ImGui::GetIO().WantCaptureKeyboard;
    auto tecla = [&](int k) { return teclado && glfwGetKey(ventana, k) == GLFW_PRESS; };

    if (camara.tipo == TipoCamara::Libre) {
        // Mouse a la derecha (dx > 0) = girar a la derecha = ángulo negativo alrededor de u.
        // Mouse arriba (dy < 0) = mirar arriba = ángulo positivo alrededor de r.
        // Inclinación limitada a ±85° (camara.limiteInclinacion) para no quedar de cabeza.
        const float sensibilidad = 0.0025f;  // radianes por píxel
        if (mirando)
            rotarLibre(camara, -(float)dxMouse * sensibilidad, -(float)dyMouse * sensibilidad);
        // Girar con la base propia acumula inclinación lateral (el horizonte se ladea).
        // Cada cuadro se endereza un poco: fuerte mirando al frente, nada mirando hacia abajo.
        enderezarSuave(camara, dt);

        glm::vec3 f = camara.fLibre;
        glm::vec3 r = glm::cross(camara.fLibre, camara.uLibre);  // ya unitario
        const float velocidad = 4.0f;  // unidades por segundo
        if (tecla(GLFW_KEY_W)) camara.posLibre += f * velocidad * dt;
        if (tecla(GLFW_KEY_S)) camara.posLibre -= f * velocidad * dt;
        if (tecla(GLFW_KEY_D)) camara.posLibre += r * velocidad * dt;
        if (tecla(GLFW_KEY_A)) camara.posLibre -= r * velocidad * dt;
    } else if (camara.tipo == TipoCamara::Orbital) {
        const float giro = 1.5f;  // radianes por segundo
        if (tecla(GLFW_KEY_LEFT))  camara.azimut -= giro * dt;
        if (tecla(GLFW_KEY_RIGHT)) camara.azimut += giro * dt;
        if (tecla(GLFW_KEY_UP))    camara.elevacion += giro * dt;
        if (tecla(GLFW_KEY_DOWN))  camara.elevacion -= giro * dt;
        camara.elevacion = glm::clamp(camara.elevacion, glm::radians(-89.0f), glm::radians(89.0f));
    }
}

// El personaje se mueve según la vista: hacia el fondo del pasillo (+X) y a su derecha (+Z).
static void leerTecladoPersonaje(GLFWwindow* ventana, glm::vec2& anterior)
{
    glm::vec2 direccion(0.0f);
    if (camara.tipo == TipoCamara::Personaje && glfwGetWindowAttrib(ventana, GLFW_FOCUSED) &&
        !ImGui::GetIO().WantCaptureKeyboard) {
        auto pulsada = [&](int tecla) { return glfwGetKey(ventana, tecla) == GLFW_PRESS ? 1.0f : 0.0f; };
        direccion = { pulsada(GLFW_KEY_W) - pulsada(GLFW_KEY_S), pulsada(GLFW_KEY_D) - pulsada(GLFW_KEY_A) };
    }
    if (direccion != anterior) {
        colaComandos.encolar(cmdDireccionAvatar(direccion.x, direccion.y));
        anterior = direccion;
    }
}

static void encuadrarPersonaje(Camara& c, const glm::vec3& pies, const BVH& bvh, const GrafoEscena& edificio)
{
    glm::vec3 centro = pies + glm::vec3(0.0f, 0.98f, 0.0f);
    glm::vec3 ojoIdeal = pies + glm::vec3(-2.8f, 1.75f, 0.0f);
    glm::vec3 haciaOjo = ojoIdeal - centro;
    float distancia = glm::length(haciaOjo);
    Rayo r{ centro, haciaOjo / distancia, ojoIdeal };
    ResultadoPicking choque = pickingBVH(bvh, edificio, r);
    if (choque.hay && choque.t < distancia) distancia = std::max(0.03f, choque.t - 0.12f);
    c.ojoSeguimiento = centro + r.dir * distancia;
    c.centroSeguimiento = centro;
}

// ---- Escena: cada cubo tiene su propia M = T · R · S (editable con el gizmo) ----
struct Cubo {
    Transformacion tr;
    float velocidadGiro;  // radianes por segundo alrededor de Y (0 = quieto); suma a tr.angulos.y
};

// ---- Recorrido del cubo móvil: rectángulo cerrado de 4 puntos en el piso (y = 0), en MUNDO ----
static const glm::vec3 PUNTOS_RECORRIDO[] = {
    {-5.0f, 0.0f,  3.0f}, { 5.0f, 0.0f,  3.0f}, { 5.0f, 0.0f, -7.0f}, {-5.0f, 0.0f, -7.0f},
};
static const int N_PUNTOS = 4;
static const float VELOCIDAD_RECORRIDO = 2.0f;  // unidades por segundo

// Posición del cubo móvil en el instante t y dirección (unitaria) hacia donde avanza.
static void posicionEnRecorrido(float t, glm::vec3& pos, glm::vec3& dir)
{
    // Longitud total del recorrido (suma de los tramos A->B, el último vuelve al primero).
    float total = 0.0f;
    for (int i = 0; i < N_PUNTOS; i++)
        total += glm::length(PUNTOS_RECORRIDO[(i + 1) % N_PUNTOS] - PUNTOS_RECORRIDO[i]);

    // s = distancia recorrida dentro de la vuelta actual; se busca en qué tramo cae.
    float s = std::fmod(t * VELOCIDAD_RECORRIDO, total);
    for (int i = 0; i < N_PUNTOS; i++) {
        glm::vec3 a = PUNTOS_RECORRIDO[i];
        glm::vec3 b = PUNTOS_RECORRIDO[(i + 1) % N_PUNTOS];
        float largo = glm::length(b - a);
        if (s <= largo || i == N_PUNTOS - 1) {
            dir = (b - a) / largo;
            pos = a + dir * s;  // avanzar s unidades desde a
            return;
        }
        s -= largo;
    }
}

// La IA del config (Ollama), ya con el modelo cargado; nullptr si no hay o no responde.
static std::unique_ptr<IAOllama> crearIA()
{
    ConfigIA c = leerConfigIA(RUTA_CONFIG);
    if (c.modelo.empty()) return nullptr;
    auto ia = std::make_unique<IAOllama>(c.url, c.modelo, c.timeoutSeg);
    std::string err = ia->precalentar();
    std::cout << "IA: " << (err.empty() ? ia->nombre() + " lista" : err) << std::endl;
    return ia;  // aunque no responda: cada orden lo intenta y, si falla, usa el de prueba
}

// Avanza como el bucle principal (simulación, luces, órdenes) hasta que la orden termina.
// Mientras la IA o el pronóstico corren en su hilo, la simulación no avanza: así las corridas con
// y sin IA parten del mismo estado (en la ventana, el tiempo real sí corre).
static void esperarOrden(EstadoOrdenes& e, Simulacion& s, GrafoNav& g, Iluminacion& il, ColaComandos& cola, float& t)
{
    for (int pasos = 0; e.esperando;) {
        if (!e.interpretando && pasos < 600) {
            actualizarSimulacion(s, g, cola, DT_SIM);
            pasos++;
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        sincronizarLuces(s, il);
        atenderOrdenes(e, s, g, il, cola, t += DT_SIM);
    }
}

// Modo de prueba sin ventana: gemelo.exe --probar-ordenes [--sin-ia]
// Corre los 5 comandos de 9.4 (y el ejemplo de la documentación) por el mismo camino que el
// panel: intérprete (IA o prueba) -> validador -> cola -> simulación -> respuesta -> ordenes.csv.
static int probarOrdenes(bool conIA, const char* archivoFrases = nullptr)
{
    GrafoNav g;
    if (!cargarGrafoNav(std::string(RUTA_ASSETS) + "edificio/edificio_borrador.json", g)) return 1;
    Simulacion s;
    reiniciarSimulacion(s, g, 50, 1);
    ColaComandos cola;
    Iluminacion il;
    EstadoOrdenes e;
    e.rutaCSV = std::string(RUTA_PRUEBAS) + "ordenes.csv";
    std::unique_ptr<IAOllama> ia = conIA ? crearIA() : nullptr;
    e.ia = ia.get();
    const char* ordenes[] = {
        "Dirigete a Info3 y busca una ruta alternativa",
        "Dirigete al laboratorio, verifica si la salida esta bloqueada y busca una ruta alternativa",
        "Simula un incendio cerca de la escalera y dime cuantos agentes no pueden evacuar",
        "Acompana al avatar mas alejado de la salida y explica por que elegiste esa ruta",
        "Apaga las luces principales, activa las de emergencia y compara la visibilidad",
        "Detente, cancela la orden anterior y dime tu posicion actual",
        "Llevame hasta Info2",                        // el intérprete local no conoce "llevame"
        "Quiero que vayas a la sala de profesores",   // ni "vayas": aquí la IA aporta
        "Bloquea la escalera",   // ambigua: debe rechazarse
        "Vuela hasta la luna",   // sin intención: debe rechazarse
        "repite",
    };
    // Con un archivo (una frase por línea) se prueban esas frases en vez de las de arriba
    // (p. ej. las del protocolo de pruebas/prueba_stt.py, para ver si el intérprete las entiende).
    std::vector<std::string> frases(std::begin(ordenes), std::end(ordenes));
    if (archivoFrases) {
        frases.clear();
        std::ifstream f(archivoFrases);
        for (std::string linea; std::getline(f, linea);)
            if (!linea.empty()) frases.push_back(linea);
    }
    float t = 0.0f;
    for (const std::string& frase : frases) {
        const char* texto = frase.c_str();
        enviarOrden(e, texto, s, g, il, cola, t);
        esperarOrden(e, s, g, il, cola, t);
        std::cout << "> " << texto << "\n  interprete: " << e.interprete
                  << (e.motivoRespaldo.empty() ? "" : " (" + e.motivoRespaldo + ")") << ", " << (int)e.msIA << " ms"
                  << "\n  JSON: " << e.json << "\n  " << (e.validacion.ok ? "aceptada" : "RECHAZADA")
                  << " (Enter -> accion " << (int)e.msAccion << " ms)\n  " << e.respuesta << "\n";
        for (int k = 0; k < 4 * 60; k++) actualizarSimulacion(s, g, cola, DT_SIM);  // 4 s entre órdenes
    }
    return 0;
}

// Casos repetibles de diálogo: las transcripciones se inyectan después del STT.
static bool probarAclaracionesVoz(const GrafoNav& g, Simulacion& s)
{
    EstadoOrdenes e;
    ColaComandos cola;
    Iluminacion il;
    auto decirOrden = [&](const char* texto, float confianza = 0.95f) {
        ResultadoSTT r;
        r.texto = texto;
        r.confianza = confianza;
        r.ok = true;
        OrigenOrden o;
        o.voz = true;
        o.finHabla = std::chrono::steady_clock::now();
        procesarTranscripcionVoz(e, r, o, s, g, il, cola, 0.0f);
    };

    const char* luces = "Apara las luces principales, activa las de emergencia y compara la visibilidad.";
    decirOrden(luces);
    if (!e.aclaracion.activa() || e.esperando || !cola.sacarTodos().empty()) return false;
    decirOrden("Sí", 0.55f);  // una respuesta dudosa no confirma nada
    if (!e.aclaracion.activa() || !cola.sacarTodos().empty()) return false;
    decirOrden("No");
    if (e.aclaracion.activa() || !cola.sacarTodos().empty()) return false;
    decirOrden(luces);
    decirOrden("Sí, confirmo.");
    auto cmds = cola.sacarTodos();
    if (e.aclaracion.activa() || !e.esperando || cmds.size() != 3 ||
        cmds[0].tipo != TipoComando::ActivarLuces || cmds[0].entero != 0 || cmds[0].bandera ||
        cmds[1].tipo != TipoComando::ActivarLuces || cmds[1].entero != 1 || !cmds[1].bandera ||
        e.origen.textoOriginal != luces) return false;

    e = EstadoOrdenes();
    decirOrden("Ve a Info.");
    if (!e.aclaracion.destino || !cola.sacarTodos().empty()) return false;
    decirOrden("Info dos y apaga las luces principales.");
    if (!e.aclaracion.destino || !cola.sacarTodos().empty()) return false;
    decirOrden("Info dos.");
    cmds = cola.sacarTodos();
    if (e.aclaracion.activa() || cmds.size() != 1 || cmds.front().tipo != TipoComando::Moverse ||
        g.nodos[cmds.front().entero].nombre.find("Info2") == std::string::npos) return false;
    std::cout << "Aclaracion: confirma, descarta, rechaza un si dudoso y acepta solo el destino.\n";
    return true;
}

// Prueba de voz sin ventana ni micrófono: gemelo.exe --probar-voz
// Piper DICE cada orden a un WAV (voz sintética), miniaudio lo lee a 16 kHz, whisper lo transcribe
// y el texto sigue el camino de siempre. Más 2 s de silencio y 2 s de ruido, que deben rechazarse.
// La latencia se mide desde que "terminó de hablar" (el WAV ya está listo), sin los 0.8 s del
// detector de silencio, que solo existen con micrófono.
static int probarVoz(bool conIA, const char* carpetaWav)
{
    ConfigVoz c = leerConfigVoz(RUTA_CONFIG);
    STTWhisper stt;
    std::string error;
    if (!stt.cargar(c.modeloWhisper, error)) { std::cout << error << "\n"; return 1; }
    TTSPiper tts(c.piperExe, c.piperVoz, RUTA_PRIVADOS);
    std::filesystem::create_directories(RUTA_PRIVADOS);
    GrafoNav g;
    if (!cargarGrafoNav(std::string(RUTA_ASSETS) + "edificio/edificio_borrador.json", g)) return 1;
    Simulacion s;
    reiniciarSimulacion(s, g, 50, 1);
    if (!probarAclaracionesVoz(g, s)) {
        std::cout << "Fallo en la prueba de aclaracion.\n";
        return 1;
    }
    ColaComandos cola;
    Iluminacion il;
    EstadoOrdenes e;
    e.rutaCSV = std::string(RUTA_PRUEBAS) + "ordenes.csv";
    std::unique_ptr<IAOllama> ia = conIA ? crearIA() : nullptr;
    e.ia = ia.get();
    std::vector<const char*> frases = {  // con tildes y eñes: así las pronuncia bien Piper
        "Dirígete a Info3 y busca una ruta alternativa.",
        "Dirígete al laboratorio, verifica si la salida está bloqueada y busca una ruta alternativa.",
        "Simula un incendio cerca de la escalera y dime cuántos agentes no pueden evacuar.",
        "Acompaña al avatar más alejado de la salida y explica por qué elegiste esa ruta.",
        "Apaga las luces principales, activa las de emergencia y compara la visibilidad.",
        "Detente, cancela la orden anterior y dime tu posición actual.",
        "",       // 2 s de silencio
        "ruido",  // 2 s de ruido blanco
    };
    // La carpeta opcional conserva las mismas muestras de Piper para comparar dos versiones.
    if (carpetaWav) {
        std::filesystem::create_directories(carpetaWav);
        frases.insert(frases.end(), { "Ve a Info dos.", "Camina hasta el laboratorio C.", "Sigue al agente siete." });
    }
    std::string wav = std::string(RUTA_PRIVADOS) + "prueba_voz.wav";
    std::string wavRespuesta = std::string(RUTA_PRIVADOS) + "prueba_voz_respuesta.wav";
    int numero = 0;
    std::mt19937 rng(7);
    float t = 0.0f;
    for (const char* frase : frases) {
        ++numero;
        std::vector<float> audio;
        if (frase[0] == '\0') {
            audio.assign(2 * FRECUENCIA_MIC, 0.0f);
        } else if (std::string(frase) == "ruido") {
            for (int i = 0; i < 2 * FRECUENCIA_MIC; i++) audio.push_back(azar(rng, -0.3f, 0.3f));
        } else {
            auto muestra = carpetaWav ? std::filesystem::path(carpetaWav) / ("orden-" + std::to_string(numero) + ".wav")
                                      : std::filesystem::path(wav);
            if (((!carpetaWav || !std::filesystem::is_regular_file(muestra)) &&
                 !tts.sintetizar(frase, muestra.string(), error)) || !leerWav16k(muestra.string(), audio, error)) {
                std::cout << error << "\n";
                return 1;
            }
        }
        // Por el MISMO detector de turno que el micrófono, en bloques de 10 ms: 0.5 s antes (calibra
        // con silencio; con "ruido", el ruido sigue de fondo) y 1 s después para cerrar el turno.
        bool fondo = std::string(frase) == "ruido";
        std::vector<float> antes(FRECUENCIA_MIC / 2, 0.0f), despues(FRECUENCIA_MIC, 0.0f);
        if (fondo) for (float& x : antes) x = azar(rng, -0.3f, 0.3f);
        if (fondo) for (float& x : despues) x = azar(rng, -0.3f, 0.3f);
        std::vector<float> todo = antes;
        todo.insert(todo.end(), audio.begin(), audio.end());
        todo.insert(todo.end(), despues.begin(), despues.end());
        Microfono mic;
        escuchar(mic);
        for (size_t i = 0; i + 160 <= todo.size(); i += 160) procesarBloque(mic, &todo[i], 160);
        OrigenOrden o;
        o.voz = true;
        o.finHabla = std::chrono::steady_clock::now();  // sin los 0.8 s de espera (aquí no hay reloj real)
        if (mic.estado != EstadoMicro::Terminado) {
            const char* motivo = mic.estado == EstadoMicro::Ruido ? "solo ruido" : "silencio";
            std::cout << "> dicho: \"" << frase << "\"\n  detector de turno: " << motivo
                      << " (umbral " << mic.umbral << ") -> no pasa a whisper\n";
            registrarRechazoVoz(e, "", motivo, o);
            continue;
        }
        audio = tomarAudio(mic);
        ResultadoSTT r = stt.transcribir(audio);
        o.confianzaStt = r.confianza;
        o.msStt = r.ms;
        std::cout << "> dicho: \"" << frase << "\"\n  whisper: \"" << r.texto << "\"  conf " << r.confianza
                  << "  no_habla " << r.noHabla << "  (" << r.ms << " ms)\n";
        procesarTranscripcionVoz(e, r, o, s, g, il, cola, t);
        if (e.aclaracion.activa()) std::cout << "  esperando aclaracion: " << e.respuesta << "\n";
        esperarOrden(e, s, g, il, cola, t);
        std::cout << "  interprete: " << e.interprete << (e.motivoRespaldo.empty() ? "" : " (" + e.motivoRespaldo + ")")
                  << ", " << (int)e.msIA << " ms\n";
        auto t0 = std::chrono::steady_clock::now();
        bool hablo = tts.sintetizar(e.respuesta, wavRespuesta, error);
        double msTts = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::cout << "  fin de habla -> accion: " << e.msAccion << " ms | Piper: " << (hablo ? "" : "FALLO ")
                  << msTts << " ms\n  " << e.respuesta.substr(0, 160) << "\n";
        cancelarAclaracionVoz(e);  // una muestra de Piper no puede confirmar por el usuario
        for (int k = 0; k < 4 * 60; k++) actualizarSimulacion(s, g, cola, DT_SIM);
    }
    std::filesystem::remove(wav);
    std::filesystem::remove(wavRespuesta);
    return 0;
}

// Experimentos sin ventana: gemelo.exe --experimentos [semillas]
// Los 3 escenarios (evacuación, incendio con foco al azar, sismo) con 50 agentes y semillas 1..N
// (5 por defecto). Cada corrida usa un grafo recién cargado (el fuego y el sismo lo modifican),
// avanza con el MISMO paso fijo de 1/60 s hasta que todos salen o quedan atrapados (tope 900 s
// simulados) y mide cuánto tarda la CPU por paso. Semilla 1: CSV completos (<escenario>_n50_s1_*).
// Todas: una fila en pruebas/experimentos_resumen.csv.
static int correrExperimentos(int semillas)
{
    std::ofstream res(std::string(RUTA_PRUEBAS) + "experimentos_resumen.csv");
    res << "escenario,semilla,terminada,tiempo_total_s,evacuados,atrapados,tiempo_medio_s,tiempo_max_s,"
           "contactos,salidas,bloqueos,exposicion_humo_media_s,us_por_paso,pasos\n";
    const Comando inicio[3] = { cmdIniciarEvacuacion(), cmdIniciarIncendio(-1, 45.0f, 0.5f), cmdIniciarSismo(15.0f, 3, 4) };
    for (int esc = 0; esc < 3; esc++) {
        for (unsigned sem = 1; sem <= (unsigned)semillas; sem++) {
            GrafoNav g;
            if (!cargarGrafoNav(std::string(RUTA_ASSETS) + "edificio/edificio_borrador.json", g)) return 1;
            Simulacion s;
            reiniciarSimulacion(s, g, 50, sem);
            ColaComandos cola;
            cola.encolar(inicio[esc]);
            auto t0 = std::chrono::steady_clock::now();
            ResumenMetricas r;
            for (int k = 0; k < 900 * 60; k++) {
                actualizarSimulacion(s, g, cola, DT_SIM);
                if (k % 60 == 0 && (r = calcularMetricas(s, g)).terminada) break;
            }
            r = calcularMetricas(s, g);
            double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() /
                        std::max<long long>(1, (long long)s.pasos);
            std::string salidas, bloqueos;
            for (const auto& p : r.porSalida) salidas += (salidas.empty() ? "" : " ") + p.first + "=" + std::to_string(p.second);
            for (const std::string& b : r.bloqueos) bloqueos += (bloqueos.empty() ? "" : " ") + b;
            res << r.escenario << "," << sem << "," << r.terminada << "," << r.tiempoTotal << "," << r.evacuados << ","
                << r.sinRuta << "," << r.tiempoMedio << "," << r.tiempoMax << "," << r.contactos << ",\"" << salidas
                << "\",\"" << bloqueos << "\"," << r.exposicionMedia << "," << us << "," << s.pasos << "\n";
            std::cout << r.escenario << " s" << sem << ": " << r.evacuados << "/50 evacuados, " << r.sinRuta
                      << " atrapados, total " << r.tiempoTotal << " s, medio " << r.tiempoMedio << " s, " << us
                      << " us/paso | " << salidas << (bloqueos.empty() ? "" : " | bloqueos: " + bloqueos) << "\n";
            // Detalle por agente: de la semilla 1 y, en evacuación e incendio, de toda semilla donde
            // alguien no salió (ahí es un error: ver en qué ambiente empezó). En el sismo quedan
            // atrapados a propósito (bloquea salidas), así que no se exporta cada semilla.
            if (sem == 1 || (r.evacuados < 50 && esc != 2)) exportarCSV(s, g, nombreBaseCSV(s, RUTA_PRUEBAS));
        }
    }
    return 0;
}

// Prueba de sincronización labial sin ventana: gemelo.exe --probar-visemas
// Piper dice 3 frases; para cada una se arma la pista de visemas y se compara la apertura de la boca
// con la energía del audio (correlación de Pearson con desfases de -300 a +300 ms) en tres modos:
// texto + energía (el de la app), solo texto, y abrir/cerrar a 4 Hz fijos. El mejor desfase dice
// cuánto se adelanta (+) o atrasa (-) la boca respecto del audio. Escribe pruebas/visemas_*.csv.
static int probarVisemas()
{
    ConfigVoz c = leerConfigVoz(RUTA_CONFIG);
    TTSPiper tts(c.piperExe, c.piperVoz, RUTA_PRIVADOS);
    std::filesystem::create_directories(RUTA_PRIVADOS);
    const char* frases[] = {
        "Hola, buen día. Por favor, ve a la puerta fija y luego sube rápido, mucho ojo.",
        "Ruta calculada hacia la salida principal: veintidós metros, evita la escalera bloqueada.",
        "Simulé un incendio cerca del laboratorio; tres agentes no pueden evacuar.",
    };
    std::string wav = std::string(RUTA_PRIVADOS) + "prueba_visemas.wav", error;
    std::ofstream marcas(std::string(RUTA_PRUEBAS) + "visemas_marcas.csv");
    std::ofstream curva(std::string(RUTA_PRUEBAS) + "visemas_curva.csv");
    std::ofstream res(std::string(RUTA_PRUEBAS) + "visemas_resultados.csv");
    marcas << "frase,t_s,visema\n";
    curva << "frase,t_s,energia,apertura_sinc,apertura_solo_texto,apertura_fija\n";
    res << "frase,modo,r_desfase0,mejor_r,mejor_desfase_ms,visemas,duracion_s\n";
    // Correlación de Pearson entre a(k) y e(k + L).
    auto pearson = [](const std::vector<float>& a, const std::vector<float>& e, int L) {
        double sa = 0, se = 0, saa = 0, see = 0, sae = 0;
        int n = 0;
        for (int k = 0; k < (int)a.size(); k++) {
            int j = k + L;
            if (j < 0 || j >= (int)e.size()) continue;
            sa += a[k]; se += e[j]; saa += a[k] * a[k]; see += e[j] * e[j]; sae += a[k] * e[j]; n++;
        }
        double va = saa - sa * sa / n, ve = see - se * se / n;
        return (va <= 0 || ve <= 0) ? 0.0 : (sae - sa * se / n) / std::sqrt(va * ve);
    };
    for (int f = 0; f < 3; f++) {
        PistaLabial p;
        if (!tts.sintetizar(frases[f], wav, error) || !prepararPista(frases[f], wav, p, error)) {
            std::cout << error << "\n";
            return 1;
        }
        for (const MarcaVisema& m : p.marcas) marcas << f << "," << m.t << "," << nombreVisema(m.v) << "\n";
        std::vector<float> e, modos[3];
        for (int k = 0; k < (int)p.rms.size(); k++) {
            float t = (k + 0.5f) * DT_RMS;
            e.push_back(energiaEn(p, t));
            modos[0].push_back(bocaEn(p, t, true).apertura);
            modos[1].push_back(bocaEn(p, t, true, false).apertura);
            modos[2].push_back(bocaEn(p, t, false).apertura);
            curva << f << "," << t << "," << e.back() << "," << modos[0].back() << "," << modos[1].back() << ","
                  << modos[2].back() << "\n";
        }
        std::cout << "> \"" << frases[f] << "\"\n  " << p.marcas.size() << " marcas, audio " << p.duracion
                  << " s (voz de " << p.inicio << " a " << p.fin << " s), " << p.anclas
                  << " pausas ancladas a silencios reales\n";
        const char* nombres[] = { "texto+energia", "solo texto", "fijo 4 Hz" };
        for (int m = 0; m < 3; m++) {
            int mejorL = 0;
            double mejor = -2;
            for (int L = -30; L <= 30; L++) {   // ±300 ms
                double r = pearson(modos[m], e, L);
                if (r > mejor) { mejor = r; mejorL = L; }
            }
            double r0 = pearson(modos[m], e, 0);
            // L > 0: la boca se parece más a la energía de DESPUÉS -> la boca va adelantada.
            std::cout << "  " << nombres[m] << ": r(0) = " << r0 << ", mejor r = " << mejor << " con desfase "
                      << mejorL * 10 << " ms\n";
            res << f << "," << nombres[m] << "," << r0 << "," << mejor << "," << mejorL * 10 << ","
                << p.marcas.size() << "," << p.duracion << "\n";
        }
        // Desfase REAL al reproducir (solo la 1.a frase): reloj desde que se pidió sonar - cursor del
        // audio, cada 50 ms. Es lo que la boca iría atrasada si usara el reloj en vez del cursor.
        if (f == 0) {
            Altavoz alt;
            if (abrirAltavoz(alt, error) && reproducirWav(alt, wav, error)) {
                auto t0 = std::chrono::steady_clock::now();
                double suma = 0, maximo = 0;
                int n = 0;
                while (sonando(alt)) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    double d = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() -
                               segundosReproducidos(alt);
                    suma += d; maximo = std::max(maximo, d); n++;
                }
                std::cout << "  reproduciendo: desfase reloj - cursor medio " << 1000 * suma / std::max(1, n)
                          << " ms, maximo " << 1000 * maximo << " ms (" << n << " muestras)\n";
                res << f << ",reloj-cursor," << suma / std::max(1, n) << "," << maximo << ",," << n << ","
                    << p.duracion << "\n";
            }
            cerrarAltavoz(alt);
        }
    }
    std::filesystem::remove(wav);
    return 0;
}

// Ensayo de la prueba final integradora (sin ventana): gemelo.exe --ensayo-final [semilla]
// Lo que hará el docente, dos veces (IA conectada y IA DESCONECTADA, con la misma semilla):
//   1) emergencia en un lugar no anunciado (incendio con foco al azar);
//   2) cambia un obstáculo (bloquea una puerta al azar);
//   3) da órdenes por voz: Piper las dice a un WAV -> whisper -> intérprete -> validador -> motor;
//   4) la respuesta se sintetiza con Piper y se arma su pista de visemas;
//   5) la simulación sigue hasta el final y se imprimen las métricas reales.
// Resultado: pruebas/ensayo_final.csv (una fila por orden).
static int ensayoFinal(unsigned semilla)
{
    ConfigVoz c = leerConfigVoz(RUTA_CONFIG);
    STTWhisper stt;
    std::string error;
    if (!stt.cargar(c.modeloWhisper, error)) { std::cout << error << "\n"; return 1; }
    TTSPiper tts(c.piperExe, c.piperVoz, RUTA_PRIVADOS);
    std::filesystem::create_directories(RUTA_PRIVADOS);
    std::unique_ptr<IAOllama> iaReal = crearIA();
    ConfigIA cia = leerConfigIA(RUTA_CONFIG);
    // "Desconectar la IA": la misma IA apuntando a un puerto donde no hay nadie (como si se cayera Ollama).
    IAOllama iaCaida("http://127.0.0.1:9", cia.modelo, 2);
    const char* frases[] = {
        "Dime tu posición actual.",
        "Se ha producido un incendio en el acceso principal. Identifica a las personas en mayor riesgo, "
        "calcula rutas alternativas y explícame tu decisión.",
        "Dirígete a la salida más cercana y explica por qué elegiste esa ruta.",
        "Llévame hasta Info dos.",   // el intérprete local no conoce "llévame": aquí sí trabaja la IA
    };
    std::ofstream csv(std::string(RUTA_PRUEBAS) + "ensayo_final.csv");
    csv << "modo,orden,dicho,transcrito,conf_stt,ms_stt,interprete,respaldo,aceptada,ms_fin_habla_a_accion,"
           "ms_piper,visemas,respuesta\n";
    std::string wav = std::string(RUTA_PRIVADOS) + "ensayo_orden.wav";
    std::string wavResp = std::string(RUTA_PRIVADOS) + "ensayo_respuesta.wav";
    for (int modo = 0; modo < 2; modo++) {
        const char* nombreModo = modo == 0 ? "IA conectada" : "IA desconectada";
        std::cout << "\n===== " << nombreModo << " (semilla " << semilla << ") =====\n";
        GrafoNav g;
        if (!cargarGrafoNav(std::string(RUTA_ASSETS) + "edificio/edificio_borrador.json", g)) return 1;
        Simulacion s;
        reiniciarSimulacion(s, g, 50, semilla);
        ColaComandos cola;
        Iluminacion il;
        EstadoOrdenes e;
        e.rutaCSV = std::string(RUTA_PRIVADOS) + "ensayo_ordenes.csv";   // no toca pruebas/ordenes.csv
        e.ia = modo == 0 ? (IIA*)iaReal.get() : (IIA*)&iaCaida;
        float t = 0.0f;
        // 1) Emergencia en un lugar no anunciado y 2) un obstáculo nuevo (puerta al azar, no una salida).
        cola.encolar(cmdIniciarIncendio(-1, 45.0f, 0.5f));
        std::mt19937 rng(semilla);
        std::vector<int> puertas;
        for (int n = 0; n < (int)g.nodos.size(); n++)
            if (g.nodos[n].tipo == TipoNodoNav::Puerta) puertas.push_back(n);
        int bloqueada = puertas[rng() % puertas.size()];
        cola.encolar(cmdBloquearAbertura(bloqueada, true));
        for (int k = 0; k < 5 * 60; k++) actualizarSimulacion(s, g, cola, DT_SIM);
        std::cout << "Incendio en " << s.incendio.celdas[s.incendio.foco].nombre << "; obstaculo nuevo: "
                  << g.nodos[bloqueada].nombre << "\n";
        // 3) Órdenes por voz.
        for (int i = 0; i < 4; i++) {
            // Fuerza la IA en una consulta breve. En las demás órdenes usa la preferencia normal de la app.
            e.iaSoloSiHaceFalta = i != 0;
            const char* frase = frases[i];
            std::vector<float> audio;
            if (!tts.sintetizar(frase, wav, error) || !leerWav16k(wav, audio, error)) { std::cout << error << "\n"; return 1; }
            OrigenOrden o;
            o.voz = true;
            o.finHabla = std::chrono::steady_clock::now();
            ResultadoSTT r = stt.transcribir(audio);
            o.confianzaStt = r.confianza;
            o.msStt = r.ms;
            procesarTranscripcionVoz(e, r, o, s, g, il, cola, t);
            esperarOrden(e, s, g, il, cola, t);
            // 4) Respuesta en voz y su pista de visemas (lo que movería la boca).
            auto t0 = std::chrono::steady_clock::now();
            PistaLabial pista;
            bool hablo = tts.sintetizar(e.respuesta, wavResp, error) && prepararPista(e.respuesta, wavResp, pista, error);
            double msPiper = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::cout << "> dicho: " << frase << "\n  whisper (" << (int)r.ms << " ms, conf " << r.confianza << "): " << r.texto
                      << "\n  interprete: " << e.interprete << (e.motivoRespaldo.empty() ? "" : " (respaldo: " + e.motivoRespaldo + ")")
                      << "\n  JSON: " << e.json << "\n  " << (e.validacion.ok ? "aceptada" : "RECHAZADA")
                      << ", fin de habla -> accion " << (int)e.msAccion << " ms"
                      << "\n  respuesta: " << e.respuesta << "\n  Piper + visemas: " << (hablo ? "" : "FALLO ")
                      << (int)msPiper << " ms, " << pista.marcas.size() << " marcas\n";
            auto limpio = [](std::string x) { for (char& ch : x) if (ch == '"' || ch == '\n') ch = '\''; return x; };
            csv << nombreModo << "," << i + 1 << ",\"" << limpio(frase) << "\",\"" << limpio(r.texto) << "\","
                << r.confianza << "," << r.ms << "," << e.interprete << ",\"" << limpio(e.motivoRespaldo) << "\","
                << e.validacion.ok << "," << e.msAccion << "," << msPiper << "," << pista.marcas.size() << ",\""
                << limpio(e.respuesta) << "\"\n";
            cancelarAclaracionVoz(e);
            for (int k = 0; k < 3 * 60; k++) actualizarSimulacion(s, g, cola, DT_SIM);
        }
        // 5) La simulación sigue hasta que todos salen o quedan atrapados (tope 600 s).
        for (int k = 0; k < 600 * 60 && !calcularMetricas(s, g).terminada; k++) actualizarSimulacion(s, g, cola, DT_SIM);
        ResumenMetricas m = calcularMetricas(s, g);
        std::cout << "Metricas: " << m.evacuados << "/50 evacuados, " << m.sinRuta << " atrapados, tiempo total "
                  << m.tiempoTotal << " s, medio " << m.tiempoMedio << " s, celdas en llamas " << m.celdasEnLlamas
                  << "/" << m.celdas << ", humo medio " << m.exposicionMedia << " s\n";
    }
    std::filesystem::remove(wav);
    std::filesystem::remove(wavResp);
    return 0;
}

// Ensayo con ventana. Se sustituye la fuente del turno por un WAV reproducible; el bucle, la
// simulación, el trabajador STT, la voz de salida y el dibujo son los de la aplicación.
struct EnsayoVisual {
    std::vector<float> audio;
    std::string carpeta;
    int fase = 0, obstaculo = -1, resultado = 1;
    long pasosConsulta = 0, pasosCambioCamara = 0;
    float aperturaMin = 1.0f, aperturaMax = 0.0f;
    double inicio = 0.0;
};

int main(int argc, char** argv)
{
    bool sinIA = argc > 2 && std::string(argv[2]) == "--sin-ia";  // compara con el intérprete de prueba
    if (argc > 1 && std::string(argv[1]) == "--probar-ordenes")
        return probarOrdenes(!sinIA, argc > 3 ? argv[3] : nullptr);    // --probar-ordenes --sin-ia frases.txt
    if (argc > 1 && std::string(argv[1]) == "--probar-voz")
        return probarVoz(!sinIA, argc > 3 ? argv[3] : nullptr);
    if (argc > 1 && std::string(argv[1]) == "--probar-visemas") return probarVisemas();
    if (argc > 1 && std::string(argv[1]) == "--ensayo-final") return ensayoFinal(argc > 2 ? (unsigned)std::atoi(argv[2]) : 3);
    if (argc > 1 && std::string(argv[1]) == "--experimentos") return correrExperimentos(argc > 2 ? std::atoi(argv[2]) : 5);
    // --captura vistas.json carpeta: guarda una imagen por vista y se cierra (ver render/captura.h)
    std::vector<VistaCaptura> capVistas;
    std::string capCarpeta;
    if (argc > 3 && std::string(argv[1]) == "--captura") {
        capVistas = leerVistasCaptura(argv[2]);
        capCarpeta = argv[3];
    }
    EnsayoVisual ensayo;
    const bool ensayarVisual = argc > 1 && std::string(argv[1]) == "--ensayo-final-visual";
    const bool ensayarCaida = ensayarVisual && argc > 5 && std::string(argv[5]) == "--caida-ia";
    const bool ensayarMicrofono = ensayarVisual && argc > 2 && std::string(argv[2]) == "--microfono";
    if (ensayarVisual) {
        std::string error;
        if (argc < 4 || (!ensayarMicrofono && (!leerWav16k(argv[2], ensayo.audio, error) || ensayo.audio.empty()))) {
            std::cerr << "Uso: --ensayo-final-visual orden.wav|--microfono carpeta [semilla] [--caida-ia] " << error << "\n";
            return 1;
        }
        ensayo.carpeta = argv[3];
        std::filesystem::create_directories(ensayo.carpeta);
    }
    size_t capIndice = 0;
    // --medir-fps segundos: sin vsync, inicia la evacuación y guarda FPS cada 1 s en
    // pruebas/rendimiento.csv; se cierra al cumplir el tiempo.
    float medirFps = (argc > 2 && std::string(argv[1]) == "--medir-fps") ? (float)std::atof(argv[2]) : 0.0f;
    int capCuadros = 0;
    if (!glfwInit()) {
        std::cerr << "No se pudo iniciar GLFW\n";
        return -1;
    }
    // Contexto OpenGL 4.x Core (el profesor pide 4.0 en adelante): se pide el más nuevo y, si la
    // GPU/driver no lo da, se baja de a uno hasta 4.1 (los shaders son #version 410 core).
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    GLFWwindow* ventana = nullptr;
    for (int menor : { 6, 5, 4, 3, 2, 1 }) {
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, menor);
        ventana = glfwCreateWindow(1280, 720, "Gemelo digital", nullptr, nullptr);
        if (ventana) break;
    }
    if (!ventana) {
        std::cerr << "No se pudo crear la ventana con OpenGL 4.1 o superior\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(ventana);
    glfwSetKeyCallback(ventana, alPulsarTecla);
    glfwSetMouseButtonCallback(ventana, alPulsarMouse);  // ImGui también lo encadena

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "No se pudo cargar OpenGL con GLAD\n";
        return -1;
    }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << " | GLSL " << glGetString(GL_SHADING_LANGUAGE_VERSION)
              << " | " << glGetString(GL_RENDERER) << std::endl;

    // Dear ImGui: se instala DESPUÉS de nuestro callback de teclado; ImGui lo encadena
    // (primero procesa la tecla él y luego llama a alPulsarTecla).
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // no guardar imgui.ini
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(ventana, true);
    ImGui_ImplOpenGL3_Init("#version 410 core");  // shaders de ImGui con la misma versión que los nuestros

    GLuint programa = crearPrograma(std::string(RUTA_SHADERS) + "cubo.vert",
                                    std::string(RUTA_SHADERS) + "cubo.frag");
    GLint locM = glGetUniformLocation(programa, "uM");
    GLint locV = glGetUniformLocation(programa, "uV");
    GLint locP = glGetUniformLocation(programa, "uP");
    GLint locAlfa = glGetUniformLocation(programa, "uAlfa");

    // Shader con iluminación Blinn-Phong para los cubos y el piso. El de arriba (color plano)
    // queda para líneas y puntos de depuración.
    GLuint programaLuz = crearPrograma(std::string(RUTA_SHADERS) + "iluminacion.vert",
                                       std::string(RUTA_SHADERS) + "iluminacion.frag");
    GLint locLuzM = glGetUniformLocation(programaLuz, "uM");
    GLint locLuzV = glGetUniformLocation(programaLuz, "uV");
    GLint locLuzP = glGetUniformLocation(programaLuz, "uP");
    GLint locLuzN = glGetUniformLocation(programaLuz, "uN");
    // Piel (skinning): mismo fragment shader de iluminación, otro vertex shader.
    GLuint programaPiel = crearPrograma(std::string(RUTA_SHADERS) + "piel.vert",
                                        std::string(RUTA_SHADERS) + "iluminacion.frag");
    GLint locPielM = glGetUniformLocation(programaPiel, "uM");
    GLint locPielV = glGetUniformLocation(programaPiel, "uV");
    GLint locPielP = glGetUniformLocation(programaPiel, "uP");
    GLint locPielN = glGetUniformLocation(programaPiel, "uN");
    GLint locPielHuesos = glGetUniformLocation(programaPiel, "uHuesos");
    GLint locPielBocaCentro = glGetUniformLocation(programaPiel, "uBocaCentro");
    GLint locPielBocaRadio = glGetUniformLocation(programaPiel, "uBocaRadio");
    GLint locPielBocaZCara = glGetUniformLocation(programaPiel, "uBocaZCara");
    GLint locPielLabios = glGetUniformLocation(programaPiel, "uLabios");
    GLint locPielBocaApertura = glGetUniformLocation(programaPiel, "uBocaApertura");
    // Sombras del sol: programa de solo profundidad y mapa de 4096 x 4096 (render/sombras.h).
    GLuint programaSombra = crearPrograma(std::string(RUTA_SHADERS) + "sombra.vert",
                                          std::string(RUTA_SHADERS) + "sombra.frag");
    GLint locSombraM = glGetUniformLocation(programaSombra, "uM");
    GLint locSombraLuz = glGetUniformLocation(programaSombra, "uLuz");
    MapaSombras mapaSombras = crearMapaSombras(4096);
    Iluminacion iluminacion;

    // Cubo de lado 1 centrado en el origen (coordenadas LOCALES). x, y, z, r, g, b.
    float vertices[] = {
        // cara +Z (frente): rojo
        -0.5f,-0.5f, 0.5f, 1,0,0,   0.5f,-0.5f, 0.5f, 1,0,0,   0.5f, 0.5f, 0.5f, 1,0,0,
         0.5f, 0.5f, 0.5f, 1,0,0,  -0.5f, 0.5f, 0.5f, 1,0,0,  -0.5f,-0.5f, 0.5f, 1,0,0,
        // cara -Z (atrás): verde
         0.5f,-0.5f,-0.5f, 0,1,0,  -0.5f,-0.5f,-0.5f, 0,1,0,  -0.5f, 0.5f,-0.5f, 0,1,0,
        -0.5f, 0.5f,-0.5f, 0,1,0,   0.5f, 0.5f,-0.5f, 0,1,0,   0.5f,-0.5f,-0.5f, 0,1,0,
        // cara +X (derecha): azul
         0.5f,-0.5f, 0.5f, 0,0,1,   0.5f,-0.5f,-0.5f, 0,0,1,   0.5f, 0.5f,-0.5f, 0,0,1,
         0.5f, 0.5f,-0.5f, 0,0,1,   0.5f, 0.5f, 0.5f, 0,0,1,   0.5f,-0.5f, 0.5f, 0,0,1,
        // cara -X (izquierda): amarillo
        -0.5f,-0.5f,-0.5f, 1,1,0,  -0.5f,-0.5f, 0.5f, 1,1,0,  -0.5f, 0.5f, 0.5f, 1,1,0,
        -0.5f, 0.5f, 0.5f, 1,1,0,  -0.5f, 0.5f,-0.5f, 1,1,0,  -0.5f,-0.5f,-0.5f, 1,1,0,
        // cara +Y (arriba): cian
        -0.5f, 0.5f, 0.5f, 0,1,1,   0.5f, 0.5f, 0.5f, 0,1,1,   0.5f, 0.5f,-0.5f, 0,1,1,
         0.5f, 0.5f,-0.5f, 0,1,1,  -0.5f, 0.5f,-0.5f, 0,1,1,  -0.5f, 0.5f, 0.5f, 0,1,1,
        // cara -Y (abajo): magenta
        -0.5f,-0.5f,-0.5f, 1,0,1,   0.5f,-0.5f,-0.5f, 1,0,1,   0.5f,-0.5f, 0.5f, 1,0,1,
         0.5f,-0.5f, 0.5f, 1,0,1,  -0.5f,-0.5f, 0.5f, 1,0,1,  -0.5f,-0.5f,-0.5f, 1,0,1,
    };

    // Piso: cuadrado de lado 1 en y = 0 (LOCAL), gris. Se escala a 30 x 30 con su M.
    // Orden antihorario visto desde arriba -> su normal (producto cruz) apunta a +Y.
    const float piso[] = {
        -0.5f, 0.0f,  0.5f, 0.55f,0.55f,0.55f,   0.5f, 0.0f,  0.5f, 0.55f,0.55f,0.55f,
         0.5f, 0.0f, -0.5f, 0.55f,0.55f,0.55f,   0.5f, 0.0f, -0.5f, 0.55f,0.55f,0.55f,
        -0.5f, 0.0f, -0.5f, 0.55f,0.55f,0.55f,  -0.5f, 0.0f,  0.5f, 0.55f,0.55f,0.55f,
    };
    const glm::mat4 M_PISO = glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.5f, 0.0f)),
                                        glm::vec3(30.0f, 1.0f, 30.0f));  // local -> mundo

    // Geometría iluminada: x, y, z, r, g, b, nx, ny, nz, u, v. Vértices 0..35 = cubo, 36..41 = piso.
    // (El arreglo 'vertices' de 6 floats se sigue usando para el picking y las normales de depuración.)
    // Piso de 30 x 30 con u, v de 0 a 15: la baldosa (2 x 2 baldosas) se repite 15 veces por lado,
    // o sea una baldosa por unidad de mundo.
    std::vector<float> geometria;
    agregarConNormales(geometria, vertices, 12, 1.0f);
    agregarConNormales(geometria, piso, 2, 15.0f);

    GLuint vao = 0, vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, geometria.size() * sizeof(float), geometria.data(), GL_STATIC_DRAW);
    const GLsizei pasoLuz = 11 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, pasoLuz, (void*)0);                    // aPos
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, pasoLuz, (void*)(3 * sizeof(float)));  // aColor
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, pasoLuz, (void*)(6 * sizeof(float)));  // aNormal
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, pasoLuz, (void*)(9 * sizeof(float)));  // aUV
    glEnableVertexAttribArray(3);
    glBindVertexArray(0);
    const GLsizei paso = 6 * sizeof(float);  // los VAO de depuración: x, y, z, r, g, b

    // Texturas: caja para los cubos, baldosa para el piso (unidad de textura 0).
    GLuint texCaja = cargarTextura(std::string(RUTA_ASSETS) + "texturas/caja.png");
    GLuint texBaldosa = cargarTextura(std::string(RUTA_ASSETS) + "texturas/baldosa.png");
    GLuint texTerrazo = cargarTextura(std::string(RUTA_ASSETS) + "texturas/terrazo.png");  // granito del edificio
    OpcionesTextura opcionesTex, opcionesTexAplicadas;
    glUseProgram(programaLuz);
    glUniform1i(glGetUniformLocation(programaLuz, "uTextura"), 0);  // sampler -> unidad 0
    glUniform1i(glGetUniformLocation(programaLuz, "uMapaNormales"), 2);  // unidad 2 (la 1 es la de sombras)
    GLint locUsarMapaNormales = glGetUniformLocation(programaLuz, "uUsarMapaNormales");
    GLint locUsarTextura = glGetUniformLocation(programaLuz, "uUsarTextura");
    GLint locMapeoPlanar = glGetUniformLocation(programaLuz, "uMapeoPlanar");
    GLint locTamBaldosa = glGetUniformLocation(programaLuz, "uTamBaldosa");

    // Edificio (BORRADOR desde el plano de evacuación, escala provisional): grafo de escena + BVH para el picking.
    GrafoEscena edificio;
    cargarModelo(std::string(RUTA_ASSETS) + "edificio/edificio_borrador.glb", edificio);
    // Losa del techo del 3er piso (nodos "TechoAzotea..."): se oculta cuando la cámara está
    // encima del edificio (y > 9.2), para poder ver la simulación desde arriba.
    std::vector<bool> esTechoAzotea(edificio.instancias.size());
    for (size_t i = 0; i < edificio.instancias.size(); i++)
        esTechoAzotea[i] = edificio.nodos[edificio.instancias[i].nodo].nombre.rfind("TechoAzotea", 0) == 0;
    BVH bvh;
    construirBVH(bvh, edificio);
    std::cout << "BVH: " << bvh.nodos.size() << " nodos para " << edificio.instancias.size() << " mallas\n";

    // Navegación: grafo armado desde el JSON del edificio (ambientes, aberturas, escaleras).
    GrafoNav grafoNav;
    cargarGrafoNav(std::string(RUTA_ASSETS) + "edificio/edificio_borrador.json", grafoNav);
    const auto hojasPuertas = vincularHojas(edificio, grafoNav);
    EstadoNav nav;
    // Órdenes (texto o voz). La IA se declara ANTES: así se destruye después de los hilos que la usan.
    ConfigIA configIA = leerConfigIA(RUTA_CONFIG);
    std::unique_ptr<IAOllama> ia;
    if (!configIA.modelo.empty()) ia = std::make_unique<IAOllama>(configIA.url, configIA.modelo, configIA.timeoutSeg);
    if (ensayarCaida)
        ia = std::make_unique<IAOllama>("http://127.0.0.1:9", configIA.modelo, 2);
    EstadoOrdenes ordenes;
    ordenes.rutaCSV = std::string(RUTA_PRUEBAS) + "ordenes.csv";
    if (ensayarVisual) ordenes.rutaCSV.clear();
    ordenes.ia = ia.get();
    if (ia && !ensayarCaida) {  // cargar el modelo en la GPU en otro hilo: la ventana abre ya
        IAOllama* p = ia.get();
        ordenes.cargaIA = std::async(std::launch::async, [p]() { return p->precalentar(); });
        ordenes.estadoIA = "cargando " + configIA.modelo + " en Ollama...";
    }
    // Voz: micrófono + whisper (STT) + Piper (TTS). Sin modelos o sin micrófono, sigue por texto.
    EstadoVoz voz;
    iniciarVoz(voz, leerConfigVoz(RUTA_CONFIG), ensayarVisual ? ensayo.carpeta + "/" : RUTA_PRIVADOS);
    if (ensayarVisual && !ensayarMicrofono) cerrarMicrofono(voz.mic);  // una sola fuente de muestras
    std::cout << "Voz: STT " << voz.estadoStt << " | TTS " << voz.estadoTts << std::endl;
    Animador animPrincipal;             // avatar principal (el que recibe las órdenes)
    float rumboPrincipal = 0.0f;
    glm::vec2 posPrincipalPrevia(0.0f);

    // Simulación de evacuación: agentes iniciales (50, semilla 1) en estado Normal.
    reiniciarSimulacion(sim, grafoNav, 50, 1);
    GLsizei nVerticesCilindro = 0;
    GLuint vaoCilindro = crearCilindro(16, nVerticesCilindro);

    // Avatares con esqueleto (los integrantes escaneados): rutas de config_local.json; si no hay,
    // la app sigue sin avatar. modelosAvatar[0] es el principal; los agentes se reparten todos en orden.
    std::vector<ModeloAvatar> modelosAvatar;
    std::map<std::string, int> indicesRig;
    auto cargarRig = [&](const std::string& ruta) {
        auto it = indicesRig.find(ruta);
        if (it != indicesRig.end()) return it->second;
        int indice = (int)modelosAvatar.size();
        modelosAvatar.emplace_back();
        cargarAvatar(ruta, modelosAvatar.back());
        std::cout << modelosAvatar.back().mensaje << "\n";
        if (!modelosAvatar.back().cargado) {
            modelosAvatar.pop_back();
            indice = -1;
        }
        indicesRig.emplace(ruta, indice);
        return indice;
    };
    {
        std::string mensaje;
        for (const std::string& ruta : rutasRigDesdeConfig(RUTA_CONFIG, mensaje))
            cargarRig(ruta);
        if (modelosAvatar.empty()) {
            modelosAvatar.emplace_back();
            modelosAvatar[0].mensaje = mensaje;
            std::cout << mensaje << "\n";
        }
    }
    // Los agentes usan SOLO los modelos de "avatar_motor" (los integrantes).
    const size_t nModelosAgentes = modelosAvatar.size();
    // Personas fijas: comparten la malla y el esqueleto, cada una tiene su propio reproductor.
    struct PersonaDibujo { PersonaFija p; int modelo; Animador anim; };
    std::vector<PersonaDibujo> personas;
    for (const PersonaFija& p : leerPersonas(std::string(RUTA_ASSETS) + "edificio/edificio_borrador.json")) {
        std::string ruta = rutaRigDe(RUTA_CONFIG, p.avatar);
        if (ruta.empty()) continue;
        int modelo = cargarRig(ruta);
        if (modelo < 0) continue;
        int clip = buscarClip(modelosAvatar[modelo], p.animacion);
        if (clip < 0) continue;
        Animador anim;
        anim.reproducir(clip, true);
        anim.t = 0.23f * (float)(personas.size() % 7);  // evita que todos escriban al mismo tiempo
        personas.push_back({ p, modelo, anim });
    }
    std::cout << "Personas fijas: " << personas.size() << "\n";
    ModeloAvatar& avatar = modelosAvatar[0];  // el principal (y el de prueba del panel)
    std::vector<BocaAvatar> bocas;            // dónde está la boca de cada modelo (visemas)
    for (const ModeloAvatar& ma : modelosAvatar) bocas.push_back(medirBoca(ma));
    const int CLIP_IDLE = buscarClip(avatar, "Idle"), CLIP_CAMINAR = buscarClip(avatar, "Caminar");
    glUseProgram(programaPiel);
    glUniform1i(glGetUniformLocation(programaPiel, "uTextura"), 0);
    glUniform1i(glGetUniformLocation(programaPiel, "uMapeoPlanar"), 0);
    // Estado visual de cada agente (no es simulación: solo cómo se dibuja).
    struct VisualAgente {
        Animador anim;
        EstadoAgente previo = EstadoAgente::Normal;
        bool reaccionando = false;
        float rumbo = 0.0f;          // ángulo alrededor de Y: el modelo mira a +Z; R_y(rumbo)·(0,0,1) = dirección
        glm::vec2 posPrevia{ 0.0f };
        float fase = 0.0f;           // 0..1: desfase de su animación (no todos respiran a la vez)
    };
    std::vector<VisualAgente> visual;
    double tSimPrevio = 0.0;
    EstadoPanelAvatar panelAvatar;
    if (CLIP_IDLE >= 0) panelAvatar.clip = CLIP_IDLE;     // el de prueba empieza respirando
    Animador animPrueba;                                 // avatar de prueba (animación elegida en el panel)
    std::vector<glm::mat4> globalPrueba, pielPrueba;      // sus matrices de este cuadro (para el panel)
    // Avatares dibujados en este cuadro: matriz local -> mundo y matrices globales (para el esqueleto).
    struct AvatarDibujado { glm::mat4 M; std::vector<glm::mat4> global, piel; int modelo = 0; FormaBoca boca; };
    std::vector<AvatarDibujado> avataresCuadro;

    // Vértice resaltado: UN punto blanco que pasa por el mismo shader (mismas M, V, P).
    // Su posición local se actualiza cada cuadro con el vértice elegido en el inspector.
    float punto[6] = { 0, 0, 0, 1, 1, 1 };  // x, y, z, r, g, b
    GLuint vaoPunto = 0, vboPunto = 0;
    glGenVertexArrays(1, &vaoPunto);
    glGenBuffers(1, &vboPunto);
    glBindVertexArray(vaoPunto);
    glBindBuffer(GL_ARRAY_BUFFER, vboPunto);
    glBufferData(GL_ARRAY_BUFFER, sizeof(punto), punto, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, paso, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    // Rayo del picking: 3 vértices en MUNDO (M = identidad).
    // 0 y 1 = la línea (amarilla), 2 = el punto de impacto (rojo).
    float rayoVerts[3 * 6] = { 0 };
    GLuint vaoRayo = 0, vboRayo = 0;
    glGenVertexArrays(1, &vaoRayo);
    glGenBuffers(1, &vboRayo);
    glBindVertexArray(vaoRayo);
    glBindBuffer(GL_ARRAY_BUFFER, vboRayo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(rayoVerts), rayoVerts, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, paso, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    // Depuración: buffer que se rellena cada cuadro con lo que haya que dibujar (líneas o triángulos).
    GLuint vaoDepuracion = 0, vboDepuracion = 0;
    glGenVertexArrays(1, &vaoDepuracion);
    glGenBuffers(1, &vboDepuracion);
    glBindVertexArray(vaoDepuracion);
    glBindBuffer(GL_ARRAY_BUFFER, vboDepuracion);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, paso, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    // Gizmo: 3 líneas (6 vértices) en MUNDO, desde el centro del objeto a lo largo de cada eje.
    float gizmoVerts[6 * 6] = { 0 };
    GLuint vaoGizmo = 0, vboGizmo = 0;
    glGenVertexArrays(1, &vaoGizmo);
    glGenBuffers(1, &vboGizmo);
    glBindVertexArray(vaoGizmo);
    glBindBuffer(GL_ARRAY_BUFFER, vboGizmo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(gizmoVerts), gizmoVerts, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, paso, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    glEnable(GL_DEPTH_TEST);

    // Los mismos 36 vértices se dibujan 5 veces; solo cambia M. El quinto es el cubo móvil.
    // Los 4 primeros son editables con el gizmo. { posición, ángulos, escala }, velocidad de giro.
    Cubo cubos[] = {
        { { { 0.0f,  0.0f,  0.0f}, {0, 0, 0}, {1.0f, 1.0f, 1.0f} }, 1.0f },  // 0: centro, gira (objetivo orbital)
        { { { 3.0f,  0.0f, -1.5f}, {0, 0, 0}, {1.0f, 1.0f, 1.0f} }, 0.5f },  // 1: derecha, gira lento (inspección)
        { { {-3.0f,  0.5f, -1.0f}, {0, 0, 0}, {1.0f, 2.0f, 1.0f} }, 0.0f },  // 2: izquierda, alto y quieto
        { { { 0.0f, -0.25f,-5.0f}, {0, 0, 0}, {3.0f, 0.5f, 2.0f} }, 0.0f },  // 3: fondo, plano y quieto
    };
    const int N_EDITABLES = 4;            // el 5.º (móvil) lo controla el recorrido
    const float LARGO_GIZMO = 1.5f;       // largo de cada eje del gizmo, en unidades de mundo
    const int N_CUBOS = 5;
    const char* nombresCubos[N_CUBOS] = {
        "0: centro (gira)", "1: derecha (gira lento)", "2: izquierda (alto)",
        "3: fondo (plano)", "4: movil (recorrido)",
    };
    // Material de cada cubo (Ka = Kd = color, Ks gris, brillo) y del piso. Editables en el panel.
    Material materiales[N_CUBOS] = {
        materialDeColor({0.80f, 0.20f, 0.20f}, 0.5f, 32.0f),  // 0: rojo
        materialDeColor({0.20f, 0.40f, 0.90f}, 0.5f, 64.0f),  // 1: azul
        materialDeColor({0.90f, 0.80f, 0.20f}, 0.5f, 32.0f),  // 2: amarillo
        materialDeColor({0.30f, 0.70f, 0.30f}, 0.2f, 16.0f),  // 3: verde
        materialDeColor({0.90f, 0.50f, 0.10f}, 0.8f, 128.0f), // 4: naranja, muy brillante
    };
    const Material MATERIAL_PISO = materialDeColor({0.55f, 0.55f, 0.55f}, 0.1f, 8.0f);
    EstadoInspector inspector;
    bool mirando = false;  // clic derecho mantenido en la cámara libre
    int ejeArrastrado = -1;        // eje del gizmo que se está arrastrando (-1 = ninguno)
    glm::vec2 mouseAnterior(0.0f); // mouse del cuadro anterior, en píxeles del framebuffer

    double xAnterior, yAnterior;
    glfwGetCursorPos(ventana, &xAnterior, &yAnterior);
    double tAnterior = glfwGetTime();

    MedidorFPS medidor;
    std::ofstream csvFps;
    double tInicioMedicion = 0.0;
    if (medirFps > 0.0f) {
        glfwSwapInterval(0);   // sin esperar al refresco del monitor: se mide lo que da la GPU
        colaComandos.encolar(cmdIniciarEvacuacion());
#ifdef NDEBUG
        const std::string build = "release";   // compilado optimizado
#else
        const std::string build = "debug";     // sin optimizar (el que se usa para depurar)
#endif
        csvFps.open(std::string(RUTA_PRUEBAS) + "rendimiento_" + build + ".csv");
        csvFps << "# GPU: " << glGetString(GL_RENDERER) << " | OpenGL " << glGetString(GL_VERSION)
               << " | ventana 1280x720 | build " << build << "\n";
        csvFps << "t_s,fps,ms_medio,ms_peor,agentes_en_piso,triangulos_edificio\n";
        tInicioMedicion = glfwGetTime();
    }
    if (ensayarVisual) {
        ensayo.inicio = glfwGetTime();
        // La salida que queda a menos distancia al iniciar se bloquea en su umbral de planta baja.
        ensayo.obstaculo = nodoBloqueableCercano(grafoNav, {0.0f, -grafoNav.elevacion, 0.0f}, 0.25f);
        unsigned semilla = argc > 4 ? (unsigned)std::atoi(argv[4]) : 3;
        colaComandos.encolar(cmdReiniciar(50, semilla));
        camara.posLibre = {45.0f, 21.0f, -30.0f};
        camara.fLibre = glm::normalize(glm::vec3(18.0f, 3.0f, 0.0f) - camara.posLibre);
        camara.uLibre = glm::normalize(glm::cross(glm::cross(camara.fLibre, {0, 1, 0}), camara.fLibre));
        camara.fovY = 58.0f;
    }
    glm::vec2 teclasPersonajePrevias(0.0f);
    while (!glfwWindowShouldClose(ventana)) {
        // Tiempo entre cuadros (dt) y movimiento del mouse desde el cuadro anterior
        double t = glfwGetTime();
        float dt = (float)(t - tAnterior);
        tAnterior = t;
        registrarCuadro(medidor, dt);
        if (medirFps > 0.0f && medidor.nuevo) {
            int enPiso = 0;
            for (const Agente& a : sim.agentes) enPiso += enPisoInicial(a.estado);
            csvFps << t - tInicioMedicion << "," << medidor.fps << "," << medidor.msMedio << "," << medidor.msPeor << ","
                   << enPiso << "," << edificio.totalTriangulos << "\n";
            if (t - tInicioMedicion > medirFps) glfwSetWindowShouldClose(ventana, 1);
        }
        if (cambioCamara) {
            actualizarTitulo(ventana);
            cambioCamara = false;
        }

        // Cámara libre: se mira con el mouse SOLO mientras se mantiene el clic derecho
        // (así el mouse queda libre para usar el panel). Si el clic empezó sobre el panel,
        // no cuenta. Al capturar/soltar el cursor salta: se ignora ese salto.
        bool clicDerecho = glfwGetMouseButton(ventana, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
        bool quiereMirar = camara.tipo == TipoCamara::Libre && clicDerecho &&
                           (mirando || !ImGui::GetIO().WantCaptureMouse);
        if (quiereMirar != mirando) {
            mirando = quiereMirar;
            glfwSetInputMode(ventana, GLFW_CURSOR, mirando ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            glfwGetCursorPos(ventana, &xAnterior, &yAnterior);
        }
        double x, y;
        glfwGetCursorPos(ventana, &x, &y);
        double dx = x - xAnterior, dy = y - yAnterior;
        xAnterior = x;
        yAnterior = y;
        moverCamara(ventana, dt, mirando, dx, dy);
        if (capIndice < capVistas.size()) {  // modo captura: cámara libre en la vista pedida
            const VistaCaptura& cv = capVistas[capIndice];
            camara.tipo = TipoCamara::Libre;
            camara.perspectiva = true;
            camara.fovY = cv.fovY;
            voz.visemaFijo = cv.visema;
            if (cv.normales >= 0) opcionesTex.normales = cv.normales == 1;
            camara.posLibre = cv.ojo;
            camara.fLibre = glm::normalize(cv.mira - cv.ojo);
            glm::vec3 arriba(0.0f, 1.0f, 0.0f);  // u = arriba sin su parte a lo largo de f (Gram-Schmidt)
            camara.uLibre = glm::normalize(arriba - glm::dot(arriba, camara.fLibre) * camara.fLibre);
        }

        glm::vec3 posMovil, dirMovil;
        posicionEnRecorrido((float)t, posMovil, dirMovil);
        if (camara.tipo == TipoCamara::Personaje) {
            const glm::vec2 p = sim.avatar.pos;
            encuadrarPersonaje(camara, pisoAMundo(grafoNav, { p.x, 0.0f, p.y }), bvh, edificio);
        } else {
            actualizarSeguimiento(camara, posMovil, dirMovil, dt);
        }

        int ancho, alto;
        glfwGetFramebufferSize(ventana, &ancho, &alto);
        if (ancho == 0 || alto == 0) {  // minimizada: no dividir entre 0
            glfwPollEvents();
            continue;
        }
        glViewport(0, 0, ancho, alto);  // NDC -> ventana

        // V: mundo -> vista, para la cámara activa (siempre con miLookAt)
        OjoCentroUp ocu = calcularOjoCentroUp(camara);
        glm::mat4 V = miLookAt(ocu.ojo, ocu.centro, ocu.up);

        // P: vista -> recorte. En la libre no hay objetivo: se usa distancia 8 para la ortográfica.
        float distancia = (camara.tipo == TipoCamara::Libre) ? 8.0f : glm::length(ocu.centro - ocu.ojo);
        glm::mat4 P = matrizProyeccion(camara, (float)ancho / (float)alto, distancia);

        // Mouse en píxeles del FRAMEBUFFER (origen arriba-izquierda). GLFW lo da en coordenadas
        // de ventana; se escala por si difieren (pantallas con escala de DPI).
        int anchoVentana, altoVentana;
        glfwGetWindowSize(ventana, &anchoVentana, &altoVentana);
        glm::vec2 mouse((float)x * ancho / std::max(anchoVentana, 1), (float)y * alto / std::max(altoVentana, 1));
        bool clicIzq = glfwGetMouseButton(ventana, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        if (!inspector.verCubos) inspector.seleccionado = -1;  // cubos ocultos: no se seleccionan
        int sel = inspector.seleccionado;     // cubo de prueba elegido (-1 = ninguno)
        int nodoSel = inspector.nodoSel;      // elemento del edificio elegido (-1 = ninguno)
        Transformacion* trSel = nodoSel >= 0 ? &edificio.nodos[nodoSel].edicion
                              : (sel >= 0 && sel < N_EDITABLES ? &cubos[sel].tr : nullptr);

        // Gizmo: mientras se arrastra un eje, el movimiento del mouse cambia SOLO esa componente.
        if (!clicIzq) ejeArrastrado = -1;
        if (ejeArrastrado >= 0 && trSel && mouse != mouseAnterior) {
            arrastrarGizmo(modoGizmo, ejeArrastrado, *trSel, centroGizmo(edificio, nodoSel, cubos[std::max(sel, 0)].tr),
                           LARGO_GIZMO, mouseAnterior, mouse, ocu.ojo, V, P, ancho, alto);
            if (nodoSel >= 0) {
                // El nodo cambió: se recalcula M_mundo de su subárbol (recorrido recursivo desde
                // él, con la M_mundo de su padre), los triángulos en mundo y la BVH.
                const Nodo& n = edificio.nodos[nodoSel];
                actualizarTransformaciones(edificio, nodoSel,
                                           n.padre >= 0 ? edificio.nodos[n.padre].Mmundo : glm::mat4(1.0f));
                actualizarInstancias(edificio);
                construirBVH(bvh, edificio);
            }
        }

        // Animación: los cubos que giran suman ángulo en Y, salvo el seleccionado
        // (se pausa para poder editarlo sin que se mueva).
        for (int i = 0; i < N_EDITABLES; i++)
            if (i != sel) cubos[i].tr.angulos.y += cubos[i].velocidadGiro * dt;

        // M: local -> mundo de cada cubo en este cuadro. Se calculan UNA vez y las usan
        // el dibujo (shader), el inspector y el picking (CPU): son exactamente las mismas.
        glm::mat4 modelos[N_CUBOS];
        for (int i = 0; i < N_EDITABLES; i++)
            modelos[i] = matrizModelo(cubos[i].tr);  // M = T · R · S
        // Cubo móvil. M = T(pos) · R_y(ángulo) · S. El ángulo gira la cara roja (+Z local)
        // hacia la dirección de avance: R_y(θ)·(0,0,1) = (sen θ, 0, cos θ) = dir => θ = atan2(dir.x, dir.z).
        {
            glm::mat4 M(1.0f);
            M = glm::translate(M, posMovil);
            M = glm::rotate(M, std::atan2(dirMovil.x, dirMovil.z), glm::vec3(0.0f, 1.0f, 0.0f));
            M = glm::scale(M, glm::vec3(0.6f));
            modelos[4] = M;
        }

        // Ejes del gizmo de lo seleccionado y cuál está bajo el mouse (se resalta en amarillo).
        glm::vec3 ejes[3];
        glm::vec3 centroSel = centroGizmo(edificio, nodoSel, cubos[std::max(sel, 0)].tr);
        int ejeResaltado = ejeArrastrado;
        if (trSel) {
            ejesGizmo(modoGizmo, *trSel, ejes);
            if (ejeResaltado < 0 && !ImGui::GetIO().WantCaptureMouse)
                ejeResaltado = ejeBajoMouse(mouse, centroSel, ejes, LARGO_GIZMO, V, P, ancho, alto);
        }

        // Al PRESIONAR el clic izquierdo (no mientras se mantiene), fuera del panel:
        // si está sobre un eje del gizmo, empieza el arrastre; si no, picking (selecciona).
        bool presiono = clicIzqPendiente;  // hubo un PRESS desde el cuadro anterior
        clicIzqPendiente = false;
        bool clicEscena = presiono && !mirando && !ImGui::GetIO().WantCaptureMouse;
        if (clicEscena && nav.modoClic != ModoClic::Seleccionar) {
            // Modos de navegación: el clic NO selecciona ni arrastra el gizmo; solo busca qué punto
            // del edificio tocó (mismo rayo y misma BVH) y lo pasa de mundo al sistema del piso.
            Rayo r = rayoDesdeVentana(mouse.x, mouse.y, ancho, alto, V, P);
            ResultadoPicking toque = pickingBVH(bvh, edificio, r);
            if (!toque.hay) {
                nav.mensaje = "El clic no toco el edificio.";
            } else {
                nav.hayPunto = true;
                nav.ultimoPunto = mundoAPiso(grafoNav, toque.punto);
                if (nav.modoClic == ModoClic::Origen) {
                    fijarOrigen(nav, grafoNav, nav.ultimoPunto);
                } else if (nav.modoClic == ModoClic::FocoIncendio) {
                    // Solo se ANOTA el foco en el panel; el incendio empieza con el comando IniciarIncendio.
                    int amb = ambienteEn(grafoNav, nav.ultimoPunto.x, nav.ultimoPunto.z);
                    if (amb >= 0) {
                        panelSim.foco = amb;
                        panelSim.focoAlAzar = false;
                        panelSim.escenario = 1;
                        nav.mensaje = "Foco de incendio: " + grafoNav.ambientes[amb].nombre;
                    } else {
                        nav.mensaje = "El foco debe estar dentro de un ambiente.";
                    }
                } else {
                    alternarBloqueo(nav, grafoNav, colaComandos, nav.ultimoPunto);
                }
            }
        } else if (clicEscena) {
            if (ejeResaltado >= 0) {
                ejeArrastrado = ejeResaltado;
            } else {
                inspector.rayo = rayoDesdeVentana(mouse.x, mouse.y, ancho, alto, V, P, &inspector.pasos);
                inspector.hayRayo = true;
                // Cubos de prueba (si se ven): fuerza bruta, son solo 60 triángulos.
                Impacto cubo;
                if (inspector.verCubos) cubo = lanzarRayo(inspector.rayo, modelos, N_CUBOS, vertices, 12);
                // Edificio: con BVH. La fuerza bruta se corre solo para comparar en el panel.
                ResultadoPicking conBVH = pickingBVH(bvh, edificio, inspector.rayo);
                ResultadoPicking sinAcel = pickingFuerzaBruta(edificio, inspector.rayo);
                inspector.triConBVH = conBVH.triangulosProbados;
                inspector.cajasBVH = conBVH.cajasProbadas;
                inspector.triSinAcel = sinAcel.triangulosProbados;
                inspector.mismoResultado = conBVH.hay == sinAcel.hay &&
                    (!conBVH.hay || (conBVH.instancia == sinAcel.instancia && conBVH.triangulo == sinAcel.triangulo));

                // Gana el impacto más cercano (cubo o edificio).
                inspector.seleccionado = inspector.nodoSel = inspector.instanciaSel = -1;
                inspector.impacto = Impacto();
                if (cubo.hay && (!conBVH.hay || cubo.distancia < conBVH.t)) {
                    inspector.impacto = cubo;
                    inspector.seleccionado = inspector.cubo = cubo.objeto;
                } else if (conBVH.hay) {
                    inspector.impacto.hay = true;
                    inspector.impacto.objeto = -1;  // -1 = no es un cubo
                    inspector.impacto.triangulo = conBVH.triangulo;
                    inspector.impacto.punto = conBVH.punto;
                    inspector.impacto.distancia = conBVH.t;
                    inspector.instanciaSel = conBVH.instancia;
                    inspector.trianguloSel = conBVH.triangulo;
                    inspector.verticeTri = 0;
                    // Se selecciona el ELEMENTO (padre de la malla tocada) para mover todas sus piezas.
                    int nodoMalla = edificio.instancias[conBVH.instancia].nodo;
                    int padre = edificio.nodos[nodoMalla].padre;
                    inspector.nodoSel = padre > 0 ? padre : nodoMalla;
                    // Se recuerda también para la tecla B (bloquear lo más cercano a este clic).
                    nav.hayPunto = true;
                    nav.ultimoPunto = mundoAPiso(grafoNav, conBVH.punto);
                }
            }
        }
        mouseAnterior = mouse;

        // ---- Navegación ----
        // Tecla B o botón: bloquear/desbloquear lo más cercano al último punto tocado (cualquier modo).
        if (teclaBPendiente || nav.pedirBloqueo) {
            teclaBPendiente = nav.pedirBloqueo = false;
            if (nav.hayPunto) alternarBloqueo(nav, grafoNav, colaComandos, nav.ultimoPunto);
            else nav.mensaje = "Primero haz clic cerca de una puerta, paso o escalera.";
        }
        // ---- Simulación: paso fijo de 1/60 s, independiente de los FPS del render ----
        // Recibe el tiempo real de este cuadro; aplica los comandos encolados y avanza 0, 1 o
        // varios pasos según lo acumulado. El render de abajo solo DIBUJA el estado resultante.
        double tiempoAntes = sim.tiempo;
        leerTecladoPersonaje(ventana, teclasPersonajePrevias);
        actualizarSimulacion(sim, grafoNav, colaComandos, dt);
        animarPuertas(edificio, bvh, grafoNav, hojasPuertas, dt);
        sincronizarLuces(sim, iluminacion);                            // luces pedidas por orden
        atenderOrdenes(ordenes, sim, grafoNav, iluminacion, colaComandos, (float)t);  // respuesta tras ejecutar
        if (teclaVPendiente) {
            teclaVPendiente = false;
            pulsarParaHablar(voz);
        }
        atenderVoz(voz, ordenes, sim, grafoNav, iluminacion, colaComandos, (float)t);  // no espera a nadie
        // Boca del que habla: el reloj es el CURSOR del audio (lo que ya sonó), no el reloj del cuadro.
        FormaBoca bocaVoz;
        if (sonando(voz.altavoz)) bocaVoz = bocaEn(voz.pista, segundosReproducidos(voz.altavoz), voz.sincronizarLabios);
        if (ensayarVisual) {
            if (ensayo.fase == 0 && voz.sttListo && ensayo.obstaculo >= 0) {
                colaComandos.encolar(cmdIniciarIncendio(-1, 45.0f, 0.5f));
                colaComandos.encolar(cmdBloquearAbertura(ensayo.obstaculo, true));
                ensayo.fase = 1;
            } else if (ensayo.fase == 1 && sim.alarma && grafoNav.nodos[ensayo.obstaculo].bloqueado &&
                       sim.tiempo - sim.tAlarma >= 2.0) {
                ordenes.iaSoloSiHaceFalta = !ensayarCaida;
                ensayo.pasosConsulta = sim.pasos;
                if (ensayarMicrofono) {
                    pulsarParaHablar(voz);
                    std::cout << "Microfono listo; espera la calibracion y di la orden." << std::endl;
                } else {
                    std::vector<float> muestras(FRECUENCIA_MIC / 2, 0.0f);
                    muestras.insert(muestras.end(), ensayo.audio.begin(), ensayo.audio.end());
                    muestras.resize(muestras.size() + FRECUENCIA_MIC + 160, 0.0f);
                    escuchar(voz.mic);
                    for (size_t i = 0; i + 160 <= muestras.size(); i += 160)
                        procesarBloque(voz.mic, &muestras[i], 160);
                    std::cout << "Detector de turno: " << nombreEstadoMicro(voz.mic.estado) << "\n";
                }
                ensayo.fase = 2;
            }
            if (ensayo.fase >= 2 && sonando(voz.altavoz)) {
                ensayo.aperturaMin = std::min(ensayo.aperturaMin, bocaVoz.apertura);
                ensayo.aperturaMax = std::max(ensayo.aperturaMax, bocaVoz.apertura);
            }
            if (t - ensayo.inicio > 60.0 || (ensayo.fase >= 2 && ordenes.nRespuestas > 0 && !ordenes.validacion.ok)) {
                std::cerr << "Ensayo visual incompleto. STT: " << voz.estadoStt << "; TTS: " << voz.estadoTts
                          << "; respuesta: " << ordenes.respuesta << "\n";
                glfwSetWindowShouldClose(ventana, 1);
            }
        }

        // ---- Animación de los avatares (sigue al tiempo SIMULADO: se congela en pausa, va x4 a x4) ----
        avataresCuadro.clear();
        if (avatar.cargado) {
            double dtSim = sim.tiempo - tSimPrevio;
            if (visual.size() != sim.agentes.size() || dtSim < 0.0) {  // Reiniciar: estado visual nuevo
                visual.assign(sim.agentes.size(), VisualAgente());
                for (size_t i = 0; i < visual.size(); i++) {
                    visual[i].posPrevia = sim.agentes[i].pos;
                    visual[i].fase = (float)((i * 37) % 100) / 100.0f;  // cada uno en otro momento del ciclo
                }
                dtSim = 0.0;
            }
            tSimPrevio = sim.tiempo;
            for (size_t i = 0; i < sim.agentes.size(); i++) {
                const Agente& ag = sim.agentes[i];
                VisualAgente& va = visual[i];
                if (i % panelAvatar.cadaN != 0 || ag.estado == EstadoAgente::Evacuado) { va.previo = ag.estado; continue; }
                // Modelo de este agente: los integrantes en orden (el primer agente dibujado usa el
                // modelo 0, el siguiente el 1, ...). Las animaciones tienen los mismos nombres en todos.
                int k = (int)((i / panelAvatar.cadaN) % nModelosAgentes);
                const ModeloAvatar& ma = modelosAvatar[k];
                const int cRea = buscarClip(ma, "Reaccionar"), cCam = buscarClip(ma, "Caminar");
                const int cAga = buscarClip(ma, "Agacharse"), cIdle = buscarClip(ma, "Idle");
                // Estado -> animación. Al ENTRAR en Alerta, Reaccionar una vez; luego la del estado.
                if (ag.estado == EstadoAgente::Alerta && va.previo != EstadoAgente::Alerta) {
                    va.anim.reproducir(cRea, false);
                    va.reaccionando = true;
                }
                if (va.reaccionando && va.anim.termino(ma)) va.reaccionando = false;
                if (!va.reaccionando) {
                    if (ag.estado == EstadoAgente::Evacuando || ag.estado == EstadoAgente::Bajando)
                        va.anim.reproducir(cCam, true);
                    else if (ag.estado == EstadoAgente::Protegiendose) va.anim.reproducir(cAga, false);
                    else va.anim.reproducir(cIdle, true);   // Normal, Alerta, Esperando
                }
                va.previo = ag.estado;
                // Velocidad de la animación: el ciclo de Caminar avanza ~1.2 m por segundo de animación;
                // si el agente va a otra rapidez, la animación se acelera o frena en la misma proporción
                // (así los pies no patinan). Al empezar un clip se corre su fase propia.
                float rapidezAnim = 1.0f;
                if (va.anim.clip == cCam && dtSim > 0.0)
                    rapidezAnim = std::clamp(glm::length(ag.pos - va.posPrevia) / (float)dtSim / 1.2f, 0.3f, 2.0f);
                if (va.anim.t == 0.0f) va.anim.t = va.fase * 2.0f;
                va.anim.avanzar((float)dtSim * rapidezAnim);
                // Rumbo: hacia donde se movió, girando suave (no de golpe) hacia ese ángulo.
                glm::vec2 d = ag.pos - va.posPrevia;
                va.posPrevia = ag.pos;
                if (glm::length(d) > 1e-3f && dtSim > 0.0) {
                    float objetivo = std::atan2(d.x, d.y);
                    float dif = std::remainder(objetivo - va.rumbo, 6.2831853f);
                    va.rumbo += dif * std::min(1.0f, 10.0f * (float)dtSim);
                }
                AvatarDibujado ad;
                ad.M = glm::rotate(glm::translate(glm::mat4(1.0f), pisoAMundo(grafoNav, ag.posicionEnPiso())),
                                   va.rumbo, glm::vec3(0.0f, 1.0f, 0.0f));   // M = T(p_mundo) · R_y(rumbo)
                posesGlobales(ma, va.anim.pose(ma), ad.global);
                matricesPiel(ma, ad.global, ad.piel);
                ad.modelo = k;
                avataresCuadro.push_back(std::move(ad));
            }
            // Avatar principal: camina (Caminar) o espera (Idle); mira hacia donde se movió.
            {
                const AvatarPrincipal& av = sim.avatar;
                glm::vec2 d = av.pos - posPrincipalPrevia;
                posPrincipalPrevia = av.pos;
                animPrincipal.reproducir(glm::length(d) > 1e-4f ? CLIP_CAMINAR : CLIP_IDLE, true);
                animPrincipal.avanzar((float)dtSim);
                if (glm::length(d) > 1e-3f) {
                    float dif = std::remainder(std::atan2(d.x, d.y) - rumboPrincipal, 6.2831853f);
                    rumboPrincipal += dif * std::min(1.0f, 10.0f * (float)dtSim);
                }
                AvatarDibujado ad;
                ad.M = glm::rotate(glm::translate(glm::mat4(1.0f), pisoAMundo(grafoNav, glm::vec3(av.pos.x, 0.0f, av.pos.y))),
                                   rumboPrincipal, glm::vec3(0.0f, 1.0f, 0.0f));  // M = T(p_mundo) · R_y(rumbo)
                std::vector<TRS> pose = animPrincipal.pose(avatar);
                abrirMandibula(avatar, bocas[0], pose, bocaVoz.apertura);   // habla el principal
                posesGlobales(avatar, pose, ad.global);
                ad.boca = bocaVoz;
                matricesPiel(avatar, ad.global, ad.piel);
                avataresCuadro.push_back(std::move(ad));
            }
            // Personas fijas: en su lugar, con su animación en bucle. M = T(p_mundo) · R_y(rumbo).
            for (PersonaDibujo& pd : personas) {
                const ModeloAvatar& ma = modelosAvatar[pd.modelo];
                pd.anim.avanzar(dt);
                AvatarDibujado ad;
                glm::vec3 pMundo(pd.p.pos.x, pd.p.elevacion, pd.p.pos.y);
                ad.M = glm::rotate(glm::translate(glm::mat4(1.0f), pMundo),
                                   glm::radians(pd.p.rumbo), glm::vec3(0.0f, 1.0f, 0.0f));
                posesGlobales(ma, pd.anim.pose(ma), ad.global);
                matricesPiel(ma, ad.global, ad.piel);
                ad.modelo = pd.modelo;
                avataresCuadro.push_back(std::move(ad));
            }
            // Avatar de prueba: en el pasillo, mirando hacia -X (hacia la cámara inicial). Tiempo REAL.
            animPrueba.reproducir(panelAvatar.clip, panelAvatar.bucle);
            animPrueba.bucle = panelAvatar.bucle;
            animPrueba.avanzar(dt);
            // También habla (o muestra el visema fijo del panel), para verlo de cerca.
            FormaBoca bocaPrueba = voz.visemaFijo >= 0 ? formaDe((Visema)voz.visemaFijo) : bocaVoz;
            std::vector<TRS> posePrueba = animPrueba.pose(avatar);
            abrirMandibula(avatar, bocas[0], posePrueba, bocaPrueba.apertura);
            posesGlobales(avatar, posePrueba, globalPrueba);
            matricesPiel(avatar, globalPrueba, pielPrueba);
            if (panelAvatar.verPrueba) {
                AvatarDibujado ad;
                ad.M = glm::rotate(glm::translate(glm::mat4(1.0f), pisoAMundo(grafoNav, glm::vec3(5.0f, 0.0f, 0.0f))),
                                   -1.5707963f, glm::vec3(0.0f, 1.0f, 0.0f));
                ad.global = globalPrueba;
                ad.piel = pielPrueba;
                ad.boca = bocaPrueba;
                avataresCuadro.push_back(std::move(ad));
            }
        }
        if (sim.tiempo < tiempoAntes) ordenes.rutas.reset();
        if (sim.cambioBloqueos) {  // se aplicó un bloqueo: la ruta del panel también cambia
            if (ordenes.rutas) {
                const ComparacionRutas& rutas = *ordenes.rutas;
                auto bloqueada = [&](const ResultadoRuta& r) {
                    return std::any_of(r.nodos.begin(), r.nodos.end(),
                                       [&](int n) { return grafoNav.nodos[n].bloqueado; });
                };
                if (bloqueada(rutas.principal) || bloqueada(rutas.alternativa)) {
                    ordenes.rutas.reset();
                    nav.mensaje = "La ultima ruta consultada cambio por un bloqueo. Vuelve a comparar las rutas.";
                }
            }
            nav.recalcular = true;
            sim.cambioBloqueos = false;
        }
        if (nav.recalcular) {
            calcularRutas(nav, grafoNav);
            nav.recalcular = false;
        }

        // La selección pudo cambiar con el clic: se vuelve a calcular para el panel y el dibujo.
        sel = inspector.seleccionado;
        nodoSel = inspector.nodoSel;
        trSel = nodoSel >= 0 ? &edificio.nodos[nodoSel].edicion
              : (sel >= 0 && sel < N_EDITABLES ? &cubos[sel].tr : nullptr);
        if (trSel) {
            ejesGizmo(modoGizmo, *trSel, ejes);
            centroSel = centroGizmo(edificio, nodoSel, cubos[std::max(sel, 0)].tr);
        }
        std::string nombreSel = nodoSel >= 0 ? rutaNodo(edificio, nodoSel) : (sel >= 0 ? nombresCubos[sel] : "");

        // Panel (se arma ahora; se dibuja al final, encima de la escena).
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        // UNA sola ventana a la izquierda con pestañas: cada panel dibuja solo su contenido y aquí se
        // elige cuál se ve. Así la escena no queda tapada por 6 ventanas sueltas.
        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(520.0f, ImGui::GetIO().DisplaySize.y - 20.0f), ImGuiCond_FirstUseEver);
        bool panelAbierto = ImGui::Begin("Panel");   // false si la ventana está plegada
        bool pestanas = panelAbierto && ImGui::BeginTabBar("pestanas", ImGuiTabBarFlags_FittingPolicyScroll);
        ImGuiTabItemFlags verCamara = ensayarVisual && ensayo.fase == 3 ? ImGuiTabItemFlags_SetSelected : 0;
        if (pestanas && ImGui::BeginTabItem("Camara", nullptr, verCamara)) {
            if (dibujarInspector(inspector, camara, modoGizmo, trSel, nombreSel, nombresCubos, modelos, N_CUBOS,
                                 edificio, ocu, V, P, ancho, alto))
                cambioCamara = true;
            ImGui::EndTabItem();
        }
        // Material editable: el de la malla tocada del edificio, o el del cubo (los 5 cubos).
        Material* matSel = nullptr;
        std::string nombreMat;
        if (inspector.instanciaSel >= 0) {
            const Instancia& ins = edificio.instancias[inspector.instanciaSel];
            matSel = &edificio.mallas[ins.malla].material;
            nombreMat = edificio.nodos[ins.nodo].nombre + " (" + edificio.mallas[ins.malla].nombreMaterial + ")";
        } else if (sel >= 0) {
            matSel = &materiales[sel];
            nombreMat = nombresCubos[sel];
        }
        if (pestanas && ImGui::BeginTabItem("Simulacion")) {
            dibujarPanelSimulacion(panelSim, sim, grafoNav, colaComandos);
            ImGui::EndTabItem();
        }
        if (pestanas && ImGui::BeginTabItem("Ordenes")) {
            dibujarPanelOrdenes(ordenes, voz, sim, grafoNav, iluminacion, colaComandos, (float)t);
            ImGui::EndTabItem();
        }
        ImGuiTabItemFlags verRutas = ensayarVisual && ensayo.fase == 2 ? ImGuiTabItemFlags_SetSelected : 0;
        if (pestanas && ImGui::BeginTabItem("Navegacion", nullptr, verRutas)) {
            if (ordenes.rutas) {
                const ComparacionRutas& rutas = *ordenes.rutas;
                ImGui::Text("Ultima comparacion (t = %.1f s)", rutas.tiempoSimulado);
                auto mostrarRuta = [&](const char* nombre, const ResultadoRuta& r) {
                    if (r.hay) ImGui::TextWrapped("%s %.1f m a %s", nombre, r.longitud,
                                                   grafoNav.nodos[r.nodos.back()].nombre.c_str());
                };
                mostrarRuta("Principal (verde):", rutas.principal);
                mostrarRuta("Alternativa (naranja):", rutas.alternativa);
                if (!rutas.principal.hay) ImGui::TextUnformatted("Sin ruta desde el origen consultado.");
                else if (rutas.evitar >= 0 && !rutas.alternativa.hay) ImGui::TextUnformatted("Sin alternativa.");
                if (ImGui::SmallButton("Ocultar la ultima comparacion")) ordenes.rutas.reset();
                ImGui::Separator();
            }
            dibujarPanelNavegacion(nav, grafoNav, colaComandos);
            ImGui::EndTabItem();
        }
        if (pestanas && ImGui::BeginTabItem("Iluminacion")) {
            dibujarPanelLuces(iluminacion, opcionesTex, matSel, nombreMat.c_str());
            ImGui::EndTabItem();
        }
        if (pestanas && ImGui::BeginTabItem("Avatar")) {
            if (ImGui::Button(camara.tipo == TipoCamara::Personaje ? "Volver a camara libre (M)" : "Controlar personaje (M)"))
                alternarCamaraPersonaje();
            ImGui::TextUnformatted("WASD para caminar por el tercer piso.");
            dibujarPanelAvatar(panelAvatar, avatar, animPrueba, globalPrueba, pielPrueba);
            ImGui::EndTabItem();
        }
        if (pestanas) ImGui::EndTabBar();
        ImGui::End();                                 // End va siempre, aunque esté plegada
        // Rendimiento: FPS y ms por cuadro (promedio y peor de cada segundo). Etiqueta fija arriba a
        // la derecha, sin barra de título, para que siempre se vea.
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 10.0f, 10.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowBgAlpha(0.6f);
        ImGui::Begin("Rendimiento", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDecoration |
                                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::Text("%.0f FPS | %.1f ms (peor %.1f ms)", medidor.fps, medidor.msMedio, medidor.msPeor);
        ImGui::TextDisabled("%d triangulos del edificio", edificio.totalTriangulos);
        ImGui::End();
        // Wrap y filtrado son estado de la textura en la GPU: se cambian solo si el panel los cambió.
        if (opcionesTex.repetir != opcionesTexAplicadas.repetir || opcionesTex.lineal != opcionesTexAplicadas.lineal ||
            opcionesTex.mipmaps != opcionesTexAplicadas.mipmaps) {
            aplicarOpciones(texCaja, opcionesTex);
            aplicarOpciones(texBaldosa, opcionesTex);
            aplicarOpciones(texTerrazo, opcionesTex);
            opcionesTexAplicadas = opcionesTex;
        }

        // ---- Pasada de SOMBRAS (desde el sol): solo profundidad, objetos opacos del edificio ----
        bool ocultarTecho = ocu.ojo.y > 11.0f;   // techo del 3er piso en y = 10.8
        glm::mat4 luzSol = matrizLuzSol(iluminacion.direccional.direccion, glm::vec3(22.0f, 4.5f, -5.0f), 40.0f);
        if (iluminacion.direccional.encendida) {
            glBindFramebuffer(GL_FRAMEBUFFER, mapaSombras.fbo);
            glViewport(0, 0, mapaSombras.tam, mapaSombras.tam);
            glClear(GL_DEPTH_BUFFER_BIT);
            glUseProgram(programaSombra);
            glUniformMatrix4fv(locSombraLuz, 1, GL_FALSE, glm::value_ptr(luzSol));
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(2.0f, 4.0f);  // aleja un poco la profundidad guardada (menos acné)
            for (size_t i = 0; i < edificio.instancias.size(); i++) {
                const Instancia& ins = edificio.instancias[i];
                if (edificio.mallas[ins.malla].material.alfa < 0.999f) continue;  // vidrio: deja pasar el sol
                if (esTechoAzotea[i] && ocultarTecho) continue;
                glUniformMatrix4fv(locSombraM, 1, GL_FALSE, glm::value_ptr(edificio.nodos[ins.nodo].Mmundo));
                glBindVertexArray(edificio.mallas[ins.malla].vao);
                glDrawArrays(GL_TRIANGLES, 0, edificio.mallas[ins.malla].nVertices);
            }
            glDisable(GL_POLYGON_OFFSET_FILL);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, ancho, alto);
        }
        // Cielo: celeste de día; casi negro si el sol está apagado (apagón).
        if (iluminacion.direccional.encendida) glClearColor(0.62f, 0.74f, 0.86f, 1.0f);
        else glClearColor(0.03f, 0.03f, 0.05f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        // El mapa de sombras va en la unidad de textura 1 (la 0 es la del material).
        auto enviarSombras = [&](GLuint prog) {
            glUniform1i(glGetUniformLocation(prog, "uMapaSombras"), 1);
            glUniformMatrix4fv(glGetUniformLocation(prog, "uLuzEspacio"), 1, GL_FALSE, glm::value_ptr(luzSol));
            glUniform1i(glGetUniformLocation(prog, "uSombras"), iluminacion.direccional.encendida ? 1 : 0);
        };
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, mapaSombras.textura);
        glActiveTexture(GL_TEXTURE0);

        // ---- Escena iluminada (Blinn-Phong): cubos y piso ----
        glUseProgram(programaLuz);
        glUniformMatrix4fv(locLuzV, 1, GL_FALSE, glm::value_ptr(V));
        glUniformMatrix4fv(locLuzP, 1, GL_FALSE, glm::value_ptr(P));
        enviarLuces(programaLuz, iluminacion, ocu.ojo, (float)t);
        enviarSombras(programaLuz);
        glUniform1i(locUsarTextura, opcionesTex.usar ? 1 : 0);
        glUniform1i(locMapeoPlanar, 0);  // cubos y piso de prueba: (u, v) del modelo
        glUniform1f(locTamBaldosa, opcionesTex.tamBaldosa);
        glActiveTexture(GL_TEXTURE0);
        if (inspector.verCubos) {  // escena de prueba: cubos con textura de caja y piso de baldosas
            glBindVertexArray(vao);
            glBindTexture(GL_TEXTURE_2D, texCaja);
            for (int i = 0; i < N_CUBOS; i++) {
                glUniformMatrix4fv(locLuzM, 1, GL_FALSE, glm::value_ptr(modelos[i]));
                glUniformMatrix3fv(locLuzN, 1, GL_FALSE, glm::value_ptr(matrizNormal(modelos[i])));
                enviarMaterial(programaLuz, materiales[i]);
                glDrawArrays(GL_TRIANGLES, 0, 36);
            }
            glUniformMatrix4fv(locLuzM, 1, GL_FALSE, glm::value_ptr(M_PISO));
            glUniformMatrix3fv(locLuzN, 1, GL_FALSE, glm::value_ptr(matrizNormal(M_PISO)));
            enviarMaterial(programaLuz, MATERIAL_PISO);
            glBindTexture(GL_TEXTURE_2D, texBaldosa);
            glDrawArrays(GL_TRIANGLES, 36, 6);
        }

        // Edificio: cada malla con la M_mundo de su nodo (grafo de escena) y su material.
        // Primero las opacas; luego las transparentes (vidrio, reja) de la más lejana a la más
        // cercana, con blending y sin escribir profundidad (si escribieran, taparían lo de atrás).
        // Texturas: si la malla trae la suya en el .glb (fotos del edificio) se usa con sus (u, v);
        // si no, el granito (pisos y escaleras) usa el terrazo con mapeo planar en mundo.
        auto dibujarInstancia = [&](const Instancia& ins) {
            const Malla& m = edificio.mallas[ins.malla];
            const glm::mat4& M = edificio.nodos[ins.nodo].Mmundo;
            bool propia = (m.textura != 0);
            bool granito = !propia && (m.nombreMaterial == "granito");
            glBindTexture(GL_TEXTURE_2D, propia ? m.textura : texTerrazo);
            glUniform1i(locUsarTextura, (propia || granito) && opcionesTex.usar ? 1 : 0);
            glUniform1i(locMapeoPlanar, granito ? 1 : 0);
            bool relieve = m.mapaNormales != 0 && opcionesTex.normales && opcionesTex.usar;
            glUniform1i(locUsarMapaNormales, relieve ? 1 : 0);
            if (relieve) {
                glActiveTexture(GL_TEXTURE2);
                glBindTexture(GL_TEXTURE_2D, m.mapaNormales);
                glActiveTexture(GL_TEXTURE0);
            }
            glUniformMatrix4fv(locLuzM, 1, GL_FALSE, glm::value_ptr(M));
            glUniformMatrix3fv(locLuzN, 1, GL_FALSE, glm::value_ptr(matrizNormal(M)));
            enviarMaterial(programaLuz, m.material);
            glBindVertexArray(m.vao);
            glDrawArrays(GL_TRIANGLES, 0, m.nVertices);
        };
        std::vector<int> transparentes;
        for (int i = 0; i < (int)edificio.instancias.size(); i++) {
            if (esTechoAzotea[i] && ocultarTecho) continue;
            if (edificio.mallas[edificio.instancias[i].malla].material.alfa < 0.999f) transparentes.push_back(i);
            else dibujarInstancia(edificio.instancias[i]);
        }
        glUniform1i(locUsarMapaNormales, 0);   // lo que sigue (agentes, escombros...) es liso
        // Agentes (opacos, antes de los transparentes): cilindro de radio 0.25 m y 1.7 m de alto.
        // M = T(p_mundo) · S(r, alto, r): local -> mundo; p_mundo = M_piso · (x, y, z) del piso 3.
        glUniform1i(locUsarTextura, 0);
        glUniform1i(locMapeoPlanar, 0);
        glBindVertexArray(vaoCilindro);
        for (size_t i = 0; i < sim.agentes.size(); i++) {
            const Agente& ag = sim.agentes[i];
            if (ag.estado == EstadoAgente::Evacuado) continue;  // ya llegó a una salida
            if (avatar.cargado && i % panelAvatar.cadaN == 0) continue;  // este se dibuja con el avatar
            // Colores en el mismo orden que los estados del panel, hasta Bajando.
            static const glm::vec3 COLOR[] = { {0.30f, 0.80f, 0.30f}, {0.75f, 0.35f, 0.95f}, {0.95f, 0.85f, 0.20f},
                                               {0.30f, 0.55f, 1.00f}, {1.00f, 0.45f, 0.10f}, {0.28f, 0.78f, 0.90f} };
            glm::vec3 pMundo = pisoAMundo(grafoNav, ag.posicionEnPiso());
            glm::mat4 M = glm::scale(glm::translate(glm::mat4(1.0f), pMundo),
                                     glm::vec3(RADIO_AGENTE, ALTO_AGENTE, RADIO_AGENTE));
            glUniformMatrix4fv(locLuzM, 1, GL_FALSE, glm::value_ptr(M));
            glUniformMatrix3fv(locLuzN, 1, GL_FALSE, glm::value_ptr(matrizNormal(M)));
            enviarMaterial(programaLuz, materialDeColor(COLOR[(int)ag.estado], 0.3f, 16.0f));
            glDrawArrays(GL_TRIANGLES, 0, nVerticesCilindro);
        }
        // Avatar principal sin modelo con piel: cilindro blanco, más alto que los agentes.
        if (!avatar.cargado) {
            glm::vec3 pMundo = pisoAMundo(grafoNav, glm::vec3(sim.avatar.pos.x, 0.0f, sim.avatar.pos.y));
            glm::mat4 M = glm::scale(glm::translate(glm::mat4(1.0f), pMundo), glm::vec3(RADIO_AGENTE, 1.9f, RADIO_AGENTE));
            glUniformMatrix4fv(locLuzM, 1, GL_FALSE, glm::value_ptr(M));
            glUniformMatrix3fv(locLuzN, 1, GL_FALSE, glm::value_ptr(matrizNormal(M)));
            enviarMaterial(programaLuz, materialDeColor({0.95f, 0.95f, 0.95f}, 0.3f, 16.0f));
            glDrawArrays(GL_TRIANGLES, 0, nVerticesCilindro);
        }
        // Avatares con piel: el vertex shader mezcla hasta 4 matrices de hueso por vértice.
        if (!avataresCuadro.empty()) {
            glUseProgram(programaPiel);
            glUniformMatrix4fv(locPielV, 1, GL_FALSE, glm::value_ptr(V));
            glUniformMatrix4fv(locPielP, 1, GL_FALSE, glm::value_ptr(P));
            enviarLuces(programaPiel, iluminacion, ocu.ojo, (float)t);
            enviarSombras(programaPiel);
            enviarMaterial(programaPiel, materialDeColor({1.0f, 1.0f, 1.0f}, 0.15f, 16.0f));  // Kd = 1: manda la textura
            for (const AvatarDibujado& ad : avataresCuadro) {
                const ModeloAvatar& ma = modelosAvatar[ad.modelo];   // malla y textura de ESE integrante
                glUniform1i(glGetUniformLocation(programaPiel, "uUsarTextura"), ma.textura ? 1 : 0);
                glBindTexture(GL_TEXTURE_2D, ma.textura);
                glBindVertexArray(ma.vao);
                glUniformMatrix4fv(locPielM, 1, GL_FALSE, glm::value_ptr(ad.M));
                glUniformMatrix3fv(locPielN, 1, GL_FALSE, glm::value_ptr(matrizNormal(ad.M)));
                glUniformMatrix4fv(locPielHuesos, MAX_HUESOS_PIEL, GL_FALSE, glm::value_ptr(ad.piel[0]));
                // Labios (visemas): zona de la boca de ESE modelo y su forma en este cuadro.
                const BocaAvatar& bo = bocas[ad.modelo];
                bool hayBoca = bo.nodo >= 0;
                glUniform3fv(locPielBocaCentro, 1, glm::value_ptr(bo.centro));
                glUniform2f(locPielBocaRadio, hayBoca ? bo.radio.x : 1.0f, hayBoca ? bo.radio.y : 1.0f);
                glUniform1f(locPielBocaZCara, bo.zCara);
                glUniform1f(locPielBocaApertura, hayBoca ? ad.boca.apertura : 0.0f);
                glUniform2f(locPielLabios, hayBoca ? ad.boca.ancho : 1.0f, hayBoca ? ad.boca.adelante * ADELANTE_LABIOS_M : 0.0f);
                glDrawElements(GL_TRIANGLES, ma.nIndices, GL_UNSIGNED_INT, nullptr);
            }
            glUseProgram(programaLuz);
            glUniform1i(locUsarTextura, 0);
        }
        // Escombros del sismo: el cubo de lado 1 (vértices 0..35 del vao), M = T(centro + h/2·Y) · S(2r, h, 2r).
        glBindVertexArray(vao);
        for (const Escombro& e : sim.sismo.escombros) {
            const float h = 0.6f;
            glm::vec3 pMundo = pisoAMundo(grafoNav, glm::vec3(e.centro.x, h / 2.0f, e.centro.y));
            glm::mat4 M = glm::scale(glm::translate(glm::mat4(1.0f), pMundo), glm::vec3(2.0f * e.radio, h, 2.0f * e.radio));
            glUniformMatrix4fv(locLuzM, 1, GL_FALSE, glm::value_ptr(M));
            glUniformMatrix3fv(locLuzN, 1, GL_FALSE, glm::value_ptr(matrizNormal(M)));
            enviarMaterial(programaLuz, materialDeColor({0.45f, 0.40f, 0.35f}, 0.1f, 8.0f));
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        std::sort(transparentes.begin(), transparentes.end(), [&](int a, int b) {
            return glm::length(edificio.instancias[a].cajaMundo.centro() - ocu.ojo) >
                   glm::length(edificio.instancias[b].cajaMundo.centro() - ocu.ojo);
        });
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);  // color = a·nuevo + (1 − a)·lo de atrás
        glDepthMask(GL_FALSE);
        for (int i : transparentes) dibujarInstancia(edificio.instancias[i]);
        glUniform1i(locUsarMapaNormales, 0);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);

        // ---- Depuración y ayudas (color plano, sin iluminación) ----
        glUseProgram(programa);
        glUniformMatrix4fv(locV, 1, GL_FALSE, glm::value_ptr(V));
        glUniformMatrix4fv(locP, 1, GL_FALSE, glm::value_ptr(P));
        glUniform1f(locAlfa, 1.0f);  // todo opaco salvo los planos de depuración

        // Incendio, por CELDA (habitaciones y tramos del pasillo), sobre el suelo del piso:
        //  - fuego: rectángulo de color según I (amarillo si recién encendida, rojo con I = 1);
        //  - humo: encima, un gris oscuro cuya opacidad es 0.7·H (sin humo no tapa nada);
        //  - borde de cada celda: líneas finas, para ver dónde empieza y termina cada tramo.
        if (sim.incendio.activo) {
            const Incendio& f = sim.incendio;
            auto esquinas = [&](const CeldaFuego& c, float y, glm::vec3 p[4]) {
                p[0] = pisoAMundo(grafoNav, {c.x0, y, c.z0}); p[1] = pisoAMundo(grafoNav, {c.x1, y, c.z0});
                p[2] = pisoAMundo(grafoNav, {c.x1, y, c.z1}); p[3] = pisoAMundo(grafoNav, {c.x0, y, c.z1});
            };
            glm::mat4 identidad(1.0f);
            glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(identidad));
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            std::vector<float> fuego, bordes;
            for (int c = 0; c < (int)f.celdas.size(); c++) {
                glm::vec3 p[4];
                esquinas(f.celdas[c], 0.03f, p);  // 3 cm sobre el suelo, para no pelear en el z-buffer
                for (int k = 0; k < 4; k++) {
                    agregarVertice(bordes, p[k], {0.15f, 0.15f, 0.15f});
                    agregarVertice(bordes, p[(k + 1) % 4], {0.15f, 0.15f, 0.15f});
                }
                if (!f.encendido[c]) continue;
                glm::vec3 color = glm::mix(glm::vec3(1.0f, 0.85f, 0.2f), glm::vec3(0.9f, 0.05f, 0.0f), f.intensidad[c]);
                for (int k : { 0, 1, 2, 2, 3, 0 }) agregarVertice(fuego, p[k], color);
            }
            glUniform1f(locAlfa, 0.6f);
            dibujarDepuracion(vaoDepuracion, vboDepuracion, fuego, GL_TRIANGLES);
            // Humo: una celda por llamada, porque la opacidad (uAlfa) es una sola por dibujo.
            for (int c = 0; c < (int)f.celdas.size(); c++) {
                if (f.humo[c] < 0.01f) continue;
                glm::vec3 p[4];
                esquinas(f.celdas[c], 0.05f, p);
                std::vector<float> humo;
                for (int k : { 0, 1, 2, 2, 3, 0 }) agregarVertice(humo, p[k], {0.08f, 0.08f, 0.1f});
                glUniform1f(locAlfa, 0.7f * f.humo[c]);
                dibujarDepuracion(vaoDepuracion, vboDepuracion, humo, GL_TRIANGLES);
            }
            glUniform1f(locAlfa, 0.8f);
            dibujarDepuracion(vaoDepuracion, vboDepuracion, bordes, GL_LINES);
            glUniform1f(locAlfa, 1.0f);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        // Vértice del inspector: punto blanco con la M de su cubo o de su nodo. Sin depth test
        // para que se vea aunque quede detrás de una cara (si está fuera del volumen, se recorta).
        glDisable(GL_DEPTH_TEST);
        if (inspector.instanciaSel >= 0 || inspector.verCubos) {
            glm::vec3 pLocal;
            glm::mat4 Mvertice;
            verticeInspeccionado(inspector, modelos, edificio, pLocal, Mvertice);
            glBindBuffer(GL_ARRAY_BUFFER, vboPunto);
            glBufferSubData(GL_ARRAY_BUFFER, 0, 3 * sizeof(float), &pLocal.x);
            glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(Mvertice));
            glBindVertexArray(vaoPunto);
            glPointSize(12.0f);
            glDrawArrays(GL_POINTS, 0, 1);
        }

        // Rayo del último clic: línea amarilla desde el plano cercano hasta el impacto
        // (o hasta el plano lejano si no tocó nada) y punto rojo en el impacto.
        // Desde la misma cámara del clic el rayo se ve como un punto: hay que cambiar de
        // cámara (o moverla) para verlo como línea.
        if (inspector.hayRayo) {
            const Impacto& im = inspector.impacto;
            glm::vec3 fin = im.hay ? im.punto : inspector.rayo.lejos;
            glm::vec3 puntos[3] = { inspector.rayo.origen, fin, im.punto };
            glm::vec3 colores[3] = { {1, 1, 0}, {1, 1, 0}, {1, 0, 0} };
            for (int k = 0; k < 3; k++) {
                rayoVerts[k * 6 + 0] = puntos[k].x;  rayoVerts[k * 6 + 3] = colores[k].r;
                rayoVerts[k * 6 + 1] = puntos[k].y;  rayoVerts[k * 6 + 4] = colores[k].g;
                rayoVerts[k * 6 + 2] = puntos[k].z;  rayoVerts[k * 6 + 5] = colores[k].b;
            }
            glBindBuffer(GL_ARRAY_BUFFER, vboRayo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(rayoVerts), rayoVerts);
            glm::mat4 identidad(1.0f);  // ya están en mundo: M = I
            glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(identidad));
            glBindVertexArray(vaoRayo);
            glDrawArrays(GL_LINES, 0, 2);
            if (im.hay) {
                glPointSize(14.0f);
                glDrawArrays(GL_POINTS, 2, 1);
            }
        }

        // Gizmo del cubo seleccionado: X rojo, Y verde, Z azul; el eje bajo el mouse o
        // arrastrado, en amarillo. Se dibuja sin depth test para que no lo tape el cubo.
        if (trSel) {
            glm::vec3 colores[3] = { {1, 0, 0}, {0, 1, 0}, {0, 0.4f, 1} };
            for (int i = 0; i < 3; i++) {
                glm::vec3 c = (i == ejeResaltado) ? glm::vec3(1, 1, 0) : colores[i];
                glm::vec3 extremos[2] = { centroSel, centroSel + LARGO_GIZMO * ejes[i] };
                for (int k = 0; k < 2; k++) {
                    float* v = gizmoVerts + (i * 2 + k) * 6;
                    v[0] = extremos[k].x; v[1] = extremos[k].y; v[2] = extremos[k].z;
                    v[3] = c.r;           v[4] = c.g;           v[5] = c.b;
                }
            }
            glBindBuffer(GL_ARRAY_BUFFER, vboGizmo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(gizmoVerts), gizmoVerts);
            glm::mat4 identidad(1.0f);  // ya están en mundo: M = I
            glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(identidad));
            glBindVertexArray(vaoGizmo);
            glDrawArrays(GL_LINES, 0, 6);
            glPointSize(8.0f);
            for (int i = 0; i < 3; i++) glDrawArrays(GL_POINTS, i * 2 + 1, 1);  // marca en la punta
        }
        glEnable(GL_DEPTH_TEST);

        // ---- Visualización de depuración (todo en MUNDO, M = I) ----
        glm::mat4 identidad(1.0f);
        glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(identidad));
        std::vector<float> lineas, triangulos;  // x, y, z, r, g, b por vértice

        // Normales: una línea de 0.5 unidades desde el centro de cada cara (naranja).
        if (inspector.verNormales && inspector.verCubos) {
            for (int i = 0; i < N_CUBOS; i++) {
                glm::vec3 centros[6], normales[6];
                normalesCaras(vertices, 6, modelos[i], centros, normales);
                for (int c = 0; c < 6; c++) {
                    agregarVertice(lineas, centros[c], {1.0f, 0.5f, 0.0f});
                    agregarVertice(lineas, centros[c] + 0.5f * normales[c], {1.0f, 0.5f, 0.0f});
                }
            }
            dibujarDepuracion(vaoDepuracion, vboDepuracion, lineas, GL_LINES);  // con depth test
            lineas.clear();
        }

        // Base TBN de cada triángulo de la malla elegida con el picking, desde su centro (mundo):
        // T = mat3(M)·t (la tangente está sobre la superficie: va con M), N = normal del triángulo
        // ya en mundo, B = w·(N × T). Es la base con la que el shader lleva el mapa de normales a mundo.
        if (inspector.verTBN && inspector.instanciaSel >= 0) {
            const Instancia& ins = edificio.instancias[inspector.instanciaSel];
            const Malla& m = edificio.mallas[ins.malla];
            glm::mat3 M3(edificio.nodos[ins.nodo].Mmundo);
            for (size_t k = 0; k < m.tangentes.size() && k < 4000; k++) {
                const glm::vec3* p = &ins.triMundo[3 * k];
                glm::vec3 c = (p[0] + p[1] + p[2]) / 3.0f;
                glm::vec3 N = glm::normalize(glm::cross(p[1] - p[0], p[2] - p[0]));
                glm::vec3 T = glm::normalize(M3 * glm::vec3(m.tangentes[k]));
                glm::vec3 B = m.tangentes[k].w * glm::cross(N, T);
                const float L = 0.15f;
                for (auto [d, col] : { std::pair{T, glm::vec3(1, 0, 0)}, {B, glm::vec3(0, 1, 0)}, {N, glm::vec3(0, 0.4f, 1)} }) {
                    agregarVertice(lineas, c, col);
                    agregarVertice(lineas, c + L * d, col);
                }
            }
            dibujarDepuracion(vaoDepuracion, vboDepuracion, lineas, GL_LINES);
            lineas.clear();
        }

        if (inspector.hayCongelada && (inspector.verFrustum || inspector.verPlanos)) {
            glm::vec3 e[8];
            esquinasFrustum(inspector.Vcongelada, inspector.Pcongelada, e);

            // Planos near (esquinas 0-3, verde) y far (4-7, rojo), semitransparentes:
            // con blending y sin escribir profundidad, para que no tapen lo de atrás.
            if (inspector.verPlanos) {
                const int quad[6] = { 0, 1, 3, 0, 3, 2 };  // 2 triángulos con las esquinas 0,1,2,3
                for (int k : quad) agregarVertice(triangulos, e[k], {0.0f, 1.0f, 0.0f});
                for (int k : quad) agregarVertice(triangulos, e[k + 4], {1.0f, 0.0f, 0.0f});
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glDepthMask(GL_FALSE);
                glUniform1f(locAlfa, 0.25f);
                dibujarDepuracion(vaoDepuracion, vboDepuracion, triangulos, GL_TRIANGLES);
                glUniform1f(locAlfa, 1.0f);
                glDepthMask(GL_TRUE);
                glDisable(GL_BLEND);
            }

            // Frustum: las 12 aristas unen esquinas que difieren en UN bit (una sola coordenada NDC).
            if (inspector.verFrustum) {
                for (int i = 0; i < 8; i++)
                    for (int bit = 1; bit <= 4; bit <<= 1)
                        if (!(i & bit)) {
                            agregarVertice(lineas, e[i], {1.0f, 1.0f, 1.0f});
                            agregarVertice(lineas, e[i | bit], {1.0f, 1.0f, 1.0f});
                        }
                glDisable(GL_DEPTH_TEST);  // siempre visible
                dibujarDepuracion(vaoDepuracion, vboDepuracion, lineas, GL_LINES);
                glEnable(GL_DEPTH_TEST);
            }
        }

        // Marcadores de las luces encendidas (un punto de su color): para ver dónde están al moverlas.
        {
            std::vector<float> marcas;
            for (const LuzPuntual& l : iluminacion.puntuales)
                if (l.encendida) agregarVertice(marcas, l.posicion, glm::min(l.Ld, glm::vec3(1.0f)));
            if (iluminacion.focal.encendida)
                agregarVertice(marcas, iluminacion.focal.posicion, glm::min(iluminacion.focal.Ld, glm::vec3(1.0f)));
            if (iluminacion.emergencia)
                for (int i = 0; i < N_EMERGENCIA; i++) {
                    LuzPuntual l = luzEmergencia(i, (float)t);
                    agregarVertice(marcas, l.posicion, l.encendida ? glm::vec3(1.0f, 0.1f, 0.1f) : glm::vec3(0.25f, 0.0f, 0.0f));
                }
            glm::mat4 identidadMarcas(1.0f);
            glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(identidadMarcas));
            glPointSize(10.0f);
            dibujarDepuracion(vaoDepuracion, vboDepuracion, marcas, GL_POINTS);
        }

        // Navegación: grafo y ruta, en MUNDO (p_mundo = M_piso · p_piso), un poco sobre el suelo
        // y sin depth test para que los muros no los tapen.
        {
            glm::mat4 identidadNav(1.0f);
            glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(identidadNav));
            glDisable(GL_DEPTH_TEST);
            const glm::vec3 alzar(0.0f, 0.05f, 0.0f);
            std::vector<float> lineasNav, puntosNav;
            if (nav.verGrafo) {
                for (int a = 0; a < (int)grafoNav.nodos.size(); a++)
                    for (const AristaNav& e : grafoNav.vecinos[a])
                        if (a < e.destino) {  // cada arista una sola vez
                            agregarVertice(lineasNav, pisoAMundo(grafoNav, grafoNav.nodos[a].pos) + alzar, {0.35f, 0.35f, 0.4f});
                            agregarVertice(lineasNav, pisoAMundo(grafoNav, grafoNav.nodos[e.destino].pos) + alzar, {0.35f, 0.35f, 0.4f});
                        }
                for (const NodoNav& n : grafoNav.nodos) {
                    glm::vec3 c = n.bloqueado ? glm::vec3(1, 0, 0)
                                : n.tipo == TipoNodoNav::Ambiente ? glm::vec3(0.2f, 0.5f, 1.0f)
                                : (n.tipo == TipoNodoNav::Escalera || n.tipo == TipoNodoNav::Salida) ? glm::vec3(1, 0.9f, 0)
                                : glm::vec3(1, 1, 1);
                    agregarVertice(puntosNav, pisoAMundo(grafoNav, n.pos) + alzar, c);
                }
            }
            auto agregarRuta = [&](const ResultadoRuta& ruta, glm::vec3 origen, glm::vec3 color, float altura) {
                if (!ruta.hay) return;
                glm::vec3 anterior = pisoAMundo(grafoNav, origen) + altura * alzar;
                for (int n : ruta.nodos) {
                    glm::vec3 p = pisoAMundo(grafoNav, grafoNav.nodos[n].pos) + altura * alzar;
                    agregarVertice(lineasNav, anterior, color);
                    agregarVertice(lineasNav, p, color);
                    anterior = p;
                }
            };
            if (ordenes.rutas) {
                const ComparacionRutas& rutas = *ordenes.rutas;
                agregarRuta(rutas.alternativa, rutas.origen, {1.0f, 0.55f, 0.1f}, 1.0f);
                agregarRuta(rutas.principal, rutas.origen, {0.1f, 1.0f, 0.3f}, 2.0f);
            } else if (nav.hayOrigen) {
                agregarRuta(nav.aEstrella, nav.origen, {0.1f, 1.0f, 0.3f}, 2.0f);
            }
            // Ruta del avatar principal (cian): de donde está a los puntos que le faltan.
            const AvatarPrincipal& av = sim.avatar;
            if (av.modo != ModoAvatar::Quieto) {
                glm::vec3 anterior = pisoAMundo(grafoNav, glm::vec3(av.pos.x, 0.0f, av.pos.y)) + 3.0f * alzar;
                for (size_t k = av.siguiente; k < av.puntos.size(); k++) {
                    glm::vec3 p = pisoAMundo(grafoNav, glm::vec3(av.puntos[k].x, 0.0f, av.puntos[k].y)) + 3.0f * alzar;
                    agregarVertice(lineasNav, anterior, {0.1f, 0.9f, 1.0f});
                    agregarVertice(lineasNav, p, {0.1f, 0.9f, 1.0f});
                    anterior = p;
                }
            }
            dibujarDepuracion(vaoDepuracion, vboDepuracion, lineasNav, GL_LINES);
            glPointSize(8.0f);
            dibujarDepuracion(vaoDepuracion, vboDepuracion, puntosNav, GL_POINTS);
            if (nav.hayOrigen) {  // origen: punto magenta grande
                std::vector<float> origenNav;
                agregarVertice(origenNav, pisoAMundo(grafoNav, nav.origen) + 2.0f * alzar, {1.0f, 0.2f, 1.0f});
                glPointSize(14.0f);
                dibujarDepuracion(vaoDepuracion, vboDepuracion, origenNav, GL_POINTS);
            }
            glEnable(GL_DEPTH_TEST);
        }

        // Esqueleto de los avatares: una línea de cada hueso a su padre (si el padre es hueso).
        // Articulación en mundo = M_avatar · M_global(hueso) · (0, 0, 0, 1).
        if (panelAvatar.verEsqueleto && !avataresCuadro.empty()) {
            std::vector<float> lineas;
            for (const AvatarDibujado& ad : avataresCuadro) {
                const ModeloAvatar& ma = modelosAvatar[ad.modelo];
                for (int nodo : ma.huesoNodo) {
                    int padre = ma.nodos[nodo].padre;
                    if (padre < 0 || ma.nodos[padre].hueso < 0) continue;
                    glm::vec3 a = glm::vec3(ad.M * ad.global[padre] * glm::vec4(0, 0, 0, 1));
                    glm::vec3 b = glm::vec3(ad.M * ad.global[nodo] * glm::vec4(0, 0, 0, 1));
                    agregarVertice(lineas, a, {0.1f, 1.0f, 0.2f});
                    agregarVertice(lineas, b, {0.1f, 1.0f, 0.2f});
                }
            }
            glm::mat4 identidad(1.0f);
            glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(identidad));
            glDisable(GL_DEPTH_TEST);
            dibujarDepuracion(vaoDepuracion, vboDepuracion, lineas, GL_LINES);
            glEnable(GL_DEPTH_TEST);
        }

        // Modo captura: tras unos cuadros (para que todo se asiente) se guarda la imagen SIN paneles.
        if (capIndice < capVistas.size() && ++capCuadros >= 4) {
            guardarCapturaPNG(capCarpeta + "/" + capVistas[capIndice].nombre + ".png", ancho, alto);
            capIndice++;
            capCuadros = 0;
            if (capIndice == capVistas.size()) glfwSetWindowShouldClose(ventana, 1);
        }

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (ensayarVisual && ordenes.rutas && voz.pista.marcas.size() > 1 && sonando(voz.altavoz)) {
            const auto& rutas = *ordenes.rutas;
            if (ensayo.fase == 2 && rutas.principal.hay && rutas.alternativa.hay &&
                guardarCapturaPNG(ensayo.carpeta + "/rutas.png", ancho, alto)) {
                ensayo.pasosCambioCamara = sim.pasos;
                camara.tipo = TipoCamara::Inspeccion;
                glm::vec3 avatarMundo = pisoAMundo(grafoNav, {sim.avatar.pos.x, 0.0f, sim.avatar.pos.y});
                camara.ojoInspeccion = avatarMundo + glm::vec3(0.0f, 1.58f, 1.5f);
                camara.centroInspeccion = avatarMundo + glm::vec3(0.0f, 1.46f, 0.0f);
                ensayo.fase = 3;
            } else if (ensayo.fase == 3 && segundosReproducidos(voz.altavoz) > 1.5f &&
                       ensayo.aperturaMax - ensayo.aperturaMin > 0.1f) {
                const ResumenMetricas m = calcularMetricas(sim, grafoNav);
                bool ok = avatar.cargado && bocas[0].nodo >= 0 && sim.pasos > ensayo.pasosCambioCamara &&
                          rutas.principal.nodos.back() != rutas.alternativa.nodos.back() &&
                          grafoNav.nodos[ensayo.obstaculo].bloqueado &&
                          ordenes.respuesta.find(m.foco) != std::string::npos &&
                          (!ensayarCaida || (ordenes.interprete == "prueba" && !ordenes.motivoRespaldo.empty()));
                ok = guardarCapturaPNG(ensayo.carpeta + "/avatar.png", ancho, alto) && ok;
                std::cout << "Ensayo visual " << (ok ? "OK" : "FALLO") << "\n"
                          << "Foco: " << m.foco << "; obstaculo: " << grafoNav.nodos[ensayo.obstaculo].nombre << "\n"
                          << "STT: " << voz.ultimo.texto << " (confianza " << voz.ultimo.confianza << ")\n"
                          << "Interprete: " << ordenes.interprete << "; respaldo: " << ordenes.motivoRespaldo << "\n"
                          << "Validada: " << ordenes.validacion.ok << "; fin de habla a accion: "
                          << ordenes.msAccion << " ms\nRespuesta: " << ordenes.respuesta << "\n"
                          << "Visemas: " << voz.pista.marcas.size() << "; apertura observada " << ensayo.aperturaMin
                          << " a " << ensayo.aperturaMax << "; pasos desde la consulta: "
                          << sim.pasos - ensayo.pasosConsulta << "; pasos tras cambiar de camara: "
                          << sim.pasos - ensayo.pasosCambioCamara << "\n"
                          << "Evacuados: " << m.evacuados << "; sin ruta: " << m.sinRuta
                          << "; tiempo simulado: " << sim.tiempo << " s\n";
                ensayo.resultado = ok ? 0 : 1;
                glfwSetWindowShouldClose(ventana, 1);
            }
        }

        glfwSwapBuffers(ventana);
        glfwPollEvents();
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glDeleteVertexArrays(1, &vaoDepuracion);
    glDeleteBuffers(1, &vboDepuracion);
    glDeleteVertexArrays(1, &vaoGizmo);
    glDeleteBuffers(1, &vboGizmo);
    glDeleteVertexArrays(1, &vaoRayo);
    glDeleteBuffers(1, &vboRayo);
    glDeleteVertexArrays(1, &vaoPunto);
    glDeleteBuffers(1, &vboPunto);
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    liberarModelo(edificio);
    glDeleteTextures(1, &texCaja);
    glDeleteTextures(1, &texBaldosa);
    glDeleteTextures(1, &texTerrazo);
    liberarAvatar(avatar);
    cerrarVoz(voz);
    glDeleteProgram(programaLuz);
    glDeleteProgram(programa);
    glfwDestroyWindow(ventana);
    glfwTerminate();
    return ensayarVisual ? ensayo.resultado : 0;
}
