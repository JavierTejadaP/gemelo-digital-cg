#include "panel_simulacion.h"

#include <cstdio>
#include <filesystem>
#include <imgui.h>

#include "metricas/metricas.h"

// Color de cada estado (el mismo con que se dibujan los cilindros).
static const ImVec4 COLOR_ESTADO[5] = {
    { 0.30f, 0.80f, 0.30f, 1 },  // Normal: verde
    { 0.95f, 0.85f, 0.20f, 1 },  // Alerta: amarillo
    { 0.30f, 0.55f, 1.00f, 1 },  // Evacuando: azul
    { 1.00f, 0.45f, 0.10f, 1 },  // Esperando: naranja
    { 0.60f, 0.60f, 0.60f, 1 },  // Evacuado: gris (ya no se dibuja)
};

void dibujarPanelSimulacion(EstadoPanelSim& e, const Simulacion& s, const GrafoNav& g, ColaComandos& cola)
{
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(10.0f, io.DisplaySize.y - 400.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(420.0f, 390.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Simulacion (evacuacion)");

    // ---- Controles: cada botón ENCOLA un comando; la simulación lo aplica al inicio del paso ----
    ImGui::SliderInt("Agentes", &e.nAgentes, 30, 100);
    ImGui::InputInt("Semilla", &e.semilla);
    if (ImGui::Button("Reiniciar")) cola.encolar(cmdReiniciar(e.nAgentes, (unsigned)e.semilla));
    ImGui::SameLine();
    ImGui::BeginDisabled(s.alarma);
    if (ImGui::Button("Iniciar evacuacion [I]")) cola.encolar(cmdIniciarEvacuacion());
    ImGui::EndDisabled();
    if (ImGui::Button(s.pausa ? "Play [Espacio]" : "Pausa [Espacio]"))
        cola.encolar(s.pausa ? cmdReanudar() : cmdPausar());
    for (float f : { 1.0f, 2.0f, 4.0f }) {
        ImGui::SameLine();
        char texto[8];
        snprintf(texto, sizeof(texto), "x%.0f", f);
        if (ImGui::RadioButton(texto, s.velocidad == f)) cola.encolar(cmdCambiarVelocidad(f));
    }
    ImGui::Text("t simulado = %.2f s  (%ld pasos de %.4f s)%s", s.tiempo, s.pasos, DT_SIM, s.pausa ? "  PAUSA" : "");
    ImGui::TextDisabled("Semilla actual: %u, %d agentes. Teclas: I, Espacio, 1/2/4", s.semilla, (int)s.agentes.size());

    // ---- Estados ----
    ResumenMetricas r = calcularMetricas(s, g);
    for (int i = 0; i < 5; i++) {
        if (i > 0) ImGui::SameLine();
        ImGui::TextColored(COLOR_ESTADO[i], "%s %d", nombreEstado((EstadoAgente)i), r.porEstado[i]);
    }

    // ---- Métricas ----
    if (ImGui::CollapsingHeader("Metricas", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (!s.alarma) {
            ImGui::TextUnformatted("Inicia la evacuacion para medir.");
        } else {
            ImGui::Text("Tiempo total: %.2f s %s", r.tiempoTotal, r.terminada ? "(terminada)" : "(en curso)");
            ImGui::Text("Evacuados: %d / %d   sin ruta: %d", r.evacuados, (int)s.agentes.size(), r.sinRuta);
            ImGui::Text("Tiempo por agente: medio %.2f s, maximo %.2f s", r.tiempoMedio, r.tiempoMax);
            ImGui::Text("Contactos entre agentes: %d", r.contactos);
            for (const auto& p : r.porSalida) ImGui::BulletText("%s: %d", p.first.c_str(), p.second);
            if (!r.puertas.empty() && ImGui::BeginTable("congestion", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY,
                                                        ImVec2(0.0f, 120.0f))) {
                ImGui::TableSetupColumn("Puerta");
                ImGui::TableSetupColumn("Cola max");
                ImGui::TableSetupColumn("Espera (ag*s)");
                ImGui::TableHeadersRow();
                for (const FilaPuerta& p : r.puertas) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(p.nombre.c_str());
                    ImGui::TableSetColumnIndex(1); ImGui::Text("%d", p.colaMax);
                    ImGui::TableSetColumnIndex(2); ImGui::Text("%.1f", p.espera);
                }
                ImGui::EndTable();
            }
        }
        // Exportar solo LEE la simulación: no cambia su estado, por eso no pasa por la cola.
        if (ImGui::Button("Exportar CSV a pruebas/")) {
            std::filesystem::create_directories(RUTA_PRUEBAS);
            std::string base = std::string(RUTA_PRUEBAS) + "evacuacion_n" + std::to_string(s.agentes.size()) +
                               "_s" + std::to_string(s.semilla);
            e.mensaje = exportarCSV(s, g, base) ? "Guardado: " + base + "_resumen.csv y _agentes.csv"
                                                 : "No se pudo escribir en " + std::string(RUTA_PRUEBAS);
        }
        if (!e.mensaje.empty()) ImGui::TextWrapped("%s", e.mensaje.c_str());
    }
    ImGui::End();
}
