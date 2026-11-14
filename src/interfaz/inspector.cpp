#include "inspector.h"

#include <cmath>
#include <cstdio>
#include <imgui.h>

glm::vec3 verticeCubo(int i)
{
    return glm::vec3((i & 1) ? 0.5f : -0.5f,
                     (i & 2) ? 0.5f : -0.5f,
                     (i & 4) ? 0.5f : -0.5f);
}

EtapasVertice calcularEtapas(const glm::vec3& pLocal, const glm::mat4& M, const glm::mat4& V,
                             const glm::mat4& P, int ancho, int alto)
{
    EtapasVertice e;
    e.local   = glm::vec4(pLocal, 1.0f);  // w = 1: punto (le afecta la traslación)
    e.mundo   = M * e.local;              // local -> mundo
    e.vista   = V * e.mundo;              // mundo -> vista
    e.recorte = P * e.vista;              // vista -> recorte

    // Recorte: el punto es visible si -w <= x, y, z <= w (antes de dividir).
    float w = e.recorte.w;
    e.dentro = w > 0.0f &&
               std::fabs(e.recorte.x) <= w && std::fabs(e.recorte.y) <= w && std::fabs(e.recorte.z) <= w;

    // División de perspectiva: recorte -> NDC.
    e.ndc = glm::vec3(e.recorte) / w;

    // Viewport (NDC -> ventana), con glViewport(0, 0, ancho, alto) y profundidad [0, 1]:
    // x_v = (x_ndc + 1)/2 · ancho,  y_v = (y_ndc + 1)/2 · alto,  z_v = (z_ndc + 1)/2.
    e.ventana = glm::vec3((e.ndc.x + 1.0f) * 0.5f * ancho,
                          (e.ndc.y + 1.0f) * 0.5f * alto,
                          (e.ndc.z + 1.0f) * 0.5f);
    return e;
}

// Muestra una mat4 como en la pizarra: fila por fila. glm guarda por COLUMNAS: m[col][fila].
static void tablaMatriz(const char* id, const glm::mat4& m)
{
    if (ImGui::BeginTable(id, 4, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit)) {
        for (int fila = 0; fila < 4; fila++) {
            ImGui::TableNextRow();
            for (int col = 0; col < 4; col++) {
                ImGui::TableSetColumnIndex(col);
                ImGui::Text("%8.3f", m[col][fila]);
            }
        }
        ImGui::EndTable();
    }
}

// Una fila de la tabla de etapas: nombre, operación y hasta 4 componentes.
static void filaEtapa(const char* nombre, const char* operacion, const float* v, int n)
{
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextUnformatted(nombre);
    for (int i = 0; i < 4; i++) {
        ImGui::TableSetColumnIndex(1 + i);
        if (i < n) ImGui::Text("%9.3f", v[i]);
    }
    ImGui::TableSetColumnIndex(5);
    ImGui::TextUnformatted(operacion);
}

bool dibujarInspector(EstadoInspector& estado, Camara& camara, ModoGizmo& modo,
                      const Transformacion* trSel, const char* const nombresCubos[],
                      const glm::mat4 modelos[], int nCubos, const OjoCentroUp& ocu,
                      const glm::mat4& V, const glm::mat4& P, int ancho, int alto)
{
    bool cambio = false;
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560, 680), ImGuiCond_FirstUseEver);
    ImGui::Begin("Inspector de vertices");

    // ---- Cámara y proyección (lo que cambia V y P) ----
    if (ImGui::CollapsingHeader("Camara y proyeccion", ImGuiTreeNodeFlags_DefaultOpen)) {
        const char* nombres[] = { "Libre", "Orbital", "Cenital", "Inspeccion", "Seguimiento" };
        int tipo = (int)camara.tipo;
        if (ImGui::Combo("Camara", &tipo, nombres, 5)) {
            camara.tipo = (TipoCamara)tipo;
            cambio = true;
        }
        int proy = camara.perspectiva ? 0 : 1;
        if (ImGui::RadioButton("Perspectiva", &proy, 0)) cambio = true;
        ImGui::SameLine();
        if (ImGui::RadioButton("Ortografica", &proy, 1)) cambio = true;
        camara.perspectiva = (proy == 0);

        ImGui::SliderFloat("fov (grados)", &camara.fovY, 10.0f, 120.0f, "%.1f");
        ImGui::DragFloat("near", &camara.cerca, 0.01f, 0.01f, camara.lejos - 0.01f, "%.2f");
        ImGui::DragFloat("far", &camara.lejos, 0.5f, camara.cerca + 0.01f, 1000.0f, "%.1f");

        // El ojo se edita según cómo lo calcula cada cámara.
        switch (camara.tipo) {
        case TipoCamara::Libre:
            ImGui::DragFloat3("ojo", &camara.posLibre.x, 0.05f);
            break;
        case TipoCamara::Inspeccion:
            ImGui::DragFloat3("ojo", &camara.ojoInspeccion.x, 0.05f);
            ImGui::DragFloat3("centro", &camara.centroInspeccion.x, 0.05f);
            break;
        case TipoCamara::Orbital:
            ImGui::DragFloat("radio", &camara.radio, 0.05f, 0.5f, 50.0f);
            ImGui::SliderAngle("azimut", &camara.azimut, -180.0f, 180.0f);
            ImGui::SliderAngle("elevacion", &camara.elevacion, -89.0f, 89.0f);
            break;
        case TipoCamara::Cenital:
            ImGui::DragFloat("altura", &camara.alturaCenital, 0.1f, 1.0f, 90.0f);
            break;
        case TipoCamara::Seguimiento:
            ImGui::DragFloat("distancia", &camara.distanciaSeguimiento, 0.05f, 0.5f, 20.0f);
            ImGui::DragFloat("altura", &camara.alturaSeguimiento, 0.05f, -5.0f, 20.0f);
            break;
        }
        ImGui::Text("ojo    = (%.3f, %.3f, %.3f)", ocu.ojo.x, ocu.ojo.y, ocu.ojo.z);
        ImGui::Text("centro = (%.3f, %.3f, %.3f)", ocu.centro.x, ocu.centro.y, ocu.centro.z);
        ImGui::Text("up     = (%.3f, %.3f, %.3f)", ocu.up.x, ocu.up.y, ocu.up.z);
    }

    // ---- Elección del vértice ----
    if (ImGui::CollapsingHeader("Vertice", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Combo("Cubo", &estado.cubo, nombresCubos, nCubos);
        char etiquetas[8][40];
        const char* punteros[8];
        for (int i = 0; i < 8; i++) {
            glm::vec3 v = verticeCubo(i);
            std::snprintf(etiquetas[i], sizeof(etiquetas[i]), "%d: (%+.1f, %+.1f, %+.1f)", i, v.x, v.y, v.z);
            punteros[i] = etiquetas[i];
        }
        ImGui::Combo("Vertice", &estado.vertice, punteros, 8);
    }

    const glm::mat4& M = modelos[estado.cubo];

    // ---- Matrices (las mismas que recibe el shader) ----
    if (ImGui::CollapsingHeader("Matrices", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::TextUnformatted("M: local -> mundo");
        tablaMatriz("M", M);
        ImGui::TextUnformatted("V: mundo -> vista");
        tablaMatriz("V", V);
        ImGui::TextUnformatted(camara.perspectiva ? "P (perspectiva): vista -> recorte"
                                                  : "P (ortografica): vista -> recorte");
        tablaMatriz("P", P);
    }

    // ---- El vértice etapa por etapa ----
    if (ImGui::CollapsingHeader("Etapas del vertice", ImGuiTreeNodeFlags_DefaultOpen)) {
        EtapasVertice e = calcularEtapas(verticeCubo(estado.vertice), M, V, P, ancho, alto);
        if (ImGui::BeginTable("etapas", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("Etapa");
            ImGui::TableSetupColumn("x");
            ImGui::TableSetupColumn("y");
            ImGui::TableSetupColumn("z");
            ImGui::TableSetupColumn("w");
            ImGui::TableSetupColumn("Operacion");
            ImGui::TableHeadersRow();
            filaEtapa("local",   "p_local",          &e.local.x, 4);
            filaEtapa("mundo",   "M * p_local",      &e.mundo.x, 4);
            filaEtapa("vista",   "V * p_mundo",      &e.vista.x, 4);
            filaEtapa("recorte", "P * p_vista",      &e.recorte.x, 4);
            filaEtapa("NDC",     "p_clip / w_clip",  &e.ndc.x, 3);
            filaEtapa("ventana", "viewport",         &e.ventana.x, 3);
            ImGui::EndTable();
        }
        ImGui::Text("Viewport: %d x %d px (origen abajo-izquierda), z = profundidad [0, 1]", ancho, alto);
        if (e.dentro)
            ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Dentro del volumen de vision: se dibuja");
        else
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Fuera del volumen de vision: lo recorta la GPU");

        // Clipping: el vértice está dentro solo si cumple LAS SEIS desigualdades (en recorte,
        // antes de dividir entre w). Cada una corresponde a un plano del frustum.
        if (estado.verClipping) {
            const glm::vec4& c = e.recorte;
            struct Desigualdad { const char* texto; const char* plano; float izq, der; };
            const Desigualdad d[6] = {
                { "-w <= x", "izquierdo", -c.w, c.x }, { " x <= w", "derecho",  c.x, c.w },
                { "-w <= y", "inferior",  -c.w, c.y }, { " y <= w", "superior", c.y, c.w },
                { "-w <= z", "near",      -c.w, c.z }, { " z <= w", "far",      c.z, c.w },
            };
            if (ImGui::BeginTable("clipping", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit)) {
                ImGui::TableSetupColumn("Desigualdad");
                ImGui::TableSetupColumn("Valores");
                ImGui::TableSetupColumn("Plano");
                ImGui::TableSetupColumn("Estado");
                ImGui::TableHeadersRow();
                for (const Desigualdad& q : d) {
                    bool ok = q.izq <= q.der;
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(q.texto);
                    ImGui::TableSetColumnIndex(1); ImGui::Text("%8.3f <= %8.3f", q.izq, q.der);
                    ImGui::TableSetColumnIndex(2); ImGui::TextUnformatted(q.plano);
                    ImGui::TableSetColumnIndex(3);
                    ImGui::TextColored(ok ? ImVec4(0.4f, 1, 0.4f, 1) : ImVec4(1, 0.4f, 0.4f, 1),
                                       ok ? "dentro" : "FUERA");
                }
                ImGui::EndTable();
            }
            ImGui::Text("w = %.3f %s", c.w, c.w > 0.0f ? "(> 0: delante de la camara)" : "(<= 0: detras de la camara)");
        }
    }

    // ---- Visualización de depuración ----
    if (ImGui::CollapsingHeader("Depuracion", ImGuiTreeNodeFlags_DefaultOpen)) {
        // Congelar = guardar V y P de ESTE cuadro. Luego se cambia de cámara para verla desde afuera.
        bool congelar = ImGui::Button(estado.hayCongelada ? "Volver a congelar camara actual"
                                                          : "Congelar camara actual");
        bool necesitaCongelada = false;
        necesitaCongelada |= ImGui::Checkbox("Frustum de la camara congelada", &estado.verFrustum) && estado.verFrustum;
        necesitaCongelada |= ImGui::Checkbox("Planos near (verde) y far (rojo)", &estado.verPlanos) && estado.verPlanos;
        ImGui::Checkbox("Normales de las caras", &estado.verNormales);
        ImGui::Checkbox("Estado de clipping del vertice", &estado.verClipping);
        if (congelar || (necesitaCongelada && !estado.hayCongelada)) {
            estado.hayCongelada = true;
            estado.Vcongelada = V;
            estado.Pcongelada = P;
            estado.tipoCongelada = camara.tipo;
            estado.perspectivaCongelada = camara.perspectiva;
        }
        if (estado.hayCongelada)
            ImGui::Text("Congelada: %s, %s. Cambia de camara (C) para verla.",
                        nombreCamara(estado.tipoCongelada),
                        estado.perspectivaCongelada ? "perspectiva" : "ortografica");
    }

    // ---- Gizmo del cubo seleccionado ----
    if (ImGui::CollapsingHeader("Gizmo (T / R / E)", ImGuiTreeNodeFlags_DefaultOpen)) {
        int m = (int)modo;
        ImGui::RadioButton("Trasladar [T]", &m, 0); ImGui::SameLine();
        ImGui::RadioButton("Rotar [R]", &m, 1);     ImGui::SameLine();
        ImGui::RadioButton("Escalar [E]", &m, 2);
        modo = (ModoGizmo)m;
        if (estado.seleccionado < 0) {
            ImGui::TextUnformatted("Haz clic en un cubo para seleccionarlo.");
        } else if (!trSel) {
            ImGui::Text("%s: lo controla el recorrido, no se edita.", nombresCubos[estado.seleccionado]);
        } else {
            ImGui::Text("Seleccionado: %s (su giro se pausa)", nombresCubos[estado.seleccionado]);
            ImGui::Text("T: posicion = (%.3f, %.3f, %.3f)", trSel->posicion.x, trSel->posicion.y, trSel->posicion.z);
            ImGui::Text("R: angulos  = (%.1f, %.1f, %.1f) grados  [R = Ry*Rx*Rz]",
                        glm::degrees(trSel->angulos.x), glm::degrees(trSel->angulos.y), glm::degrees(trSel->angulos.z));
            ImGui::Text("S: escala   = (%.3f, %.3f, %.3f)", trSel->escala.x, trSel->escala.y, trSel->escala.z);
            ImGui::TextUnformatted("Arrastra un eje (clic izquierdo). La M de arriba se actualiza.");
        }
    }

    // ---- Picking: último clic izquierdo ----
    if (ImGui::CollapsingHeader("Picking (clic izquierdo)", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (!estado.hayRayo) {
            ImGui::TextUnformatted("Haz clic izquierdo en la escena (fuera del panel).");
        } else {
            const PasosRayo& p = estado.pasos;
            ImGui::Text("ventana  = (%.1f, %.1f) px (origen arriba-izquierda)", p.ventana.x, p.ventana.y);
            ImGui::Text("NDC      = (%.4f, %.4f)", p.ndc.x, p.ndc.y);
            ImGui::Text("vista cerca = (%.3f, %.3f, %.3f)", p.vistaCerca.x, p.vistaCerca.y, p.vistaCerca.z);
            ImGui::Text("vista lejos = (%.3f, %.3f, %.3f)", p.vistaLejos.x, p.vistaLejos.y, p.vistaLejos.z);
            ImGui::Text("rayo origen = (%.3f, %.3f, %.3f)", estado.rayo.origen.x, estado.rayo.origen.y, estado.rayo.origen.z);
            ImGui::Text("rayo dir    = (%.3f, %.3f, %.3f)", estado.rayo.dir.x, estado.rayo.dir.y, estado.rayo.dir.z);
            const Impacto& im = estado.impacto;
            if (im.hay) {
                const char* caras[6] = { "+Z (frente)", "-Z (atras)", "+X (derecha)", "-X (izquierda)",
                                         "+Y (arriba)", "-Y (abajo)" };
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "Objeto: %s", nombresCubos[im.objeto]);
                ImGui::Text("Triangulo: %d (cara %s)", im.triangulo, caras[im.triangulo / 2]);
                ImGui::Text("Punto (mundo) = (%.3f, %.3f, %.3f)", im.punto.x, im.punto.y, im.punto.z);
                ImGui::Text("Distancia t   = %.3f (desde el plano cercano)", im.distancia);
            } else {
                ImGui::TextUnformatted("El rayo no toca ningun cubo.");
            }
        }
    }

    ImGui::End();
    return cambio;
}
