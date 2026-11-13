// Bloque 1, paso 1: ventana 1280x720 que dibuja un triángulo con shaders propios.
#include <glad/glad.h>   // SIEMPRE antes de GLFW (define las funciones de OpenGL)
#include <GLFW/glfw3.h>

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

    // Ya están copiados dentro del programa; los objetos sueltos sobran.
    glDeleteShader(vs);
    glDeleteShader(fs);
    return programa;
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

    GLFWwindow* ventana = glfwCreateWindow(1280, 720, "Gemelo digital - Bloque 1", nullptr, nullptr);
    if (!ventana) {
        std::cerr << "No se pudo crear la ventana\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(ventana);

    // 2) GLAD busca en el driver las direcciones de las funciones de OpenGL
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "No se pudo cargar OpenGL con GLAD\n";
        return -1;
    }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << "\n";

    // 3) Shaders propios (carpeta shaders/)
    GLuint programa = crearPrograma(std::string(RUTA_SHADERS) + "triangulo.vert",
                                    std::string(RUTA_SHADERS) + "triangulo.frag");

    // 4) Datos del triángulo: por vértice, posición (x, y, z) en NDC y color (r, g, b)
    float vertices[] = {
        // posición            // color
        -0.5f, -0.5f, 0.0f,    1.0f, 0.0f, 0.0f,   // abajo izquierda: rojo
         0.5f, -0.5f, 0.0f,    0.0f, 1.0f, 0.0f,   // abajo derecha: verde
         0.0f,  0.5f, 0.0f,    0.0f, 0.0f, 1.0f    // arriba: azul
    };

    GLuint vao = 0, vbo = 0;
    glGenVertexArrays(1, &vao);  // VAO: recuerda CÓMO leer los vértices
    glGenBuffers(1, &vbo);       // VBO: memoria en la GPU con los vértices

    glBindVertexArray(vao);      // a partir de aquí, la configuración se guarda en este VAO

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    const GLsizei paso = 6 * sizeof(float);  // bytes entre un vértice y el siguiente
    // location 0 = aPos: 3 floats desde el byte 0
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso, (void*)0);
    glEnableVertexAttribArray(0);
    // location 1 = aColor: 3 floats desde el byte 12 (después de x, y, z)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, paso, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);  // desenlazar para no modificarlo por accidente

    // 5) Bucle de dibujo
    while (!glfwWindowShouldClose(ventana)) {
        if (glfwGetKey(ventana, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(ventana, true);

        // Transformación de viewport: NDC (-1..1) -> ventana (píxeles)
        int ancho, alto;
        glfwGetFramebufferSize(ventana, &ancho, &alto);
        glViewport(0, 0, ancho, alto);

        glClearColor(0.10f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(programa);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);  // 3 vértices desde el índice 0 = 1 triángulo

        glfwSwapBuffers(ventana);  // mostrar el cuadro dibujado
        glfwPollEvents();          // procesar teclado, ratón, cerrar ventana
    }

    // 6) Liberar recursos
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    glDeleteProgram(programa);
    glfwDestroyWindow(ventana);
    glfwTerminate();
    return 0;
}
