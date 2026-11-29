#include "panel_luces.h"

#include <imgui.h>

// Colores RGB que pueden pasar de 1 (luces intensas): HDR + valores en float.
static const ImGuiColorEditFlags RGB = ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR;

// La, Ld, Ls de una luz.
static void componentesLuz(glm::vec3& La, glm::vec3& Ld, glm::vec3& Ls)
{
    ImGui::ColorEdit3("La (ambiental)", &La.x, RGB);
    ImGui::ColorEdit3("Ld (difusa)", &Ld.x, RGB);
    ImGui::ColorEdit3("Ls (especular)", &Ls.x, RGB);
}

// Controles de atenuación + una calculadora: cuánto llega a la distancia d.
static void controlesAtenuacion(float& kc, float& kl, float& kq)
{
    ImGui::DragFloat("kc (constante)", &kc, 0.01f, 0.0f, 10.0f, "%.3f");
    ImGui::DragFloat("kl (lineal)", &kl, 0.005f, 0.0f, 5.0f, "%.3f");
    ImGui::DragFloat("kq (cuadratica)", &kq, 0.002f, 0.0f, 5.0f, "%.3f");
    static float d = 5.0f;  // distancia de prueba (compartida por todas las luces del panel)
    ImGui::SliderFloat("d de prueba", &d, 0.0f, 30.0f, "%.1f");
    ImGui::Text("atenuacion(d) = 1 / (%.2f + %.3f*%.1f + %.3f*%.1f^2) = %.3f",
                kc, kl, d, kq, d, atenuacion(kc, kl, kq, d));
}

void dibujarPanelLuces(Iluminacion& il, OpcionesTextura& tex, Material* materialSel, const char* nombreSel)
{
    ImGui::SetNextWindowPos(ImVec2(900, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(370, 600), ImGuiCond_FirstUseEver);
    ImGui::Begin("Iluminacion");

    ImGui::TextWrapped("Por luz: Ka*La + [Kd*Ld*max(N.L,0) + Ks*Ls*max(N.H,0)^brillo] * atenuacion * foco");

    // ---- Escenas ----
    if (ImGui::Button("Apagon")) aplicarApagon(il);
    ImGui::SameLine();
    if (ImGui::Button(il.emergencia ? "Luces de emergencia: ON" : "Luces de emergencia: OFF"))
        il.emergencia = !il.emergencia;
    ImGui::Checkbox("Fluorescentes del techo (3er piso)", &il.lucesTecho);
    ImGui::SameLine();
    if (ImGui::Button("Restaurar")) il = Iluminacion();
    ImGui::ColorEdit3("La de la escena", &il.LaEscena.x, RGB);
    ImGui::ColorEdit3("La rebotada del piso (techos)", &il.LaPiso.x, RGB);

    // ---- Texturas ----
    if (ImGui::CollapsingHeader("Texturas", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Usar textura (Kd = Kd_material * textura)", &tex.usar);
        ImGui::Checkbox("Mapa de normales (relieve: N' = T*n.x + B*n.y + N*n.z)", &tex.normales);
        int wrap = tex.repetir ? 0 : 1;
        ImGui::TextUnformatted("Wrap:");   ImGui::SameLine();
        ImGui::RadioButton("GL_REPEAT", &wrap, 0); ImGui::SameLine();
        ImGui::RadioButton("GL_CLAMP_TO_EDGE", &wrap, 1);
        tex.repetir = (wrap == 0);
        int filtro = tex.lineal ? 1 : 0;
        ImGui::TextUnformatted("Filtro:"); ImGui::SameLine();
        ImGui::RadioButton("GL_NEAREST", &filtro, 0); ImGui::SameLine();
        ImGui::RadioButton("GL_LINEAR", &filtro, 1);
        tex.lineal = (filtro == 1);
        ImGui::Checkbox("Mipmaps", &tex.mipmaps);
        // Piso y escaleras (granito): uv = p_mundo.xz / tamBaldosa (mapeo planar).
        ImGui::SliderFloat("Baldosa del piso (m)", &tex.tamBaldosa, 0.05f, 2.0f, "%.2f");
        ImGui::TextDisabled("uv = p_mundo.xz / %.2f (medida provisional)", tex.tamBaldosa);
    }

    // ---- Material del cubo seleccionado ----
    if (ImGui::CollapsingHeader("Material de lo seleccionado", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (!materialSel) {
            ImGui::TextUnformatted("Haz clic en un objeto para editar su material.");
        } else {
            ImGui::TextWrapped("%s", nombreSel);
            ImGui::SliderFloat("alfa (opacidad)", &materialSel->alfa, 0.05f, 1.0f, "%.2f");
            ImGui::ColorEdit3("Ka (ambiental)", &materialSel->Ka.x, ImGuiColorEditFlags_Float);
            ImGui::ColorEdit3("Kd (difuso)", &materialSel->Kd.x, ImGuiColorEditFlags_Float);
            ImGui::ColorEdit3("Ks (especular)", &materialSel->Ks.x, ImGuiColorEditFlags_Float);
            ImGui::SliderFloat("brillo", &materialSel->brillo, 1.0f, 256.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
        }
    }

    // ImGui identifica cada control por su texto: PushID evita choques entre luces iguales.
    ImGui::PushID("dir");
    if (ImGui::CollapsingHeader("Direccional (sol)")) {
        ImGui::Checkbox("Encendida", &il.direccional.encendida);
        ImGui::DragFloat3("Direccion", &il.direccional.direccion.x, 0.01f, -1.0f, 1.0f);
        componentesLuz(il.direccional.La, il.direccional.Ld, il.direccional.Ls);
    }
    ImGui::PopID();

    for (int i = 0; i < 2; i++) {
        ImGui::PushID(i);
        LuzPuntual& l = il.puntuales[i];
        if (ImGui::CollapsingHeader(i == 0 ? "Puntual 1 (calida)" : "Puntual 2 (fria)")) {
            ImGui::Checkbox("Encendida", &l.encendida);
            ImGui::DragFloat3("Posicion", &l.posicion.x, 0.05f);
            componentesLuz(l.La, l.Ld, l.Ls);
            controlesAtenuacion(l.kc, l.kl, l.kq);
        }
        ImGui::PopID();
    }

    ImGui::PushID("focal");
    LuzFocal& f = il.focal;
    if (ImGui::CollapsingHeader("Focal (spot)")) {
        ImGui::Checkbox("Encendida", &f.encendida);
        ImGui::DragFloat3("Posicion", &f.posicion.x, 0.05f);
        ImGui::DragFloat3("Direccion", &f.direccion.x, 0.02f);
        componentesLuz(f.La, f.Ld, f.Ls);
        ImGui::SliderFloat("Angulo interno", &f.anguloInterno, 1.0f, f.anguloExterno, "%.1f grados");
        ImGui::SliderFloat("Angulo externo", &f.anguloExterno, f.anguloInterno, 80.0f, "%.1f grados");
        controlesAtenuacion(f.kc, f.kl, f.kq);
    }
    ImGui::PopID();

    ImGui::End();
}
