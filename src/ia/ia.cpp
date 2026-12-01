#include "ia/ia.h"
#include "voz/interprete_prueba.h"
#include "voz/orden.h"
#include "voz/validador.h"

#include <cctype>
#include <chrono>
#include <fstream>
#include <set>
#include <sstream>
#include <httplib.h>  // cliente HTTP (cpp-httplib); solo aquí, porque trae las cabeceras de Windows
#include <nlohmann/json.hpp>
using json = nlohmann::json;

// Instrucciones fijas para el modelo. Ejemplos cortos: un modelo de 3B los imita muy bien.
static const char* INSTRUCCIONES = R"(Eres el interprete de ordenes del avatar de un gemelo digital de un edificio.
Conviertes la orden del usuario en JSON con la lista "ordenes". Reglas:
1. Una orden compuesta se divide en varias, en el orden en que se dijeron.
2. Copia los lugares EXACTAMENTE como los dijo el usuario. Si dijo algo general ("el laboratorio", "la salida", "la escalera"), escribe esa palabra ("laboratorio", "salida", "escalera"): NO elijas tu cual; lo decide el motor.
3. NUNCA inventes coordenadas, rutas, distancias ni tiempos: los calcula el motor.
4. "verifica/revisa si X esta bloqueada" es inspeccionar, NUNCA bloquear_ruta. Usa abrir_puerta, bloquear_ruta, evacuar o activar_luces solo cuando el usuario pida esa accion.
5. En parametros pon solo los de esa intencion. "confianza" entre 0 y 1; baja si la orden es dudosa o no la entiendes.
6. Responde el JSON compacto en UNA sola linea, sin espacios ni saltos de linea.
Intenciones y parametros:
moverse {destino, explicar?} | detenerse {} | seguir {agente: numero, "mas_alejado" o "mas_cercano"; explicar?} |
inspeccionar {objeto} | localizar {objetivo: "avatar" (tu mismo), "agente N" o un ambiente} |
evacuar {escenario: general|incendio|sismo, lugar?} | bloquear_ruta {nodo, bloquear} | abrir_puerta {puerta} |
activar_luces {grupo: principales|emergencia, encender} | consultar_estado {dato: general|atrapados|evacuados|visibilidad|riesgo} |
comparar_rutas {origen?, destino?, alternativa?} | cancelar {} | repetir_ultima_respuesta {}
"explica por que elegiste esa ruta" es explicar=true en la orden de movimiento anterior.
Ejemplos:
"ve a Info3 y busca otra ruta" -> [moverse {destino:"Info3"}, comparar_rutas {alternativa:true}]
"ve al laboratorio y revisa si la salida esta bloqueada" -> [moverse {destino:"laboratorio"}, inspeccionar {objeto:"salida"}]
"simula un incendio cerca de la escalera y dime cuantos no pueden evacuar" -> [evacuar {escenario:"incendio", lugar:"escalera"}, consultar_estado {dato:"atrapados"}]
"abra la puerta de Info2" -> [abrir_puerta {puerta:"puerta de Info2"}]
"apaga las luces principales" -> [activar_luces {grupo:"principales", encender:false}]
"hay un incendio en el pasillo, identifica a los de mayor riesgo y calcula rutas alternativas" -> [evacuar {escenario:"incendio", lugar:"pasillo"}, consultar_estado {dato:"riesgo"}, comparar_rutas {alternativa:true}]
"donde estas" -> [localizar {objetivo:"avatar"}])";

// El formato de salida que se le exige a Ollama, armado desde la MISMA tabla ESQUEMA del
// validador: una alternativa (anyOf) por intención, con sus parámetros y nada más.
static json esquemaOllama()
{
    static const std::map<std::string, std::vector<std::string>> VALORES = {
        { "escenario", { "general", "incendio", "sismo" } },
        { "grupo", { "principales", "emergencia" } },
        { "dato", { "general", "atrapados", "evacuados", "visibilidad", "riesgo" } },
    };
    json alternativas = json::array();
    for (const auto& [intencion, params] : ESQUEMA) {
        json props = json::object(), requeridos = json::array();
        for (const auto& [nombre, p] : params) {
            json tipo = { { "type", p.tipo == 'b' ? "boolean" : "string" } };
            if (VALORES.count(nombre)) tipo["enum"] = VALORES.at(nombre);
            props[nombre] = tipo;
            if (p.obligatorio) requeridos.push_back(nombre);
        }
        json parametros = { { "type", "object" }, { "properties", props }, { "required", requeridos },
                            { "additionalProperties", false } };
        alternativas.push_back({ { "type", "object" },
                                 { "properties", { { "intencion", { { "type", "string" }, { "enum", { intencion } } } },
                                                   { "parametros", parametros },
                                                   { "confianza", { { "type", "number" } } } } },
                                 { "required", { "intencion", "parametros", "confianza" } } });
    }
    return { { "type", "object" },
             { "properties", { { "ordenes", { { "type", "array" }, { "items", { { "anyOf", alternativas } } } } } } },
             { "required", { "ordenes" } } };
}

ResultadoIA IAOllama::interpretar(const std::string& texto, const std::string& contexto)
{
    ResultadoIA r;
    auto t0 = std::chrono::steady_clock::now();
    httplib::Client cliente(url_);
    cliente.set_connection_timeout(1);       // s: si Ollama está apagado, falla enseguida
    cliente.set_read_timeout(timeout_);      // s: si tarda más, se usa el intérprete de prueba
    json pedido = {
        { "model", modelo_ },
        { "stream", false },
        { "keep_alive", "30m" },
        { "format", esquemaOllama() },       // salida estructurada: JSON con este esquema
        { "options", { { "temperature", 0 } } },  // misma orden -> misma respuesta
        { "messages", { { { "role", "system" }, { "content", INSTRUCCIONES } },
                        { { "role", "user" }, { "content", "Estado de la escena:\n" + contexto + "\n\nOrden: " + texto } } } },
    };
    auto res = cliente.Post("/api/chat", pedido.dump(), "application/json");
    r.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (!res) {
        r.error = "Ollama no responde (" + httplib::to_string(res.error()) + ")";
        return r;
    }
    if (res->status != 200) {
        r.error = "Ollama respondio " + std::to_string(res->status) + ": " + res->body.substr(0, 120);
        return r;
    }
    json d = json::parse(res->body, nullptr, false);
    if (d.is_discarded() || !d.contains("message")) {
        r.error = "respuesta de Ollama ilegible";
        return r;
    }
    r.json = d["message"].value("content", "");
    r.ok = true;
    return r;
}

std::string IAOllama::precalentar()
{
    httplib::Client cliente(url_);
    cliente.set_connection_timeout(1);
    cliente.set_read_timeout(60);  // cargar el modelo en la GPU puede tardar
    json pedido = { { "model", modelo_ }, { "keep_alive", "30m" } };  // sin "prompt": solo lo carga
    auto res = cliente.Post("/api/generate", pedido.dump(), "application/json");
    if (!res) return "Ollama no responde en " + url_;
    if (res->status != 200)
        return "Ollama respondio " + std::to_string(res->status) + " (falta 'ollama pull " + modelo_ + "'?)";
    return "";
}

ResultadoIA IAPrueba::interpretar(const std::string& texto, const std::string&)
{
    auto t0 = std::chrono::steady_clock::now();
    ResultadoIA r;
    r.json = interpretarPrueba(texto);
    r.ok = true;
    r.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return r;
}

bool formaValida(const std::string& texto)
{
    json d = json::parse(texto, nullptr, false);
    if (d.is_discarded() || !d.is_object() || !d.contains("ordenes") || !d["ordenes"].is_array() || d["ordenes"].empty())
        return false;
    for (const json& o : d["ordenes"])
        if (!o.is_object() || !o.contains("intencion") || !o["intencion"].is_string()) return false;
    return true;
}

// Minúsculas, sin tildes y solo letras y números: "Aula3_Info3" -> "aula3info3".
static std::string compacta(const std::string& s)
{
    std::string r;
    for (char c : normalizar(s))
        if (std::isalnum((unsigned char)c)) r += c;
    return r;
}

std::string revisarFidelidad(const std::string& jsonIA, const std::string& textoUsuario)
{
    // Palabras generales: dichas solas, no alcanzan para elegir un lugar concreto.
    static const std::set<std::string> GENERALES = { "laboratorio", "salida", "escalera", "aula", "oficina",
                                                     "puerta", "cubiculo", "terraza", "info" };
    static const std::set<std::string> VACIAS = { "a", "al", "la", "el", "de", "del", "en", "y", "que", "si", "por" };
    json d = json::parse(jsonIA, nullptr, false);
    std::string dicho = compacta(textoUsuario);
    std::vector<std::string> palabras;  // palabras dichas que SÍ distinguen un lugar ("info3", "exterior")
    std::istringstream in(normalizar(textoUsuario));
    for (std::string w; in >> w;) {
        std::string c = compacta(w);
        if (c.size() >= 3 && !GENERALES.count(c) && !VACIAS.count(c)) palabras.push_back(c);
    }
    // 1) Lugares
    for (const json& o : d["ordenes"]) {
        if (!o.contains("parametros") || !o["parametros"].is_object()) continue;
        for (const char* clave : { "destino", "objeto", "lugar", "nodo", "puerta", "origen" }) {
            if (!o["parametros"].contains(clave) || !o["parametros"][clave].is_string()) continue;
            std::string valor = o["parametros"][clave].get<std::string>(), v = compacta(valor);
            if (v.empty() || dicho.find(v) != std::string::npos) continue;  // lo dijo tal cual
            bool completa = false;  // completó un nombre a partir de una palabra que sí distingue
            for (const std::string& p : palabras) completa = completa || v.find(p) != std::string::npos;
            if (!completa) return "la IA puso '" + valor + "', que no se dijo";
        }
    }
    // 2) Omisiones: intenciones que el intérprete local sí reconoce y la IA no trae.
    json local = json::parse(interpretarPrueba(textoUsuario), nullptr, false);
    int reconocidas = 0;
    for (const json& o : local["ordenes"]) reconocidas += o["intencion"] != "desconocida";
    if (reconocidas > (int)d["ordenes"].size())
        return "la IA omitio ordenes (" + std::to_string(d["ordenes"].size()) + " de " + std::to_string(reconocidas) + ")";
    return "";
}

std::string contextoEscena(const Simulacion& s, const GrafoNav& g, const Iluminacion& il)
{
    std::string ambientes, salidas, bloqueadas;
    for (const AmbienteNav& a : g.ambientes) ambientes += (ambientes.empty() ? "" : ", ") + a.nombre;
    for (const NodoNav& n : g.nodos) {
        if (n.tipo == TipoNodoNav::Escalera)
            salidas += (salidas.empty() ? "" : ", ") + n.nombre + (n.bloqueado ? " (bloqueada)" : " (libre)");
        else if (n.bloqueado)
            bloqueadas += (bloqueadas.empty() ? "" : ", ") + n.nombre;
    }
    int enPiso = 0, bajando = 0, evacuados = 0, sinRuta = 0;
    for (const Agente& a : s.agentes) {
        if (a.estado == EstadoAgente::Evacuado) evacuados++;
        else if (a.estado == EstadoAgente::Bajando) bajando++;
        else { enPiso++; sinRuta += a.sinRuta; }
    }
    int amb = ambienteCercano(g, s.avatar.pos);
    std::string r;
    r += "Ambientes: " + ambientes + ".\n";
    r += "Salidas (escaleras): " + salidas + ".\n";
    r += "Otras aberturas bloqueadas: " + (bloqueadas.empty() ? std::string("ninguna") : bloqueadas) + ".\n";
    r += "Avatar (tu): en " + (amb >= 0 ? g.ambientes[amb].nombre : std::string("?")) + ", " +
         (s.avatar.orden.empty() ? std::string("sin orden") : s.avatar.orden) + ".\n";
    r += "Agentes: " + std::to_string(enPiso) + " en el piso (0 a " + std::to_string(s.agentes.size() - 1) + "), " +
         std::to_string(bajando) + " bajando, " + std::to_string(evacuados) + " evacuados, " +
         std::to_string(sinRuta) + " sin ruta.\n";
    r += std::string("Luces principales: ") + (il.direccional.encendida ? "encendidas" : "apagadas") +
         "; de emergencia: " + (il.emergencia ? "encendidas" : "apagadas") + ".\n";
    r += std::string("Escenario: ") + (s.alarma ? nombreEscenario(s.escenario) : "ninguno") + ".";
    return r;
}

ConfigIA leerConfigIA(const std::string& rutaConfig)
{
    ConfigIA c;
    std::ifstream f(rutaConfig);
    json d = json::parse(f, nullptr, false);
    if (d.is_discarded() || !d.contains("ia")) return c;
    c.url = d["ia"].value("url", c.url);
    c.modelo = d["ia"].value("modelo", "");
    c.timeoutSeg = d["ia"].value("timeout_s", 5);
    return c;
}
