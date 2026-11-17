#include "panel_navegacion.h"

#include <cmath>
#include <imgui.h>

void calcularRutas(EstadoNav& e, const GrafoNav& g)
{
    if (!e.hayOrigen) return;
    e.aEstrella = buscarRuta(g, e.origen, e.ambienteOrigen, true);
    e.dijkstra = buscarRuta(g, e.origen, e.ambienteOrigen, false);
}

void fijarOrigen(EstadoNav& e, const GrafoNav& g, const glm::vec3& p)
{
    int amb = ambienteEn(g, p.x, p.z);
    if (std::fabs(p.y) > 0.05f || amb < 0) {  // y = 0 es el suelo en el sistema del piso
        e.mensaje = "El origen debe estar sobre el suelo de un ambiente.";
        return;
    }
    e.hayOrigen = true;
    e.origen = glm::vec3(p.x, 0.0f, p.z);
    e.ambienteOrigen = amb;
    e.recalcular = true;
    e.mensaje.clear();
}

void alternarBloqueo(EstadoNav& e, const GrafoNav& g, ColaComandos& cola, const glm::vec3& p)
{
    int n = nodoBloqueableCercano(g, p, 2.5f);
    if (n < 0) {
        e.mensaje = "No hay puerta, paso ni escalera a menos de 2.5 m del clic.";
        return;
    }
    bool bloquear = !g.nodos[n].bloqueado;
    cola.encolar(cmdBloquearAbertura(n, bloquear));  // el panel recalcula cuando se aplique
    e.mensaje = (bloquear ? "Bloqueado: " : "Desbloqueado: ") + g.nodos[n].nombre;
}

void dibujarPanelNavegacion(EstadoNav& e, const GrafoNav& g, ColaComandos& cola)
{
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 420.0f, io.DisplaySize.y - 330.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(410.0f, 320.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Navegacion (A* vs Dijkstra)");

    ImGui::Text("Grafo: %d nodos, %d aristas (edificio BORRADOR)", (int)g.nodos.size(), g.nAristas);
    ImGui::TextUnformatted("Clic izquierdo:");
    int modo = (int)e.modoClic;
    ImGui::RadioButton("Seleccionar/Gizmo", &modo, (int)ModoClic::Seleccionar); ImGui::SameLine();
    ImGui::RadioButton("Origen de ruta", &modo, (int)ModoClic::Origen); ImGui::SameLine();
    ImGui::RadioButton("Bloquear", &modo, (int)ModoClic::Bloquear); ImGui::SameLine();
    ImGui::RadioButton("Foco de incendio", &modo, (int)ModoClic::FocoIncendio);
    e.modoClic = (ModoClic)modo;
    ImGui::Checkbox("Ver grafo", &e.verGrafo);
    ImGui::TextDisabled("Verde: ruta  Azul: ambiente  Blanco: puerta/paso  Amarillo: escalera  Rojo: bloqueado");

    if (!e.hayOrigen) {
        ImGui::TextWrapped("Elige \"Origen de ruta\" y haz clic en el piso de un ambiente.");
    } else {
        ImGui::Text("Origen: (%.2f, %.2f) en %s", e.origen.x, e.origen.z,
                    g.ambientes[e.ambienteOrigen].nombre.c_str());
        if (ImGui::BeginTable("comparacion", 3, ImGuiTableFlags_Borders)) {
            ImGui::TableSetupColumn("Algoritmo");
            ImGui::TableSetupColumn("Longitud (m)");
            ImGui::TableSetupColumn("Nodos expandidos");
            ImGui::TableHeadersRow();
            const ResultadoRuta* filas[2] = { &e.aEstrella, &e.dijkstra };
            const char* nombres[2] = { "A* (h = linea recta)", "Dijkstra (h = 0)" };
            for (int i = 0; i < 2; i++) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(nombres[i]);
                ImGui::TableSetColumnIndex(1);
                if (filas[i]->hay) ImGui::Text("%.2f", filas[i]->longitud); else ImGui::TextUnformatted("sin ruta");
                ImGui::TableSetColumnIndex(2); ImGui::Text("%d", filas[i]->expandidos);
            }
            ImGui::EndTable();
        }
        if (e.aEstrella.hay) {
            bool iguales = e.dijkstra.hay && std::fabs(e.aEstrella.longitud - e.dijkstra.longitud) < 1e-3f;
            ImGui::Text("Misma longitud en ambos: %s", iguales ? "si" : "NO");
            std::string ruta = "origen";
            for (int n : e.aEstrella.nodos) ruta += " > " + g.nodos[n].nombre;
            ImGui::TextWrapped("Ruta A*: %s", ruta.c_str());
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "No hay salida alcanzable desde el origen.");
        }
    }

    ImGui::Separator();
    if (ImGui::Button("Bloquear/desbloquear lo mas cercano al ultimo clic [B]")) e.pedirBloqueo = true;
    for (int i = 0; i < (int)g.nodos.size(); i++) {
        const NodoNav& n = g.nodos[i];
        if (!n.bloqueado) continue;
        ImGui::PushID(i);
        if (ImGui::SmallButton("Desbloquear")) {
            cola.encolar(cmdBloquearAbertura(i, false));
            e.mensaje = "Desbloqueado: " + n.nombre;
        }
        ImGui::PopID();
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", n.nombre.c_str());
    }
    if (!e.mensaje.empty()) ImGui::TextWrapped("%s", e.mensaje.c_str());
    ImGui::End();
}
