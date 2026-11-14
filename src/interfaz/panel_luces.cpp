#include "panel_luces.h"

#include <imgui.h>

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

void dibujarPanelLuces(Iluminacion& il)
{
    ImGui::SetNextWindowPos(ImVec2(900, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(370, 600), ImGuiCond_FirstUseEver);
    ImGui::Begin("Iluminacion");

    // ---- Escenas ----
    if (ImGui::Button("Apagon")) aplicarApagon(il);
    ImGui::SameLine();
    if (ImGui::Button(il.emergencia ? "Luces de emergencia: ON" : "Luces de emergencia: OFF"))
        il.emergencia = !il.emergencia;
    ImGui::SameLine();
    if (ImGui::Button("Restaurar")) il = Iluminacion();

    ImGui::ColorEdit3("Ambiente", &il.ambiente.x);
    ImGui::SliderFloat("Brillo (exponente)", &il.brillo, 1.0f, 256.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
    ImGui::SliderFloat("Fuerza especular", &il.especular, 0.0f, 2.0f);

    // ImGui identifica cada control por su texto: PushID evita choques entre luces iguales.
    ImGui::PushID("dir");
    if (ImGui::CollapsingHeader("Direccional (sol)")) {
        ImGui::Checkbox("Encendida", &il.direccional.encendida);
        ImGui::DragFloat3("Direccion", &il.direccional.direccion.x, 0.01f, -1.0f, 1.0f);
        ImGui::ColorEdit3("Color", &il.direccional.color.x);
        ImGui::SliderFloat("Intensidad", &il.direccional.intensidad, 0.0f, 3.0f);
    }
    ImGui::PopID();

    for (int i = 0; i < 2; i++) {
        ImGui::PushID(i);
        LuzPuntual& l = il.puntuales[i];
        if (ImGui::CollapsingHeader(i == 0 ? "Puntual 1 (calida)" : "Puntual 2 (fria)")) {
            ImGui::Checkbox("Encendida", &l.encendida);
            ImGui::DragFloat3("Posicion", &l.posicion.x, 0.05f);
            ImGui::ColorEdit3("Color", &l.color.x);
            ImGui::SliderFloat("Intensidad", &l.intensidad, 0.0f, 5.0f);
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
        ImGui::ColorEdit3("Color", &f.color.x);
        ImGui::SliderFloat("Intensidad", &f.intensidad, 0.0f, 5.0f);
        ImGui::SliderFloat("Angulo interno", &f.anguloInterno, 1.0f, f.anguloExterno, "%.1f grados");
        ImGui::SliderFloat("Angulo externo", &f.anguloExterno, f.anguloInterno, 80.0f, "%.1f grados");
        controlesAtenuacion(f.kc, f.kl, f.kq);
    }
    ImGui::PopID();

    ImGui::End();
}
