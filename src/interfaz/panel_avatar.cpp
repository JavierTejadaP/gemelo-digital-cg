#include "panel_avatar.h"

#include <cmath>
#include <string>
#include <imgui.h>

static void tablaMatriz(const char* id, const glm::mat4& M)
{
    if (ImGui::BeginTable(id, 4, ImGuiTableFlags_Borders)) {
        for (int fila = 0; fila < 4; fila++) {
            ImGui::TableNextRow();
            for (int col = 0; col < 4; col++) {
                ImGui::TableSetColumnIndex(col);
                ImGui::Text("%7.3f", M[col][fila]);  // glm guarda por columnas: M[col][fila]
            }
        }
        ImGui::EndTable();
    }
}

static void textoCuaternion(const char* nombre, const glm::quat& q)
{
    float angulo = 2.0f * std::acos(std::fmin(1.0f, std::fabs(q.w))) * 57.29578f;
    ImGui::Text("%s = (w %.4f, x %.4f, y %.4f, z %.4f)  -> %.2f grados", nombre, q.w, q.x, q.y, q.z, angulo);
}

void dibujarPanelAvatar(EstadoPanelAvatar& e, const ModeloAvatar& m, Animador& prueba,
                        const std::vector<glm::mat4>& global, const std::vector<glm::mat4>& piel)
{
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 470.0f, 40.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(460.0f, 560.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Avatar (skinning)");
    ImGui::TextWrapped("%s", m.mensaje.c_str());
    if (!m.cargado) {
        ImGui::TextDisabled("Los agentes se dibujan como capsulas.");
        ImGui::End();
        return;
    }

    ImGui::SliderInt("1 de cada N agentes con avatar", &e.cadaN, 1, 10);
    ImGui::TextDisabled("Normal/Alerta/Esperando: Idle  Evacuando: Caminar  Protegiendose: Agacharse");
    ImGui::TextDisabled("Al pasar a Alerta: Reaccionar una vez. Transicion de %.1f s.", T_MEZCLA);
    ImGui::Checkbox("Ver esqueleto (lineas)", &e.verEsqueleto);

    ImGui::SeparatorText("Avatar de prueba (en el pasillo)");
    ImGui::Checkbox("Mostrar", &e.verPrueba);
    if (ImGui::BeginCombo("Animacion", e.clip < (int)m.clips.size() ? m.clips[e.clip].nombre.c_str() : "")) {
        for (int i = 0; i < (int)m.clips.size(); i++)
            if (ImGui::Selectable(m.clips[i].nombre.c_str(), i == e.clip)) e.clip = i;
        ImGui::EndCombo();
    }
    ImGui::Checkbox("En bucle", &e.bucle);
    ImGui::SameLine();
    if (ImGui::Button("Desde el inicio")) prueba.t = 0.0f;
    if (prueba.clip >= 0) {
        float d = m.clips[prueba.clip].duracion;
        float tClip = prueba.bucle && d > 0.0f ? std::fmod(prueba.t, d) : std::fmin(prueba.t, d);
        ImGui::Text("t = %.3f s de %.3f s%s", tClip, d,
                    prueba.tMezcla < T_MEZCLA ? "  (mezclando con la anterior)" : "");
    }

    ImGui::SeparatorText("Hueso");
    if (e.hueso >= (int)m.huesoNodo.size()) e.hueso = 0;
    if (ImGui::BeginCombo("Hueso", m.nodos[m.huesoNodo[e.hueso]].nombre.c_str())) {
        for (int i = 0; i < (int)m.huesoNodo.size(); i++)
            if (ImGui::Selectable(m.nodos[m.huesoNodo[i]].nombre.c_str(), i == e.hueso)) e.hueso = i;
        ImGui::EndCombo();
    }
    int nodo = m.huesoNodo[e.hueso];
    int padre = m.nodos[nodo].padre;
    ImGui::Text("Padre: %s", padre >= 0 ? m.nodos[padre].nombre.c_str() : "-");
    if (!global.empty()) {
        ImGui::TextUnformatted("M_global (hueso -> modelo) = M_padre_global * M_local:");
        tablaMatriz("global", global[nodo]);
        ImGui::TextUnformatted("Matriz de piel P = M_global * B^-1 (la que recibe el shader):");
        tablaMatriz("piel", piel[e.hueso]);
    }
    InfoKeyframe k = infoRotacion(m, prueba.clip, nodo, prueba.t, prueba.bucle);
    if (k.hay) {
        ImGui::Text("Rotacion entre keyframes %d (t=%.4f s) y %d (t=%.4f s): u = %.3f", k.k, k.t0, k.k + 1, k.t1, k.u);
        textoCuaternion("q0", k.q0);
        textoCuaternion("q1", k.q1);
        textoCuaternion("slerp", k.q);
    } else {
        ImGui::TextDisabled("Este hueso no tiene keyframes de rotacion en la animacion actual.");
    }
    ImGui::End();
}
