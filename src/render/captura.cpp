#include "render/captura.h"

#include <glad/glad.h>
#include <fstream>
#include <nlohmann/json.hpp>

#define STB_IMAGE_WRITE_IMPLEMENTATION  // el código de stb_image_write se compila SOLO aquí
#include <stb_image_write.h>

std::vector<VistaCaptura> leerVistasCaptura(const std::string& ruta)
{
    std::vector<VistaCaptura> vistas;
    std::ifstream f(ruta);
    if (!f) return vistas;
    nlohmann::json j = nlohmann::json::parse(f);
    for (const auto& v : j) {
        VistaCaptura c;
        c.nombre = v["nombre"].get<std::string>();
        c.ojo = { v["ojo"][0].get<float>(), v["ojo"][1].get<float>(), v["ojo"][2].get<float>() };
        c.mira = { v["mira"][0].get<float>(), v["mira"][1].get<float>(), v["mira"][2].get<float>() };
        c.fovY = v.value("fov_v", 45.0f);
        c.visema = v.value("visema", -1);
        c.normales = v.value("normales", -1);
        vistas.push_back(c);
    }
    return vistas;
}

bool guardarCapturaPNG(const std::string& ruta, int ancho, int alto)
{
    std::vector<unsigned char> px(3 * ancho * alto), filas(3 * ancho * alto);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, ancho, alto, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < alto; y++)  // fila y de OpenGL (desde abajo) -> fila alto-1-y del PNG
        std::copy(px.begin() + 3 * ancho * y, px.begin() + 3 * ancho * (y + 1),
                  filas.begin() + 3 * ancho * (alto - 1 - y));
    return stbi_write_png(ruta.c_str(), ancho, alto, 3, filas.data(), 3 * ancho) != 0;
}
