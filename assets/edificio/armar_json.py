# Arma edificio_borrador.json a partir del PLANO OFICIAL DE EVACUACIÓN del 3er piso
# (UNT - Dirección de Calidad Universitaria, plano SE-FM-1.2.11-c, esc. 1/100, agosto 2018),
# digitalizado en píxeles de la foto del plano y convertido a metros con UNA escala.
#
# CALIBRACIÓN: S_PX_M = píxeles por metro en la foto del plano. Valor provisional estimado con el
# mobiliario dibujado (paso entre filas de carpetas ≈ 0.95–1.0 m ≈ 21 px). Cuando midas con wincha
# el ancho del pasillo (en el plano mide 80 px), usa S_PX_M = 80 / ancho_medido y vuelve a ejecutar.
import json

import numpy as np

from pabellon2_tramo import LARGO, puntos_bajada

S_PX_M = 80 / 3.75   # px/m: el pasillo mide 80 px en el plano y 3.75 m con wincha (2026-11-18)
X_MAMPARA = 1845     # x (px) del FRENTE del saliente del ingreso en la foto del plano (origen x = 0)
Y_EJE = 908          # y (px) del eje del pasillo
H = 3.60             # alto de piso a techo. Fotos de las puertas (hoja de 2.13 m con wincha y zócalo de
                     # 1.20 m como escala): el marco con su vidrio superior llega a ~3.40-3.50 m y la viga
                     # del pasillo va encima. Antes se estimó 3.0 y las puertas salían achatadas.
T = 0.18             # espesor de muro (wincha, Info2)
ZOC = 1.20           # alto del zócalo (fotos)

# Sistema del modelo (convención del curso, mano derecha, Y arriba):
#   X = hacia adentro del pasillo desde la mampara;  Z: mirando a +X, izquierda = -Z, derecha = +Z.
#   En la foto del plano la mampara está a la derecha y el pasillo va hacia la izquierda (-x_px);
#   mirando hacia -x_px la izquierda es +y_px (abajo en la foto), por eso Z = -(y - Y_EJE)/S.
def X(xp): return round((X_MAMPARA - xp) / S_PX_M, 3)
def Z(yp): return round(-(yp - Y_EJE) / S_PX_M, 3)

muros = []

def _ab(pos, ancho, tipo, y0, y1):
    return {"pos": round(pos, 3), "ancho": round(ancho, 3), "y0": y0, "y1": y1, "tipo": tipo}

def muro_h(nombre, yp, xa, xb, aberturas=(), material="pared"):
    """Muro paralelo al pasillo (y_px fijo) entre x_px xa..xb. Aberturas en px: (x1, x2, tipo[, y0, y1])."""
    a, b = X(max(xa, xb)), X(min(xa, xb))          # en X crece al revés que x_px
    ab = []
    for o in aberturas:
        x1, x2, tipo = o[0], o[1], o[2]
        y0, y1 = (o[3], o[4]) if len(o) > 3 else ((0.0, 2.13) if tipo in ("puerta", "vano") else (1.30, 2.76))
        ab.append(_ab(X(max(x1, x2)) - a, abs(x2 - x1) / S_PX_M, tipo, y0, y1))
    muros.append({"nombre": nombre, "padre": "Piso3", "desde": [a, Z(yp)], "hasta": [b, Z(yp)],
                  "alto": H, "espesor": T, "material": material, "aberturas": ab})

def muro_v(nombre, xp, ya, yb, aberturas=(), material="pared"):
    """Muro perpendicular al pasillo (x_px fijo) entre y_px ya..yb. Aberturas en px: (y1, y2, tipo[, y0, y1])."""
    a, b = Z(max(ya, yb)), Z(min(ya, yb))          # en Z crece al revés que y_px
    ab = []
    for o in aberturas:
        p1, p2, tipo = o[0], o[1], o[2]
        y0, y1 = (o[3], o[4]) if len(o) > 3 else ((0.0, 2.13) if tipo in ("puerta", "vano") else (1.30, 2.76))
        ab.append(_ab(Z(max(p1, p2)) - a, abs(p2 - p1) / S_PX_M, tipo, y0, y1))
    muros.append({"nombre": nombre, "padre": "Piso3", "desde": [X(xp), a], "hasta": [X(xp), b],
                  "alto": H, "espesor": T, "material": material, "aberturas": ab})

def rect(nombre, x1, y1, x2, y2):
    xs, zs = sorted([X(x1), X(x2)]), sorted([Z(y1), Z(y2)])
    return {"nombre": nombre, "rect": [xs[0], zs[0], xs[1], zs[1]]}

# ----------------------------------------------------------------------------------------------
# Coordenadas leídas del plano (px). Fila derecha (y 703–868) / pasillo (868–948) / fila izq (948–1113)
YD, YPD, YPI, YI = 703, 868, 948, 1113
XFIN, XV = 792, 1770           # extremo del fondo (EFIN) y línea donde empieza el vestíbulo

# --- Medidas con wincha (2026-11-18) de Info2 (= Aula2 del plano) e Info3 (= Aula3), en metros.
# Pared del pasillo vista desde dentro del aula, desde la pared de la pizarra hacia el fondo:
#   pizarra | ESQ | marco de puerta | PUERTA_PILAR | pilar | PILAR_FONDO | pared del fondo
L_INFO2, L_INFO3 = 8.382, 7.85     # largo interior (pared de la pizarra -> pared del fondo)
MARCO, PUERTA_PILAR, PILAR_FONDO, PILAR = 1.685, 2.10, 3.64, 0.27
ESQ = L_INFO2 - MARCO - PUERTA_PILAR - PILAR - PILAR_FONDO   # tramo pizarra -> marco (≈ 0.69 m)
def px(m): return m * S_PX_M          # metros -> px del plano
# Las aulas se miden desde el muro de Dirección (x = 1545 px) hacia el fondo (x_px decrece).
X_DIV_DIR = 1545
X_DIV_32 = X_DIV_DIR - px(L_INFO2 + T)     # muro entre Info2 e Info3
X_DIV_35 = X_DIV_32 - px(L_INFO3 + T)      # muro entre Info3 y Aula5 (Aula5: falta medir)
def puerta_aula(x_div):                    # (x1, x2) de la puerta, pegada a la pared de la pizarra
    x1 = x_div - px(T / 2 + ESQ)
    return (x1, x1 - px(MARCO), "puerta")
def pilar_aula(x_div):                     # centro del pilar intermedio del aula
    return x_div - px(T / 2 + ESQ + MARCO + PUERTA_PILAR + PILAR / 2)

# --- Muros del pasillo
muro_h("MuroPasilloDer", YPD, XFIN, XV, [
    (982, 1015, "puerta"), puerta_aula(X_DIV_35), puerta_aula(X_DIV_32),
    puerta_aula(X_DIV_DIR), (1668, 1695, "puerta")])
muro_h("MuroPasilloIzq", YPI, XFIN, XV, [
    (922, 938, "puerta"), (997, 1013, "puerta"), (1025, 1042, "puerta"), (1100, 1117, "puerta"),
    (1153, 1170, "vano"), (1175, 1192, "puerta"), (1250, 1267, "puerta"), (1523, 1540, "puerta"),
    (1598, 1615, "puerta"), (1622, 1638, "puerta")])
# Franja de ventanas altas sobre los muros del pasillo, también encima de las puertas
# (fotos 27/11: IMG_..._150251, 151020-151034, 151307). Alturas estimadas tomando el zócalo (1.20 m) como escala.
FRANJA_VIDRIO = [2.75, 3.40]   # ventanas altas del pasillo: arriba del muro, a la altura del vidrio
                                # superior de las puertas (videos IMG_1933, fotos de las puertas)
for m in muros:
    if m["nombre"] in ("MuroPasilloDer", "MuroPasilloIzq"):
        m["franja_vidrio"] = FRANJA_VIDRIO
# El EFIN es una caseta de tablas de madera oscura de ~2.6 m de alto, que no llega al techo, con
# botiquín y aforo pegados (IMG_1887 y video IMG_1933, 60-74 s). NO cierra todo el ancho del pasillo:
# a su izquierda (lado -Z) queda un paso de ~0.9 m; su puerta está del lado +Z.
Z_EFIN = round(Z(YPI) + T / 2 + 0.90, 3)                 # costado -Z de la caseta
muros.append({"nombre": "MuroEFIN", "desde": [X(867), Z(YPD)], "hasta": [X(867), Z_EFIN], "alto": 2.6,
              "espesor": 0.06, "material": "madera_oscura",
              # la hoja abre hacia el PASILLO (fotos 150251-150302) y lleva el cartel de aforo
              "aberturas": [{**_ab(0.45, 0.85, "puerta", 0.0, 2.13), "abre": -1.0, "abierta": 80.0, "aforo": True}]})
muros.append({"nombre": "MuroEFIN_Lado", "desde": [X(867), Z_EFIN], "hasta": [X(XFIN), Z_EFIN], "alto": 2.6,
              "espesor": 0.06, "material": "madera_oscura", "aberturas": []})
# --- Puertas del pasillo: cómo es cada una en las fotos (no se pega la foto: se arma la hoja con
# madera texturizada y, si la tiene, una ventanita de VIDRIO transparente). Lab C es de DOS hojas
# (~1.3 m) en su foto, no simple como en el plano: se ensancha hacia -X (pilastra en x = 10.55).
VENT_AULA = [0.20, 0.32, 1.45]      # ventanita: ancho, alto, altura del centro (m), en cada hoja
# placa = nombre del ambiente encima de la puerta: "nombre_*" recortadas de fotos (info2, info5, labc,
# salaprof, direccion, comite) o generadas con el mismo estilo (texturas_de_fotos.py, PLACAS_GENERADAS).
PUERTAS_PASILLO = {   # (muro, x de inicio en el plano) -> (ventanita, cartel de aforo, placa)
    ("MuroPasilloDer", 7.03): (True, False, "nombre_direccion"),    # Hall 321 / Dirección de Escuela
    ("MuroPasilloDer", 14.84): (True, False, "nombre_info2"),       # Info2 (foto IMG_..._151307)
    ("MuroPasilloDer", 23.40): (True, False, "nombre_info3"),       # Info3 (placa generada)
    ("MuroPasilloDer", 31.43): (True, False, "nombre_info5"),       # Info5 (foto IMG_..._190117)
    ("MuroPasilloDer", 38.91): (True, False, "nombre_labcomputo"),  # Laboratorio de Cómputo (generada)
    ("MuroPasilloIzq", 42.52): (False, False, "nombre_cubiculos"),  # Cubículos 308
    ("MuroPasilloIzq", 39.00): (True, True, "nombre_cubiculos"),    # Cubículos 309
    ("MuroPasilloIzq", 37.64): (False, True, "nombre_comite"),      # Comité de Calidad (foto IMG_1879)
    ("MuroPasilloIzq", 34.12): (False, False, "nombre_cubiculos"),
    ("MuroPasilloIzq", 30.61): (True, True, "nombre_oflab"),        # Of. Laboratorio de Cómputo
    ("MuroPasilloIzq", 27.09): (False, True, "nombre_laba"),        # Laboratorio A
    ("MuroPasilloIzq", 14.30): (False, False, "nombre_salaprof"),   # Sala de Profesores (foto)
    ("MuroPasilloIzq", 10.78): (False, True, "nombre_dpto"),        # Of. 317: Departamento Académico (foto IMG_2384)
    ("MuroPasilloIzq", 9.70): (False, False, "nombre_labc"),        # Lab C (dos hojas, sin ventanita: fotos)
}
TAM_PLACA = {"nombre_labc": [0.36, 0.24], "nombre_dpto": [0.40, 0.21], "nombre_salaprof": [0.50, 0.30], "nombre_comite": [0.30, 0.09],
             "nombre_info2": [0.28, 0.14], "nombre_info5": [0.28, 0.14], "nombre_direccion": [0.40, 0.17]}
for m in muros:
    for ab in m["aberturas"]:
        x = round(m["desde"][0] + ab["pos"], 2)
        clave = next((k for k in PUERTAS_PASILLO if k[0] == m["nombre"] and abs(k[1] - x) < 0.05), None)
        if clave and ab["tipo"] == "puerta":
            ventanita, aforo, placa = PUERTAS_PASILLO[clave]
            if ventanita:
                ab["ventanita"] = VENT_AULA
            if aforo:
                ab["aforo"] = True
            if placa:
                ab["placa"] = placa
                ab["tam_placa"] = TAM_PLACA.get(placa, [0.40, 0.16])
            ab["alto_hoja"] = 2.13               # la hoja; encima, el vidrio superior de 2 paños
            ab["y1"] = FRANJA_VIDRIO[1]          # el vano (marco completo) sube hasta 3.40 m
            if clave == ("MuroPasilloDer", 7.03):     # Dirección de Escuela (foto 152239): UNA hoja,
                ab.update({"hojas": 1, "bisagra": "fin", "abierta": 88.0})   # bisagra a la izq., abre a la pared
            if clave == ("MuroPasilloIzq", 9.70):     # Lab C: dos hojas de 0.65 m
                ab["pos"], ab["ancho"] = round(9.10 - m["desde"][0], 3), 1.30
            # Ninguna puerta puede tener la columna del pasillo dentro del vano (Javier, 01/12: en el Lab A
            # había una columna en medio de la puerta). Se corren a un lado de la columna.
            if clave == ("MuroPasilloIzq", 27.09):    # Lab A: a la izquierda de la columna de x = 27.32
                ab["pos"] = round(26.37 - m["desde"][0], 3)
            if clave == ("MuroPasilloIzq", 30.61):    # Of. Laboratorio: a la izquierda de la de x = 30.65
                ab["pos"] = round(29.70 - m["desde"][0], 3)
            if clave == ("MuroPasilloDer", 7.03):     # Dirección: empieza después de la columna de x = 7.03
                ab["pos"], ab["ancho"] = round(ab["pos"] + 0.15, 3), round(ab["ancho"] - 0.15, 3)

# --- Ingreso (video IMG_1890, 28/11): el pasillo termina DIRECTO en la mampara, en x = XV. La franja
# de 3.5 m del plano entre XV y X_MAMPARA no es un vestíbulo: es el saliente con la terraza y la caja
# de la Escalera 01 (ver "Saliente del ingreso" más abajo).
muro_v("MamparaIngreso", XV, YPD, YPI, [(887, 926, "vano")], material="vidrio")
# Puerta de la mampara (video IMG_1890, 0-12 s): dos hojas de vidrio con marco de aluminio, abiertas
# hacia la terraza
muros[-1]["aberturas"][0].update({"hojas_vidrio": True, "abre": -1.0, "abierta": 65.0})
muro_v("FachadaLabC_Ingreso", XV, YPI, YI, material="ladrillo")     # fin de Lab C (detrás de la escalera)
# --- Divisiones fila derecha (aulas y dirección)
for nombre, xp in (("DivLabComputo_Aula5", 1020), ("DivAula5_Aula3", X_DIV_35),
                   ("DivAula3_Aula2", X_DIV_32), ("DivAula2_Direccion", 1545)):
    muro_v(nombre, xp, YD, YPD)
# Zona de Dirección (plano ampliado + video IMG_1892): del pasillo se entra al Hall 321 y de ahí a
# un PASAJE 322 angosto (~0.95 m) que corre a lo largo del Cubículo y de la Dirección (puertas a un
# lado). Debajo del pasaje: Depósito 319, Baño 320 (docentes) y el Hall 321.
# Bordes del pasaje en el plano (px). En el plano mide 20 px (0.76 m libres), pero en el lugar mide
# ~1.20 m (Javier, 01/12): a ese tamaño el grosor de las líneas del plano se come el espacio. Se
# abre 4.7 px hacia cada lado (1.38 m entre ejes = 1.20 m libres con muros de 18 cm).
Y_PASAJE0, Y_PASAJE1 = 803 - 4.7, 823 + 4.7
muro_v("DivCubiculo_Direccion", 1617, YD, Y_PASAJE0)
muro_h("PasajeDireccion", Y_PASAJE0, 1545, 1695, [(1598, 1615, "puerta"), (1620, 1637, "puerta")])
muro_h("PasajeDeposito_Banio", Y_PASAJE1, 1545, 1667, [(1549, 1565, "puerta"), (1650, 1666, "puerta")])
for ab in muros[-1]["aberturas"]:
    ab["abre"] = -1.0                                    # abren hacia el depósito y el baño (-Z), no al pasaje
muro_v("DivDeposito_Banio", 1618, Y_PASAJE1, YPD)
muro_v("DivBanio_Hall", 1667, Y_PASAJE1, YPD)
muro_v("DivHall_OfSecDireccion", 1695, YD, YPD)
# Puerta de la Secretaría (fotos 114940, 114622 y el plano): en la pared x = 7.03, FRENTE A LA VENTANA
# GRANDE, a media oficina: donde el Hall 321 se junta con el pasaje (z ≈ 4.1-4.9, como en el plano).
# Abre HACIA AFUERA a 90° (foto 114622), con la bisagra del lado de la Dirección (+Z): la hoja queda
# pegada a la pared del pasaje. 0.80 m, con cartel de aforo.
_m = muros[-1]
_m["aberturas"].append({**_ab(round(Z(YPD) + 2.19 - _m["desde"][1], 3), 0.80, "puerta", 0.0, 2.13),
                        "abre": 1.0, "aforo": True, "bisagra": "fin", "abierta": 90.0})
muro_v("FachadaDerEsquina", XV, YD, YPD, [(740, 830, "ventana")], material="ladrillo")
# --- Divisiones fila izquierda (cubículos, laboratorios, oficinas)
for nombre, xp in (("Div308_309", 942), ("Div309_310", 1020), ("Div311_OfLab", 1173),
                   ("DivOfLab_LabA", 1245), ("DivLabA_SalaProf", 1470), ("DivSalaProf_Of317", 1545),
                   ("DivOf316_LabC", 1618)):
    muro_v(nombre, xp, YPI, YI)
muro_h("DivOf317_Of316", 1030, 1545, 1618, [(1583, 1600, "puerta")])
# --- Fachadas
muro_h("FachadaDer", YD, XFIN, XV, [(810, 1000, "ventana"), (1040, 1225, "ventana"), (1265, 1373, "ventana"),
                                     (1413, 1522, "ventana"), (1560, 1600, "ventana"), (1635, 1680, "ventana"),
                                     (1710, 1755, "ventana")], material="ladrillo")
muro_h("FachadaIzq", YI, XFIN, XV, [(810, 925, "ventana"), (955, 1005, "ventana"), (1035, 1160, "ventana"),
                                            (1185, 1235, "ventana"), (1265, 1450, "ventana"), (1485, 1530, "ventana"),
                                            (1560, 1605, "ventana"), (1640, 1750, "ventana")],
       material="ladrillo")
muro_v("FachadaFondo", XFIN, YD, YI, material="ladrillo")

# --- Saliente del ingreso: es la franja del plano entre XV y X_MAMPARA (3.5 m de fondo, igual que en la
# vista aérea de Google Maps: ~3.6 m) y ~10 m de ancho. Tiene dos partes una al lado de la otra
# (video IMG_1890, foto de la fachada, vista aérea):
#   - TERRAZA (lado del pasillo): ~4.9 m de ancho; su borde +Z sigue el muro derecho del pasillo.
#     Se sale a ella por la mampara. Debajo, el bloque de ingreso de 2 pisos; encima, la calamina.
#   - CAJA DE LA ESCALERA 01 (lado -Z): torre de ladrillo, un piso más alta que la terraza. Se entra
#     DESDE LA TERRAZA por una reja (cartel "3° piso") con una ventana enrejada al lado (IMG_1890
#     a los 21-22 s, IMG_1913). Termina donde termina la escalera en el plano (y = 1080 px).
# Del lado +Z, delante de Secretaría, NO hay losa (en la vista aérea solo hay árboles).
X_SAL, X_ING = X(X_MAMPARA), X(XV)              # frente del saliente (x = 0) y mampara (x = 3.52)
Z_TER_D = Z(YPD)                                # borde +Z de la terraza (= muro derecho del pasillo)
Z_TER_I = round(Z_TER_D - 4.9, 3)               # borde -Z de la terraza = muro de la caja de escalera
Z_TORRE = Z(1080)                               # fin de la caja de escalera

ambientes = [
    rect("Pasillo", 867, YPD, XV, YPI),
    {"nombre": "EFIN_ServicioTecnico", "rect": [X(867), Z_EFIN, X(XFIN), Z(YPD)]},
    {"nombre": "PasoFondo", "rect": [X(867), Z(YPI), X(XFIN), Z_EFIN]},     # paso junto a la caseta
    {"nombre": "CajaEscalera01", "rect": [X_SAL, Z_TORRE, X_ING, Z_TER_I]},
    # fila derecha (+Z)
    rect("LaboratorioComputo", XFIN, YD, 1020, YPD),
    rect("Aula5_Info5", 1020, YD, X_DIV_35, YPD),
    rect("Aula3_Info3", X_DIV_35, YD, X_DIV_32, YPD),
    rect("Aula2_Info2", X_DIV_32, YD, X_DIV_DIR, YPD),
    rect("Cubiculo", 1545, YD, 1617, Y_PASAJE0),
    rect("DireccionInformatica", 1617, YD, 1695, Y_PASAJE0),
    rect("Pasaje322", 1545, Y_PASAJE0, 1695, Y_PASAJE1),
    rect("Deposito319", 1545, Y_PASAJE1, 1618, YPD),
    rect("Banio320", 1618, Y_PASAJE1, 1667, YPD),
    rect("Hall321", 1667, Y_PASAJE1, 1695, YPD),
    rect("OfSecretariaDireccion", 1695, YD, XV, YPD),
    # fila izquierda (-Z)
    rect("Cubiculos308", XFIN, YPI, 942, YI),
    rect("Cubiculos309", 942, YPI, 1020, YI),
    rect("Cubiculos310_311_312", 1020, YPI, 1173, YI),
    rect("OfLaboratorioComputo", 1173, YPI, 1245, YI),
    rect("LaboratorioA_314", 1245, YPI, 1470, YI),
    rect("SalaProfesores_315", 1470, YPI, 1545, YI),
    rect("OfSecretaria_317", 1545, YPI, 1618, 1030),
    rect("Oficina01_316", 1545, 1030, 1618, YI),
    rect("LaboratorioC_318", 1618, YPI, XV, YI),
    # exterior (NO está en el plano: vista aérea, foto de la fachada y fotos de la terraza)
    {"nombre": "TerrazaIngreso", "rect": [X_SAL, Z_TER_I, X_ING, Z_TER_D]},
]

# Parapeto con pasamanos en el frente y en el lado +Z; el lado -Z lo cierra el muro de la torre.
barandas = [
    {"nombre": "BarandaTerrazaFrente", "desde": [X_SAL, Z_TER_I], "hasta": [X_SAL, Z_TER_D]},
    {"nombre": "BarandaTerrazaDer", "desde": [X_SAL, Z_TER_D], "hasta": [X_ING, Z_TER_D]},
]

def torre_ladrillo(con_muro_terraza):
    """Muros de ladrillo de la caja de escalera (un piso de alto cada uno): frente, y fondo con la
    ventana del descanso. En el 3ro también el muro hacia la terraza con la reja de entrada y la
    ventana enrejada; en los pisos 1 y 2 ese muro es el costado del bloque de ingreso."""
    def muro(nombre, desde, hasta, aberturas=()):
        return {"nombre": nombre, "desde": desde, "hasta": hasta, "alto": H, "espesor": T,
                "material": "ladrillo", "aberturas": list(aberturas)}
    # Ladrillo por fuera y MAYÓLICA por dentro (videos IMG_1934-1952: la caja es naranja en todas sus caras)
    lista = [dict(muro("Torre_Frente", [X_SAL, Z_TER_I], [X_SAL, Z_TORRE]), revestimiento="mayolica", lado_revestimiento=1.0),
             dict(muro("Torre_Fondo", [X_SAL, Z_TORRE], [X_ING, Z_TORRE],
                       [_ab(0.40, X_ING - X_SAL - 0.80, "ventana", 0.80, 2.60)]), revestimiento="mayolica", lado_revestimiento=1.0)]
    if con_muro_terraza:
        # Hacia la terraza (IMG_1890, 21-22 s): pilar de ladrillo de ~0.5 m en la esquina del frente y
        # luego muro de concreto crema con la reja de entrada, una columna y la ventana enrejada sobre
        # un murete blanco.
        lista.append(muro("Torre_PilarLadrillo", [X_SAL, Z_TER_I], [X_SAL + 0.5, Z_TER_I]))
        lado = muro("Torre_LadoTerraza", [X_SAL + 0.5, Z_TER_I], [X_ING, Z_TER_I],
                    [{**_ab(0.0, 1.00, "reja", 0.0, 2.40), "diseno": True, "direccion_abierta": [0, 1]},
                     {**_ab(1.40, 1.45, "reja", 1.00, 2.40), "diseno": True}])
        lado["material"] = "parapeto"
        lista.append(lado)
    for m in lista:                                  # por dentro, mayólica naranja (IMG_1890, IMG_1934)
        m["revestimiento"] = "mayolica"
    lista[-1]["lado_revestimiento"] = -1.0           # el muro hacia la terraza: la mayólica va hacia -Z
    if con_muro_terraza:
        lista[-2]["lado_revestimiento"] = -1.0
    return lista
muros += torre_ladrillo(True)

# Escalera 01 de ida y vuelta (fotos 28/11, IMG_1934-1951): al entrar por la reja hay un descanso corto;
# el tramo A baja hacia el fondo de la caja por el lado de afuera (x0, "a la izquierda" en IMG_1890),
# descanso con ventana, y el tramo B vuelve al 2do piso. Caja interior de la escalera:
CAJA_ESC = [round(X_SAL + T / 2, 3), round(Z_TORRE + T / 2, 3), round(X_ING - T / 2, 3), round(Z_TER_I - T / 2, 3)]
ESC_N, ESC_R, ESC_H, ESC_W, ESC_D = 11, round(H / 22, 4), 0.28, 1.50, 1.50   # peldaños por tramo, contrahuella,
                                                                  # huella, ancho de tramo, fondo del descanso
Z_HUECO = round(CAJA_ESC[1] + ESC_D + ESC_N * ESC_H, 3)          # donde empieza a bajar el tramo A
escaleras = [
    {"nombre": "Escalera01_325", "forma": "U", "caja": CAJA_ESC, "descanso": ESC_D, "tramo_a": "x0",
     "hueco": [CAJA_ESC[0], CAJA_ESC[1], CAJA_ESC[2], Z_HUECO],
     # El grafo crea el comienzo del tramo A y su llegada al descanso.
     "inicio": [round(CAJA_ESC[0] + ESC_W / 2, 3), Z_HUECO], "direccion": [0, -1], "ancho": ESC_W,
     "peldanos": ESC_N, "contrahuella": ESC_R, "huella": ESC_H, "salida": True,
     "nota": "única escalera interior del plano; todas las flechas de evacuación van hacia ella"},
]
# (Se quitó la "EscaleraExterior_CONFIRMAR" que bajaba de una terraza lateral: ni el plano ni la vista
#  aérea muestran esa terraza, y el plano dice que la Escalera 01 es la única.)

# Columnas del plano (líneas de ejes) junto a los muros del pasillo
# Entre Aula5 y Dirección los ejes salen de la wincha (pilares en los muros divisorios y uno dentro de cada aula).
EJES_X = [867, 942, 1020, 1097, X_DIV_35, pilar_aula(X_DIV_32), X_DIV_32, pilar_aula(X_DIV_DIR), X_DIV_DIR,
          1620, 1695]
columnas = []
for i, xp in enumerate(EJES_X):
    columnas.append({"nombre": f"Pilastra_Der_{i}", "centro": [X(xp), Z(YPD) - 0.15], "lado": PILAR, "alto": H})
    columnas.append({"nombre": f"Pilastra_Izq_{i}", "centro": [X(xp), Z(YPI) + 0.15], "lado": PILAR, "alto": H})

def obst(nombre, xp, yp, tam, material, dz=0.0):
    return {"nombre": nombre, "centro": [X(xp), round(Z(yp) + dz, 3)], "tam": tam, "material": material}

obstaculos = [
    # gabinete contra incendio del plano, junto al pasillo
    obst("Ducto308", 893, 992, [53 / S_PX_M, H, 80 / S_PX_M], "pared"),       # recuadro dentro de 308
]

# Techo de calamina sobre la terraza del ingreso (IMG_1907-1925): del muro (x = 0) hacia afuera,
# un poco inclinado. Alturas estimadas con la mampara (puerta de 2.13 m) como escala.
techos = [{"nombre": "TechoTerrazaIngreso", "rect": [X_SAL, Z_TER_I, X_ING, Z_TER_D], "alto": [H - 0.10, H + 0.20]}]

# ----------------------------------------------------------------------------------------------
# Vigas del techo (fotos del pasillo): una a lo ancho del pasillo sobre cada eje de pilastras,
# de 25 cm de ancho y 45 cm de peralte (estimado), de cara a cara de los muros del pasillo.
Z_DER, Z_IZQ = Z(YPD) - T / 2, Z(YPI) + T / 2      # caras de los muros del pasillo (lado pasillo)
vigas = [{"nombre": f"Viga_{i}", "caja": [round(X(xp) - 0.125, 3), FRANJA_VIDRIO[1], Z_IZQ, round(X(xp) + 0.125, 3), H, Z_DER]}
         for i, xp in enumerate(EJES_X)]
# Videos del pasillo: las vigas son GRIS CLARO y, además de las que cruzan, corren vigas a lo largo
# sobre cada muro del pasillo (0.25 m de ancho, desde 3.20 m hasta el techo).
for v in vigas:
    v["material"] = "viga_gris"
for lado, zc in (("Der", Z_DER - 0.125), ("Izq", Z_IZQ + 0.125)):
    vigas.append({"nombre": f"VigaLongitudinal{lado}", "material": "viga_gris",
                  "caja": [X_ING, 3.20, round(zc - 0.125, 3), X(867), H, round(zc + 0.125, 3)]})

# Detalles de las FOTOS DE CAMPO (27/11, carpeta TERCER PISO): posiciones ESTIMADAS con el orden en
# que aparecen en las fotos al recorrer el pasillo; las medidas de cada objeto están en detalles.py.
# Objetos de pared: rumbo 180 en el muro derecho (miran a -Z) y 0 en el izquierdo (miran a +Z).
detalles_ = []
def det(nombre, tipo, x, z, rumbo=0, y=0.0):
    detalles_.append({"nombre": nombre, "tipo": tipo, "pos": [round(x, 3), round(z, 3)], "y": y, "rumbo": rumbo})
def der(nombre, tipo, x): det(nombre, tipo, x, Z_DER, 180)     # en el muro derecho del pasillo
def izq(nombre, tipo, x): det(nombre, tipo, x, Z_IZQ, 0)       # en el muro izquierdo del pasillo

# Muro derecho, desde el ingreso: tablero, dispensador y malla curricular junto a Secretaría,
# maceta, puerta de Dirección, vitrina de la Escuela y plano de evacuación, reloj...
# OJO: mirando este muro, la DERECHA de quien mira es -X (hacia la escalera; así apuntan las flechas
# de SALIDA). Fotos IMG_..._151725-151833 y las 2 de WhatsApp del 27/11, de izquierda a derecha:
# puerta de Info2 | tablero eléctrico (SALIDA encima) | dispensador | malla curricular | "S" en la
# pilastra; todo entre las pilastras de x = 14.06 y x = 10.55. Luego (IMG_..._152158-152239):
# vitrina de la Escuela | plano de evacuación | puerta de Dirección (x = 7.03-8.30).
der("TableroElectrico", "tablero", 13.40)
der("Dispensador", "dispensador", 12.85)
der("MallaCurricular", "malla", 11.64)
det("ZonaSegura_0", "zona_segura", X(1620), Z(YPD) - 0.15 - PILAR / 2, 180)   # en la cara de la pilastra
# La vitrina (1.20 m) va centrada entre el plano (hasta x = 9.07) y la pilastra (desde x = 10.415),
# con ~7 cm libres a cada lado: si toca la pilastra (que sale 27 cm del muro), esta la tapa al mirarla.
der("VitrinaEscuela", "vitrina_escuela", 9.74)
der("PlanoEvacuacion", "plano_evacuacion", 8.72)
det("Maceta_1", "maceta", 9.0, Z_DER - 0.35)
# Reloj digital rojo: cuelga de la cara de la viga del eje x = 14.06, en el centro del pasillo,
# mirando al ingreso (video IMG_1933, 22-25 s). El modelo del reloj tiene su panel a 2.00-2.13 m.
det("Reloj", "reloj", X(X_DIV_DIR) - 0.125 - 0.01, 0.0, -90, FRANJA_VIDRIO[1] - 2.15)   # su borde de arriba toca la viga
det("Tacho_1", "tacho", 6.5, Z_DER - 0.25)
# Fondo del pasillo, muro derecho: banca larga donde se sientan los alumnos y tacho con caja de
# reciclaje (video IMG_1933, 44-62 s).
der("BancaLarga_3", "banca_larga", 43.6)
det("Tacho_3", "tacho", 31.0, Z_DER - 0.25)
# Recorrido de las fotos (IMG_..._150409 a 151447): del fondo hacia la escalera (-X).
# Muro derecho, tramo de Info2 entre las pilastras 22.62 y 18.76, saliendo de la puerta de Info3
# (IMG_..._150940-151034): "Guardar silencio" | placa XXVII | placa XXVI | pilastra | SALIDA | "S".
der("Silencio_1", "silencio", 22.0)
der("Placa_XXVII", "placa_4", 21.25)
der("Placa_XXVI_TBL", "placa_5", 20.40)
der("ZonaSegura_1", "zona_segura", 18.45)
der("ZonaSegura_2", "zona_segura", 33.6)
der("Silencio_Info5", "silencio", 35.8)
der("Extintor_1", "extintor", X(970))
for i, x in enumerate((13.05, 19.35, 37.0, 45.0)):   # flechas hacia la escalera (la flecha apunta a -X)
    der(f"Salida_{i}", "cartel_salida", x)
for i, x in enumerate((6.0, 27.8, 37.7)):
    der(f"LuzEmergencia_{i}", "luz_emergencia", x)
# Muro izquierdo (mirándolo, la DERECHA es +X). Frente a Info3, en el muro del Lab A:
# tacho junto a la puerta del Lab A | vitrina Bienestar con la banca debajo (IMG_..._150650-150748,
# 151040) | placas XVIII, XIV y XXVI "Alan Turing" (IMG_..._151109-151125) | vitrina "Informática".
det("TachoIngreso", "tacho", 4.2, Z_IZQ + 0.45)
det("Tacho_2", "tacho", 26.65, Z_DER - 0.25)  # fuera del vano del Lab A
izq("VitrinaBienestar", "vitrina_bienestar", 25.85)
izq("Banca", "banca", 25.85)
izq("Placa_XVIII", "placa_2", 23.40)
izq("Placa_XIV", "placa_8", 23.95)
izq("Placa_XXVI_Turing", "placa_3", 24.55)
izq("VitrinaInformatica", "vitrina_informatica", 20.6)
# Junto a la Sala de Profesores, a la IZQUIERDA de su puerta (IMG_..._151419-151447):
# extintor 11 | placa XVI "Wozniak" | placa XVII | placa XXV | (pilastra) | puerta; maceta al pie.
izq("Extintor_3", "extintor", 11.85)
izq("Placa_XVI", "placa_1", 12.40)
izq("Placa_XVII", "placa_6", 12.95)
izq("Placa_XXV", "placa_7", 13.45)
det("Maceta_2", "maceta", 13.0, Z_IZQ + 0.35)
det("Maceta_3", "maceta", 33.0, Z_IZQ + 0.35)
izq("Extintor_2", "extintor", X(1068))
# Ingreso (fotos 28/11, IMG_1894-1912): placas de las promociones en el muro izquierdo, después del
# vestíbulo, a ambos lados de la pilastra de x = 7.03; cartel de aforo junto a la mampara; dos bancas
# largas debajo (IMG_1929-1932). Posiciones estimadas por el orden de las fotos.
izq("Aforo674", "aforo_674", 3.75)
for nombre, x in (("promo_minsky", 4.10), ("promo_kohonen", 4.83), ("promo_brin", 5.58), ("promo_ritchie", 6.34),
                  ("promo_turing", 7.44), ("promo_jobs", 8.02), ("promo_knuth", 8.69)):
    # (a la derecha de la pilastra caben justo las 3 entre ella, x = 7.17, y el marco de la puerta del
    #  Lab C, x = 9.04, a 3 cm una de otra; antes Knuth tapaba la puerta)
    izq("Placa_" + nombre, nombre, x)
# Más plantas y bancas del pasillo (video IMG_1933, 16-40 s): macetas junto a las pilastras del muro
# derecho y bancas largas en el izquierdo, en tramos sin puertas.
for i, x in enumerate((19.21, 23.07, 27.77, 35.51)):
    det(f"MacetaPasillo_{i}", "maceta", x, Z_DER - 0.35)
izq("BancaLarga_4", "banca_larga", 28.60)  # deja libre la puerta de la oficina del Lab A
izq("BancaLarga_5", "banca_larga", 36.30)
izq("BancaLarga_1", "banca_larga", 5.20)
izq("BancaLarga_2", "banca_larga", 8.00)  # termina antes del vano del Lab C
# Fluorescentes del pasillo, a lo largo del eje
for i in range(1, 14):                               # cada 3.5 m desde x = 5.3 hasta 47.3
    det(f"Fluorescente_Pasillo_{i}", "fluorescente", 1.8 + 3.5 * i, 0.0)
# Terraza de ingreso: macetas (fotos 360)
# Sala de Profesores (315): mesa larga con mantel y 8 sillas, mesita, panel rojo, 2 fluorescentes
xs0, xs1 = X(1545) + T / 2, X(1470) - T / 2
# Mesa, mesita y sofá son MUEBLES con huella (antes eran solo decoración y los agentes los atravesaban)
def _m(nombre, tipo, x, z, rumbo, huella):
    return {"nombre": nombre, "tipo": tipo, "pos": [round(x, 3), round(z, 3)], "y": 0.0, "rumbo": rumbo, "huella": huella}
sala_prof = [_m("MesaSalaProfesores", "mesa_reuniones", (xs0 + xs1) / 2, -5.8, 0, [2.02, 3.32, 0.0]),
             _m("MesitaSalaProfesores", "mesita", xs1 - 0.55, Z(YI) + 0.6, 0, [0.80, 0.80, 0.0]),
             _m("SofaSalaProfesores", "sofa", xs0 + 1.2, Z(YI) + T / 2, 0, [1.90, 0.85, 0.425])]
det("CorchoSalaProfesores", "corcho", xs0, -4.0, 90)
det("CorchoCumpleanos", "corcho", xs1, -5.5, -90)        # panel "Cumpleaños" en la pared de enfrente (IMG_1893)
for i, z in enumerate((-4.0, -7.5)):
    det(f"Fluorescente_SalaProf_{i}", "fluorescente", (xs0 + xs1) / 2, z, 90)

# ----------------------------------------------------------------------------------------------
# Oficina de la Secretaría de Dirección (fotos 19/11, IMG_..._114915-114940). Se entra desde el Hall
# 321; ventanas grandes con cortinas azules hacia el frente (x = 3.5) y la fachada (z = 9.6).
# Posiciones estimadas por foto. Los muebles grandes van en "mobiliario" con su "huella" (ancho,
# fondo, corrimiento del centro en z local) para que los agentes los esquiven.
SX0, SX1, SZ0, SZ1 = X_ING + T / 2, X(1695) - T / 2, Z(YPD) + T / 2, Z(YD) - T / 2   # caras interiores
def mueble(nombre, tipo, x, z, rumbo, huella=None, y=0.0):
    m = {"nombre": nombre, "tipo": tipo, "pos": [round(x, 3), round(z, 3)], "y": y, "rumbo": rumbo}
    if huella:
        m["huella"] = huella
    return m
# Distribución (fotos 114915-114940 y las 5 de Javier). Puerta a media oficina (x = 7.03, z ≈ 4.5).
#  - Jackeline: apenas entrando, de frente a la puerta (mira a +X); detrás, bajo la ventana grande,
#    archivadores con bidón (114940); el estante metálico a la derecha de esa ventana (foto 17).
#  - OTRA SECRETARIA (foto 19): en el rincón del pasillo y la fachada, mirando hacia adentro (+Z), con
#    la mesa del hervidor detrás bajo la ventana grande y el calendario. Su silla vacía (sin escaneo).
#  - Contra la pared del pasillo: el armario gris y, delante de la ventana con reja, el TV; el ventilador
#    de pie delante (fotos 15, 18, 19).
# Distribución (60 fotos de SECRETARIA, video IMG_2334 y correcciones de Javier, 01/12):
#  - Pared de la PUERTA (x = 7.03): ventilador de pie, botiquín, puerta, ARMARIO GRIS 1, mesa blanca con
#    silla de madera y, en la esquina con la fachada, la MESITA PLATEADA 1 (2290-2295, 2316-2318).
#  - FACHADA (z = 9.6): archivadores grises con tela roja y bidón, y los estantes metálicos con
#    archivadores; el segundo estante dobla en la esquina con el frente (2282-2287).
#  - FRENTE (x = 3.5): armario de madera con el trofeo y el calendario a su derecha; en la esquina con el
#    pasillo, la MESITA PLATEADA 2 (2302-2313). Las dos mesitas quedan en esquinas opuestas (diagonal).
#  - Jackeline: escritorio en L delante del armario de madera, de frente a la puerta (+X). La otra
#    secretaria: escritorio negro delante de la mesita 2.
#  - PASILLO (z = 1.875): la TV bajo la ventanita con reja y, a su lado, el ARMARIO GRIS 2 (2296-2300).
ESC_X, ESC_Z = 4.9, 6.0          # deja ~0.55 m de paso hasta la mesa blanca (si no, el fondo quedaba encerrado)
secretaria = [
    mueble("EscritorioSecretaria", "escritorio_secretaria", ESC_X, ESC_Z, -90, [1.95, 1.75, 0.35]),
    mueble("ArmarioMaderaSec", "armario_madera", SX0, 6.45, 90, [0.90, 0.45, 0.225]),
    mueble("EscritorioSecretaria2", "escritorio_negro", 4.75, 3.05, -90, [1.20, 1.25, 0.30]),
    mueble("MesaHervidor", "mesa_hervidor", SX0, 2.35, 90, [0.62, 0.52, 0.25]),            # mesita 2
    mueble("MesaHervidor2", "mesa_hervidor", SX1, 8.95, -90, [0.62, 0.52, 0.25]),          # mesita 1
    # gris 1: DE CANTO junto a la puerta, como biombo (tapa la vista desde la puerta); su espalda con
    # los afiches mira a la puerta y su frente a la oficina
    mueble("ArmarioSecretaria", "armario_afiches", SX1 - 0.47, 4.95, 0, [0.90, 0.45, 0.225]),
    mueble("ArmarioSecretaria2", "armario_metal", 5.25, SZ0, 0, [0.90, 0.45, 0.225]),      # gris 2
    mueble("MesaTV", "mesa_tv", 6.25, SZ0 + 0.35, 0, [0.80, 0.60, 0.0]),
    mueble("MesaBlancaSec", "mesa_blanca", SX1 - 0.375, 7.0, -90, [1.55, 0.95, 0.10]),
    mueble("ArchivadorSec_1", "archivador", 6.10, SZ1, 180, [0.47, 0.62, 0.31]),
    mueble("ArchivadorSec_2", "archivador", 5.62, SZ1, 180, [0.47, 0.62, 0.31]),
    mueble("EstanteSecretaria", "estante_metalico", 4.60, SZ1, 180, [0.90, 0.35, 0.175]),
    mueble("EstanteSecretaria2", "estante_metalico", SX0, 8.85, 90, [0.90, 0.35, 0.175]),
]
det("BidonSecretaria", "bidon_bandejas", 5.86, SZ1, 180)
det("CalendarioSec", "calendario_unt", SX0, 5.55, 90)
det("VentiladorPieSec", "ventilador_pie", 6.55, 3.35, -120)
det("BotiquinSec", "botiquin", SX1, 3.65, -90)
# El paso entre el escritorio en L y la mesa blanca es más angosto que la rejilla.
next(a for a in ambientes if a["nombre"] == "OfSecretariaDireccion")["puntos_paso"] = [
    [5.71, 7.25], [5.71, 5.60], [5.71, 4.45],
]
det("VentiladorSec_1", "ventilador", SX1, 4.47, -90, 0.2)                 # sobre la puerta
det("VentiladorSec_2", "ventilador", 4.2, SZ0, 0, 0.2)
det("VentiladorTechoSec", "ventilador_techo", (SX0 + SX1) / 2, (SZ0 + SZ1) / 2, 0)
det("FluorescenteSec", "fluorescente", (SX0 + SX1) / 2, SZ0 + 1.5, 90)
# Ventanas de la Secretaría (fotos de Javier; por la ventana angosta con reja se ve la placa de la
# promoción "Sergey Brin & Larry Page" del PASILLO, en x = 5.58): esa ventana está en la pared del
# PASILLO (z = 1.875), con las ventanas altas del pasillo tapadas por la cenefa azul a su izquierda.
# En la fachada del frente (x = 3.5): una ventana grande en el rincón del pasillo (detrás de la otra
# secretaria) y otra frente a la puerta (archivadores debajo), con cortinas largas casi cerradas.
X_REJA0, X_REJA1 = 5.95, 6.55                      # ventana angosta con reja hacia el pasillo
for m in muros:
    if m["nombre"] == "FachadaDerEsquina":           # desde z = 1.875 hacia +Z
        m["aberturas"] = [
            {**_ab(0.30, 1.45, "ventana", 0.90, 2.95), "cortina": "morado", "cortina_larga": True},
            {**_ab(2.05, 1.50, "ventana", 0.90, 2.95), "cortina": "morado", "cortina_larga": True}]
    if m["nombre"] == "MuroPasilloDer":              # desde x = 3.516 hacia +X
        m["aberturas"].append({**_ab(round(X_REJA0 - m["desde"][0], 3), X_REJA1 - X_REJA0, "ventana", 0.95, 2.75),
                               "rejilla": True})
    if m["nombre"] == "FachadaDer":
        for ab in m["aberturas"]:
            if ab["tipo"] == "ventana" and m["desde"][0] + ab["pos"] < SX1:
                ab.update({"y0": 0.90, "y1": 3.0, "cortina": "morado", "cortina_larga": True})
# Ventanas de las fachadas largas: ninguna puede cruzar un muro divisorio ni una columna (antes una ventana
# pasaba de un aula a la otra y se veía la cortina de la otra aula). Se parten dejando 0.35 m de muro.
for m in muros:
    if m["nombre"] not in ("FachadaDer", "FachadaIzq"):
        continue
    zf_ = m["desde"][1]
    cortes = [X(xp) for xp in EJES_X] + [o["desde"][0] for o in muros if abs(o["desde"][0] - o["hasta"][0]) < 1e-6
                                         and min(abs(o["desde"][1] - zf_), abs(o["hasta"][1] - zf_)) < 0.2]
    nuevas = []
    for ab in m["aberturas"]:
        if ab["tipo"] != "ventana":
            nuevas.append(ab)
            continue
        tramos = [(m["desde"][0] + ab["pos"], m["desde"][0] + ab["pos"] + ab["ancho"])]
        for xc in sorted(cortes):
            res = []
            for x0, x1 in tramos:
                if x0 + 0.2 < xc < x1 - 0.2:
                    res += [(x0, xc - 0.35), (xc + 0.35, x1)]
                else:
                    res.append((x0, x1))
            tramos = [(a_, b_) for a_, b_ in res if b_ - a_ > 0.5]
        for x0, x1 in tramos:
            nuevas.append({**ab, "pos": round(x0 - m["desde"][0], 3), "ancho": round(x1 - x0, 3)})
    m["aberturas"] = nuevas
# Pilares por DENTRO de las fachadas (videos de Info 2 y Lab A: columna blanca entre ventanas, con la "S")
for i, xp in enumerate(EJES_X):
    for lado, zin, s in (("Der", Z(YD) - T / 2 - 0.02, -1), ("Izq", Z(YI) + T / 2 + 0.02, 1)):
        z0, z1 = sorted([zin, zin + s * 0.15])
        vigas.append({"nombre": f"PilarInterior{lado}_{i}", "caja": [round(X(xp) - 0.15, 3), 0.0, z0, round(X(xp) + 0.15, 3), H, z1]})
# Aulas y laboratorios: cortinas largas crema (videos de Info 2 y Lab A) y su piso más oscuro
for m in muros:
    if m["nombre"] in ("FachadaDer", "FachadaIzq"):
        for ab in m["aberturas"]:
            if ab["tipo"] == "ventana" and "cortina" not in ab:
                ab["cortina_larga"] = True
for a_ in ambientes:
    if a_["nombre"] in ("Aula2_Info2", "Aula3_Info3", "Aula5_Info5", "LaboratorioA_314", "LaboratorioC_318",
                        "LaboratorioComputo"):
        a_["piso"] = "granito_aula"
# Cenefa azul por dentro de la oficina, sobre las ventanas altas del pasillo (desde la fachada hasta la
# ventana con reja), y la cortina larga al lado derecho de la ventana con reja (fotos 15 y 18).
det("CenefaSecretaria", "cenefa_azul", (SX0 + X_REJA0) / 2, SZ0 + 0.03, 0)
det("CortinaRejaSec", "cortina_azul_paño", X_REJA1 + 0.18, SZ0 + 0.03, 0)
# Jackeline (secretaria; autorizó su escaneo): sentada en su escritorio, de frente a la puerta (+X).
personas = [{"avatar": "jackeline", "pos": [round(ESC_X - 0.42, 3), ESC_Z], "rumbo": 90,
             "animacion": "Sentada"}]                 # sentada en su silla, escribiendo en la computadora



# ----------------------------------------------------------------------------------------------
# Tarima y mobiliario de Info2, Info3 e Info5 (fotos y wincha 2026-11-18).
# La pared de la pizarra es la del lado del ingreso (X menor); los alumnos miran hacia -X.
# Tarima (solo Info2 e Info5): 17.5 cm de alto, 7.21 m de ancho, 1.105 m de fondo. Va pegada a la
# pizarra y llega hasta la fachada; en la esquina del lado de la puerta tiene un chaflán. Su borde
# frontal empieza a 0.97 m del muro del pasillo.
TAR_ALTO, TAR_ANCHO, TAR_FONDO, TAR_DESDE_PASILLO = 0.175, 7.21, 1.105, 0.97
FONDO_REAL = 7.747                                     # Info2: muro del pasillo -> fachada (wincha)
TAR_CHAFLAN = TAR_DESDE_PASILLO - (FONDO_REAL - TAR_ANCHO)   # catetos del chaflán (≈ 0.43 m)
FILAS, COLUMNAS = 6, 7                                 # carpetas por aula (fotos)
PASO_FILA, PASO_COL = 0.95, 1.0                        # separación entre carpetas (m)

def interior(x_frente_px, x_fondo_px):
    """Caras interiores del aula en el modelo: (x pizarra, x fondo, z pasillo, z fachada)."""
    return (X(x_frente_px) + T / 2, X(x_fondo_px) - T / 2, Z(YPD) + T / 2, Z(YD) - T / 2)

tarimas, mobiliario = [], []

def amoblar(nombre, x_frente_px, x_fondo_px, con_tarima):
    xp, xf, zp, zf = interior(x_frente_px, x_fondo_px)
    y_prof = 0.0
    if con_tarima:
        z0 = zp + FONDO_REAL - TAR_ANCHO               # lado del pasillo de la tarima
        z1 = min(z0 + TAR_ANCHO, zf)                   # hasta la fachada
        xb, c = xp + TAR_FONDO, TAR_CHAFLAN            # borde frontal y chaflán
        tarimas.append({"nombre": f"Tarima_{nombre}", "alto": TAR_ALTO, "poligono": [
            [round(v, 3) for v in q] for q in ([xp, z0], [xb - c, z0], [xb, z0 + c], [xb, z1], [xp, z1])]})
        y_prof = TAR_ALTO
    # Escritorio del profesor en el extremo de la tarima junto a la fachada (fotos): el frente
    # cerrado mira hacia la puerta (-Z) y la silla queda entre el escritorio y la ventana.
    mobiliario.append({"nombre": f"EscritorioProfesor_{nombre}", "tipo": "escritorio_profesor",
                       "pos": [round(xp + TAR_FONDO / 2, 3), round(zf - 0.95, 3)], "y": y_prof, "rumbo": 0})
    # Carpetas en filas y columnas, centradas a lo ancho; la primera fila deja 1.2 m libres
    x0 = xp + (TAR_FONDO if con_tarima else 0.3) + 1.2
    zc = (zp + zf) / 2
    # Detalles de las fotos del aula: pizarra en la pared del frente (mira a +X), proyector colgado,
    # 2 ventiladores en la pared del fondo (miran a -X) y 3 x 3 fluorescentes paralelos a la pizarra.
    det(f"Pizarra_{nombre}", "pizarra", xp, zc, 90, y_prof)
    det(f"Proyector_{nombre}", "proyector", xp + 3.2, zc)
    # Ventiladores de pared en la fachada, en el tramo de muro JUNTO a las ventanas, con la "S" debajo
    # (videos de Info 2): se buscan los tramos sin ventana de la fachada dentro del aula.
    fach = next(m for m in muros if m["nombre"] == "FachadaDer")
    vent = sorted((fach["desde"][0] + o["pos"], fach["desde"][0] + o["pos"] + o["ancho"]) for o in fach["aberturas"])
    libres, x = [], xp
    for v0, v1 in vent + [(xf, xf)]:
        if min(v0, xf) - x > 0.6:
            libres.append((x + min(v0, xf)) / 2)
        x = max(x, v1)
    # Ventilador de pared en la COLUMNA de la fachada, con la "S" al lado (video IMG_2256, 2-6 s), y otro
    # en la pared del fondo, junto a la esquina con la fachada (9-17 s)
    cols = [X(e) for e in EJES_X if xp + 0.5 < X(e) < xf - 0.5] or libres[:1]
    det(f"Ventilador_{nombre}_0", "ventilador", round(cols[0], 3), zf - 0.15, 180)
    det(f"ZonaSeguraAula_{nombre}_0", "zona_segura", round(cols[0], 3), zf - 0.15, 180, -0.6)
    det(f"Ventilador_{nombre}_1", "ventilador", xf, round(zf - 1.2, 3), -90)
    for i, fx in enumerate((0.2, 0.5, 0.8)):
        for k, dz in enumerate((-2.4, 0.0, 2.4)):
            det(f"Fluorescente_{nombre}_{i}_{k}", "fluorescente", xp + fx * (xf - xp), zc + dz, 90)
    for f in range(FILAS):
        for k in range(COLUMNAS):
            z = zc + (k - (COLUMNAS - 1) / 2) * PASO_COL
            mobiliario.append({"nombre": f"Carpeta_{nombre}_{f + 1}_{k + 1}", "tipo": "carpeta",
                               "pos": [round(x0 + f * PASO_FILA, 3), round(z, 3)], "y": 0.0, "rumbo": 90})

amoblar("Info2", X_DIV_DIR, X_DIV_32, True)
amoblar("Info3", X_DIV_32, X_DIV_35, False)
amoblar("Info5", X_DIV_35, 1020, True)

# Laboratorio A (314), fotos de LAB A (IMG_1867-1869, IMG_..._124055 y 155245-155345 del 30/11):
#  - el FRENTE es el muro del lado de la Oficina de Laboratorio (x = 28.1): tarima a lo largo de él,
#    pizarra encima y el proyector colgado; la puerta está en la esquina de ese muro con el pasillo;
#  - mesas de cómputo DOBLES pegadas a las dos paredes largas (bajo las ventanas de la fachada y
#    bajo la franja de vidrio del pasillo), el alumno mirando a la pared; el centro queda libre;
#  - al fondo (x = 17.6): el parlante en la pared y unas carpetas sueltas; ventiladores de pared
#    y de pie como en las fotos.
AX0, AX1 = 17.578 + T / 2, 28.125 - T / 2          # caras interiores de los muros laterales
AZ_PAS, AZ_FAC = -1.875 - T / 2, -9.609 + T / 2 + 0.02   # muro del pasillo y fachada (con su tarrajeo)
AZC = (AZ_PAS + AZ_FAC) / 2
A_TAR_Z = -3.0                                     # la tarima deja libre el paso a la puerta
tarimas_lab_a = [{"nombre": "Tarima_LabA", "alto": TAR_ALTO, "poligono": [
    [round(v, 3) for v in q] for q in ([AX1 - TAR_FONDO, AZ_FAC], [AX1, AZ_FAC], [AX1, A_TAR_Z], [AX1 - TAR_FONDO, A_TAR_Z])]}]
lab_a = []
MESA_W, HUELLA_MESA = 1.50, [1.50, 1.15, 0.275]    # la huella incluye las sillas (de z = -0.30 a 0.85)
# Las mesas forman una U (Javier): 5 en cada pared larga y 4 en la pared del fondo (x = 17.6)
for k in range(5):
    x = AX0 + 0.90 + MESA_W / 2 + k * MESA_W
    lab_a.append(mueble(f"MesaLabA_Fachada_{k + 1}", "mesa_computo_doble", x, AZ_FAC + 0.31, 0, HUELLA_MESA))
    if k < 5:   # en la pared del pasillo solo 5: frente a la puerta queda ~1.5 m libre (foto 155331);
                # con 6, la última mesa y la tarima dejaban 8 cm y nadie podía salir del laboratorio
        lab_a.append(mueble(f"MesaLabA_Pasillo_{k + 1}", "mesa_computo_doble", x, AZ_PAS - 0.31, 180, HUELLA_MESA))
for k in range(4):                                 # fondo de la U: el alumno mira a la pared (-X)
    lab_a.append(mueble(f"MesaLabA_Fondo_{k + 1}", "mesa_computo_doble", AX0 + 0.31,
                        AZC + (k - 1.5) * MESA_W, 90, HUELLA_MESA))
det("Pizarra_LabA", "pizarra", AX1, AZC + 0.5, -90, TAR_ALTO)
det("Proyector_LabA", "proyector", AX1 - 3.2, AZC + 0.5)
det("Parlante_LabA", "parlante", AX0, -4.2, 90)
for i, x in enumerate((20.5, 24.5)):
    det(f"VentiladorLabA_{i}", "ventilador", x, AZ_PAS, 180)
det("VentiladorLabA_Fondo", "ventilador", AX0, AZC - 1.5, 90)
det("VentiladorPieLabA_0", "ventilador_pie", AX1 - 0.45, AZC - 1.6, -90, TAR_ALTO)   # sobre la tarima (video)
# Carpetas sueltas al centro del laboratorio (IMG_2395 a los 83 s, VID_155144 a los 22-26 s), mirando a la
# pizarra; quedan pasos de ~1.7 m a cada lado, hacia las mesas.
for k, x in enumerate((21.0, 22.2, 23.4)):
    for f, z in enumerate((-5.3, -6.2)):
        lab_a.append(mueble(f"CarpetaCentroLabA_{k}_{f}", "carpeta_suelta", x, z, -90, [0.45, 1.05, 0.275]))
det("VentiladorPieLabA_1", "ventilador_pie", AX0 + 0.5, AZC + 1.2, 70)
for i, fx in enumerate((0.2, 0.5, 0.8)):
    for k, dz in enumerate((-2.4, 0.0, 2.4)):
        det(f"Fluorescente_LabA_{i}_{k}", "fluorescente", AX0 + fx * (AX1 - AX0), AZC + dz, 90)

# Laboratorio C (318), plano del 3ro y fotos de LAB C (27/11 y 18/11):
#  - pizarra blanca larga con écran en el muro de la Oficina 316 (x = 10.64), sobre una tarima, y el
#    escritorio negro del profesor en la esquina con la fachada (plano); la puerta queda a la derecha
#    de la pizarra (foto), por eso la tarima termina antes de ella;
#  - computadoras en ISLAS espalda con espalda a lo largo del laboratorio (plano: una junto al pasillo
#    y otra junto a las ventanas; la fila suelta del medio no entra con pasillos de paso y se omite);
#  - ventilador de pie, cámara de seguridad y 3 x 3 fluorescentes; en la puerta, el cartel de medidas
#    COVID y el horario del laboratorio (con el nombre del docente difuminado).
CX0, CX1 = 3.516 + T / 2, 10.641 - T / 2           # caras interiores de los muros este y oeste
CZ_PAS, CZ_FAC = -1.875 - T / 2, -9.609 + T / 2 + 0.02
tarimas_lab_c = [{"nombre": "Tarima_LabC", "alto": TAR_ALTO, "poligono": [
    [round(v, 3) for v in q] for q in ([CX1 - TAR_FONDO, CZ_FAC], [CX1, CZ_FAC], [CX1, -3.2], [CX1 - TAR_FONDO, -3.2])]}]
lab_c = []
for k, x in enumerate((CX0 + 1.05 + MESA_W / 2, CX0 + 1.05 + 1.5 * MESA_W)):   # 2 mesas dobles por fila
    for fila, zc in (("Pasillo", -3.6), ("Fachada", -8.0)):                       # islas espalda con espalda
        lab_c.append(mueble(f"MesaLabC_{fila}A_{k + 1}", "mesa_computo_doble", x, zc + 0.30, 0, HUELLA_MESA))
        lab_c.append(mueble(f"MesaLabC_{fila}B_{k + 1}", "mesa_computo_doble", x, zc - 0.30, 180, HUELLA_MESA))
lab_c.append({"nombre": "EscritorioProfesor_LabC", "tipo": "escritorio_profesor",
              "pos": [round(CX1 - TAR_FONDO / 2, 3), round(CZ_FAC + 0.95, 3)], "y": TAR_ALTO, "rumbo": 180})
det("Pizarra_LabC", "pizarra", CX1, -5.9, -90, TAR_ALTO)
det("Proyector_LabC", "proyector", CX1 - 3.0, -5.9)
det("VentiladorPieLabC", "ventilador_pie", CX1 - TAR_FONDO - 0.65, -3.75, 220)  # al lado de la tarima, fuera del paso
det("CamaraLabC", "camara_seguridad", CX0, -8.6, 90)
for i, fx in enumerate((0.2, 0.5, 0.8)):
    for k, dz in enumerate((-2.4, 0.0, 2.4)):
        det(f"Fluorescente_LabC_{i}_{k}", "fluorescente", CX0 + fx * (CX1 - CX0), -5.742 + dz, 90)
for m in muros:
    for ab in m["aberturas"]:
        if m["nombre"] == "MuroPasilloIzq" and ab.get("placa") == "nombre_labc":
            ab["carteles_hoja"] = [["cartel_covid", 0.30, 0.20, 1.62], ["horario_labc", 0.30, 0.22, 1.33]]
            ab["abierta"] = 20.0                    # casi cerrada (foto): los carteles se leen desde el pasillo

# Cubículos 308, 309 y 310 (lado -Z, plano del 3ro; fotos de CUBIL N2, N3 y 5). Las fotos solo muestran
# las puertas (con un cartel de papel con los nombres de los docentes: se genera sin nombres) y el
# video del Cubículo 5 (IMG_1888) el interior: escritorios grises de metal con monitor, sillas negras,
# estante de madera con libros y armario metálico. Los escritorios van donde los dibuja el plano
# (px de la foto del plano; 'mira' = hacia dónde mira quien se sienta). Qué número corresponde a cada
# puerta se dedujo del orden de las fotos (N2 junto al Comité de Calidad): CONFIRMAR.
HUELLA_ESC = [1.20, 1.15, 0.275]
RUMBO = {"sur": 0, "norte": 180, "este": 90, "oeste": -90}   # sur = -Z, este = -X (hacia el ingreso)
cubiculos = []
for nombre, xp, yp, mira in (
        ("Cub308_1", 833, 977, "sur"), ("Cub308_2", 816, 1022, "este"), ("Cub308_3", 891, 1055, "sur"),
        ("Cub308_4", 883, 1095, "norte"),
        ("Cub309_1", 965, 1042, "este"), ("Cub309_2", 965, 1089, "este"), ("Cub309_3", 1001, 989, "oeste"),
        ("Cub309_4", 1001, 1038, "oeste"), ("Cub309_5", 1001, 1089, "oeste"),
        ("Cub310_1", 1045, 1059, "este"), ("Cub310_2", 1045, 1088, "este"), ("Cub310_3", 1075, 1059, "oeste")):
    cubiculos.append(mueble("Escritorio" + nombre, "escritorio_cubiculo", X(xp), Z(yp), RUMBO[mira], HUELLA_ESC))
ZF_I = Z(YI) + T / 2 + 0.02                              # cara interior de la fachada -Z
for nombre, x in (("Cub308", 42.33 + T / 2 + 0.55), ("Cub309", 40.40), ("Cub310", 31.5 + T / 2 + 0.55)):
    cubiculos.append(mueble("Estante" + nombre, "estante_libros", x, ZF_I, 0, [0.90, 0.35, 0.175]))
# Armarios: en el 310 de espaldas al muro este; en el 308, al OESTE: junto al muro este queda el único
# paso (1 m) entre ese muro y el cuartito cerrado, y un armario ahí lo dejaba en 58 cm (nadie salía).
for nombre, x, rumbo in (("Cub308", 49.359 - T / 2, -90), ("Cub310", 31.5 + T / 2, 90)):
    cubiculos.append(mueble("Armario" + nombre, "armario_metal", x, -3.2, rumbo, [0.90, 0.45, 0.225]))
# cuartitos cerrados del plano dentro del 308 (x 865-920 px) y del 310 (el 312: x 1045-1100 px), desde
# junto al muro del pasillo (y = 952 px) hacia el sur, con su puerta al sur (rumbo 180: +Z local -> -Z)
for nombre, xa, xb in (("Deposito308", 865, 920), ("Cubiculo312", 1045, 1100)):
    cubiculos.append(mueble(nombre, "cuarto_deposito", (X(xa) + X(xb)) / 2, Z(952), 180, [2.40, 3.50, 1.75]))
for m in muros:
    if m["nombre"] != "MuroPasilloIzq":
        continue
    for ab in m["aberturas"]:
        x0 = m["desde"][0] + ab["pos"]
        num = {42.5: "03", 39.0: "02", 34.1: "05"}.get(round(x0, 1))
        if ab["tipo"] == "puerta" and num:
            ab["carteles_hoja"] = [["cartel_cub" + num, 0.30, 0.21, 1.55]]

# Comité de Calidad (fotos de COMITE CALIDAD): su cartel de aforo dice 8 personas (no 21 como el genérico)
for m in muros:
    for ab in m["aberturas"]:
        if ab.get("placa") == "nombre_comite":
            ab["foto_aforo"] = "aforo_8"
# Fondo: EFIN - Servicio Técnico (fotos de FONDO (TECNICOS), 27/11 y 30/11). En el frente de la caseta,
# a la izquierda de la puerta, los carteles de botiquín, primeros auxilios, gel y COVID (una foto);
# adentro, computadoras (foto 150302). Al final del paso de 0.9 m junto a la caseta hay otra puerta,
# del Cubículo 308 (IMG_2366-2371: se ve abierta, con las computadoras del cubículo).
ZC_EFIN = (Z_EFIN + 0.575) / 2                     # centro de la zona de carteles (antes, una sola foto)
for tipo, (uc, vc) in (("efin_botiquin", (0.175, 0.24)), ("efin_primeros_auxilios", (0.17, 0.58)),
                       ("efin_gel", (0.655, 0.55)), ("efin_covid", (0.65, 0.82))):
    det("Cartel_" + tipo, tipo, X(867) - 0.03, round(ZC_EFIN + (uc - 0.5) * 0.72, 3), -90, round((0.5 - vc) * 0.80, 3))
der("ZonaSegura_EFIN", "zona_segura", 45.30)
# Adentro: solo la mesa del primer técnico con su silla, mirando hacia la puerta (-X) (Javier, 01/12)
efin = [mueble("MesaTecnicoEFIN", "escritorio_cubiculo", 47.40, 0.55, 90, HUELLA_ESC)]
for m in muros:
    if m["nombre"] == "MuroPasilloIzq":
        m["aberturas"].append(_ab(48.25 - m["desde"][0], 0.75, "puerta", 0.0, 2.13))   # 308, fin del paso

# Laboratorio de Cómputo = "Lab B" (fotos de LAB B y video WhatsApp 30/11 8.25.09): igual que el Lab A,
# mesas dobles de cómputo pegadas a las dos paredes largas (bajo las ventanas de la fachada y bajo la
# franja de vidrio del pasillo), tarima con la pizarra y el écran en la pared del lado del ingreso
# (x = 38.7), la puerta junto a ella, ventilador de pie sobre la tarima y el centro libre.
LX0 = X(1020) + T / 2
BX1 = 49.359 - T / 2
BZ_PAS, BZ_FAC = 1.875 + T / 2, 9.609 - T / 2 - 0.02
BZC = (BZ_PAS + BZ_FAC) / 2
tarimas_lab_b = [{"nombre": "Tarima_LabB", "alto": TAR_ALTO, "poligono": [
    [round(v, 3) for v in q] for q in ([LX0, 3.0], [LX0 + TAR_FONDO, 3.0], [LX0 + TAR_FONDO, BZ_FAC], [LX0, BZ_FAC])]}]
lab_computo = []
for k in range(5):                                  # fachada: 5 mesas desde la tarima (U)
    x = LX0 + TAR_FONDO + 0.25 + MESA_W / 2 + k * MESA_W
    lab_computo.append(mueble(f"MesaLabB_Fachada_{k + 1}", "mesa_computo_doble", x, BZ_FAC - 0.31, 180, HUELLA_MESA))
for k in range(5):                                  # pasillo: 5, dejando libre la entrada por la puerta
    x = BX1 - 0.90 - MESA_W / 2 - k * MESA_W
    lab_computo.append(mueble(f"MesaLabB_Pasillo_{k + 1}", "mesa_computo_doble", x, BZ_PAS + 0.31, 0, HUELLA_MESA))
for k in range(4):                                  # fondo de la U, contra la pared del fondo (+X)
    lab_computo.append(mueble(f"MesaLabB_Fondo_{k + 1}", "mesa_computo_doble", BX1 - 0.31,
                              BZC + (k - 1.5) * MESA_W, -90, HUELLA_MESA))
det("Pizarra_LabComputo", "pizarra", LX0, BZC + 0.6, 90, TAR_ALTO)
det("Proyector_LabComputo", "proyector", LX0 + 3.0, BZC + 0.6)
det("VentiladorPieLabB", "ventilador_pie", LX0 + 0.45, BZC + 2.4, 90, TAR_ALTO)
for i, fx in enumerate((0.2, 0.5, 0.8)):
    for k, dz in enumerate((-2.4, 0.0, 2.4)):
        det(f"Fluorescente_LabB_{i}_{k}", "fluorescente", LX0 + fx * (BX1 - LX0), BZC + dz, 90)

# Canaletas con tomacorrientes a lo largo de las paredes de aulas y laboratorios (video IMG_2385)
for amb in ambientes:
    if amb["nombre"] not in ("Aula2_Info2", "Aula3_Info3", "Aula5_Info5", "LaboratorioA_314", "LaboratorioC_318",
                             "LaboratorioComputo"):
        continue
    x0_, z0_, x1_, z1_ = amb["rect"]
    for zpar, rumbo in ((z0_ + T / 2, 0), (z1_ - T / 2, 180)):
        # vanos que llegan al piso en ESA pared (puertas, vanos): ahí no va canaleta (antes cruzaba la puerta)
        vanos = [(m["desde"][0] + o["pos"] - 0.15, m["desde"][0] + o["pos"] + o["ancho"] + 0.15)
                 for m in muros if abs(m["desde"][1] - m["hasta"][1]) < 1e-6 and abs(m["desde"][1] - zpar) < T
                 for o in m["aberturas"] if o["y0"] < 0.05]
        n = int((x1_ - x0_ - 0.6) // 1.5)
        for k in range(n):
            xc = x0_ + 0.3 + 0.75 + 1.5 * k
            if any(a_ < xc + 0.75 and xc - 0.75 < b_ for a_, b_ in vanos):
                continue
            det(f"Canaleta_{amb['nombre']}_{rumbo}_{k}", "canaleta", round(xc, 3), round(zpar, 3), rumbo)

# Dirección de Escuela (fotos de DIRECCION DE ESCUELA y video IMG_1892, 30/11). Se entra por el Hall 321
# al pasaje 322; a la derecha, las puertas de la Dirección y del Cubículo; a la izquierda, las del baño
# de docentes y del depósito. La oficina del director no se ve en las fotos (puerta cerrada): no se
# amuebla. Sí se modelan los carteles de papel de las puertas y los muebles guardados al fondo.
# En el video esas puertas están cerradas: se dejan casi cerradas (15°) para que los carteles se lean.
CARTELES_PASAJE = {   # (muro, posición de la puerta): carteles [foto, ancho, alto, altura del centro]
    ("PasajeDireccion", 2.719): {"carteles_hoja": [["cartel_direccion", 0.26, 0.20, 1.55]], "aforo": True, "abierta": 15.0},
    ("PasajeDireccion", 3.75): {"carteles_hoja": [["cartel_cubiculo", 0.30, 0.112, 1.60]], "abierta": 15.0},
    ("PasajeDeposito_Banio", 0.047): {"carteles_hoja": [["cartel_banos", 0.21, 0.40, 1.50]], "abierta": 15.0},
}
for m in muros:
    for ab in m["aberturas"]:
        extra = CARTELES_PASAJE.get((m["nombre"], round(ab["pos"], 3)))
        if extra and ab["tipo"] == "puerta":
            ab.update(extra)
det("MueblesGuardados_Pasaje", "muebles_guardados", 14.062 - T / 2, (Z(Y_PASAJE0) + Z(Y_PASAJE1)) / 2, -90)


# ----------------------------------------------------------------------------------------------
# PISOS 1 y 2: de sus PLANOS DE EVACUACIÓN (SE-FM-1.2.11-a y -b, 2018; ver pisos12.py). El edificio
# mide ~77.5 m; el 3ro (Informática) ocupa los primeros 49.36 m y el resto es azotea. Hall central
# (x = 38.67-42.33) con salida a ambos lados en el 1ro y a la pasarela en el 2do; Escalera 02 al oeste.
# De las fotos y videos del 28/11 se conserva lo que el plano no dibuja en detalle:
#  - Bajo la terraza del 3ro está el BLOQUE DE INGRESO de ladrillo (foto de la fachada). 1er piso:
#    puerta de madera de dos hojas y ventana angosta con reja; 2do: ventana angosta y ventana ancha.
#    En ambos pisos el paso de la escalera queda abierto bajo la viga (IMG_1963 e IMG_2002).
#  - Tuberías bajo el techo del pasillo y plafones cuadrados en vez de fluorescentes.
import copy
XB0, XB1 = X_SAL, X_ING                                 # bloque de ingreso: debajo de la terraza
ZB0, ZB1 = Z_TER_I, Z_TER_D
S_PUERTA = round(ZB1 - 0.80, 3)                        # puerta centrada en el eje del pasillo (z = 0)
S_ANGOSTA = round(ZB1 + 2.0, 3)                        # ventana angosta en z = -2.0 (izquierda desde afuera)

def muro_bloque(nombre, desde, hasta, aberturas=(), material="ladrillo"):
    return {"nombre": nombre, "desde": desde, "hasta": hasta, "alto": H, "espesor": T,
            "material": material, "aberturas": list(aberturas)}

def bloque_ingreso(piso):
    if piso == 1:
        frente = [dict(_ab(S_PUERTA, 1.60, "puerta", 0.0, 2.91),
                       alto_hoja=2.13, hojas=2, sobre="reja", abierta=90.0, abre=1.0),
                  _ab(S_ANGOSTA, 0.45, "reja", 0.60, 2.70)]
    else:
        frente = [_ab(S_PUERTA - 0.20, 2.00, "ventana", 0.90, 2.60), _ab(S_ANGOSTA, 0.45, "ventana", 0.60, 2.70)]
    # El descanso comunica con el hall en todo el ancho, debajo de la viga.
    paso = _ab(0.0, XB1 - XB0, "vano", 0.0, H - 0.45)
    # Ladrillo por fuera y tarrajeo crema por dentro (IMG_2002 a los 100 s, IMG_1970 a los 112 s)
    return [dict(muro_bloque("BloqueIngreso_Frente", [XB0, ZB1], [XB0, ZB0], frente),
                 revestimiento="pared", lado_revestimiento=1.0),
            dict(muro_bloque("BloqueIngreso_Der", [XB0, ZB1], [XB1, ZB1]),
                 revestimiento="pared", lado_revestimiento=-1.0),
            muro_bloque("BloqueIngreso_Izq", [XB0, ZB0], [XB1, ZB0], [paso], material="pared")]

# franja de concreto crema en el borde de la losa, alrededor del bloque (por fuera)
FRANJA = [{"nombre": "BloqueIngreso_Franja", "caja": [XB0 - 0.12, H - 0.45, ZB0 - 0.12, XB0 + 0.12, H, ZB1 + 0.12]}]

def detalles_pasillo_inferior():
    lista = []
    for i in range(21):                                # cada 3.5 m a lo largo del pasillo (77 m)
        x = 5.0 + 3.5 * i
        lista.append({"nombre": f"Tuberia_{i}", "tipo": "tuberia", "pos": [x, round(Z_DER - 0.35, 3)],
                      "y": 0.0, "rumbo": 0})
        lista.append({"nombre": f"Plafon_{i}", "tipo": "plafon", "pos": [x, 0.0], "y": 0.0, "rumbo": 0})
    return lista

# --- Distribución de los pisos 1 y 2: de SUS planos de evacuación (pisos12.py) ---
import pisos12
from laboratorios import amoblar_laboratorios
from pisos12 import X_HALL0, X_HALL1
COL_12, VIG_12 = pisos12.columnas_y_vigas()
P2, P1 = pisos12.piso2(), pisos12.piso1()
# Fotos IMG_2419–2465: madera de tablas, vidrio superior con reja o persiana
# y, en las dobles del segundo piso, una mirilla por hoja. Se conserva el vano del plano.
for nivel, distribucion in ((1, P1), (2, P2)):
    for muro in distribucion.muros:
        if not muro["nombre"].startswith("MuroPasillo"):
            continue
        for ab in muro["aberturas"]:
            if ab["tipo"] != "puerta":
                continue
            doble = ab["ancho"] >= 1.20
            ab.update(alto_hoja=2.13, y1=2.86 if nivel == 1 else 2.95,
                      hojas=2 if doble else 1, abierta=75.0,
                      sobre="reja" if doble else "persiana")
            if nivel == 2 and doble:
                # IMG_2451 y 2462 muestran puertas dobles con vidrio de lamas.
                x = muro["desde"][0] + ab["pos"]
                if 25 < x < 31 or 45 < x < 53:
                    ab["sobre"] = "persiana"
                ab["ventanita"] = [0.16, 0.36, 1.55]
                ab["aforo"] = True
# 2do piso: el hall central da a la PASARELA exterior (lado -Z) que va a los otros pabellones
# (videos IMG_2007 y VID_..._155912; vista aérea: perpendicular al edificio, ~20 m, ~3.5 m de ancho).
H2_X0, H2_X1 = X_HALL0 + T / 2, X_HALL1 - T / 2
centro_pasarela = round((H2_X0 + H2_X1) / 2, 3)
tramo_pabellon_ii = {"origen": [centro_pasarela, Z(YI)], "ancho": round(H2_X1 - H2_X0, 3),
                    "largo": LARGO, "alto": H}

HALL = {"nombre": "HallBloqueIngreso", "rect": [XB0, ZB0, XB1, ZB1]}

def detalles_pasillo_p2(piso):
    """Pasillo del 2do piso (212 fotos de SEGUNDO PISO, 27-30/11): extintores con su cartel, flechas de
    SALIDA hacia la Escalera 01 o la 02 (la más cercana), luces de emergencia y tachos rojos, cada ~7 m,
    en los tramos de muro LIBRES (sin puerta ni pilastra) de los muros del pasillo; el letrero
    "2° PISO" con el aforo de 102 junto al ingreso (IMG_1960)."""
    lista, k = [], 0
    for m in piso.muros:
        if not m["nombre"].startswith("MuroPasillo"):
            continue
        der = m["desde"][1] > 0
        z, rumbo = (Z_DER, 180) if der else (Z_IZQ, 0)
        ocupado = [(m["desde"][0] + o["pos"] - 0.15, m["desde"][0] + o["pos"] + o["ancho"] + 0.15) for o in m["aberturas"]]
        ocupado += [(e - 0.35, e + 0.35) for e in pisos12.EJES]
        x0, x1 = m["desde"][0] + 1.0, m["hasta"][0] - 1.0
        libres = lambda a, b: all(b < u or a > v for u, v in ocupado)
        x = x0
        while x < x1:
            if libres(x - 0.40, x + 0.40):
                tipo = ("extintor", "cartel_salida", "luz_emergencia", "tacho")[k % 4]
                zz = z - (0.25 if der else -0.25) if tipo == "tacho" else z
                lista.append({"nombre": f"P2_{tipo}_{k}", "tipo": tipo, "pos": [round(x, 3), round(zz, 3)], "y": 0.0, "rumbo": rumbo})
                k += 1
                x += 7.0
            else:
                x += 0.25
    lista.append({"nombre": "Letrero2doPiso", "tipo": "letrero_piso2_fm", "pos": [X_ING + 0.45, Z_IZQ], "y": 0.0, "rumbo": 0})
    # IMG_2442: panel FICBA apoyado contra el muro, debajo de la señal de salida.
    lista.extend([
        {"nombre": "PanelFeriaFICBA", "tipo": "panel_feria_ficba", "pos": [16.25, Z_IZQ], "rumbo": 0},
        {"nombre": "SalidaSobreFICBA", "tipo": "cartel_salida", "pos": [16.0, Z_IZQ], "rumbo": 0},
    ])
    return lista

CONSERVAR = ["Torre_Frente", "Torre_Fondo", "CajaEscalera01"]   # la caja de la Escalera 01 es la misma
pisos_inferiores = [
    {"nombre": "Piso2", "nivel": 2, "elevacion": H, "escalera": True, "hay_piso_abajo": True,
     "conservar": CONSERVAR, "ambientes": [HALL] + P2.ambientes,
     "muros": bloque_ingreso(2) + P2.muros, "columnas": COL_12,
     "vigas": VIG_12 + FRANJA,
     "detalles": detalles_pasillo_inferior() + detalles_pasillo_p2(P2)},
    {"nombre": "Piso1", "nivel": 1, "elevacion": 0.0, "escalera": False, "hay_piso_abajo": False,
     "conservar": CONSERVAR, "ambientes": [HALL] + P1.ambientes,
     "muros": bloque_ingreso(1) + P1.muros, "columnas": COL_12, "vigas": VIG_12 + FRANJA,
     "detalles": detalles_pasillo_inferior()},
]

# Puestos en los espacios de enseñanza de los planos. Dos filas de dos, con paso a los lados.
salas_con_estudiantes = (
    ("LabMateriales241", "LabElectronica237", "LabOpticaTeorica229"),
    ("LabProduccion110", "Lab103_Fotonica", "Laboratorio_E"),
)
modelos_estudiantes = ("javier", "pesantes", "kytzia", "jackeline")
for piso, salas in zip(pisos_inferiores, salas_con_estudiantes):
    piso["personas"] = []
    piso["mobiliario"] = []
    for sala in salas:
        x0, z0, x1, z1 = next(a["rect"] for a in piso["ambientes"] if a["nombre"] == sala)
        cx, cz = (x0 + x1) / 2, (z0 + z1) / 2
        for i, (dx, dz) in enumerate(((-0.68, -0.82), (0.68, -0.82), (-0.68, 0.82), (0.68, 0.82))):
            x, z = round(cx + dx, 3), round(cz + dz, 3)
            piso["mobiliario"].append({"nombre": f"Carpeta_{sala}_{i + 1}", "tipo": "carpeta", "pos": [x, z]})
            # Los pies van detrás del tablero. El clip Sentada mueve la cadera hacia el asiento.
            piso["personas"].append({"avatar": modelos_estudiantes[i], "animacion": "Sentada",
                                     "pos": [x, round(z + 0.12, 3)], "rumbo": 180.0})

    amoblar_laboratorios(piso, mueble)

# La caja de la escalera termina en el 3er piso (el edificio tiene 3 pisos, sin 4to ni caseta en el
# techo): se tapa con una losa a la altura del techo. Solo en el 3ro ("quitar" en los pisos 1 y 2,
# porque ahí esa losa taparía el hueco de la escalera del piso de arriba).
# Fachadas largas (video IMG_2007, foto de la fachada): franja de concreto crema en el borde de cada
# losa y columnas crema en los ejes que separan los paños de ladrillo. Sobresalen 6 cm del ladrillo.
# Son "vigas" (cajas de "pared"): se repiten en los pisos 1 y 2 igual que las del pasillo.
SAL_F = 0.06
for lado, zf, s in (("Der", Z(YD), 1), ("Izq", Z(YI), -1)):
    zin, zout = sorted([zf + s * (T / 2), zf + s * (T / 2 + SAL_F)])
    vigas.append({"nombre": f"FranjaFachada{lado}", "caja": [X_ING, H - 0.45, zin, X(XFIN) + T / 2, H, zout]})
    for i, xp in enumerate(EJES_X):
        vigas.append({"nombre": f"ColumnaFachada{lado}_{i}",
                      "caja": [round(X(xp) - 0.18, 3), 0.0, zin, round(X(xp) + 0.18, 3), H - 0.45, zout]})
vigas.append({"nombre": "FranjaFachadaFondo", "caja": [X(XFIN) + T / 2, H - 0.45, Z(YI) - T / 2 - SAL_F,
                                                       X(XFIN) + T / 2 + SAL_F, H, Z(YD) + T / 2 + SAL_F]})

# Losa del techo del 3er piso, sobre todo el cuerpo del edificio (no sobre la terraza ni la torre).
# La app la oculta cuando la cámara está encima (nombre "TechoAzotea"), para ver la simulación.
vigas.append({"nombre": "TechoAzotea", "caja": [X_ING, H, Z(YI) - T / 2, X(XFIN) + T / 2, H + 0.15, Z(YD) + T / 2],
              "material": "techo"})
# AZOTEA OESTE del 3er piso (plano del 3ro y fotos de "TERCER PISO PARTE TRASERA", IMG_1971-1992):
# de x = 49.36 (fin de Informática) a la fachada oeste. Piso de pastelero sobre la losa, parapeto de
# 1 m, jardinera con flores en el borde sur, varillas de fierro en los ejes de columnas, la caseta del
# ascensor (cuadrado del plano) y un cobertizo techado al fondo (rectángulo con X del plano, lado +Z).
# La ESCALERA 02 sube hasta aquí (caja de mayólica, puerta de reja a la azotea: IMG_1978); es el
# reflejo en espejo de la 01.
XO = pisos12.X_OESTE + T / 2
XE0, ZE0 = pisos12.X_ESC02, pisos12.Z_ESC02           # caja de la Escalera 02 (ejes de sus muros)
ESC02 = pisos12.escalera02(escaleras[0])
escaleras.append(ESC02)                               # se dibuja desde el 3ro hasta el 1ro (y el 2do la copia)
hx0, hz0, hx1, hz1 = ESC02["hueco"]
ZN, ZS = Z(YD) + T / 2, Z(YI) - T / 2                 # bordes de la losa
for nombre, caja_ in (("AzoteaLosa_E", [X(XFIN), -0.15, ZS, hx0, -0.01, ZN]),    # losa con el hueco de la escalera
                      ("AzoteaLosa_O", [hx1, -0.15, ZS, XO, -0.01, ZN]),
                      ("AzoteaLosa_N", [hx0, -0.15, hz1, hx1, -0.01, ZN]),
                      ("AzoteaLosa_S", [hx0, -0.15, ZS, hx1, -0.01, hz0])):
    vigas.append({"nombre": nombre, "caja": caja_, "material": "techo"})
XI0 = XE0 - T / 2                                     # cara este de la caja de la escalera
for nombre, caja_ in (("AzoteaPiso_E", [X(XFIN) + T / 2, -0.01, ZS, XI0, 0.005, ZN]),   # pastelero, fuera de la caja
                      ("AzoteaPiso_N", [XI0, -0.01, -1.875 + T / 2, XO, 0.005, ZN]),
                      ("AzoteaPiso_S", [XI0, -0.01, ZS, XO, 0.005, ZE0 - T / 2])):
    vigas.append({"nombre": nombre, "caja": caja_, "material": "pastelero"})
vigas.append({"nombre": "Escalera02_Llegada", "caja": [hx0, -0.01, hz1, hx1, 0.005, -1.875 - T / 2], "material": "granito"})
for nombre, caja_ in (("ParapetoAzotea_N", [X(XFIN) + T / 2, 0.005, Z(YD) - 0.03, XO, 1.0, ZN]),
                      ("ParapetoAzotea_S", [X(XFIN) + T / 2, 0.005, ZS, XO, 1.0, Z(YI) + 0.03]),
                      ("ParapetoAzotea_O1", [XO - 0.15, 0.005, -1.875 + T / 2, XO, 1.0, Z(YD) - 0.03]),
                      ("ParapetoAzotea_O2", [XO - 0.15, 0.005, Z(YI) + 0.03, XO, 1.0, ZE0 - T / 2])):
    vigas.append({"nombre": nombre, "caja": caja_, "material": "parapeto"})
# Caja de la Escalera 02 en el 3ro: ladrillo por fuera y mayólica por dentro; hacia la azotea (este)
# la puerta de reja con una ventana al lado; techo a la altura del piso.
def muro_esc02(nombre, desde, hasta, lado, aberturas=()):
    return {"nombre": nombre, "desde": desde, "hasta": hasta, "alto": H, "espesor": T, "material": "ladrillo",
            "revestimiento": "mayolica", "lado_revestimiento": lado, "aberturas": list(aberturas)}
# En ESPEJO de la caja de la 01 (Torre_LadoTerraza): la reja de entrada y la ventana van en el muro
# NORTE (hacia la azotea), la reja junto a la esquina de afuera (aquí la oeste), tras un pilar de 0.5 m.
muros += [muro_esc02("Escalera02_Este", [XE0, -1.875], [XE0, ZE0], 1.0),
          muro_esc02("Escalera02_Sur", [XE0, ZE0], [pisos12.X_OESTE, ZE0], 1.0),
          muro_esc02("Escalera02_Oeste", [pisos12.X_OESTE, ZE0], [pisos12.X_OESTE, -1.875], -1.0),
          muro_esc02("Escalera02_Norte", [pisos12.X_OESTE, -1.875], [XE0, -1.875], -1.0,
                     [{**_ab(0.50, 1.00, "reja", 0.0, 2.40), "diseno": True, "direccion_abierta": [0, 1]}, _ab(1.90, 1.35, "ventana", 1.00, 2.40)])]
vigas.append({"nombre": "Escalera02_Techo", "caja": [XE0 - T / 2, H, ZE0 - T / 2, XO, H + 0.15, -1.875 + T / 2]})
# Caseta del ascensor (cuadrado del plano: x 585-638 px, y 822-875 px) y cobertizo del fondo
vigas.append({"nombre": "CasetaAscensor", "caja": [X(638), 0.005, Z(875), X(585), 2.60, Z(822)]})
X_COB = X(490)                                        # inicio del cobertizo (plano)
vigas.append({"nombre": "Cobertizo_Techo", "caja": [X_COB, 3.00, 0.0, XO, 3.12, ZN], "material": "calamina"})
for i, x in enumerate(e for e in pisos12.EJES if e >= X_COB - 0.1):
    for k, z in enumerate((0.3, Z(YD) - 0.3)):
        vigas.append({"nombre": f"Cobertizo_Poste_{i}_{k}", "caja": [x - 0.12, 0.005, z - 0.12, x + 0.12, 3.00, z + 0.12],
                      "material": "parapeto"})
for i, x in enumerate(np.arange(X(XFIN) + 2.0, XE0 - 2.0, 3.45)):       # jardinera a lo largo del borde sur
    det(f"Jardinera_{i}", "jardinera", x + 1.7, Z(YI) + 0.03, 0)
for i, x in enumerate(e for e in pisos12.EJES if X(XFIN) + 1 < e < X_COB - 1):
    for k, z in enumerate((1.875, -1.875)):
        det(f"Varillas_{i}_{k}", "varillas", x, z)
# Cara de la fachada del Lab C hacia la escalera: mayólica solo dentro de la caja (afuera es ladrillo)
vigas.append({"nombre": "MayolicaEscalera01_Este", "material": "mayolica",
              "caja": [X_ING - T / 2 - 0.025, 0.0, Z_TORRE + T / 2, X_ING - T / 2 - 0.005, H, Z_TER_I - T / 2]})
for p_ in pisos_inferiores:                          # y en los pisos 1 y 2 (allí ese muro sale del plano)
    p_["vigas"] = p_.get("vigas", []) + [dict(vigas[-1])]
vigas.append({"nombre": "Torre_Techo", "caja": [X_SAL - T / 2, H, Z_TORRE - T / 2, X_ING, H + 0.15, Z_TER_I + T / 2]})
# ----------------------------------------------------------------------------------------------
# RUTA DE BAJADA (navegación por los 3 pisos). La simulación de emergencia (fuego, humo, choques)
# corre en el 3er piso. Los agentes recorren la Escalera 01 y siguen por estos nodos
# (sistema del 3er piso: y = -H en el 2do, y = -2H en el 1ro) hasta una de
# las 3 SALIDAS REALES del edificio. Así hay rutas alternativas: si se bloquea la puerta principal,
# se sale hacia el patio del pabellón II tras bajar su escalera, o por la vidriera del hall lateral.
# Tipos: "paso" (bloqueable), "salida" (fin de la ruta), "lugar" (punto de paso no bloqueable).
XA = round(CAJA_ESC[0] + ESC_W / 2, 3)             # carril del tramo A (baja desde cada piso)
XB = round(CAJA_ESC[2] - ESC_W / 2, 3)             # carril del tramo B (llega a cada piso)
ZD = round(CAJA_ESC[1] + ESC_D / 2, 3)             # centro del descanso con ventana
Z_BORDE = Z_HUECO - ESC_N * ESC_H                  # inicio del descanso en los dos tramos
Z_GIRO_HALL = Z_TER_I + 0.40                       # cruce por el hall, a distancia de la baranda
BAJA_TRAMO = ESC_N * ESC_R                         # desnivel de un tramo
X_P2 = X_P1 = round((X_HALL0 + X_HALL1) / 2, 3)    # eje del hall central (pisos 1 y 2)
def nb(nombre, tipo, x, y, z): return {"nombre": nombre, "tipo": tipo, "pos": [round(x, 3), y, round(z, 3)]}
bajada = {"nodos": [
    nb("Vano escalera 2do piso", "paso", 0.75, -H, Z_GIRO_HALL + 0.35),
    nb("Hall de ingreso 2do piso", "lugar", 1.75, -H, -0.6),
    nb("Pasillo 2do piso (ingreso)", "lugar", X_ING + 1.5, -H, 0.0),
    nb("Pasillo 2do piso (hall pasarela)", "lugar", X_P2, -H, 0.0),
    nb("Mampara de la pasarela", "paso", X_P2, -H, Z(YI)),
    nb("Escalera 2do a 1er piso", "paso", XA, -H, Z_HUECO),
    nb("Fin tramo A hacia 1er piso", "lugar", XA, -H - BAJA_TRAMO, Z_BORDE),
    nb("Vano escalera 1er piso", "paso", 0.75, -2 * H, Z_GIRO_HALL + 0.35),
    nb("Hall de ingreso 1er piso", "lugar", 1.75, -2 * H, -0.6),
    nb("Puerta principal", "paso", X_SAL, -2 * H, 0.0),
    nb("Inicio de vereda", "lugar", X_SAL - 0.35, -2 * H - 0.11, 0.0),
    nb("SALIDA Puerta principal (1er piso)", "salida", X_SAL - 2.0, -2 * H - 0.11, 0.0),
    nb("Pasillo 1er piso (ingreso)", "lugar", X_ING + 1.5, -2 * H, 0.0),
    nb("Pasillo 1er piso (hall lateral)", "lugar", X_P1, -2 * H, 0.0),
    nb("Vidriera del hall lateral", "paso", X_P1, -2 * H, Z(YD)),
    nb("SALIDA Hall lateral (1er piso)", "salida", X_P1, -2 * H, Z(YD) + 2.0)],
  "aristas": [
    ["Llegada 2do piso", "Vano escalera 2do piso"], ["Vano escalera 2do piso", "Hall de ingreso 2do piso"],
    ["Hall de ingreso 2do piso", "Pasillo 2do piso (ingreso)"],
    ["Pasillo 2do piso (ingreso)", "Pasillo 2do piso (hall pasarela)"],
    ["Pasillo 2do piso (hall pasarela)", "Mampara de la pasarela"],
    ["Llegada 2do piso", "Escalera 2do a 1er piso"], ["Escalera 2do a 1er piso", "Fin tramo A hacia 1er piso"],
    ["Llegada 1er piso", "Vano escalera 1er piso"], ["Vano escalera 1er piso", "Hall de ingreso 1er piso"],
    ["Hall de ingreso 1er piso", "Puerta principal"], ["Puerta principal", "Inicio de vereda"],
    ["Inicio de vereda", "SALIDA Puerta principal (1er piso)"],
    ["Hall de ingreso 1er piso", "Pasillo 1er piso (ingreso)"],
    ["Pasillo 1er piso (ingreso)", "Pasillo 1er piso (hall lateral)"],
    ["Pasillo 1er piso (hall lateral)", "Vidriera del hall lateral"], ["Vidriera del hall lateral", "SALIDA Hall lateral (1er piso)"]]}
def agregar_tramo_b(piso, y_inicio, y_llegada):
    """Cruza el descanso, recorre el tramo B y gira en el rellano."""
    yd = y_inicio - BAJA_TRAMO
    nodos = [
        nb(f"Descanso lado A hacia {piso}", "lugar", XA, yd, ZD),
        nb(f"Descanso lado B hacia {piso}", "lugar", XB, yd, ZD),
        nb(f"Inicio tramo B hacia {piso}", "lugar", XB, yd, Z_BORDE),
        nb(f"Fin tramo B hacia {piso}", "lugar", XB, y_llegada, Z_HUECO),
        nb(f"Giro en rellano {piso}", "lugar", XB, y_llegada, Z_GIRO_HALL),
        nb(f"Llegada {piso}", "lugar", XA, y_llegada, Z_GIRO_HALL),
    ]
    bajada["nodos"].extend(nodos)
    bajada["aristas"].extend([a["nombre"], b["nombre"]] for a, b in zip(nodos, nodos[1:]))
    return nodos[0]["nombre"]

escaleras[0]["baja_a"] = agregar_tramo_b("2do piso", 0.0, -H)
bajada["aristas"].append(["Fin tramo A hacia 1er piso", agregar_tramo_b("1er piso", -H, -2 * H)])

# La ruta usa los mismos puntos de giro que la geometría del tramo. Maqueta local -> piso 3.
puntos_ii = puntos_bajada(tramo_pabellon_ii["ancho"], tramo_pabellon_ii["largo"], H)
x_ii, z_ii = tramo_pabellon_ii["origen"]
anterior = "Mampara de la pasarela"
for nombre, (x, y, z) in puntos_ii:
    tipo = "salida" if nombre.startswith("SALIDA ") else "lugar"
    bajada["nodos"].append(nb(nombre, tipo, x + x_ii, round(y - 2 * H, 3), z + z_ii))
    bajada["aristas"].append([anterior, nombre])
    anterior = nombre

# Letrero "Escuela Profesional de Informática - UNT" en el frente del parapeto de la terraza del
# 3ro, mirando hacia afuera (-X); en la foto baja hasta la franja de la losa. Va 1 cm DELANTE de la
# franja (que sale hasta XB0 - 0.12): si su placa quedara en ese mismo plano habría z-fighting.
det("LetreroEscuela", "letrero_escuela", XB0 - 0.13, 0.0, -90)

DEL_TECHO = {"fluorescente", "proyector", "ventilador_techo", "plafon", "tuberia"}
for d_ in detalles_ + [x for p in pisos_inferiores for x in p.get("detalles", [])]:
    if d_["tipo"] in DEL_TECHO:
        d_["y"] = round(d_.get("y", 0.0) + H - 3.0, 3)

# Proyección de la parte rígida a altura de un agente (medidas de detalles.py).
# [ancho X, fondo Z, centro Z], en el sistema local de cada modelo.
HUELLAS_DETALLE = {
    "banca": [1.20, 0.35, 0.195], "banca_larga": [2.00, 0.30, 0.17],
    "bidon_bandejas": [0.46, 0.35, 0.275], "botiquin": [0.30, 0.123, 0.0615],
    "canaleta": [1.50, 0.052, 0.026], "corcho": [0.90, 0.035, 0.0175],
    "dispensador": [0.56, 0.44, 0.26], "extintor": [0.264, 0.18, 0.09],
    "jardinera": [3.40, 0.60, 0.30], "maceta": [0.42, 0.42, 0.0],
    "malla": [1.90, 0.016, 0.008], "muebles_guardados": [0.75, 0.58, 0.29],
    "panel_feria_ficba": [2.13, 0.17, 0.085],
    "pizarra": [3.46, 0.13, 0.065], "tablero": [0.45, 0.121, 0.0605],
    "tacho": [0.40, 0.40, 0.0], "varillas": [0.28, 0.28, 0.0],
    "ventilador_pie": [0.50, 0.50, 0.0], "vitrina_bienestar": [1.20, 0.104, 0.052],
    "vitrina_escuela": [1.20, 0.104, 0.052], "vitrina_informatica": [1.40, 0.104, 0.052],
}

def separar_muebles(detalles):
    muebles, adornos = [], []
    for d in detalles:
        huella = HUELLAS_DETALLE.get(d["tipo"])
        if huella is None:
            adornos.append(d)
        else:
            muebles.append({**d, "huella": huella})
    return muebles, adornos

muebles_detalle, detalles_ = separar_muebles(detalles_)
for p in pisos_inferiores:
    muebles, p["detalles"] = separar_muebles(p.get("detalles", []))
    p["mobiliario"].extend(muebles)

# Mesas bajo los dos cobertizos de la fachada este, a la derecha del ingreso.
# Posiciones estimadas desde IMG_20261130_162916. La vereda del desalojo queda libre.
piso1 = next(p for p in pisos_inferiores if p["nombre"] == "Piso1")
for k, z in enumerate((3.38, 6.43), 1):
    piso1["mobiliario"].append(mueble(f"MesaExterior_{k}", "mesa_exterior", 2.22, z, -90,
                                     [1.56, 1.22, 0.0], y=-0.02))
    piso1["detalles"].append(mueble(f"CobertizoExterior_{k}", "cobertizo_exterior", 2.26, z, -90, y=-0.02))

datos = {
    "_aviso": "BORRADOR basado en el plano oficial de evacuación del 3er piso (UNT, SE-FM-1.2.11-c, esc. 1/100, "
              "ago. 2018). Distribución del plano; medidas convertidas con una escala PROVISIONAL "
              f"({S_PX_M} px/m). Calibrar con el ancho real del pasillo. Saliente del ingreso y pisos 1 y 2: "
              "fotos, videos y vista aérea del 28/11 (no figuran en el plano).",
    "fuente": {"plano": "SE-FM-1.2.11-c, 3er nivel, esc. 1/100, agosto 2018",
               "escala_px_por_m": S_PX_M, "ancho_pasillo_px": YPI - YPD,
               "ancho_pasillo_m": round((YPI - YPD) / S_PX_M, 2)},
    "unidades": "metros; X hacia adentro del pasillo desde la mampara, Y arriba, Z transversal; "
                "mirando a +X desde el ingreso: izquierda = -Z, derecha = +Z",
    "piso": {"nombre": "Piso3", "nivel": 3, "elevacion": 2 * H,
             "nota": "3er piso; elevación = 2 pisos x alto estimado. Pisos 1 y 2: ver pisos_inferiores."},
    "alto_piso": H, "espesor_muro": T, "alto_zocalo": ZOC,
    "ambientes": ambientes, "muros": muros, "barandas": barandas,
    "escaleras": escaleras, "columnas": columnas, "obstaculos": obstaculos,
    "tarimas": tarimas + tarimas_lab_a + tarimas_lab_c + tarimas_lab_b, "mobiliario": mobiliario + secretaria + lab_computo + lab_a + lab_c + cubiculos + efin + sala_prof + muebles_detalle, "personas": personas, "vigas": vigas, "detalles": detalles_, "techos": techos,
    "pisos_inferiores": pisos_inferiores,
    "bajada": bajada, "tramo_pabellon_ii": tramo_pabellon_ii,
    # Alrededor (vista aérea): áreas verdes y una vereda de concreto de 3 m frente al ingreso.
    "terreno": [{"nombre": "Terreno_Pasto", "rect": [-40.0, -45.0, 90.0, 40.0], "material": "pasto"},
                {"nombre": "Terreno_Vereda", "rect": [-12.0, -4.0, 0.0, 2.0], "material": "vereda", "y": -0.11, "paño": 0.92},
                {"nombre": "VeredaExterior", "rect": [-2.85, 2.0, 3.51, 10.05], "material": "vereda", "y": -0.11, "paño": 0.92},
                {"nombre": "PlataformaMesas", "rect": [0.87, 1.96, 3.49, 9.36], "material": "vereda", "y": -0.02, "paño": 0.84},
                {"nombre": "VeredaLateral", "rect": [3.516, 9.609, 48.0, 11.40], "material": "vereda", "y": -0.11, "paño": 0.96}],
}
json.dump(datos, open("edificio_borrador.json", "w", encoding="utf-8"), ensure_ascii=False, indent=2)
print(len(muros), "muros,", len(ambientes), "ambientes; pasillo",
      datos["fuente"]["ancho_pasillo_m"], "m; largo", X(XFIN), "m")
