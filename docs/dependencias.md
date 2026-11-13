# Dependencias del proyecto

Todas se instalan con vcpkg en modo manifiesto (`vcpkg.json`). La versión exacta queda fijada
por el `baseline` de `vcpkg-configuration.json`, así cualquier integrante obtiene las mismas versiones.

| Librería | Qué es | Por qué la usamos | Licencia |
|---|---|---|---|
| vcpkg | Gestor de paquetes C++ de Microsoft (viene con Visual Studio 2022) | Descarga y compila las librerías sin pasos manuales | MIT |
| glfw3 (3.4) | Crea la ventana, el contexto OpenGL y lee teclado/ratón | OpenGL no sabe abrir ventanas; GLFW lo hace en Windows/Linux/Mac. No dibuja nada por nosotros | zlib/libpng |
| glad | Cargador de funciones de OpenGL | En Windows las funciones de OpenGL 3.3+ hay que pedírselas al driver en tiempo de ejecución; GLAD lo hace | MIT (generador); el código generado deriva de la especificación de Khronos (Apache 2.0) |
| glm (1.0.2) | Matemática para gráficos: vec3, mat4, transformaciones | Mismas convenciones que GLSL (vectores columna). Solo cálculo, no renderiza | MIT |

Ninguna de estas librerías implementa los módulos evaluados (pipeline, iluminación, simulación, etc.).
