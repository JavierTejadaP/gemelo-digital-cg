#include "interfaz/panel_ordenes.h"

#include <algorithm>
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

// Sincronización labial: con/sin sincronía, frase de prueba con todos los visemas, el visema que
// suena y el desfase entre el reloj y el cursor del audio. Un visema fijo en el avatar de prueba.
static void seccionVisemas(EstadoVoz& v)
{
    if (!ImGui::TreeNode("Visemas (sincronizacion labial)")) return;
    ImGui::Checkbox("Sincronizar labios con el audio", &v.sincronizarLabios);
    ImGui::SameLine();
    ImGui::TextDisabled(v.sincronizarLabios ? "(visemas + energia)" : "(abre/cierra a 4 Hz fijos)");
    if (ImGui::Button("Decir frase de prueba"))
        decir(v, "Hola, buen día. Por favor, ve a la puerta fija y luego sube rápido, mucho ojo.");
    if (sonando(v.altavoz)) {
        float tc = segundosReproducidos(v.altavoz);
        float tr = std::chrono::duration<float>(std::chrono::steady_clock::now() - v.inicioAudio).count();
        FormaBoca f = bocaEn(v.pista, tc, v.sincronizarLabios);
        ImGui::Text("t audio %.2f s | visema %s | mandibula %.0f%% | ancho %.2f", tc,
                    nombreVisema(visemaEn(v.pista, tc)), 100 * f.apertura, f.ancho);
        ImGui::Text("desfase reloj - cursor: %.0f ms", 1000 * (tr - tc));
    }
    ImGui::TextDisabled("%d marcas en %.2f s de audio (voz de %.2f a %.2f s)", (int)v.pista.marcas.size(),
                        v.pista.duracion, v.pista.inicio, v.pista.fin);
    const char* nombres[(int)Visema::Cantidad + 1];
    nombres[0] = "(ninguno: el que suena)";
    for (int k = 0; k < (int)Visema::Cantidad; k++) nombres[k + 1] = nombreVisema((Visema)k);
    int sel = v.visemaFijo + 1;
    if (ImGui::Combo("Visema fijo (avatar de prueba)", &sel, nombres, (int)Visema::Cantidad + 1)) v.visemaFijo = sel - 1;
    ImGui::TreePop();
}

// Sección de voz: hablar/cancelar, nivel del micrófono, transcripción y confianza, lectura en voz alta.
static void seccionVoz(EstadoVoz& v, const EstadoOrdenes& e)
{
    ImGui::TextDisabled("STT: %s", v.estadoStt.c_str());
    ImGui::TextDisabled("TTS: %s", v.estadoTts.c_str());
    EstadoMicro em = v.mic.estado;
    bool escuchando = em == EstadoMicro::Calibrando || em == EstadoMicro::EsperandoVoz || em == EstadoMicro::Hablando;
    if (ImGui::Button(escuchando || v.transcribiendo ? "Cancelar turno [V]" : "Pulsar para hablar [V]")) pulsarParaHablar(v);
    ImGui::SameLine();
    // Barra de nivel: RMS del micrófono (x 10 para que se vea); la marca es el umbral de voz.
    ImGui::ProgressBar(std::min(1.0f, 10.0f * v.mic.nivel.load()), ImVec2(120.0f, 0.0f), "");
    ImGui::SameLine();
    ImGui::Text("%s", v.transcribiendo ? "Transcribiendo..." : nombreEstadoMicro(em));
    if (escuchando) ImGui::TextDisabled("umbral de voz (RMS) = %.3f", v.mic.umbral);
    if (!v.mensaje.empty()) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "%s", v.mensaje.c_str());
    if (v.ultimo.ok) ImGui::Text("Transcripcion: \"%s\"  confianza %.2f  (%.0f ms)", v.ultimo.texto.c_str(), v.ultimo.confianza, v.ultimo.ms);
    ImGui::Checkbox("Leer respuestas en voz alta", &v.leerRespuestas);
    ImGui::SameLine();
    if (ImGui::Button("Repetir ultima respuesta")) {
        if (e.aclaracion.activa()) decir(v, e.respuesta);
        else repetirUltima(v, e);
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancelar audio")) callar(v);
    if (ImGui::Button("Borrar datos de voz")) borrarDatosVoz(v);
    ImGui::SameLine();
    ImGui::TextDisabled("(el audio del microfono solo vive en memoria)");
    seccionVisemas(v);
}

void dibujarPanelOrdenes(EstadoOrdenes& e, EstadoVoz& v, const Simulacion& s, const GrafoNav& g, const Iluminacion& il,
                         ColaComandos& cola, float t)
{
    static char caja[256] = "";
    // Solo el contenido: la ventana (pestaña "Ordenes" del panel único) la abre main.cpp.
    seccionVoz(v, e);
    ImGui::Separator();
    // Intérprete: IA (Ollama) o el de prueba; el checkbox permite comparar en vivo.
    ImGui::TextDisabled("IA: %s", e.estadoIA.c_str());
    if (e.ia) ImGui::Checkbox("Interpretar con IA (si falla o tarda, se usa el de prueba)", &e.usarIA);
    if (e.ia && e.usarIA) ImGui::Checkbox("IA solo si el interprete local no entiende (mas rapido)", &e.iaSoloSiHaceFalta);
    if (e.aclaracion.activa()) {
        ImGui::TextWrapped("%s", e.respuesta.c_str());
        if (!e.aclaracion.destino) {
            ImGui::TextWrapped("Propuesta: %s", e.aclaracion.propuesta.c_str());
            if (ImGui::Button("Confirmar orden")) responderAclaracionVoz(e, "si", s, g, il, cola, t);
            ImGui::SameLine();
        }
        if (ImGui::Button("Descartar orden")) cancelarAclaracionVoz(e);
    }
    ImGui::TextDisabled(e.aclaracion.activa() ? "Escribe la aclaracion:" : "O escribe la orden:");
    ImGui::SetNextItemWidth(-70.0f);  // la caja ocupa el ancho, menos el botón
    bool enviar = ImGui::InputText("##orden", caja, sizeof(caja), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    enviar = ImGui::Button("Enviar") || enviar;
    if (enviar && caja[0] != '\0') {
        if (e.aclaracion.activa()) responderAclaracionVoz(e, caja, s, g, il, cola, t);
        else enviarOrden(e, caja, s, g, il, cola, t);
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
        return;
    }
    const auto& reconocido = e.origen.textoOriginal.empty() ? e.texto : e.origen.textoOriginal;
    ImGui::TextWrapped("Texto reconocido: %s", reconocido.c_str());
    if (e.aclaracion.activa()) return;
    if (!e.origen.textoOriginal.empty()) ImGui::TextWrapped("Orden aclarada: %s", e.texto.c_str());
    if (e.interpretando) {
        ImGui::Text("La IA esta interpretando...");
        return;
    }
    ImGui::Text("Interprete: %s (%.0f ms)", e.interprete.c_str(), e.msIA);
    if (!e.motivoRespaldo.empty()) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "Respaldo: %s", e.motivoRespaldo.c_str());
    if (ImGui::TreeNode("JSON usado")) {
        ImGui::TextWrapped("%s", e.json.c_str());
        ImGui::TreePop();
    }
    if (!e.jsonCrudo.empty() && ImGui::TreeNode("JSON crudo de la IA")) {
        ImGui::TextWrapped("%s", e.jsonCrudo.c_str());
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
        if (e.origen.voz)
            ImGui::Text("Latencia fin de habla -> accion: %.0f ms (whisper %.0f ms, interpretar + validar %.1f ms)",
                        e.msAccion, e.origen.msStt, e.msValidar);
        else
            ImGui::Text("Latencia Enter -> accion: %.1f ms (interpretar + validar: %.1f ms)", e.msAccion, e.msValidar);
        ImGui::Separator();
        ImGui::TextWrapped("Respuesta: %s", e.respuesta.c_str());
    }
    ImGui::TextDisabled("Registro: pruebas/ordenes.csv");
}
