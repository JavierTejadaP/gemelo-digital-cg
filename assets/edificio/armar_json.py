# Arma edificio_borrador.json a partir del PLANO OFICIAL DE EVACUACIÓN del 3er piso
# (UNT - Dirección de Calidad Universitaria, plano SE-FM-1.2.11-c, esc. 1/100, agosto 2018),
# digitalizado en píxeles de la foto del plano y convertido a metros con UNA escala.
#
# CALIBRACIÓN: S_PX_M = píxeles por metro en la foto del plano. Valor provisional estimado con el
# mobiliario dibujado (paso entre filas de carpetas ≈ 0.95–1.0 m ≈ 21 px). Cuando midas con wincha
# el ancho del pasillo (en el plano mide 80 px), usa S_PX_M = 80 / ancho_medido y vuelve a ejecutar.
import json

S_PX_M = 80 / 3.75   # px/m: el pasillo mide 80 px en el plano y 3.75 m con wincha (2026-11-18)
X_MAMPARA = 1845     # x (px) de la mampara de ingreso en la foto del plano
Y_EJE = 908          # y (px) del eje del pasillo
H = 3.0              # alto de piso a techo (estimado)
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
muro_h("MuroPasilloDer", YPD, XFIN, XV + 75, [
    (982, 1015, "puerta"), puerta_aula(X_DIV_35), puerta_aula(X_DIV_32),
    puerta_aula(X_DIV_DIR), (1668, 1695, "puerta")])
muro_h("MuroPasilloIzq", YPI, XFIN, XV, [
    (922, 938, "puerta"), (997, 1013, "puerta"), (1025, 1042, "puerta"), (1100, 1117, "puerta"),
    (1153, 1170, "vano"), (1175, 1192, "puerta"), (1250, 1267, "puerta"), (1523, 1540, "puerta"),
    (1598, 1615, "puerta"), (1622, 1638, "puerta")])
muro_v("MuroEFIN", 867, YPD, YPI, [(928, 946, "puerta")])                 # cierra el fondo del pasillo
# --- Ingreso
muro_v("MamparaIngreso", X_MAMPARA, YPD, YPI, [(887, 926, "vano")], material="vidrio")
# --- Caja de la Escalera 01 (325): vano desde el vestíbulo + reja hacia la terraza (fotos 360)
muro_h("CajaEscalera01_Pasillo", YPI, XV, X_MAMPARA, [(1790, 1825, "vano")])
muro_v("CajaEscalera01_Reja", X_MAMPARA, YPI, YI, [(952, 985, "reja", 0.0, 2.4), (995, 1035, "reja")],
       material="ladrillo")
muro_v("CajaEscalera01_LabC", XV, YPI, YI)
# --- Divisiones fila derecha (aulas y dirección)
for nombre, xp in (("DivLabComputo_Aula5", 1020), ("DivAula5_Aula3", X_DIV_35),
                   ("DivAula3_Aula2", X_DIV_32), ("DivAula2_Direccion", 1545)):
    muro_v(nombre, xp, YD, YPD)
muro_v("DivCubiculo_Direccion", 1617, YD, 815)
muro_h("PasajeDireccion", 815, 1545, 1695, [(1598, 1615, "puerta"), (1620, 1637, "puerta")])
muro_v("DivHall_OfSecDireccion", 1695, YD, YPD, [(815, 832, "puerta")])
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
muro_h("FachadaIzq", YI, XFIN, X_MAMPARA, [(810, 925, "ventana"), (955, 1005, "ventana"), (1035, 1160, "ventana"),
                                            (1185, 1235, "ventana"), (1265, 1450, "ventana"), (1485, 1530, "ventana"),
                                            (1560, 1605, "ventana"), (1640, 1750, "ventana")], material="ladrillo")
muro_v("FachadaFondo", XFIN, YD, YI, material="ladrillo")

ambientes = [
    rect("Vestibulo", XV, YPD, X_MAMPARA, YPI),
    rect("Pasillo", 867, YPD, XV, YPI),
    rect("EFIN_ServicioTecnico", XFIN, YPD, 867, YPI),
    rect("CajaEscalera01", XV, YPI, X_MAMPARA, YI),
    # fila derecha (+Z)
    rect("LaboratorioComputo", XFIN, YD, 1020, YPD),
    rect("Aula5_Info5", 1020, YD, X_DIV_35, YPD),
    rect("Aula3_Info3", X_DIV_35, YD, X_DIV_32, YPD),
    rect("Aula2_Info2", X_DIV_32, YD, X_DIV_DIR, YPD),
    rect("Cubiculo", 1545, YD, 1617, 815),
    rect("DireccionInformatica", 1617, YD, 1695, 815),
    rect("Pasaje322_Hall321", 1545, 815, 1695, YPD),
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
    # exterior (NO está en el plano: sale de las fotos 360; medir)
    {"nombre": "TerrazaIngreso_CONFIRMAR", "rect": [-4.0, Z(1035), 0.0, Z(780)]},
    {"nombre": "TerrazaLateral_CONFIRMAR", "rect": [0.0, Z(YPD), X(XV), Z(YD)]},
]

zt_i, zt_d = Z(1035), Z(780)
barandas = [
    {"nombre": "BarandaTerrazaFrente", "desde": [-4.0, zt_i], "hasta": [-4.0, zt_d]},
    {"nombre": "BarandaTerrazaIzq", "desde": [-4.0, zt_i], "hasta": [0.0, zt_i]},
    {"nombre": "BarandaTerrazaDer", "desde": [-4.0, zt_d], "hasta": [0.0, zt_d]},
    {"nombre": "BarandaLateral", "desde": [0.0, zt_d], "hasta": [0.0, Z(YD)]},
    {"nombre": "BarandaLateralFondo", "desde": [0.0, Z(YD)], "hasta": [X(XV), Z(YD)]},
]

escaleras = [
    {"nombre": "Escalera01_325", "inicio": [round(X(1808), 3), Z(YPI) - 0.3], "direccion": [0, -1], "ancho": 2.6,
     "peldanos": 18, "contrahuella": 0.167, "huella": 0.28, "salida": True,
     "nota": "única escalera interior del plano; todas las flechas de evacuación van hacia ella"},
    {"nombre": "EscaleraExterior_CONFIRMAR", "inicio": [round(X(XV) - 0.9, 3), Z(YPD) + 0.4], "direccion": [0, 1],
     "ancho": 1.4, "peldanos": 18, "contrahuella": 0.167, "huella": 0.28, "salida": True,
     "nota": "vista en las fotos 360 (baja junto a la fachada); NO figura en el plano: confirmar en campo"},
]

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
    # equipos del plano (extintores y gabinete contra incendio junto al pasillo)
    obst("Extintor_1", 970, YPD, [0.2, 0.6, 0.2], "rojo", -0.2),
    obst("GabineteIncendio", 1262, YPD, [0.8, 1.2, 0.25], "rojo", -0.2),
    obst("Extintor_2", 1068, YPI, [0.2, 0.6, 0.2], "rojo", 0.2),
    obst("Extintor_3", 1387, YPI, [0.2, 0.6, 0.2], "rojo", 0.2),
    obst("Ducto308", 893, 992, [53 / S_PX_M, H, 80 / S_PX_M], "pared"),       # recuadro dentro de 308
    # de las fotos de la mampara (vestíbulo) y la terraza
    {"nombre": "ExtintorVestibulo", "centro": [0.4, Z(YPI) + 0.15], "tam": [0.2, 0.6, 0.2], "material": "rojo"},
    {"nombre": "TachoVestibulo", "centro": [0.3, Z(YPI) + 0.5], "tam": [0.45, 0.8, 0.45], "material": "verde"},
    {"nombre": "MaceteroTerraza1", "centro": [-0.6, Z(YPD) - 0.6], "tam": [0.5, 0.75, 0.5], "material": "barro"},
    {"nombre": "MaceteroTerraza2", "centro": [-0.6, Z(YPD) - 1.2], "tam": [0.5, 0.75, 0.5], "material": "barro"},
]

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
    for f in range(FILAS):
        for k in range(COLUMNAS):
            z = zc + (k - (COLUMNAS - 1) / 2) * PASO_COL
            mobiliario.append({"nombre": f"Carpeta_{nombre}_{f + 1}_{k + 1}", "tipo": "carpeta",
                               "pos": [round(x0 + f * PASO_FILA, 3), round(z, 3)], "y": 0.0, "rumbo": 90})

amoblar("Info2", X_DIV_DIR, X_DIV_32, True)
amoblar("Info3", X_DIV_32, X_DIV_35, False)
amoblar("Info5", X_DIV_35, 1020, True)

datos = {
    "_aviso": "BORRADOR basado en el plano oficial de evacuación del 3er piso (UNT, SE-FM-1.2.11-c, esc. 1/100, "
              "ago. 2018). Distribución del plano; medidas convertidas con una escala PROVISIONAL "
              f"({S_PX_M} px/m). Calibrar con el ancho real del pasillo. Terraza y escalera exterior salen de "
              "fotos 360 (no figuran en el plano).",
    "fuente": {"plano": "SE-FM-1.2.11-c, 3er nivel, esc. 1/100, agosto 2018",
               "escala_px_por_m": S_PX_M, "ancho_pasillo_px": YPI - YPD,
               "ancho_pasillo_m": round((YPI - YPD) / S_PX_M, 2)},
    "unidades": "metros; X hacia adentro del pasillo desde la mampara, Y arriba, Z transversal; "
                "mirando a +X desde el ingreso: izquierda = -Z, derecha = +Z",
    "piso": {"nombre": "Piso3", "nivel": 3, "elevacion": 2 * H,
             "nota": "3er piso; elevación = 2 pisos x alto estimado. Pisos 1 y 2 no modelados."},
    "alto_piso": H, "espesor_muro": T, "alto_zocalo": ZOC,
    "ambientes": ambientes, "muros": muros, "barandas": barandas,
    "escaleras": escaleras, "columnas": columnas, "obstaculos": obstaculos,
    "tarimas": tarimas, "mobiliario": mobiliario,
}
json.dump(datos, open("edificio_borrador.json", "w", encoding="utf-8"), ensure_ascii=False, indent=2)
print(len(muros), "muros,", len(ambientes), "ambientes; pasillo",
      datos["fuente"]["ancho_pasillo_m"], "m; largo", X(XFIN), "m")
