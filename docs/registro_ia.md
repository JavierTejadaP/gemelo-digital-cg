# Registro de uso de herramientas de IA

Cada sesión importante: fecha, herramienta/modelo, qué se pidió y qué se usó.

## 2026-11-13 — Claude Code (Claude Opus 5.5)

**Qué se pidió:** Bloque 1, paso 1. Crear la estructura base del proyecto con CMake + vcpkg en
modo manifiesto (glfw3, glad, glm) y una ventana 1280x720 que dibuje un triángulo con un vertex
shader y un fragment shader propios. Compilar, ejecutar y explicar cada llamada de OpenGL.

**Qué se usó (generado por la IA y revisado por Javier):**
- `CMakeLists.txt`, `vcpkg.json`, `vcpkg-configuration.json`.
- `src/main.cpp`: ventana con GLFW, carga de OpenGL con GLAD, compilación de shaders, VBO, VAO y
  `glDrawArrays`.
- `shaders/triangulo.vert` y `shaders/triangulo.frag`.
- `docs/dependencias.md`.

**Verificación:** compiló con Visual Studio 2022 (MSVC 19.44, x64, Debug) sin errores ni
advertencias; al ejecutarlo se ve el triángulo con colores interpolados (rojo, verde, azul).

**Notas:** se usó el vcpkg que trae Visual Studio 2022 y el CMake de Visual Studio (no el de Strawberry Perl).
