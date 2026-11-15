# Arma edificio_borrador.json (medidas ESTIMADAS a partir de fotos; reemplazar con medidas reales)
import json
H = 3.0      # alto de piso a techo (estimado)
T = 0.15     # espesor de muro (estimado)
ZOC = 1.20   # alto del zócalo beige (estimado)
PW = 2.8     # ancho del pasillo (estimado)
z_n, z_s = PW/2, -PW/2
L = 52.0     # largo total del pabellón (estimado: vista aérea ≈ 3 veces el ancho de 16.8 m)
D = 7.0      # fondo de aulas/oficinas (estimado)

def puerta(pos, ancho=1.0, alto=2.1, tipo="puerta"):
    return {"pos": pos, "ancho": ancho, "y0": 0.0, "y1": alto, "tipo": tipo}

muros = []
def muro(nombre, a, b, material="pared", aberturas=None, alto=H, padre="Piso3"):
    muros.append({"nombre": nombre, "padre": padre, "desde": a, "hasta": b, "alto": alto,
                  "espesor": T, "material": material, "aberturas": aberturas or []})

# ===== Versión 5: ingreso (fotos 2015 y mampara) + vistas aéreas (largo, 2da escalera al fondo) =====
# Escala de la foto frontal: vano de puerta ≈ 2.1 m ≈ 568 px -> ≈ 270 px/m; mampara ≈ 3.6 m.
V = 1.8      # medio ancho del vestíbulo (mampara 3.6 m)
XV = 6.0     # fondo del vestíbulo (estimado)
NAU = 4; AAU = 10.0                  # 4 aulas de 10 m entre las dos cajas de escalera
XB = XV + NAU * AAU                  # inicio de la caja de escalera B (46)
NOF = 6; AOF = (L - 16) / NOF        # 6 oficinas de 6 m (foto del pasillo: muchas puertas juntas a la derecha)

# --- Pasillo
muro("MuroPasilloNorte", [XV, z_n], [L, z_n],
     aberturas=[puerta(AAU*i + 1.0) for i in range(NAU)] + [puerta(XB - XV + 2.0, ancho=1.2)])
muro("MuroPasilloSur", [XV, z_s], [L, z_s],
     aberturas=[puerta(1.0), {"pos": 2.5, "ancho": 7.0, "y0": 1.8, "y1": 2.7, "tipo": "ventana_alta"}]
               + [puerta(10 + AOF*i + 1.0) for i in range(NOF)])
muro("FondoPasillo", [L, z_s], [L, z_n],
     aberturas=[{"pos": 0.6, "ancho": 1.6, "y0": 0.0, "y1": 2.1, "tipo": "vano"}])   # da a un ambiente (foto)
muro("AmbienteFondo_Este", [L + 4.0, z_s], [L + 4.0, z_n], material="ladrillo")
muro("AmbienteFondo_Norte", [L, z_n], [L + 4.0, z_n], material="ladrillo")
muro("AmbienteFondo_Sur", [L, z_s], [L + 4.0, z_s], material="ladrillo")
# --- Vestíbulo e ingreso
muro("VestibuloNorte", [0, V], [XV, V])
muro("VestibuloSur", [0, -V], [XV, -V], aberturas=[puerta(4.0)])
muro("MamparaIngreso", [0, -V], [0, V], material="vidrio",
     aberturas=[{"pos": 1.1, "ancho": 1.6, "y0": 0.0, "y1": 2.1, "tipo": "vano"}])
# --- Caja de escalera A (adelante): reja doble + ventana enrejada con mayólica amarilla
muro("CajaEscaleraA_Oeste", [0, V], [0, z_n + D], material="ladrillo",
     aberturas=[{"pos": 0.2, "ancho": 1.6, "y0": 0.0, "y1": 2.4, "tipo": "reja"},
                {"pos": 2.2, "ancho": 2.0, "y0": 1.0, "y1": 2.6, "tipo": "reja"}])
muro("CajaEscaleraA_Este", [XV, z_n], [XV, z_n + D])
# --- Caja de escalera B (al fondo; volumen visto en la vista aérea)
muro("CajaEscaleraB_Oeste", [XB, z_n], [XB, z_n + D])
muro("CierreEsteEscaleraB", [L, z_n], [L, z_n + D], material="ladrillo")
# --- Sala de docentes (derecha del vestíbulo) con ventana hacia la terraza
muro("SalaDocentes_Oeste", [0, -V], [0, z_s - D], material="ladrillo",
     aberturas=[{"pos": 1.0, "ancho": 3.0, "y0": 1.0, "y1": 2.6, "tipo": "ventana"}])
muro("DivSala_Lab", [XV, z_s], [XV, z_s - D])
# --- Divisiones y fachadas
for i in range(1, NAU):
    muro(f"DivAula{i}_{i+1}", [XV + AAU*i, z_n], [XV + AAU*i, z_n + D])
for i in range(NOF):
    muro(f"DivSur{i}", [16 + AOF*i, z_s], [16 + AOF*i, z_s - D])
muro("FachadaNorte", [0, z_n + D], [L, z_n + D], material="ladrillo",
     aberturas=[{"pos": XV + AAU*i + 2.5, "ancho": 5.0, "y0": 1.0, "y1": 2.6, "tipo": "ventana"} for i in range(NAU)])
muro("FachadaSur", [0, z_s - D], [L, z_s - D], material="ladrillo",
     aberturas=[{"pos": 7.0, "ancho": 8.0, "y0": 1.0, "y1": 2.6, "tipo": "ventana"}]
               + [{"pos": 16 + AOF*i + 2.5, "ancho": 4.0, "y0": 1.0, "y1": 2.6, "tipo": "ventana"} for i in range(NOF)])
muro("CierreEsteOf", [L, z_s], [L, z_s - D], material="ladrillo")

ambientes = [
    {"nombre": "TerrazaIngreso", "rect": [-5.0, -V - 1.8, 0, V + 3.0]},
    {"nombre": "Vestibulo", "rect": [0, -V, XV, V]},
    {"nombre": "Pasillo", "rect": [XV, z_s, L, z_n]},
    {"nombre": "CajaEscaleraA", "rect": [0, V, XV, z_n + D]},
    {"nombre": "SalaDocentes", "rect": [0, z_s - D, XV, -V]},
    *[{"nombre": f"Aula{i+1}", "rect": [XV + AAU*i, z_n, XV + AAU*(i+1), z_n + D]} for i in range(NAU)],
    {"nombre": "CajaEscaleraB", "rect": [XB, z_n, L, z_n + D]},
    {"nombre": "Laboratorio", "rect": [XV, z_s - D, 16, z_s]},
    {"nombre": "AmbienteFondo_CONFIRMAR", "rect": [L, z_s, L + 4.0, z_n]},
    *[{"nombre": f"Oficina{i+1}", "rect": [16 + AOF*i, z_s - D, 16 + AOF*(i+1), z_s]} for i in range(NOF)],
]

zt_s, zt_n = -V - 1.8, V + 3.0      # bordes de la terraza
barandas = [  # parapeto 1.0 m + pasamanos negro (fotos de la terraza)
    {"nombre": "BarandaTerrazaOeste", "desde": [-5.0, zt_s], "hasta": [-5.0, zt_n]},
    {"nombre": "BarandaTerrazaNorte", "desde": [-5.0, zt_n], "hasta": [0, zt_n]},
    {"nombre": "BarandaTerrazaSur",   "desde": [-5.0, zt_s], "hasta": [-1.8, zt_s]},
    {"nombre": "BarandaEscaleraExterior", "desde": [-1.9, zt_s], "hasta": [-1.9, zt_s - 5.2]},
]

escaleras = [  # 3 rutas de salida
    {"nombre": "EscaleraA_ConReja", "inicio": [0.3, V + 1.2], "direccion": [1, 0], "ancho": 2.0,
     "peldanos": 18, "contrahuella": 0.167, "huella": 0.28, "salida": True, "nota": "baja al piso 2 y sigue al 1"},
    {"nombre": "EscaleraExterior_Fachada", "inicio": [-1.0, zt_s], "direccion": [0, -1], "ancho": 1.6,
     "peldanos": 18, "contrahuella": 0.167, "huella": 0.28, "salida": True,
     "nota": "baja pegada a la fachada desde la terraza (foto 360)"},
    {"nombre": "EscaleraB_Fondo", "inicio": [L - 0.3, z_n + 1.6], "direccion": [-1, 0], "ancho": 2.4,
     "peldanos": 18, "contrahuella": 0.167, "huella": 0.28, "salida": True,
     "nota": "volumen al fondo visto en la vista aérea: CONFIRMAR que es escalera"},
]

columnas = [{"nombre": f"Pilastra_{lado}_{i}", "centro": [XV + 4.5*i, z + (-0.15 if lado == 'N' else 0.15)],
             "lado": 0.3, "alto": H} for i in range(1, 10) for lado, z in (("N", z_n), ("S", z_s))]

obstaculos = [  # tamaño [x, y, z] en metros
    {"nombre": "MaceteroTerraza1", "centro": [-0.6, -1.0], "tam": [0.5, 0.75, 0.5], "material": "barro"},
    {"nombre": "MaceteroTerraza2", "centro": [-0.6, -1.6], "tam": [0.5, 0.75, 0.5], "material": "barro"},
    {"nombre": "MacetaReja", "centro": [-0.4, V + 2.6], "tam": [0.4, 0.4, 0.4], "material": "barro"},
    {"nombre": "ExtintorVestibulo", "centro": [0.5, V - 0.15], "tam": [0.2, 0.6, 0.2], "material": "rojo"},
    {"nombre": "TachoVestibulo", "centro": [0.3, V - 0.5], "tam": [0.45, 0.8, 0.45], "material": "verde"},
    {"nombre": "BancaVestibulo", "centro": [2.4, V - 0.3], "tam": [1.6, 0.45, 0.45], "material": "madera"},
    {"nombre": "Banca1", "centro": [33.5, z_s + 0.3], "tam": [1.5, 0.45, 0.4], "material": "madera"},
    {"nombre": "Vitrina", "centro": [31.5, z_s + 0.1], "tam": [1.0, 1.2, 0.2], "material": "madera"},
    {"nombre": "TachoFondo", "centro": [44.0, z_n - 0.3], "tam": [0.4, 0.7, 0.4], "material": "verde"},
    {"nombre": "Tacho1", "centro": [9.5, z_n - 0.3], "tam": [0.4, 0.7, 0.4], "material": "verde"},
    {"nombre": "Tacho2", "centro": [17.0, z_s + 0.3], "tam": [0.4, 0.7, 0.4], "material": "verde"},
    {"nombre": "MesaLab1", "centro": [11.0, z_s - 3.5], "tam": [6.0, 0.75, 1.2], "material": "madera"},
]

datos = {
    "_aviso": "BORRADOR. Todas las medidas son ESTIMADAS desde fotos (Escuela de Informática UNT, piso 3; ingreso según fotos 360 de 2015 y foto de la mampara; largo y 2da escalera según vistas aéreas; lados del pasillo según foto del pasillo). "
              "Reemplazar cada valor con medidas propias de campo antes de usarlo como escenario final.",
    "unidades": "metros; X a lo largo del pasillo, Z transversal, Y hacia arriba; origen = inicio oeste del eje del pasillo",
    "piso": {"nombre": "Piso3", "nivel": 3, "elevacion": 2*H, "nota": "Informática está en el 3er piso; elevación = 2 pisos x alto estimado. Pisos 1 y 2 no modelados."},
    "alto_piso": H, "espesor_muro": T, "alto_zocalo": ZOC,
    "ambientes": ambientes, "muros": muros, "barandas": barandas,
    "escaleras": escaleras, "columnas": columnas, "obstaculos": obstaculos,
}

# --- Reflejo en Z: con mano derecha e Y arriba, mirando hacia +X la IZQUIERDA es -Z.
# En la foto 360 la escalera con reja está a la izquierda y la rampa a la derecha.
def espejo(d):
    for a in d["ambientes"]:
        x0, z0, x1, z1 = a["rect"]; a["rect"] = [x0, -z1, x1, -z0]
    for m in d["muros"] + d["barandas"]:
        m["desde"][1] *= -1; m["hasta"][1] *= -1
    for e in d["escaleras"]:
        e["inicio"][1] *= -1; e["direccion"][1] *= -1
    for c in d["columnas"] + d["obstaculos"]:
        c["centro"][1] *= -1
    for a in d["ambientes"] + d["muros"] + d["barandas"] + d["escaleras"] + d["columnas"] + d["obstaculos"]:
        a["nombre"] = a["nombre"].replace("Norte", "#S").replace("Sur", "Norte").replace("#S", "Sur")
espejo(datos)
json.dump(datos, open("edificio_borrador.json", "w", encoding="utf-8"), ensure_ascii=False, indent=2)
print(len(muros), "muros,", len(ambientes), "ambientes")
