#include "panel_simulacion.h"

#include <cstdio>
#include <filesystem>
#include <imgui.h>

#include "metricas/metricas.h"

// Color de cada estado (el mismo con que se dibujan los cilindros).
static const ImVec4 COLOR_ESTADO[N_ESTADOS] = {
    { 0.30f, 0.80f, 0.30f, 1 },  // Normal: verde
    { 0.75f, 0.35f, 0.95f, 1 },  // Protegiendose: violeta
    { 0.95f, 0.85f, 0.20f, 1 },  // Alerta: amarillo
    { 0.30f, 0.55f, 1.00f, 1 },  // Evacuando: azul
    { 1.00f, 0.45f, 0.10f, 1 },  // Esperando: naranja
    { 0.60f, 0.60f, 0.60f, 1 },  // Evacuado: gris (ya no se dibuja)
};

Comando comandoIniciarEscenario(const EstadoPanelSim& e)
{
    if (e.escenario == 1) return cmdIniciarIncendio(e.focoAlAzar ? -1 : e.foco, e.tPropagacion, e.umbral);
    if (e.escenario == 2) return cmdIniciarSismo(e.duracionSismo, e.puertasSismo, e.escombrosSismo);
    return cmdIniciarEvacuacion();
}

void dibujarPanelSimulacion(EstadoPanelSim& e, const Simulacion& s, const GrafoNav& g, ColaComandos& cola)
{
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(10.0f, io.DisplaySize.y - 520.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(440.0f, 510.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Simulacion (escenarios)");

    // ---- Escenario y sus parámetros (se envían dentro del comando al iniciar) ----
    const char* escenarios[] = { "Evacuacion general", "Incendio", "Sismo" };
    ImGui::Combo("Escenario", &e.escenario, escenarios, 3);
    if (e.escenario == 1) {
        ImGui::Checkbox("Foco al azar (con la semilla)", &e.focoAlAzar);
        if (!e.focoAlAzar) {
            if (e.foco >= 0) ImGui::Text("Foco: %s", g.ambientes[e.foco].nombre.c_str());
            else ImGui::TextColored(ImVec4(1, 0.6f, 0.3f, 1), "Elige el foco: modo \"Foco de incendio\" y clic en un ambiente");
        }
        ImGui::SliderFloat("T propagacion (s)", &e.tPropagacion, 10.0f, 120.0f, "%.0f");
        ImGui::SliderFloat("Umbral de bloqueo", &e.umbral, 0.2f, 1.0f, "%.2f");
    } else if (e.escenario == 2) {
        ImGui::SliderFloat("Duracion (s)", &e.duracionSismo, 5.0f, 60.0f, "%.0f");
        ImGui::SliderInt("Puertas bloqueadas", &e.puertasSismo, 0, 6);
        ImGui::SliderInt("Escombros en pasillo", &e.escombrosSismo, 0, 8);
        ImGui::TextDisabled("Ademas se bloquea una escalera al azar.");
    }

    // ---- Controles: cada botón ENCOLA un comando; la simulación lo aplica al inicio del paso ----
    ImGui::SliderInt("Agentes", &e.nAgentes, 30, 100);
    ImGui::InputInt("Semilla", &e.semilla);
    if (ImGui::Button("Reiniciar")) cola.encolar(cmdReiniciar(e.nAgentes, (unsigned)e.semilla));
    ImGui::SameLine();
    bool faltaFoco = e.escenario == 1 && !e.focoAlAzar && e.foco < 0;
    ImGui::BeginDisabled(s.alarma || faltaFoco);
    char boton[48];
    snprintf(boton, sizeof(boton), "Iniciar %s [I]", escenarios[e.escenario]);
    if (ImGui::Button(boton)) cola.encolar(comandoIniciarEscenario(e));
    ImGui::EndDisabled();
    if (s.alarma) { ImGui::SameLine(); ImGui::TextDisabled("(Reiniciar para otro)"); }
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
    for (int i = 0; i < N_ESTADOS; i++) {
        if (i % 3 != 0) ImGui::SameLine();
        ImGui::TextColored(COLOR_ESTADO[i], "%s %d", nombreEstado((EstadoAgente)i), r.porEstado[i]);
    }
    if (s.sismo.activo && s.tiempo < s.tInicioReaccion)
        ImGui::TextColored(ImVec4(0.75f, 0.35f, 0.95f, 1), "TEMBLANDO: faltan %.1f s", s.tInicioReaccion - s.tiempo);

    // ---- Métricas ----
    if (ImGui::CollapsingHeader("Metricas", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (!s.alarma) {
            ImGui::TextUnformatted("Inicia un escenario para medir.");
        } else {
            ImGui::Text("Escenario: %s", r.escenario.c_str());
            ImGui::Text("Tiempo total: %.2f s %s", r.tiempoTotal, r.terminada ? "(terminada)" : "(en curso)");
            ImGui::Text("Evacuados: %d / %d   atrapados (sin ruta): %d", r.evacuados, (int)s.agentes.size(), r.sinRuta);
            ImGui::Text("Tiempo por agente: medio %.2f s, maximo %.2f s", r.tiempoMedio, r.tiempoMax);
            ImGui::Text("Contactos entre agentes: %d", r.contactos);
            if (s.incendio.activo) {
                ImGui::Text("Foco: %s   celdas en llamas: %d / %d", r.foco.c_str(), r.celdasEnLlamas, r.celdas);
                if (r.tPrimerBloqueo >= 0.0f) ImGui::Text("Primer bloqueo por fuego: %.2f s", r.tPrimerBloqueo);
                ImGui::Text("Exposicion al humo: media %.2f s, maxima %.2f s", r.exposicionMedia, r.exposicionMax);
            }
            if (s.sismo.activo) ImGui::Text("Escombros en el pasillo: %d", r.escombros);
            for (const auto& p : r.porSalida) ImGui::BulletText("%s: %d", p.first.c_str(), p.second);
            if (!r.bloqueos.empty()) {
                std::string lista;
                for (const std::string& b : r.bloqueos) lista += (lista.empty() ? "" : ", ") + b;
                ImGui::TextWrapped("Bloqueado por el escenario: %s", lista.c_str());
            }
            if (!r.puertas.empty() && ImGui::BeginTable("congestion", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY,
                                                        ImVec2(0.0f, 110.0f))) {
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
            std::string base = nombreBaseCSV(s, RUTA_PRUEBAS);
            char t[32];
            snprintf(t, sizeof(t), "%.2f", s.tiempo);
            e.mensaje = exportarCSV(s, g, base) ? "Guardado (t = " + std::string(t) + " s): " + base + "_resumen.csv y _agentes.csv"
                                                 : "No se pudo escribir en " + std::string(RUTA_PRUEBAS);
        }
        if (!e.mensaje.empty()) ImGui::TextWrapped("%s", e.mensaje.c_str());
    }
    ImGui::End();
}
