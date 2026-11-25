#include "interfaz/panel_ordenes.h"

#include <cstdio>
#include <imgui.h>

// Los 5 comandos de prueba de la sección 9.4 del enunciado (un clic los copia a la caja).
static const char* EJEMPLOS[] = {
    "Dirigete al laboratorio, verifica si la salida esta bloqueada y busca una ruta alternativa",
    "Simula un incendio cerca de la escalera y dime cuantos agentes no pueden evacuar",
    "Acompana al avatar mas alejado de la salida y explica por que elegiste esa ruta",
    "Apaga las luces principales, activa las de emergencia y compara la visibilidad",
    "Detente, cancela la orden anterior y dime tu posicion actual",
};

void dibujarPanelOrdenes(EstadoOrdenes& e, const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                         ColaComandos& cola, float t)
{
    static char caja[256] = "";
    // Abajo a la izquierda (el de navegación está abajo a la derecha), con espacio para la respuesta.
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(10.0f, io.DisplaySize.y - 330.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560.0f, 320.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Ordenes");
    ImGui::TextDisabled("Modo de prueba: interprete local por palabras clave (sin voz ni IA)");
    ImGui::SetNextItemWidth(-70.0f);  // la caja ocupa el ancho, menos el botón
    bool enviar = ImGui::InputText("##orden", caja, sizeof(caja), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    enviar = ImGui::Button("Enviar") || enviar;
    if (enviar && caja[0] != '\0') {
        enviarOrden(e, caja, s, g, il, cola, t);
        caja[0] = '\0';
    }
    if (ImGui::CollapsingHeader("Comandos de prueba (9.4)")) {
        for (const char* ej : EJEMPLOS)
            if (ImGui::Selectable(ej)) snprintf(caja, sizeof(caja), "%s", ej);
    }
    ImGui::Separator();

    const AvatarPrincipal& av = s.avatar;
    ImGui::Text("Avatar: (%.1f, %.1f) m  %s", av.pos.x, av.pos.y, av.orden.empty() ? "sin orden" : av.orden.c_str());
    if (!e.aviso.empty()) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "Aviso: %s", e.aviso.c_str());
    if (e.texto.empty()) {
        ImGui::End();
        return;
    }
    ImGui::TextWrapped("Texto reconocido: %s", e.texto.c_str());
    if (ImGui::TreeNode("JSON del interprete")) {
        ImGui::TextWrapped("%s", e.json.c_str());
        ImGui::TreePop();
    }
    if (e.validacion.ok) {
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Validador: aceptada (%d ordenes)", (int)e.validacion.ordenes.size());
        for (size_t i = 0; i < e.validacion.ordenes.size(); i++) {
            const OrdenValidada& o = e.validacion.ordenes[i];
            const char* motor = i < e.ejecuciones.size() ? (e.ejecuciones[i].ok ? "ejecutada" : "el motor no pudo") : "en cola";
            ImGui::BulletText("%s %s  [%s]", o.intencion.c_str(), o.parametros.c_str(), motor);
        }
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Validador: rechazada");
        ImGui::TextWrapped("Motivo: %s", e.validacion.motivo.c_str());
    }
    if (e.esperando) {
        ImGui::Text("Esperando al motor...");
    } else {
        ImGui::Text("Latencia: %.1f ms (interpretar + validar: %.1f ms)", e.msTotal, e.msValidar);
        ImGui::Separator();
        ImGui::TextWrapped("Respuesta: %s", e.respuesta.c_str());
    }
    ImGui::TextDisabled("Registro: pruebas/ordenes.csv");
    ImGui::End();
}
