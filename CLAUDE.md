# Gemelo digital — Proyecto final Computación Gráfica (UNT 2026-II)

Profesor: Ing. José Luis Peralta Luján. El enunciado completo está en docs/enunciado.docx.
Autor principal: Javier Tejada (grupo: Javier, Pesantes, Kytzia).

## Reglas de trabajo (OBLIGATORIAS)
- Trabajar UN bloque a la vez. No generar módulos que no se pidieron.
- Código pequeño y explicable: Javier debe poder defender cada línea en la sustentación en vivo.
- Al terminar cada cambio: explicar qué hace cada parte nueva, en español y en simple.
- Prohibido Unity, Unreal, Godot o cualquier motor que haga solo lo evaluado.
- Toda dependencia nueva se justifica en docs/dependencias.md (qué es, por qué, licencia).
- Shaders GLSL propios en shaders/. OpenGL 4.x Core (se pide 4.6 y se baja hasta 4.1; shaders `#version 410 core`). El profesor pidió 4.0 en adelante (lab 17/11).
- Commits pequeños en español, uno por avance funcional.

## Compilar (Windows, PowerShell; comandos verificados 2026-11-13)
$env:VCPKG_ROOT = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\vcpkg"
$cmake = "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
& $cmake --build build --config Debug
.\build\Debug\gemelo.exe
- Llamar SIEMPRE al cmake de VS 2022 por ruta completa (3.31). El `cmake` del PATH es el de Strawberry Perl (C:\Strawberry\c\bin) y NO debe usarse, igual que su MinGW.
- VCPKG_ROOT no está definida en el sistema: fijarla como arriba (vcpkg que trae VS 2022).
- Usar SIEMPRE el generador "Visual Studio 17 2022" y x64 (también hay VS 2026 instalado; no usarlo).
- Dependencias con vcpkg en modo manifiesto (vcpkg.json).

## Librerías permitidas
glfw3, glad, glm, assimp, imgui, nlohmann-json, miniaudio, stb_image.
Voz: el profesor NO indicó librerías específicas; solo dijo que STT/TTS son librerías existentes y que la IA va por API o local con Ollama. Elegidas (justificadas en docs/dependencias.md): whisper.cpp (STT, modelo base) y Piper (TTS, voz es_MX-ald) locales, miniaudio para el audio. Visemas: candidata Rhubarb Lip Sync.

## Convenciones matemáticas del curso (no cambiar)
- Mano derecha, vectores columna, se multiplica por la izquierda.
- p_mundo = M·p_local; p_vista = V·p_mundo; p_clip = P·p_vista; p_ndc = p_clip / w_clip; luego viewport.
- Cámara por defecto en el origen mirando a −Z, up = (0,1,0).
- V = (matriz de la cámara)^-1. lookAt: f = norm(centro − ojo), r = norm(f × up), u = r × f; filas r, u, −f.
- Inversas: T^-1 = T(−d), R^-1 = R^T, (ABC)^-1 = C^-1 B^-1 A^-1.
- En código y comentarios, nombrar SIEMPRE el sistema de partida y de llegada de cada matriz.
- Usar las palabras del profesor (local/objeto, mundo/escena, vista/ojo, recorte, NDC, viewport/ventana).

## Arquitectura
- Bucle con paso fijo: simulación a 60 Hz; render independiente.
- Cola de comandos: teclado, interfaz y voz generan los MISMOS comandos.
- La IA solo devuelve JSON con intención y parámetros. Un VALIDADOR revisa esquema, rutas y precondiciones.
  Nunca ejecutar código generado por IA. La IA no inventa posiciones, rutas ni tiempos: los calcula el motor.
- Interfaces con versión real y versión de prueba: ISTT, IIA, ITTS.
  La app DEBE funcionar sin internet ni IA (modo prueba).
- La voz corre en otro hilo con colas; el render nunca se bloquea.
- Grafo de escena (M = M_padre · M_local) y máquina de estados para agentes.
- Edificio descrito en datos (assets/edificio/*.json), un modelo por piso/bloque, para escalar a la facultad.

## Carpetas
src/{render,escena,animacion,fisica,navegacion,simulacion,interfaz,audio,stt,ia,tts,visemas,metricas}
shaders/  assets/  docs/  pruebas/

## Seguridad
- Claves de API solo en .env o config_local.json (ignorados por git). Nunca en el código.
- Grabaciones de voz y rostros: carpeta datos_privados/ (ignorada), con opción de borrado.

## Registro de uso de IA
Cada sesión importante se anota en docs/registro_ia.md: fecha, herramienta/modelo, qué se pidió, qué se usó.
