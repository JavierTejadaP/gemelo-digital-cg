cmake_minimum_required(VERSION 3.21)
project(GemeloDigital LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Librerías instaladas por vcpkg (modo manifiesto: vcpkg.json)
find_package(glfw3 CONFIG REQUIRED)   # ventana + teclado/ratón
find_package(glad CONFIG REQUIRED)    # cargador de funciones OpenGL
find_package(glm CONFIG REQUIRED)     # matemática (vectores, matrices)

add_executable(gemelo
    src/main.cpp
    src/render/camara.cpp
)

target_link_libraries(gemelo PRIVATE glfw glad::glad glm::glm)

# Ruta absoluta a shaders/ para que el .exe los encuentre desde cualquier carpeta
target_compile_definitions(gemelo PRIVATE RUTA_SHADERS="${CMAKE_SOURCE_DIR}/shaders/")
