# Dependencias del proyecto

Todas se instalan con vcpkg en modo manifiesto (`vcpkg.json`). La versión exacta queda fijada
por el `baseline` de `vcpkg-configuration.json`, así cualquier integrante obtiene las mismas versiones.

| Librería | Qué es | Por qué la usamos | Licencia |
|---|---|---|---|
| vcpkg | Gestor de paquetes C++ de Microsoft (viene con Visual Studio 2022) | Descarga y compila las librerías sin pasos manuales | MIT |
| glfw3 (3.4) | Crea la ventana, el contexto OpenGL y lee teclado/ratón | OpenGL no sabe abrir ventanas; GLFW lo hace en Windows/Linux/Mac. No dibuja nada por nosotros | zlib/libpng |
| glad | Cargador de funciones de OpenGL | En Windows las funciones de OpenGL 4.x hay que pedírselas al driver en tiempo de ejecución; GLAD lo hace | MIT (generador); el código generado deriva de la especificación de Khronos (Apache 2.0) |
| glm (1.0.2) | Matemática para gráficos: vec3, mat4, transformaciones | Mismas convenciones que GLSL (vectores columna). Solo cálculo, no renderiza | MIT |
| imgui (1.91.9, features `glfw-binding` y `opengl3-binding`) | Dear ImGui: interfaz de depuración en modo inmediato (paneles, sliders, tablas) | Para el inspector de vértices y para cambiar cámara, fov, near y far en vivo durante la sustentación. Solo dibuja la interfaz; no calcula ni dibuja la escena 3D (las matrices M, V, P y las etapas del vértice las calcula nuestro código) | MIT |
| stb (2024-07-29, `stb_image.h`) | Cabecera de un solo archivo que lee PNG/JPG/BMP/TGA a un arreglo de píxeles en memoria | Para cargar las texturas. Solo decodifica la imagen: subirla a la GPU (`glTexImage2D`), los mipmaps, el filtrado, el wrap y el muestreo en el shader los hace nuestro código | MIT o dominio público (a elección) |
| assimp | Open Asset Import Library: lee modelos 3D (aquí glTF binario `.glb`) a una estructura en memoria (nodos con su matriz, mallas, materiales) | Para cargar el edificio. Solo lee el archivo: el grafo de escena (M_mundo = M_padre · M_local), la conversión de materiales a Ka/Kd/Ks/brillo, el dibujo, la transparencia, el picking y la BVH los hace nuestro código | BSD de 3 cláusulas |
| nlohmann-json (3.12.0) | Lector/escritor de JSON para C++ en cabeceras | Para leer `edificio_borrador.json` (ambientes, muros con aberturas, escaleras) y armar el grafo de navegación. Solo convierte el texto a datos: el grafo, los pesos, A* y Dijkstra los hace nuestro código (`src/navegacion/`). Más adelante servirá para el JSON de intenciones de la IA | MIT |

Las texturas `caja.png` y `baldosa.png` no son de terceros: las genera `assets/texturas/generar_texturas.py`.
`terrazo.png` (512×512, piso de granito del edificio) se copió de la carpeta del borrador en Sync
(`modelo_borrador/texturas/`); **origen y licencia: por confirmar por el autor** (si es una foto propia
del piso, anotarlo aquí; si viene de un banco de texturas, poner el sitio y su licencia).

**Modelo del edificio (`assets/edificio/`): BORRADOR**, no medidas de campo. **Fuente:** plano oficial de evacuación del 3er piso (UNT, Dirección de Calidad Universitaria, plano SE-FM-1.2.11-c, esc. 1/100, agosto 2018; foto en `docs/plano_evacuacion_piso3_2018.jpg`), usado como referencia para la distribución; se digitalizó a mano en píxeles y se convirtió a metros con una **escala PROVISIONAL de 21 px/m** (a calibrar midiendo el ancho real del pasillo). Terraza de ingreso y escalera exterior salen de fotos 360 (marcadas `_CONFIRMAR`); alturas estimadas desde fotos. Lo generan nuestros scripts (`armar_json.py` -> `edificio_borrador.json` -> `generar_edificio.py` -> `edificio_borrador.glb`). Esos scripts usan, solo para preparar el archivo y fuera del programa, trimesh (MIT), numpy (BSD-3) y, para las vistas previas, matplotlib (licencia PSF/BSD); no son dependencias del ejecutable.

Ninguna de estas librerías implementa los módulos evaluados (pipeline, iluminación, simulación, etc.).

## Herramienta de preparación de avatares (Bloque 4) — no es dependencia del ejecutable

| Herramienta | Qué es | Por qué la usamos | Licencia |
|---|---|---|---|
| Blender 5.3 (`bpy`, modo background) | Suite 3D libre; su API de Python permite automatizar modelado, rigging y keyframes | Los scripts de `assets/avatares/` (nuestros) preparan la malla escaneada (Decimate, escala, orientación, textura), crean NUESTRO esqueleto de 22 huesos con articulaciones calculadas por nosotros, calculan los pesos de piel (pesos automáticos de Blender, luego nuestro recorte a 4 huesos y normalización), escriben NUESTRAS animaciones con keyframes y exportan un .glb. Blender solo se usa para PREPARAR el archivo; el programa nunca lo llama. La reproducción de las animaciones, la interpolación y el skinning en el motor serán nuestro código | GPL-3.0 (el programa). Lo que uno crea o exporta con Blender es del autor, no queda bajo GPL |

**No se usa Mixamo** (el profesor no lo permite): el esqueleto y las animaciones son propios.
Los modelos de avatares (escaneos de personas reales) **no van al repo**: viven en una carpeta
`avatares_PRIVADO/` fuera de él (también ignorada en `.gitignore`), y su ruta se lee de
`config_local.json` (ignorado; ver `config_local.ejemplo.json`). Las articulaciones
(`articulaciones_<avatar>.json`, medidas del cuerpo de una persona) también quedan en esa carpeta.

## Bloque 5, paso 1 (órdenes escritas, modo de prueba) — sin librerías nuevas

- El JSON de las órdenes (`docs/esquema_comandos.json`) se lee y se escribe con **nlohmann-json**, que ya estaba.
- El pronóstico de "¿cuántos no pueden evacuar?" corre en otro hilo con `std::async`/`std::future`
  (biblioteca estándar de C++17, no es una dependencia).
- El intérprete de prueba es nuestro (palabras clave); todavía no hay STT, IA ni TTS.
