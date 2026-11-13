// Bloque 1, paso 2: cubo 3D con matrices M, V, P (uniforms) y depth test.
#include <glad/glad.h>   // SIEMPRE antes de GLFW (define las funciones de OpenGL)
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>  // glm::rotate, glm::perspective, glm::lookAt
#include <glm/gtc/type_ptr.hpp>          // glm::value_ptr (puntero a los 16 floats)

#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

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

// V: mundo -> vista. Convención del curso:
//   f = norm(centro - ojo), r = norm(f x up), u = r x f
//   filas de la parte 3x3: r, u, -f ; traslación: -(R · ojo)
// Es la inversa de la matriz de la cámara (cámara en 'ojo' con ejes r, u, -f).
// OJO: glm guarda por COLUMNAS, así que V[col][fila].
static glm::mat4 miLookAt(const glm::vec3& ojo, const glm::vec3& centro, const glm::vec3& up)
{
    glm::vec3 f = glm::normalize(centro - ojo);
    glm::vec3 r = glm::normalize(glm::cross(f, up));
    glm::vec3 u = glm::cross(r, f);

    glm::mat4 V(1.0f);
    V[0][0] =  r.x;  V[1][0] =  r.y;  V[2][0] =  r.z;   // fila 0 = r
    V[0][1] =  u.x;  V[1][1] =  u.y;  V[2][1] =  u.z;   // fila 1 = u
    V[0][2] = -f.x;  V[1][2] = -f.y;  V[2][2] = -f.z;   // fila 2 = -f
    V[3][0] = -glm::dot(r, ojo);                        // columna 3 = traslación
    V[3][1] = -glm::dot(u, ojo);
    V[3][2] =  glm::dot(f, ojo);
    return V;
}

int main()
{
    // 1) Ventana y contexto OpenGL 3.3 Core
    if (!glfwInit()) {
        std::cerr << "No se pudo iniciar GLFW\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);  // pedir buffer de profundidad (z-buffer)

    GLFWwindow* ventana = glfwCreateWindow(1280, 720, "Gemelo digital - Bloque 1", nullptr, nullptr);
    if (!ventana) {
        std::cerr << "No se pudo crear la ventana\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(ventana);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "No se pudo cargar OpenGL con GLAD\n";
        return -1;
    }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << "\n";

    // 2) Shaders propios y ubicación de los uniforms M, V, P
    GLuint programa = crearPrograma(std::string(RUTA_SHADERS) + "cubo.vert",
                                    std::string(RUTA_SHADERS) + "cubo.frag");
    GLint locM = glGetUniformLocation(programa, "uM");
    GLint locV = glGetUniformLocation(programa, "uV");
    GLint locP = glGetUniformLocation(programa, "uP");

    // 3) Cubo de lado 1 centrado en el origen (coordenadas LOCALES).
    //    6 caras x 2 triángulos x 3 vértices = 36 vértices. Por vértice: x, y, z, r, g, b.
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

    // 4) Depth test: por cada píxel se queda el fragmento más cercano a la cámara
    glEnable(GL_DEPTH_TEST);

    // 5) Cámara (fija en este paso)
    const glm::vec3 ojo(0.0f, 2.0f, 5.0f);
    const glm::vec3 centro(0.0f, 0.0f, 0.0f);
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    // V: mundo -> vista (constante mientras la cámara no se mueva)
    const glm::mat4 V = miLookAt(ojo, centro, up);

    // Comprobación: nuestra V debe coincidir con glm::lookAt
    glm::mat4 Vglm = glm::lookAt(ojo, centro, up);
    float difMax = 0.0f;
    for (int c = 0; c < 4; ++c)
        for (int f = 0; f < 4; ++f)
            difMax = std::fmax(difMax, std::fabs(V[c][f] - Vglm[c][f]));
    std::cout << "Diferencia maxima miLookAt vs glm::lookAt: " << difMax << "\n";

    // 6) Bucle de dibujo
    while (!glfwWindowShouldClose(ventana)) {
        if (glfwGetKey(ventana, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(ventana, true);

        int ancho, alto;
        glfwGetFramebufferSize(ventana, &ancho, &alto);
        if (ancho == 0 || alto == 0) {  // ventana minimizada: no dividir entre 0
            glfwPollEvents();
            continue;
        }
        // Viewport: NDC (-1..1) -> ventana (píxeles)
        glViewport(0, 0, ancho, alto);

        // M: local -> mundo. Rotación alrededor del eje (1,1,0) según el tiempo.
        float t = (float)glfwGetTime();
        glm::mat4 M = glm::rotate(glm::mat4(1.0f), t, glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f)));

        // P: vista -> recorte (clip). Perspectiva: fov vertical 45°, near 0.1, far 100.
        float aspecto = (float)ancho / (float)alto;
        glm::mat4 P = glm::perspective(glm::radians(45.0f), aspecto, 0.1f, 100.0f);

        glClearColor(0.10f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);  // limpiar color Y profundidad

        glUseProgram(programa);
        // GL_FALSE: glm ya guarda por columnas, igual que GLSL; no hay que transponer
        glUniformMatrix4fv(locM, 1, GL_FALSE, glm::value_ptr(M));
        glUniformMatrix4fv(locV, 1, GL_FALSE, glm::value_ptr(V));
        glUniformMatrix4fv(locP, 1, GL_FALSE, glm::value_ptr(P));

        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 36);  // 36 vértices = 12 triángulos = 6 caras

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
