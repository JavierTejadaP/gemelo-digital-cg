// Bloque 1, paso 3: varios cubos y sistema de cámaras (libre, orbital, cenital, inspección,
// seguimiento) con proyección perspectiva u ortográfica.
#include <glad/glad.h>   // SIEMPRE antes de GLFW (define las funciones de OpenGL)
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>  // glm::translate, glm::rotate, glm::scale
#include <glm/gtc/type_ptr.hpp>          // glm::value_ptr

#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "render/camara.h"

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

// ---- Entrada ----
static Camara camara;
static bool cambioCamara = true;  // para actualizar el título solo cuando cambia algo

// Se llama UNA vez por pulsación (no cada cuadro), ideal para alternar modos.
static void alPulsarTecla(GLFWwindow* ventana, int tecla, int, int accion, int)
{
    if (accion != GLFW_PRESS) return;

    if (tecla == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(ventana, true);
    } else if (tecla == GLFW_KEY_C) {  // Libre -> Orbital -> Cenital -> Inspección -> Seguimiento
        camara.tipo = (TipoCamara)(((int)camara.tipo + 1) % 5);
        cambioCamara = true;
    } else if (tecla == GLFW_KEY_R && camara.tipo == TipoCamara::Libre) {  // enderezar horizonte
        enderezarHorizonte(camara);
    } else if (tecla == GLFW_KEY_P) {  // alternar perspectiva / ortográfica
        camara.perspectiva = !camara.perspectiva;
        cambioCamara = true;
    }
}

static void actualizarTitulo(GLFWwindow* ventana)
{
    std::string texto = std::string("Gemelo digital - Camara: ") + nombreCamara(camara.tipo) +
                        " | Proyeccion: " + (camara.perspectiva ? "Perspectiva" : "Ortografica") +
                        " | [C] camara  [P] proyeccion  [R] enderezar (libre)";
    glfwSetWindowTitle(ventana, texto.c_str());
    std::cout << texto << "\n";

    // El mouse solo se captura en la cámara libre.
    glfwSetInputMode(ventana, GLFW_CURSOR,
                     camara.tipo == TipoCamara::Libre ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
}

// Teclas que se mantienen presionadas: se leen cada cuadro y se multiplican por dt.
static void moverCamara(GLFWwindow* ventana, float dt, double dxMouse, double dyMouse)
{
    auto tecla = [&](int k) { return glfwGetKey(ventana, k) == GLFW_PRESS; };

    if (camara.tipo == TipoCamara::Libre) {
        // Mouse a la derecha (dx > 0) = girar a la derecha = ángulo negativo alrededor de u.
        // Mouse arriba (dy < 0) = mirar arriba = ángulo positivo alrededor de r.
        // Sin límite de ±89°: la base r, u, f nunca se degenera.
        const float sensibilidad = 0.0025f;  // radianes por píxel
        rotarLibre(camara, -(float)dxMouse * sensibilidad, -(float)dyMouse * sensibilidad);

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

// ---- Escena: cada cubo tiene su propia M ----
struct Cubo {
    glm::vec3 posicion;
    glm::vec3 escala;
    float velocidadGiro;  // radianes por segundo alrededor de Y (0 = quieto)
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

int main()
{
    if (!glfwInit()) {
        std::cerr << "No se pudo iniciar GLFW\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);

    GLFWwindow* ventana = glfwCreateWindow(1280, 720, "Gemelo digital", nullptr, nullptr);
    if (!ventana) {
        std::cerr << "No se pudo crear la ventana\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(ventana);
    glfwSetKeyCallback(ventana, alPulsarTecla);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "No se pudo cargar OpenGL con GLAD\n";
        return -1;
    }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << "\n";

    GLuint programa = crearPrograma(std::string(RUTA_SHADERS) + "cubo.vert",
                                    std::string(RUTA_SHADERS) + "cubo.frag");
    GLint locM = glGetUniformLocation(programa, "uM");
    GLint locV = glGetUniformLocation(programa, "uV");
    GLint locP = glGetUniformLocation(programa, "uP");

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

    GLuint vao = 0, vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    const GLsizei paso = 6 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso, (void*)0);                    // aPos
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, paso, (void*)(3 * sizeof(float)));  // aColor
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    glEnable(GL_DEPTH_TEST);

    // Los mismos 36 vértices se dibujan 4 veces; solo cambia M.
    const Cubo cubos[] = {
        { { 0.0f,  0.0f,  0.0f}, {1.0f, 1.0f, 1.0f}, 1.0f },  // 0: centro, gira (objetivo orbital)
        { { 3.0f,  0.0f, -1.5f}, {1.0f, 1.0f, 1.0f}, 0.5f },  // 1: derecha, gira lento (inspección)
        { {-3.0f,  0.5f, -1.0f}, {1.0f, 2.0f, 1.0f}, 0.0f },  // 2: izquierda, alto y quieto
        { { 0.0f, -0.25f,-5.0f}, {3.0f, 0.5f, 2.0f}, 0.0f },  // 3: fondo, plano y quieto
    };

    double xAnterior, yAnterior;
    glfwGetCursorPos(ventana, &xAnterior, &yAnterior);
    double tAnterior = glfwGetTime();

    while (!glfwWindowShouldClose(ventana)) {
        // Tiempo entre cuadros (dt) y movimiento del mouse desde el cuadro anterior
        double t = glfwGetTime();
        float dt = (float)(t - tAnterior);
        tAnterior = t;
        double x, y;
        glfwGetCursorPos(ventana, &x, &y);
        double dx = x - xAnterior, dy = y - yAnterior;
        xAnterior = x;
        yAnterior = y;

        if (cambioCamara) {
            actualizarTitulo(ventana);
            cambioCamara = false;
            dx = dy = 0.0;  // al capturar/soltar el mouse el cursor salta: ignorar ese salto
            glfwGetCursorPos(ventana, &xAnterior, &yAnterior);
        }
        moverCamara(ventana, dt, dx, dy);

        // Cubo móvil: dónde está y hacia dónde avanza. La cámara de seguimiento se
        // actualiza siempre (aunque no esté activa) para que al elegirla ya esté en su sitio.
        glm::vec3 posMovil, dirMovil;
        posicionEnRecorrido((float)t, posMovil, dirMovil);
        actualizarSeguimiento(camara, posMovil, dirMovil, dt);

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

        glClearColor(0.10f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(programa);
        glUniformMatrix4fv(locV, 1, GL_FALSE, glm::value_ptr(V));
        glUniformMatrix4fv(locP, 1, GL_FALSE, glm::value_ptr(P));
        glBindVertexArray(vao);

        for (const Cubo& c : cubos) {
            // M: local -> mundo. M = T · R · S (primero escala, luego rota, luego traslada)
            glm::mat4 M(1.0f);
            M = glm::translate(M, c.posicion);
            M = glm::rotate(M, (float)t * c.velocidadGiro, glm::vec3(0.0f, 1.0f, 0.0f));
            M = glm::scale(M, c.escala);
            glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(M));
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        // Cubo móvil. M: local -> mundo = T(pos) · R_y(ángulo) · S.
        // El ángulo gira la cara roja (+Z local) hacia la dirección de avance:
        // R_y(θ)·(0,0,1) = (sen θ, 0, cos θ) = dir  =>  θ = atan2(dir.x, dir.z).
        {
            glm::mat4 M(1.0f);
            M = glm::translate(M, posMovil);
            M = glm::rotate(M, std::atan2(dirMovil.x, dirMovil.z), glm::vec3(0.0f, 1.0f, 0.0f));
            M = glm::scale(M, glm::vec3(0.6f));
            glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(M));
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        glfwSwapBuffers(ventana);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    glDeleteProgram(programa);
    glfwDestroyWindow(ventana);
    glfwTerminate();
    return 0;
}
