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

## 2026-11-13 — Claude Code (Claude Opus 5.5) — Bloque 1, paso 2

**Qué se pidió:** reemplazar el triángulo por un cubo 3D con un color por cara y depth test;
matrices M, V, P con glm enviadas como uniforms (gl_Position = P·V·M·p_local). M rota con el
tiempo, V con lookAt según la convención f, r, u del curso, P en perspectiva (45°, 0.1, 100).

**Qué se usó:**
- `src/main.cpp`: cubo de 36 vértices, `miLookAt` propia (filas r, u, −f), `glm::rotate`,
  `glm::perspective`, `glUniformMatrix4fv`, `glEnable(GL_DEPTH_TEST)`.
- `shaders/cubo.vert` y `shaders/cubo.frag` (reemplazan a los del triángulo).

**Verificación:** compila sin advertencias; al ejecutar, el cubo gira con las caras ocultas bien
tapadas. Al inicio el programa compara `miLookAt` con `glm::lookAt`: diferencia máxima 0.

## 2026-11-13 — Claude Code (Claude Opus 5.5) — Bloque 1, paso 3

**Qué se pidió:** sistema de cámaras (libre WASD + mouse, orbital, cenital, inspección fija) con
tecla para cambiar, otra tecla para perspectiva/ortográfica, V siempre con miLookAt, 3-4 cubos con
su propia M y mostrar cámara/proyección activas.

**Qué se usó:**
- `src/render/camara.h` y `camara.cpp`: `calcularOjoCentroUp` por tipo de cámara, `miLookAt`
  (movida desde main), `matrizProyeccion` (perspectiva u ortográfica con el mismo alto visible
  a la distancia del objetivo).
- `src/main.cpp`: teclas C (cámara) y P (proyección) con callback; WASD + mouse en la libre;
  flechas en la orbital; 4 cubos con M = T·R·S; título de ventana y consola con el estado.

**Verificación:** compila sin advertencias. Se probaron las 4 cámaras y ambas proyecciones con
capturas: la cenital usa up = (0,0,−1) para evitar f × up = 0.
