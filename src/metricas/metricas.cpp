#include "metricas.h"

#include <algorithm>
#include <fstream>

ResumenMetricas calcularMetricas(const Simulacion& s, const GrafoNav& g)
{
    ResumenMetricas r;
    r.escenario = nombreEscenario(s.escenario);
    float suma = 0.0f, sumaExp = 0.0f;
    for (const Agente& a : s.agentes) {
        r.porEstado[(int)a.estado]++;
        sumaExp += a.exposicionHumo;
        r.exposicionMax = std::max(r.exposicionMax, a.exposicionHumo);
        if (a.sinRuta && a.estado != EstadoAgente::Evacuado) r.sinRuta++;
        if (a.estado != EstadoAgente::Evacuado) continue;
        r.evacuados++;
        suma += a.tiempoEvacuacion;
        r.tiempoMax = std::max(r.tiempoMax, a.tiempoEvacuacion);
        // Evacuados por salida (la lista es corta: se busca linealmente).
        const std::string& nombre = g.nodos[a.salida].nombre;
        auto it = std::find_if(r.porSalida.begin(), r.porSalida.end(),
                               [&](const std::pair<std::string, int>& p) { return p.first == nombre; });
        if (it == r.porSalida.end()) r.porSalida.push_back({ nombre, 1 });
        else it->second++;
    }
    if (r.evacuados > 0) r.tiempoMedio = suma / r.evacuados;
    if (!s.agentes.empty()) r.exposicionMedia = sumaExp / s.agentes.size();
    r.terminada = s.alarma && r.evacuados + r.sinRuta == (int)s.agentes.size();
    // Tiempo total: hasta el último evacuado si ya terminó; si no, lo que va desde el inicio.
    r.tiempoTotal = r.terminada ? r.tiempoMax : (s.alarma ? (float)(s.tiempo - s.tAlarma) : 0.0f);
    r.contactos = s.contactos;
    for (size_t n = 0; n < s.congestion.size() && n < g.nodos.size(); n++)
        if (s.congestion[n].esperaTotal > 0.0f)
            r.puertas.push_back({ g.nodos[n].nombre, s.congestion[n].colaMax, s.congestion[n].esperaTotal });
    std::sort(r.puertas.begin(), r.puertas.end(),
              [](const FilaPuerta& a, const FilaPuerta& b) { return a.espera > b.espera; });
    for (int n : s.bloqueosEscenario) r.bloqueos.push_back(g.nodos[n].nombre);

    const Incendio& f = s.incendio;
    if (f.activo) {
        r.foco = f.celdas[f.foco].nombre;
        r.celdas = (int)f.celdas.size();
        for (char e : f.encendido) r.celdasEnLlamas += e ? 1 : 0;
        r.tPrimerBloqueo = f.tPrimerBloqueo;
    }
    r.escombros = (int)s.sismo.escombros.size();
    return r;
}

std::string nombreBaseCSV(const Simulacion& s, const std::string& carpeta)
{
    return carpeta + nombreEscenario(s.escenario) + "_n" + std::to_string(s.agentes.size()) + "_s" +
           std::to_string(s.semilla);
}

bool exportarCSV(const Simulacion& s, const GrafoNav& g, const std::string& base)
{
    ResumenMetricas r = calcularMetricas(s, g);

    std::ofstream res(base + "_resumen.csv");
    if (!res) return false;
    res << "seccion,nombre,valor,valor2\n";
    res << "config,escenario," << r.escenario << ",\n";
    res << "config,agentes," << s.agentes.size() << ",\n";
    res << "config,semilla," << s.semilla << ",\n";
    res << "config,paso_s," << DT_SIM << ",\n";
    res << "config,pasos_simulados," << s.pasos << ",\n";
    if (s.incendio.activo) {
        res << "config,foco," << r.foco << ",\n";
        res << "config,t_propagacion_s," << s.incendio.tPropagacion << ",\n";
        res << "config,umbral_bloqueo," << s.incendio.umbral << ",\n";
    }
    if (s.sismo.activo) {
        res << "config,duracion_sismo_s," << s.sismo.duracion << ",\n";
        res << "config,escombros," << r.escombros << ",\n";
    }
    res << "resumen,terminada," << (r.terminada ? 1 : 0) << ",\n";
    res << "resumen,tiempo_total_s," << r.tiempoTotal << ",\n";
    res << "resumen,evacuados," << r.evacuados << ",\n";
    res << "resumen,atrapados_sin_ruta," << r.sinRuta << ",\n";
    res << "resumen,tiempo_medio_s," << r.tiempoMedio << ",\n";
    res << "resumen,tiempo_max_s," << r.tiempoMax << ",\n";
    res << "resumen,contactos," << r.contactos << ",\n";
    if (s.incendio.activo) {
        res << "resumen,celdas_en_llamas," << r.celdasEnLlamas << "," << r.celdas << "\n";
        res << "resumen,primer_bloqueo_s," << r.tPrimerBloqueo << ",\n";
        res << "resumen,exposicion_humo_media_s," << r.exposicionMedia << ",\n";
        res << "resumen,exposicion_humo_max_s," << r.exposicionMax << ",\n";
    }
    for (const auto& p : r.porSalida) res << "salida," << p.first << "," << p.second << ",\n";
    for (const std::string& b : r.bloqueos) res << "bloqueo," << b << ",1,\n";
    // Puertas: valor = cola máxima (agentes), valor2 = espera total (agente·s)
    for (const FilaPuerta& p : r.puertas) res << "puerta," << p.nombre << "," << p.colaMax << "," << p.espera << "\n";

    std::ofstream ag(base + "_agentes.csv");
    if (!ag) return false;
    ag << "id,ambiente_inicial,estado,salida,velocidad_m_s,reaccion_s,evacuacion_s,contactos,exposicion_humo_s\n";
    for (size_t i = 0; i < s.agentes.size(); i++) {
        const Agente& a = s.agentes[i];
        ag << i << "," << (a.ambienteInicial >= 0 ? g.ambientes[a.ambienteInicial].nombre : "") << ","
           << nombreEstado(a.estado) << "," << (a.salida >= 0 ? g.nodos[a.salida].nombre : "") << ","
           << a.velocidadDeseada << "," << a.tiempoReaccion << "," << a.tiempoEvacuacion << "," << a.contactos
           << "," << a.exposicionHumo << "\n";
    }
    return true;
}
