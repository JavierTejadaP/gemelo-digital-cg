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
| stb (mismo paquete, `stb_image_write.h`) | Cabecera que escribe un arreglo de píxeles como PNG | Solo para el modo `--captura` (revisar el realismo sin manejar la ventana): `glReadPixels` y la inversión de filas son nuestros | MIT o dominio público |
| assimp | Open Asset Import Library: lee modelos 3D (aquí glTF binario `.glb`) a una estructura en memoria (nodos con su matriz, mallas, materiales) | Para cargar el edificio. Solo lee el archivo: el grafo de escena (M_mundo = M_padre · M_local), la conversión de materiales a Ka/Kd/Ks/brillo, el dibujo, la transparencia, el picking y la BVH los hace nuestro código | BSD de 3 cláusulas |
| nlohmann-json (3.12.0) | Lector/escritor de JSON para C++ en cabeceras | Para leer `edificio_borrador.json` (ambientes, muros con aberturas, escaleras) y armar el grafo de navegación. Solo convierte el texto a datos: el grafo, los pesos, A* y Dijkstra los hace nuestro código (`src/navegacion/`). Más adelante servirá para el JSON de intenciones de la IA | MIT |

Las texturas `caja.png` y `baldosa.png` no son de terceros: las genera `assets/texturas/generar_texturas.py`.
`terrazo.png` (512×512, piso de granito del edificio) se copió de la carpeta del borrador en Sync
(`modelo_borrador/texturas/`); **origen y licencia: por confirmar por el autor** (si es una foto propia
del piso, anotarlo aquí; si viene de un banco de texturas, poner el sitio y su licencia).

**Modelo del edificio (`assets/edificio/`): BORRADOR**, no medidas de campo. **Fuente:** plano oficial de evacuación del 3er piso (UNT, Dirección de Calidad Universitaria, plano SE-FM-1.2.11-c, esc. 1/100, agosto 2018; foto en `docs/plano_evacuacion_piso3_2018.jpg`), usado como referencia para la distribución; se digitalizó a mano en píxeles y se convirtió a metros con una **escala PROVISIONAL de 21 px/m** (a calibrar midiendo el ancho real del pasillo). Terraza de ingreso y escalera exterior salen de fotos 360 (marcadas `_CONFIRMAR`); alturas estimadas desde fotos. Lo generan nuestros scripts (`armar_json.py` -> `edificio_borrador.json` -> `generar_edificio.py` -> `edificio_borrador.glb`). Esos scripts usan, solo para preparar el archivo y fuera del programa, trimesh (MIT), numpy (BSD-3), Pillow (licencia MIT-CMU/HPND: recortar las texturas de las fotos de campo y meterlas al .glb) y, para las vistas previas, matplotlib (licencia PSF/BSD); no son dependencias del ejecutable.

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

## Bloque 5, paso 2: voz (STT y TTS) — local, gratis, sin credenciales y sin internet

El profesor (teoría 11/11): STT y TTS "no son del curso, existen, yo solo los utilizo". Se eligió
todo LOCAL: no hay claves de API ni costos, funciona sin internet y la voz no sale de la PC.
Los modelos y Piper NO van al repo: van en `modelos_ia/` (ignorada por git) y sus rutas en
`config_local.json` → `"voz"` (ver `config_local.ejemplo.json`). Si faltan, la app sigue por texto.

| Librería / programa | Qué es | Por qué la usamos | Licencia |
|---|---|---|---|
| miniaudio 0.11.23 (vcpkg, una sola cabecera) | Acceso a la tarjeta de sonido (micrófono y parlantes) y decodificador de WAV | Para capturar el micrófono a 16 kHz mono y reproducir la respuesta, con cancelación. Solo entrega y recibe muestras: la detección de inicio y fin de turno por energía (RMS, calibración del ruido, 0.8 s de silencio) y los estados son nuestros (`src/audio/audio.cpp`) | Dominio público o MIT-0 (a elección) |
| whisper.cpp 1.8.2 + ggml 0.9.4 (vcpkg) | Implementación en C/C++ del modelo Whisper de reconocimiento de voz | STT local en CPU. Solo convierte audio en texto y da la probabilidad de cada palabra: el idioma, el vocabulario del edificio (prompt), la confianza (promedio de p) y la decisión de pedir repetir son nuestros (`src/stt/stt.cpp`, `src/voz/voz.cpp`). En Debug se copian sus DLL optimizadas (CMakeLists) | MIT |
| Modelo `ggml-base.bin` (~148 MB) | Pesos de Whisper "base", multilingüe, de huggingface.co/ggerganov/whisper.cpp | Base y no small: transcribe en ~2 s en esta laptop (small sería ~3 veces más lento) | MIT (pesos de OpenAI Whisper) |
| Piper 2023.11.14-2 (`piper.exe`, github.com/rhasspy/piper) | Programa de texto a voz neuronal (usa onnxruntime y espeak-ng) | TTS local en español. Se llama como PROCESO aparte (no se enlaza): recibe el texto de la respuesta (armado con datos del motor) y escribe un WAV, que reproduce miniaudio | MIT (Piper); trae onnxruntime (MIT) y espeak-ng (GPL-3.0), que solo se ejecutan como programa aparte, no se enlazan con el nuestro |
| Voz `es_MX-ald-medium` (~63 MB, huggingface.co/rhasspy/piper-voices) | Modelo de voz en español de México, 22 050 Hz | Acento cercano al nuestro. Su JSON trae 5 fonemas de 2 caracteres que solo entiende Piper 1.5; se hizo una copia sin esas 5 entradas (el original queda como `.orig` en `modelos_ia/`) | Datos: Unlicense; modelo base: CC0 |

Privacidad: el audio del micrófono solo vive en memoria (nunca se guarda). En `datos_privados/`
(ignorada) quedan solo el último WAV de respuesta y su texto; el botón "Borrar datos de voz" los borra.

## Bloque 5, paso 3: interpretación con IA — Ollama local

| Librería / programa | Qué es | Por qué la usamos | Licencia |
|---|---|---|---|
| Ollama 0.24 (instalado aparte, `ollama.com`) | Servidor local que ejecuta modelos de lenguaje en la PC y responde por HTTP en `localhost:11434` | El enunciado (9.1) pide enviar la transcripción y el estado de la escena a un modelo de lenguaje. El profesor permitió "API o local con Ollama": local = sin claves, sin costo, sin internet y la orden no sale de la PC. Su salida estructurada (`format` = esquema JSON) obliga al modelo a responder con la forma de nuestras órdenes | MIT |
| Modelo `qwen2.5:3b` (~1.9 GB, `ollama pull qwen2.5:3b`) | Modelo de lenguaje pequeño multilingüe de Alibaba (Qwen 2.5, 3 mil millones de parámetros) | Buen español y buen seguimiento de JSON; cabe en la GPU de la laptop y responde en ~1 s. No va al repo: lo guarda Ollama | Qwen Research License (uso académico/no comercial permitido) |
| cpp-httplib 0.27 (vcpkg, una cabecera, sin brotli ni OpenSSL) | Cliente HTTP para C++ | Para hacer el POST a Ollama con tiempo máximo de espera (conexión 1 s, respuesta 5 s). Solo envía y recibe texto: el pedido, el esquema, el contexto de la escena, el respaldo y la validación son nuestros (`src/ia/ia.cpp`, `src/voz/ordenes.cpp`) | MIT |

Lo que devuelve la IA es solo texto JSON y pasa SIEMPRE por nuestro validador; nunca se ejecuta
código ni se usan posiciones, rutas o tiempos de la IA. Nombre del modelo, URL y timeout van en
`config_local.json` → `"ia"`. Si Ollama no responde, tarda más del timeout o su JSON no tiene la
forma pedida, se usa el intérprete de prueba del paso 1 (y el panel y el CSV dicen cuál se usó).

## Herramienta de revisión (no es dependencia del programa)

| Programa | Qué es | Para qué se usó | Licencia |
|---|---|---|---|
| Blender 5.3 (ya instalado en la PC) | Programa de modelado y render 3D | SOLO para revisar: dibuja el .glb desde la misma cámara que un cuadro de video para compararlos (`docs/comparaciones/render_vistas.py`). El programa no lo usa ni lo necesita; el modelo sale de nuestros scripts | GPL |

**Relieve del letrero exterior**. Matplotlib (licencia PSF) obtiene los contornos de la tipografía
DejaVu Sans (licencia Bitstream Vera). Shapely 2.1 o posterior (BSD-3-Clause, con GEOS bajo LGPL 2.1)
triangula esos contornos antes de extruirlos. Ambos se usan al generar el GLB con Python.
