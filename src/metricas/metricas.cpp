#include "metricas.h"

#include <algorithm>
#include <fstream>

ResumenMetricas calcularMetricas(const Simulacion& s, const GrafoNav& g)
{
    ResumenMetricas r;
    float suma = 0.0f;
    for (const Agente& a : s.agentes) {
        r.porEstado[(int)a.estado]++;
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
    r.terminada = s.alarma && r.evacuados + r.sinRuta == (int)s.agentes.size();
    // Tiempo total: hasta el último evacuado si ya terminó; si no, lo que va desde la alarma.
    r.tiempoTotal = r.terminada ? r.tiempoMax : (s.alarma ? (float)(s.tiempo - s.tAlarma) : 0.0f);
    r.contactos = s.contactos;
    for (size_t n = 0; n < s.congestion.size() && n < g.nodos.size(); n++)
        if (s.congestion[n].esperaTotal > 0.0f)
            r.puertas.push_back({ g.nodos[n].nombre, s.congestion[n].colaMax, s.congestion[n].esperaTotal });
    std::sort(r.puertas.begin(), r.puertas.end(),
              [](const FilaPuerta& a, const FilaPuerta& b) { return a.espera > b.espera; });
    return r;
}

bool exportarCSV(const Simulacion& s, const GrafoNav& g, const std::string& base)
{
    ResumenMetricas r = calcularMetricas(s, g);

    std::ofstream res(base + "_resumen.csv");
    if (!res) return false;
    res << "seccion,nombre,valor,valor2\n";
    res << "config,agentes," << s.agentes.size() << ",\n";
    res << "config,semilla," << s.semilla << ",\n";
    res << "config,paso_s," << DT_SIM << ",\n";
    res << "config,pasos_simulados," << s.pasos << ",\n";
    res << "resumen,terminada," << (r.terminada ? 1 : 0) << ",\n";
    res << "resumen,tiempo_total_s," << r.tiempoTotal << ",\n";
    res << "resumen,evacuados," << r.evacuados << ",\n";
    res << "resumen,sin_ruta," << r.sinRuta << ",\n";
    res << "resumen,tiempo_medio_s," << r.tiempoMedio << ",\n";
    res << "resumen,tiempo_max_s," << r.tiempoMax << ",\n";
    res << "resumen,contactos," << r.contactos << ",\n";
    for (const auto& p : r.porSalida) res << "salida," << p.first << "," << p.second << ",\n";
    // Puertas: valor = cola máxima (agentes), valor2 = espera total (agente·s)
    for (const FilaPuerta& p : r.puertas) res << "puerta," << p.nombre << "," << p.colaMax << "," << p.espera << "\n";

    std::ofstream ag(base + "_agentes.csv");
    if (!ag) return false;
    ag << "id,ambiente_inicial,estado,salida,velocidad_m_s,reaccion_s,evacuacion_s,contactos\n";
    for (size_t i = 0; i < s.agentes.size(); i++) {
        const Agente& a = s.agentes[i];
        ag << i << "," << (a.ambienteInicial >= 0 ? g.ambientes[a.ambienteInicial].nombre : "") << ","
           << nombreEstado(a.estado) << "," << (a.salida >= 0 ? g.nodos[a.salida].nombre : "") << ","
           << a.velocidadDeseada << "," << a.tiempoReaccion << "," << a.tiempoEvacuacion << "," << a.contactos << "\n";
    }
    return true;
}
