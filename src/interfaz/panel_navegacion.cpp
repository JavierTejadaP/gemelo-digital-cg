#include "panel_navegacion.h"

#include <cmath>
#include <imgui.h>

void calcularRutas(EstadoNav& e, const GrafoNav& g)
{
    if (!e.hayOrigen) return;
    e.aEstrella = buscarRuta(g, e.origen, e.ambienteOrigen, true);
    e.dijkstra = buscarRuta(g, e.origen, e.ambienteOrigen, false);
}

void dibujarPanelNavegacion(EstadoNav& e, GrafoNav& g)
{
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 420.0f, io.DisplaySize.y - 330.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(410.0f, 320.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Navegacion (A* vs Dijkstra)");

    ImGui::Text("Grafo: %d nodos, %d aristas (edificio BORRADOR)", (int)g.nodos.size(), g.nAristas);
    ImGui::Checkbox("Clic en el piso elige el origen", &e.clicEligeOrigen);
    ImGui::SameLine();
    ImGui::Checkbox("Ver grafo", &e.verGrafo);
    ImGui::TextDisabled("Verde: ruta  Azul: ambiente  Blanco: puerta/paso  Amarillo: escalera  Rojo: bloqueado");

    if (!e.hayOrigen) {
        ImGui::TextWrapped("Haz clic en el piso de un ambiente para elegir el origen.");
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
    for (NodoNav& n : g.nodos) {
        if (!n.bloqueado) continue;
        ImGui::PushID(&n);
        if (ImGui::SmallButton("Desbloquear")) {
            n.bloqueado = false;
            e.recalcular = true;
            e.mensaje = "Desbloqueado: " + n.nombre;
        }
        ImGui::PopID();
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", n.nombre.c_str());
    }
    if (!e.mensaje.empty()) ImGui::TextWrapped("%s", e.mensaje.c_str());
    ImGui::End();
}
