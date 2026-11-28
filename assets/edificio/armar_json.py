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
# Franja de ventanas altas sobre los muros del pasillo, también encima de las puertas
# (fotos 27/11: IMG_..._150251, 151020-151034, 151307). Alturas estimadas tomando el zócalo (1.20 m) como escala.
FRANJA_VIDRIO = [2.20, 2.75]
for m in muros:
    if m["nombre"] in ("MuroPasilloDer", "MuroPasilloIzq"):
        m["franja_vidrio"] = FRANJA_VIDRIO
muro_v("MuroEFIN", 867, YPD, YPI, [(928, 946, "puerta")])                 # cierra el fondo del pasillo
# --- Ingreso
muro_v("MamparaIngreso", X_MAMPARA, YPD, YPI, [(887, 926, "vano")], material="vidrio")
# --- Caja de la Escalera 01 (325): vano desde el vestíbulo + reja hacia la terraza (fotos 360)
# Muros interiores de la caja forrados de mayólica naranja (fotos 27/11: IMG_..._154029, 154043, 154116)
muro_h("CajaEscalera01_Pasillo", YPI, XV, X_MAMPARA, [(1790, 1825, "vano")], material="mayolica")
muro_v("CajaEscalera01_Reja", X_MAMPARA, YPI, YI, [(952, 985, "reja", 0.0, 2.4), (995, 1035, "reja")],
       material="ladrillo")
muro_v("CajaEscalera01_LabC", XV, YPI, YI, material="mayolica")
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
                                            (1560, 1605, "ventana"), (1640, 1750, "ventana"),
                                            (1778, 1837, "ventana", 0.0, 2.20)],   # sobre el descanso de la escalera
       material="ladrillo")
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

# Escalera 01 de ida y vuelta (fotos 28/11, IMG_1934-1951): desde el 3er piso baja el tramo A hacia
# la fachada, descanso con ventana, y el tramo B vuelve al 2do piso. Caja interior de la escalera:
CAJA_ESC = [round(X(X_MAMPARA) + T / 2, 3), round(Z(YI) + T / 2, 3), round(X(XV) - T / 2, 3), round(Z(YPI) - T / 2, 3)]
ESC_N, ESC_R, ESC_H, ESC_W, ESC_D = 9, 0.167, 0.28, 1.50, 1.50   # peldaños por tramo, contrahuella,
                                                                  # huella, ancho de tramo, fondo del descanso
Z_HUECO = round(CAJA_ESC[1] + ESC_D + ESC_N * ESC_H, 3)          # donde empieza a bajar el tramo A
escaleras = [
    {"nombre": "Escalera01_325", "forma": "U", "caja": CAJA_ESC, "descanso": ESC_D,
     "hueco": [CAJA_ESC[0], CAJA_ESC[1], CAJA_ESC[2], Z_HUECO],
     # Para la navegación: el agente entra al tramo A y "sale" al llegar al descanso
     "inicio": [round(CAJA_ESC[2] - ESC_W / 2, 3), Z_HUECO], "direccion": [0, -1], "ancho": ESC_W,
     "peldanos": ESC_N, "contrahuella": ESC_R, "huella": ESC_H, "salida": True,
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
    # gabinete contra incendio del plano, junto al pasillo
    obst("GabineteIncendio", 1262, YPD, [0.8, 1.2, 0.25], "rojo", -0.2),
    obst("Ducto308", 893, 992, [53 / S_PX_M, H, 80 / S_PX_M], "pared"),       # recuadro dentro de 308
]

# Techo de calamina sobre la terraza del ingreso (IMG_1907-1925): del muro (x = 0) hacia afuera,
# un poco inclinado. Alturas estimadas con la mampara (puerta de 2.13 m) como escala.
techos = [{"nombre": "TechoTerrazaIngreso", "rect": [-4.0, Z(1035), 0.0, Z(780)], "alto": [3.25, 3.55]}]

# ----------------------------------------------------------------------------------------------
# Vigas del techo (fotos del pasillo): una a lo ancho del pasillo sobre cada eje de pilastras,
# de 25 cm de ancho y 45 cm de peralte (estimado), de cara a cara de los muros del pasillo.
Z_DER, Z_IZQ = Z(YPD) - T / 2, Z(YPI) + T / 2      # caras de los muros del pasillo (lado pasillo)
vigas = [{"nombre": f"Viga_{i}", "caja": [round(X(xp) - 0.125, 3), 2.55, Z_IZQ, round(X(xp) + 0.125, 3), H, Z_DER]}
         for i, xp in enumerate(EJES_X)]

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
der("VitrinaEscuela", "vitrina_escuela", 9.76)
der("PlanoEvacuacion", "plano_evacuacion", 8.75)
det("Maceta_1", "maceta", 9.0, Z_DER - 0.35)
der("Reloj", "reloj", 5.0)
det("Tacho_1", "tacho", 6.5, Z_DER - 0.25)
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
izq("ExtintorVestibulo", "extintor", 0.4)
det("TachoVestibulo", "tacho", 0.3, Z_IZQ + 0.45)
det("Tacho_2", "tacho", 26.8, Z_IZQ + 0.25)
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
                  ("promo_turing", 7.66), ("promo_jobs", 8.36), ("promo_knuth", 9.15)):
    izq("Placa_" + nombre, nombre, x)
izq("BancaLarga_1", "banca_larga", 5.20)
izq("BancaLarga_2", "banca_larga", 8.45)
# Fluorescentes del pasillo, a lo largo del eje
for i in range(14):                                  # cada 3.5 m desde x = 1.8 hasta 47.3
    det(f"Fluorescente_Pasillo_{i}", "fluorescente", 1.8 + 3.5 * i, 0.0)
# Terraza de ingreso: macetas (fotos 360)
det("MaceteroTerraza1", "maceta", -0.6, Z(YPD) - 0.6)
det("MaceteroTerraza2", "maceta", -0.6, Z(YPD) - 1.2)
# Sala de Profesores (315): mesa larga con mantel y 8 sillas, mesita, panel rojo, 2 fluorescentes
xs0, xs1 = X(1545) + T / 2, X(1470) - T / 2
det("MesaSalaProfesores", "mesa_reuniones", (xs0 + xs1) / 2, -5.8)
det("MesitaSalaProfesores", "mesita", xs1 - 0.55, Z(YI) + 0.6)
det("CorchoSalaProfesores", "corcho", xs0, -4.0, 90)
for i, z in enumerate((-4.0, -7.5)):
    det(f"Fluorescente_SalaProf_{i}", "fluorescente", (xs0 + xs1) / 2, z, 90)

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
    for i, dz in enumerate((-2.2, 2.2)):
        det(f"Ventilador_{nombre}_{i}", "ventilador", xf, zc + dz, -90)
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
    "tarimas": tarimas, "mobiliario": mobiliario, "vigas": vigas, "detalles": detalles_, "techos": techos,
}
json.dump(datos, open("edificio_borrador.json", "w", encoding="utf-8"), ensure_ascii=False, indent=2)
print(len(muros), "muros,", len(ambientes), "ambientes; pasillo",
      datos["fuente"]["ancho_pasillo_m"], "m; largo", X(XFIN), "m")
