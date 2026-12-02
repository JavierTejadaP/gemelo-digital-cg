#include "voz/interprete_prueba.h"
#include "voz/orden.h"

#include <sstream>
#include <vector>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

std::string normalizar(const std::string& texto)
{
    // Vocales con tilde, ñ y ü en UTF-8 (2 bytes: 0xC3 y otro) -> letra simple.
    static const char* CON[] = { "á", "é", "í", "ó", "ú", "ü", "ñ", "Á", "É", "Í", "Ó", "Ú", "Ü", "Ñ", "¿", "¡" };
    static const char* SIN[] = { "a", "e", "i", "o", "u", "u", "n", "a", "e", "i", "o", "u", "u", "n", "", "" };
    std::string r;
    for (size_t i = 0; i < texto.size();) {
        bool cambiado = false;
        for (int k = 0; k < 16 && !cambiado; k++) {
            std::string c = CON[k];
            if (texto.compare(i, c.size(), c) == 0) {
                r += SIN[k];
                i += c.size();
                cambiado = true;
            }
        }
        if (cambiado) continue;
        char ch = texto[i++];
        r += (ch >= 'A' && ch <= 'Z') ? (char)(ch - 'A' + 'a') : ch;
    }
    return r;
}

static bool tiene(const std::string& s, std::initializer_list<const char*> palabras)
{
    for (const char* p : palabras)
        if (s.find(p) != std::string::npos) return true;
    return false;
}

// Lo que viene después de la primera palabra clave encontrada, sin artículos ni preposiciones
// del inicio: "dirigete al laboratorio" -> "laboratorio"; "cerca de la escalera" -> "escalera".
static std::string complemento(const std::string& s, std::initializer_list<const char*> claves)
{
    size_t desde = std::string::npos;
    for (const char* c : claves) {
        size_t p = s.find(c);
        if (p != std::string::npos) { desde = p + std::string(c).size(); break; }
    }
    if (desde == std::string::npos) return "";
    static const std::vector<std::string> VACIAS = { "a", "al", "la", "el", "los", "las", "hacia", "hasta", "de",
                                                      "del", "cerca", "en", "que", "si", "un", "una", "por", "con",
                                                      "me", "te", "se", "ir", "ti" };
    std::istringstream in(s.substr(desde));
    std::string palabra, r;
    bool empezo = false;
    while (in >> palabra) {
        bool vacia = false;
        for (const std::string& v : VACIAS) vacia = vacia || palabra == v;
        if (!empezo && vacia) continue;
        empezo = true;
        r += (r.empty() ? "" : " ") + palabra;
    }
    const std::string cortesia = " por favor";
    if (r.size() >= cortesia.size() && r.compare(r.size() - cortesia.size(), cortesia.size(), cortesia) == 0)
        r.resize(r.size() - cortesia.size());
    return r;
}

// Una cláusula -> una orden {intencion, parametros, confianza}. 'previa' = intención anterior.
static json interpretarClausula(const std::string& c, const std::string& previa)
{
    json o = { { "intencion", "desconocida" }, { "parametros", json::object() }, { "confianza", 0.2 } };
    json& p = o["parametros"];
    auto es = [&](const char* intencion) { o["intencion"] = intencion; o["confianza"] = 0.9; };

    const std::initializer_list<const char*> abrir = { " abre ", " abra ", " abrir ", " abran ", " abreme ", " abres " };
    const std::initializer_list<const char*> liberar = { " desbloquea ", " desbloquee ", " desbloquear ",
                                                        " libera ", " libere ", " liberar " };
    const std::initializer_list<const char*> bloquear = { " bloquea ", " bloquear ", " cierra ", " cierre ",
                                                         " cierren ", " cerrar ", " obstruye " };

    // Dar prioridad a las consultas ("revisa si está bloqueada") sobre los cambios de la escena.
    if (tiene(c, { "repite", "repetir", "que dijiste", "dilo otra vez" })) {
        es("repetir_ultima_respuesta");
    } else if (tiene(c, { "cancela", "anula", "olvida la orden", "deja eso" })) {
        es("cancelar");
    } else if (tiene(c, { "detente", "detener", "quedate quieto", "no te muevas", "alto ahi", "frena", "parate" })) {
        es("detenerse");
    } else if (tiene(c, { "visibilidad", "cuanto se ve", "que tanto se ve" })) {
        es("consultar_estado");
        p["dato"] = "visibilidad";
    } else if (tiene(c, { "riesgo", "peligro" })) {
        es("consultar_estado");            // "identifica a las personas en mayor riesgo"
        p["dato"] = "riesgo";
    } else if (tiene(c, { "cuantos", "cuantas", "estado", "como va", "resumen" })) {
        es("consultar_estado");
        p["dato"] = tiene(c, { "no pueden", "atrapad", "sin salida" }) ? "atrapados"
                  : tiene(c, { "evacuad", "salieron", "lograron salir" }) ? "evacuados" : "general";
    } else if (tiene(c, { "alternativ", "otra ruta", "otro camino", "compara", "rutas" })) {
        es("comparar_rutas");
        p["alternativa"] = tiene(c, { "alternativ", "otra ruta", "otro camino" });
    } else if (tiene(c, { "luz", "luces", "ilumina" }) || (tiene(c, { "emergencia" }) && previa == "activar_luces")) {
        es("activar_luces");
        p["grupo"] = tiene(c, { "emergencia" }) ? "emergencia" : "principales";
        // El verbo tiene que estar claro: si no se oye ni "apaga" ni "enciende/activa", no se adivina
        // (con voz, "apara" no debe volverse "encender"): confianza baja y el validador pide repetir.
        bool apagar = tiene(c, { "apaga", "desactiva", "quita" });
        bool encender = tiene(c, { "enciende", "prende", "activa", "pon " });
        p["encender"] = !apagar;
        if (apagar == encender) o["confianza"] = 0.4;
    } else if (tiene(c, { "verifica", "revisa", "inspecciona", "comprueba", "mira si", "esta bloquead" })) {
        es("inspeccionar");
        p["objeto"] = tiene(c, { "salida" }) ? "salida"
                    : complemento(c, { "verifica", "revisa", "inspecciona", "comprueba", "mira si" });
    } else if (tiene(c, abrir)) {
        if (tiene(c, { " no ", " sin " })) return o;
        es("abrir_puerta");
        p["puerta"] = complemento(c, abrir);
    } else if (tiene(c, bloquear) || tiene(c, liberar)) {
        if (tiene(c, { " no ", " sin " })) return o;
        es("bloquear_ruta");
        bool cerrar = !tiene(c, liberar);
        p["bloquear"] = cerrar;
        p["nodo"] = complemento(c, cerrar ? bloquear : liberar);
    } else if (tiene(c, { "evacua", "desaloja", "incen", "insen", "fuego", "sismo", "terremoto", "temblor", "alarma" })) {
        // "incen"/"insen": whisper a veces oye "incendio" como "inseño" o "insendio".
        es("evacuar");
        p["escenario"] = tiene(c, { "incen", "insen", "fuego" }) ? "incendio"
                       : tiene(c, { "sismo", "terremoto", "temblor" }) ? "sismo" : "general";
        std::string lugar = complemento(c, { "cerca de", "junto a", " en " });
        if (!lugar.empty()) p["lugar"] = lugar;
    } else if (tiene(c, { "sigue", "acompana", "escolta", "ve con" })) {
        es("seguir");
        std::string a = complemento(c, { "sigue", "acompana", "escolta", "ve con" });
        p["agente"] = tiene(c, { "mas alejado", "mas lejano", "mas lejos" }) ? "mas_alejado"
                    : tiene(c, { "mas cercano", "mas proximo" }) ? "mas_cercano" : a;
    } else if (tiene(c, { "explica", "por que elegiste" })) {
        // "explica por qué elegiste esa ruta": completa la orden de movimiento anterior.
        o["intencion"] = "explicar_ruta";  // marca interna: se junta con la anterior (no sale en el JSON)
    } else if (tiene(c, { "donde esta", "donde estas", "posicion", "ubica", "localiza", "encuentra" })) {
        es("localizar");
        std::string obj = complemento(c, { "donde esta", "ubica", "localiza", "encuentra" });
        p["objetivo"] = tiene(c, { "donde estas", "tu posicion", "tu ubicacion" }) || obj.empty() ? "avatar" : obj;
    } else if (tiene(c, { "dirigete", "ve al", "ve a", "anda al", "anda a", "camina", "muevete", "vete", "acercate", "llega a", "ir a" })) {
        es("moverse");
        p["destino"] = complemento(c, { "dirigete", "ve al", "ve a", "anda al", "anda a", "camina", "muevete", "vete",
                                        "acercate", "llega a", "ir a" });
    }
    return o;
}

std::string interpretarPrueba(const std::string& texto)
{
    // 1) Normalizar y partir en cláusulas: ", ", ";", "." y " y " / " luego " / " despues ".
    std::string s = " " + normalizar(texto) + " ";
    for (char& ch : s)
        if (ch == '?' || ch == '!') ch = ' ';
    for (const char* sep : { ",", ";", ".", " y luego ", " luego ", " despues ", " y " }) {
        std::string t(sep);
        for (size_t p = s.find(t); p != std::string::npos; p = s.find(t, p + 1)) s.replace(p, t.size(), " | ");
    }
    // 2) Cada cláusula es una orden.
    json ordenes = json::array();
    std::stringstream partes(s);
    std::string clausula, previa;
    while (std::getline(partes, clausula, '|')) {
        size_t primero = clausula.find_first_not_of(' ');
        if (primero == std::string::npos) continue;
        std::string limpia = clausula.substr(primero, clausula.find_last_not_of(' ') - primero + 1);
        if (limpia == "por favor") continue;
        json o = interpretarClausula(" " + limpia + " ", previa);
        if (o["intencion"] == "explicar_ruta") {
            if (!ordenes.empty() && (previa == "seguir" || previa == "moverse")) {
                ordenes.back()["parametros"]["explicar"] = true;
                continue;
            }
            if (previa == "comparar_rutas" || previa == "consultar_estado") continue;  // esa respuesta ya explica
            o = { { "intencion", "comparar_rutas" }, { "parametros", { { "alternativa", false } } }, { "confianza", 0.7 } };
        }
        previa = o["intencion"].get<std::string>();
        ordenes.push_back(o);
    }
    return json{ { "ordenes", ordenes } }.dump();
}
