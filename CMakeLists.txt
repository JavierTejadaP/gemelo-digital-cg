cmake_minimum_required(VERSION 3.21)
project(GemeloDigital LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Librerías instaladas por vcpkg (modo manifiesto: vcpkg.json)
find_package(glfw3 CONFIG REQUIRED)   # ventana + teclado/ratón
find_package(glad CONFIG REQUIRED)    # cargador de funciones OpenGL
find_package(glm CONFIG REQUIRED)     # matemática (vectores, matrices)
find_package(imgui CONFIG REQUIRED)   # interfaz de depuración (paneles, botones, sliders)
find_package(Stb REQUIRED)            # stb: solo cabeceras (lectura de imágenes)
find_package(assimp CONFIG REQUIRED)  # lectura de modelos 3D (.glb del edificio)
find_package(nlohmann_json CONFIG REQUIRED)  # lectura del JSON del edificio (navegación)
find_package(whisper CONFIG REQUIRED) # STT local (whisper.cpp): audio -> texto
find_path(MINIAUDIO_INCLUDE_DIRS "miniaudio.h")  # audio: micrófono y parlante (solo cabecera)
find_package(httplib CONFIG REQUIRED)  # cliente HTTP para hablar con Ollama (IA local)

add_executable(gemelo
    src/main.cpp
    src/render/camara.cpp
    src/render/picking.cpp
    src/render/depuracion.cpp
    src/render/luces.cpp
    src/render/textura.cpp
    src/render/captura.cpp
    src/render/sombras.cpp
    src/escena/grafo.cpp
    src/escena/bvh.cpp
    src/interfaz/inspector.cpp
    src/interfaz/gizmo.cpp
    src/interfaz/panel_luces.cpp
    src/navegacion/grafo_nav.cpp
    src/interfaz/panel_navegacion.cpp
    src/render/cilindro.cpp
    src/simulacion/simulacion.cpp
    src/simulacion/escenarios.cpp
    src/metricas/metricas.cpp
    src/interfaz/panel_simulacion.cpp
    src/animacion/avatar.cpp
    src/interfaz/panel_avatar.cpp
    src/voz/interprete_prueba.cpp
    src/voz/validador.cpp
    src/voz/respuesta.cpp
    src/voz/ordenes.cpp
    src/interfaz/panel_ordenes.cpp
    src/audio/audio.cpp
    src/stt/stt.cpp
    src/tts/tts.cpp
    src/voz/voz.cpp
    src/visemas/visemas.cpp
    src/ia/ia.cpp
)

target_link_libraries(gemelo PRIVATE glfw glad::glad glm::glm imgui::imgui assimp::assimp
                                     nlohmann_json::nlohmann_json whisper httplib::httplib)

# Includes desde src/ (ej. #include "render/camara.h" desde cualquier carpeta)
target_include_directories(gemelo PRIVATE ${CMAKE_SOURCE_DIR}/src ${Stb_INCLUDE_DIR} ${MINIAUDIO_INCLUDE_DIRS})

# Ruta absoluta a shaders/ para que el .exe los encuentre desde cualquier carpeta
target_compile_definitions(gemelo PRIVATE RUTA_SHADERS="${CMAKE_SOURCE_DIR}/shaders/"
                                         RUTA_ASSETS="${CMAKE_SOURCE_DIR}/assets/"
                                         RUTA_PRUEBAS="${CMAKE_SOURCE_DIR}/pruebas/"
                                         RUTA_CONFIG="${CMAKE_SOURCE_DIR}/config_local.json"
                                         RUTA_PRIVADOS="${CMAKE_SOURCE_DIR}/datos_privados/")

# whisper.cpp/ggml: en Debug también se usan las DLL OPTIMIZADAS (las de bin/, release). Las de
# debug no optimizan y whisper tardaba ~14 s por orden. Es seguro mezclarlas: su API es en C
# (punteros y números; no pasan objetos de la biblioteca de C++). Este paso corre después del
# copiado automático de vcpkg y reemplaza esas 4 DLL.
set(DLL_RELEASE "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
add_custom_command(TARGET gemelo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy "${DLL_RELEASE}/whisper.dll" "${DLL_RELEASE}/ggml.dll"
            "${DLL_RELEASE}/ggml-base.dll" "${DLL_RELEASE}/ggml-cpu.dll" "$<TARGET_FILE_DIR:gemelo>")
