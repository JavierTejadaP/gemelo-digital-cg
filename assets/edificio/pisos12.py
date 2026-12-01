"""
Pisos 1 y 2 del edificio de la Facultad de CC. Físicas y Matemáticas, digitalizados de sus PLANOS
OFICIALES DE EVACUACIÓN (UNT, SE-FM-1.2.11-a y -b, esc. 1/100, agosto 2018; fotos en
docs/plano_evacuacion_piso1_2018.jpg y docs/plano_evacuacion_piso2_2018.jpg).

El edificio entero mide ~77.5 m; el 3er piso (Informática) ocupa solo los primeros 49.36 m desde el
ingreso y el resto es azotea. Los pisos 1 y 2 tienen dos bloques (a cada lado del pasillo) partidos
por un HALL central (x = 38.67-42.33) y dos escaleras: la 01 en el ingreso y la 02 en el extremo oeste.

Cómo se pasa del plano (px de la foto) al modelo (m), para que los 3 pisos calcen:
  - X: por TRAMOS entre puntos de anclaje que se reconocen en los tres planos (contando columnas,
    cada 3.516 m): el ingreso (x = 3.516), la junta del bloque derecho (38.672, el muro del Lab de
    Cómputo del 3ro), el bloque izquierdo (42.33, columna del 3ro) y el extremo oeste (77.49 =
    42.33 + 10 vanos). Así la columna x = 715 px del 2do piso cae en 49.36, el fin del 3er piso.
  - Z: por tramos entre las fachadas (±9.609) y los muros del pasillo (±1.875), los mismos del 3ro.
Las fachadas y los muros del pasillo se escriben con esas coordenadas exactas, no con los px.
"""
import numpy as np

H, T = 3.60, 0.18                       # alto de piso y espesor de muro (los del 3er piso)
ZF_D, ZP_D, ZP_I, ZF_I = 9.609, 1.875, -1.875, -9.609   # fachada +Z, pasillo +Z, pasillo -Z, fachada -Z
X_ING, X_OESTE = 3.516, 77.49           # muro del ingreso y fachada oeste
X_HALL0, X_HALL1 = 38.672, 42.33        # hall central (entre los dos bloques)
X_ESC02 = 74.135                        # muro este de la caja de la Escalera 02 (fin del bloque -Z)
Z_ESC02 = -7.77                         # muro sur de la caja de la Escalera 02
VANO = 3.516                            # distancia entre columnas
# Columnas: bloque derecho (ingreso -> junta) y bloque izquierdo (hall -> oeste), 10 vanos cada uno
EJES = [round(X_ING + k * VANO, 3) for k in range(11)] + [round(X_HALL1 + k * VANO, 3) for k in range(11)]


class Plano:
    """Conversión px -> m de UNA foto de plano: interpolación lineal por tramos (np.interp)."""
    def __init__(self, anclas_x, anclas_y):
        self.px, self.mx = zip(*sorted(anclas_x))
        self.py, self.mz = zip(*sorted(anclas_y))

    def X(self, xp):
        return round(float(np.interp(xp, self.px, self.mx)), 3)

    def Z(self, yp):
        return round(float(np.interp(yp, self.py, self.mz)), 3)


PLANO2 = Plano([(1581, X_ING), (930, X_HALL0), (845, X_HALL1), (195, X_OESTE)],
               [(661.7, ZF_D), (810.7, ZP_D), (888.3, ZP_I), (1044, ZF_I)])
PLANO1 = Plano([(946, X_ING), (591, X_HALL0), (552, X_HALL1), (208.8, X_OESTE)],
               [(437, ZF_D), (512.5, ZP_D), (553.5, ZP_I), (631.5, ZF_I)])


def _ab(pos, ancho, tipo, y0=0.0, y1=2.13):
    return {"pos": round(pos, 3), "ancho": round(ancho, 3), "y0": y0, "y1": y1, "tipo": tipo}


def muro(nombre, desde, hasta, aberturas=(), material="pared", alto=H, espesor=T):
    return {"nombre": nombre, "desde": [round(v, 3) for v in desde], "hasta": [round(v, 3) for v in hasta],
            "alto": alto, "espesor": espesor, "material": material, "aberturas": list(aberturas)}


def con_puertas(nombre, desde, hasta, puertas_m, material="pared", tipo="puerta"):
    """Muro recto con puertas dadas en METROS sobre su eje: [(a, b), ...] (coordenada X si el muro
    va a lo largo de X, Z si va a lo largo de Z). La posición se mide desde 'desde'."""
    eje = 0 if abs(hasta[0] - desde[0]) > abs(hasta[1] - desde[1]) else 1
    ab = [_ab(abs(min(a, b, key=lambda v: abs(v - desde[eje])) - desde[eje]), abs(b - a), tipo)
          for a, b in puertas_m]
    return muro(nombre, desde, hasta, ab, material)


class Piso:
    """Arma un piso a partir de lo digitalizado (todo en px de SU foto de plano)."""
    def __init__(self, plano, prefijo):
        self.p, self.pre = plano, prefijo
        self.muros, self.ambientes = [], []

    def h(self, nombre, yp, xa, xb, puertas=()):
        """Muro paralelo al pasillo en y = yp px, de xa a xb px; puertas [(x1, x2)] en px."""
        P = self.p
        self.muros.append(con_puertas(nombre, [P.X(xa), P.Z(yp)], [P.X(xb), P.Z(yp)],
                                      [(P.X(a), P.X(b)) for a, b in puertas]))

    def v(self, nombre, xp, ya, yb, puertas=()):
        """Muro perpendicular al pasillo en x = xp px, de ya a yb px; puertas [(y1, y2)] en px."""
        P = self.p
        self.muros.append(con_puertas(nombre, [P.X(xp), P.Z(ya)], [P.X(xp), P.Z(yb)],
                                      [(P.Z(a), P.Z(b)) for a, b in puertas]))

    def div(self, nombre, xp, lado):
        """Divisoria entre dos ambientes de un bloque: del muro del pasillo a la fachada."""
        z0, z1 = (ZP_D, ZF_D) if lado == "D" else (ZP_I, ZF_I)
        self.muros.append(muro(nombre, [self.p.X(xp), z0], [self.p.X(xp), z1]))

    def amb(self, nombre, xa, ya, xb, yb):
        """Ambiente (losa del piso) entre dos esquinas en px; se ajusta al pasillo y a las fachadas."""
        P = self.p
        x0, x1 = sorted([P.X(xa), P.X(xb)])
        z0, z1 = sorted([P.Z(ya), P.Z(yb)])
        self.ambientes.append({"nombre": nombre, "rect": [x0, z0, x1, z1]})

    def pasillo_y_fachadas(self, puertas_d, puertas_i, hall_d, hall_i):
        """Muros del pasillo, fachadas y extremos, con coordenadas EXACTAS (las del 3er piso).
        puertas_d / puertas_i: puertas de los muros del pasillo (+Z / -Z) en px.
        hall_d / hall_i: True si el hall central se abre a ese lado (sin muro de pasillo ni fachada:
        lleva una mampara de vidrio con puerta hacia afuera)."""
        P = self.p
        X = P.X

        def tramos(x0, x1, abierto):
            return [(x0, X_HALL0), (X_HALL1, x1)] if abierto else [(x0, x1)]

        for lado, zp, zf, puertas, abierto, x_fin in (("Der", ZP_D, ZF_D, puertas_d, hall_d, X_OESTE),
                                                      ("Izq", ZP_I, ZF_I, puertas_i, hall_i, X_ESC02)):
            pm = [(X(a), X(b)) for a, b in puertas]
            for k, (x0, x1) in enumerate(tramos(X_ING, x_fin, abierto)):
                dentro = [d for d in pm if x0 <= min(d) and max(d) <= x1]
                self.muros.append(con_puertas(f"MuroPasillo{lado}_{k}", [x0, zp], [x1, zp], dentro))
                # Fachada del mismo tramo: una ventana por vano entre columnas (como en el 3ro)
                ventanas = []
                for e0, e1 in zip(EJES, EJES[1:]):
                    a, b = max(e0, x0) + 0.45, min(e1, x1) - 0.45
                    if b - a > 1.0:
                        ventanas.append(_ab(a - x0, b - a, "ventana", 1.30, 2.76))
                self.muros.append(muro(f"Fachada{lado}_{k}", [x0, zf], [x1, zf], ventanas, "ladrillo"))
            if abierto:                                    # mampara del hall con puerta al exterior
                self.muros.append(muro(f"MamparaHall{lado}", [X_HALL0, zf], [X_HALL1, zf],
                                       [_ab(1.10, 1.40, "vano")], "vidrio", 2.80))
        # Extremos: ingreso (+Z y -Z del pasillo) y oeste; caja de la Escalera 02 al sur del pasillo
        self.muros += [
            muro("FachadaEsteDer", [X_ING, ZP_D], [X_ING, ZF_D],
                 [_ab(1.2, 2.4, "ventana", 1.30, 2.76), _ab(4.3, 2.4, "ventana", 1.30, 2.76)], "ladrillo"),
            muro("FachadaEsteIzq", [X_ING, ZF_I], [X_ING, ZP_I], [], "ladrillo"),
            muro("FachadaOeste", [X_OESTE, ZF_D], [X_OESTE, Z_ESC02],
                 [_ab(1.2, 2.4, "ventana", 1.30, 2.76), _ab(4.3, 2.4, "ventana", 1.30, 2.76),
                  _ab(12.4, 2.0, "ventana", 0.90, 2.60)], "ladrillo"),
            muro("FachadaEscalera02", [X_ESC02, Z_ESC02], [X_OESTE, Z_ESC02], [], "ladrillo"),
            muro("DivEscalera02", [X_ESC02, ZP_I], [X_ESC02, ZF_I]),
        ]
        self.ambientes += [
            {"nombre": "Pasillo", "rect": [X_ING, ZP_I, X_OESTE, ZP_D]},
            # "CajaEscalera02" y no "Escalera02": así se llama la escalera, y en el grafo de escena dos
            # nodos con el mismo nombre se pisan (se perdía la losa o los peldaños: quedaba un hueco)
            {"nombre": "CajaEscalera02", "rect": [X_ESC02, Z_ESC02, X_OESTE, ZP_I]},
            {"nombre": "HallCentral", "rect": [X_HALL0, ZF_I if hall_i else ZP_I, X_HALL1, ZF_D if hall_d else ZP_D]},
        ]


def piso2():
    """2do piso (plano SE-FM-1.2.11-b). Px de docs/plano_evacuacion_piso2_2018.jpg."""
    s = Piso(PLANO2, "Piso2_")
    yD, yd, yi, yI = 661.7, 810.7, 888.3, 1044       # fachada +Z, pasillo +Z, pasillo -Z, fachada -Z
    # --- Bloque +Z (de oeste a este) ---
    s.v("Div224", 258, yd, yD, [(777, 763), (703, 690)])        # con las puertas de los cubículos 222 y 223
    for nombre, x in (("Div225", 388), ("Div226", 518), ("Div229", 650), ("Div231", 778),
                      ("Junta_O", 923), ("Junta_E", 930), ("Div235", 1061), ("Div237", 1125),
                      ("Div239", 1319), ("Div241", 1453)):
        s.div(nombre, x, "D")
    s.v("Div234_Micro", 996, yD, yd, [(770, 790)])
    s.h("Cub223_222", 737, 195, 258)
    s.h("Pasaje243_N", 740, 518, 650, [(541, 556), (607, 622)])
    s.h("Pasaje243_S", 757, 518, 650, [(610, 627)])
    s.v("Cub226_227", 584, yD, 740)
    s.v("Cub228", 584, 757, yd)
    s.v("HallAscensor_O", 550, 757, yd)
    s.h("Ascensor243", 806, 550, 584)
    s.h("Pasaje250_N", 737, 778, 923, [(800, 815), (870, 885)])
    s.h("Pasaje250_S", 760, 778, 923, [(800, 815), (870, 885)])
    s.v("Cub231_232", 845, yD, 737)
    s.v("Cub230_233", 845, 760, yd)
    s.h("Pasaje251_N", 737, 1061, 1125, [(1083, 1100)])
    s.h("Pasaje251_S", 760, 1061, 1125, [(1083, 1100)])
    s.h("Pasaje242_N", 740, 1319, 1453, [(1340, 1360), (1410, 1430)])
    s.h("Pasaje242_S", 760, 1319, 1453, [(1360, 1380)])
    s.v("Of239_240", 1385, yD, 740)
    s.v("Cub238", 1385, 760, yd)
    s.v("HallAscensor_E", 1410, 760, yd)
    s.h("Ascensor242", 806, 1410, 1453)
    for nombre, xa, ya, xb, yb in (
            ("Cubiculo223", 195, yD, 258, 737), ("Cubiculo222", 195, 737, 258, yd),
            ("LabEspectroscopia224", 258, yD, 388, yd), ("LabOpticaLaser225", 388, yD, 518, yd),
            ("Cubiculo226", 518, yD, 584, 740), ("Cubiculo227", 584, yD, 650, 740),
            ("Pasaje243", 518, 740, 650, 757), ("HallAscensor243", 518, 757, 584, yd),
            ("Cubiculo228", 584, 757, 650, yd), ("LabOpticaTeorica229", 650, yD, 778, yd),
            ("Cubiculo231", 778, yD, 845, 737), ("Cubiculo232", 845, yD, 923, 737),
            ("Pasaje250", 778, 737, 923, 760), ("Cubiculo230", 778, 760, 845, yd),
            ("Cubiculo233", 845, 760, 923, yd), ("Ambiente234", 930, yD, 996, yd),
            ("LabMicroscopia", 996, yD, 1061, yd), ("Cubiculo235", 1061, yD, 1125, 737),
            ("Pasaje251", 1061, 737, 1125, 760), ("Cubiculo236", 1061, 760, 1125, yd),
            ("LabElectronica237", 1125, yD, 1319, yd), ("OfMateriales239", 1319, yD, 1385, 740),
            ("OfMateriales240", 1385, yD, 1453, 740), ("Pasaje242", 1319, 740, 1453, 760),
            ("Cubiculo238", 1319, 760, 1385, yd), ("HallAscensor242", 1385, 760, 1453, yd),
            ("LabMateriales241", 1453, yD, 1581, yd)):
        s.amb(nombre, xa, ya, xb, yb)
    # --- Bloque -Z (de oeste a este) ---
    s.v("Div221", 388, yi, yI, [(940, 953), (1003, 1017)])      # con las puertas de los cubículos 220 y 219
    for nombre, x in (("Div218", 453), ("Div217", 583), ("Div215", 650),
                      ("Div212", 1061), ("Div211", 1125), ("Div210", 1190), ("Div204", 1385),
                      ("Div202", 1517)):
        s.div(nombre, x, "I")
    s.v("Div215_Hall", 845, yi, yI, [(937, 952)])
    s.v("Junta_I", 930, yi, yI)
    s.v("Div214", 996, yi, yI)
    s.h("Cub220_219", 965, 388, 453)
    s.h("Cub217_216", 963, 583, 650)
    s.v("Ducto215_E", 823, yi, 935)
    s.v("Ducto215_O", 778, yi, 935)
    s.h("Ducto215_S", 935, 778, 823)
    s.v("SSHH_Pasaje", 975, yi, 985)
    s.h("SSHH_Hombres", 985, 930, 996, [(978, 990)])
    s.h("Cub214_213", 987, 996, 1061, [(1010, 1025)])
    s.h("Pasaje207_N", 950, 1255, 1385, [(1280, 1300), (1337, 1357)])
    s.h("Pasaje207_S", 970, 1190, 1385, [(1213, 1228), (1273, 1290), (1337, 1353)])
    s.v("Cub208", 1255, yi, 950)
    s.v("Cub205", 1255, 970, yI)
    s.v("Cub207", 1319, yi, 950)
    s.v("Cub206", 1319, 970, yI)
    s.v("Oficina203_E", 1450, yi, 952)
    s.h("Oficina203_S", 952, 1450, 1517, [(1457, 1473)])
    s.h("LabComputo_N", 972, 1385, 1517, [(1400, 1415)])
    s.h("Taller202_S", 952, 1517, 1583)
    for nombre, xa, ya, xb, yb in (
            ("LabBiofisica221", 257, yi, 388, yI), ("Cubiculo220", 388, yi, 453, 965),
            ("Cubiculo219", 388, 965, 453, yI), ("LabMateriales218", 453, yi, 583, yI),
            ("Cubiculo217", 583, yi, 650, 963), ("Cubiculo216", 583, 963, 650, yI),
            ("LabEnergia215", 650, yi, 845, yI), ("SSHH_Mujeres245", 930, yi, 975, 985),
            ("SSHH_Paso", 975, yi, 996, 985), ("SSHH_Hombres244", 930, 985, 996, yI),
            ("Cubiculo214", 996, yi, 1061, 987), ("Cubiculo213", 996, 987, 1061, yI),
            ("LabFisicaMedica212", 1061, yi, 1125, yI), ("Lab211", 1125, yi, 1190, yI),
            ("Hall210", 1190, yi, 1255, 950), ("Cubiculo208", 1255, yi, 1319, 950),
            ("Cubiculo207", 1319, yi, 1385, 950), ("Pasaje207", 1190, 950, 1385, 970),
            ("Cubiculo209", 1190, 970, 1255, yI), ("Cubiculo205", 1255, 970, 1319, yI),
            ("Cubiculo206", 1319, 970, 1385, yI), ("Recepcion204", 1385, yi, 1450, 972),
            ("Oficina203", 1450, yi, 1517, 952), ("Pasaje203", 1450, 952, 1517, 972),
            ("LabComputo", 1385, 972, 1517, yI), ("TallerMateriales202", 1517, yi, 1583, 952),
            ("Almacen", 1517, 952, 1583, yI)):
        s.amb(nombre, xa, ya, xb, yb)
    s.pasillo_y_fachadas(
        puertas_d=[(343, 365), (470, 500), (521, 533), (673, 697), (1013, 1043), (1153, 1173),
                   (1277, 1298), (1388, 1400), (1467, 1497)],
        puertas_i=[(343, 365), (470, 500), (730, 760), (937, 950), (978, 990), (1083, 1107),
                   (1147, 1170), (1227, 1243), (1407, 1430), (1523, 1535)],
        hall_d=False, hall_i=True)          # el hall da a la PASARELA (lado -Z)
    return s


def piso1():
    """1er piso (plano SE-FM-1.2.11-a). Px de docs/plano_evacuacion_piso1_2018.jpg (foto de menor
    resolución: se digitalizan los ambientes grandes; los cubículos internos, solo los visibles)."""
    s = Piso(PLANO1, "Piso1_")
    yD, yd, yi, yI = 437, 512.5, 553.5, 631.5
    # --- Bloque +Z ---
    for nombre, x in (("Div_A", 274), ("Div_B", 342), ("Div_C", 414), ("Div_D", 482),
                      ("HallO_D", 552), ("HallE_D", 591), ("Div_E", 697), ("Div_F", 767), ("Div_G", 837), ("Div_H", 876)):
        s.div(nombre, x, "D")
    s.h("Lab103_S", 477, 342, 414)
    s.v("Hall118_E", 370, 485, yd)
    s.h("Ascensor118_N", 487, 370, 414)
    s.h("Almacen101_S", 471, 591, 629, [(605, 618)])
    s.v("Almacen101_E", 629, yD, 471)
    s.h("Subestacion_S", 474, 837, 876)
    s.v("HallAscensor_E", 852, 486, yd)
    s.h("Ascensor104", 486, 852, 876)
    s.h("Almacen107_S", 473, 876, 946, [(890, 902)])
    s.v("Hall105_E", 908, 473, yd, [(485, 495)])
    for nombre, xa, ya, xb, yb in (
            ("Laboratorio_A", 208.8, yD, 274, yd), ("Laboratorio_B", 274, yD, 342, yd),
            ("Lab103", 342, yD, 414, 477), ("Hall118", 342, 477, 370, yd), ("Ascensor118", 370, 487, 414, yd),
            ("Laboratorio_D", 414, yD, 482, yd), ("Laboratorio_E", 482, yD, 552, yd),
            ("OficinaAlmacen", 591, yD, 629, 471), ("AlmacenFisica101", 591, 471, 697, yd),
            ("AlmacenFisica101_N", 629, yD, 697, 471), ("Lab102", 697, yD, 767, yd),
            ("Lab103_Fotonica", 767, yD, 837, yd), ("SubestacionElectrica", 837, yD, 876, 474),
            ("HallAscensor104", 837, 474, 876, yd), ("Almacen107", 876, yD, 946, 473),
            ("Hall105", 876, 473, 908, yd), ("Cubiculo106", 908, 473, 946, yd)):
        s.amb(nombre, xa, ya, xb, yb)
    # --- Bloque -Z ---
    s.v("Div_I2", 377, yi, yI, [(570, 580), (605, 615)])        # con las puertas del almacén y del cubículo
    for nombre, x in (("Div_I1", 307), ("Div_I3", 412), ("Div_I4", 517), ("HallO_I", 552),
                      ("HallE_I", 591), ("Div_I5", 607), ("Div_I6", 662), ("Div_I7", 767), ("Div_I8", 802), ("Div_I9", 877)):
        s.div(nombre, x, "I")
    s.v("LabFisica_Cub", 287, yi, yI, [(565, 575)])
    s.h("Almacen116_S", 592, 377, 412)
    s.h("Ascensor_S", 575, 517, 552)
    s.v("Ascensor_O", 540, yi, 575)
    s.h("SSHH_N", 583, 592, 662, [(640, 652)])
    s.v("SSHH_E", 630, 583, yI)
    s.h("Cub108_S", 584, 767, 802, [(780, 792)])
    s.h("Microscopia_S", 584, 802, 877, [(810, 822)])
    s.h("Cub112_113_N", 595, 802, 877, [(812, 824), (848, 860)])
    s.v("Cub112_113", 840, 595, yI)
    s.v("Cuarto114_O", 697, 590, yI)
    s.v("Cuarto114_E", 735, 590, yI)
    s.h("Cuarto114_N", 590, 697, 735, [(705, 718)])
    s.v("Sala116_E", 912, 595, yI)
    s.h("Sala116_N", 595, 877, 912, [(890, 902)])
    for nombre, xa, ya, xb, yb in (
            ("LabFisicaMolecular", 240, yi, 287, yI), ("LabFisicaMolecular_Cub", 287, yi, 307, yI),
            ("LabInstrumentacion117", 307, yi, 377, yI), ("Almacen116", 377, yi, 412, 592),
            ("Cubiculo115", 377, 592, 412, yI), ("TallerElectronica", 412, yi, 517, yI),
            ("Ascensor", 517, yi, 552, 575), ("SubestacionElectrica01", 517, 575, 552, yI),
            ("Hall109", 591, yi, 607, 583), ("Cubiculo115_E", 607, yi, 662, 583),
            ("SSHH_Hombres", 591, 583, 630, yI), ("Deposito", 630, 583, 662, yI),
            ("LabMateriales111", 662, yi, 697, yI), ("LabMateriales111_C", 697, yi, 767, 590),
            ("Cuarto114", 697, 590, 735, yI), ("LabMateriales111_E", 735, 590, 767, yI),
            ("Cubiculo108", 767, yi, 802, 584), ("Cubiculo108_S", 767, 584, 802, yI),
            ("LabMicroscopia", 802, yi, 877, 584), ("PasajeMicroscopia", 802, 584, 877, 595),
            ("Cubiculo112", 802, 595, 840, yI), ("Cubiculo113", 840, 595, 877, yI),
            ("LabProduccion110", 877, yi, 946, 595), ("Sala116", 877, 595, 912, yI),
            ("LabProduccion110_S", 912, 595, 946, yI)):
        s.amb(nombre, xa, ya, xb, yb)
    s.pasillo_y_fachadas(
        puertas_d=[(221, 236), (317, 332), (346, 368), (424, 435), (525, 540), (707, 722), (812, 830),
                   (840, 850), (880, 895)],
        puertas_i=[(260, 272), (355, 367), (460, 472), (595, 605), (675, 690), (780, 792), (815, 830),
                   (880, 890)],
        hall_d=True, hall_i=True)           # hall con salida a ambos lados (las "S" del plano)
    return s


def columnas_y_vigas():
    """Pilastras del pasillo en cada eje, vigas que lo cruzan y las dos longitudinales (como en el
    3ro), y la franja y columnas crema de las fachadas exteriores, a todo lo largo."""
    col, vig = [], []
    for i, x in enumerate(EJES):
        col.append({"nombre": f"Pilastra_Der_{i}", "centro": [x, ZP_D - 0.15], "lado": 0.27, "alto": H})
        if x <= X_ESC02 + 0.01:
            col.append({"nombre": f"Pilastra_Izq_{i}", "centro": [x, ZP_I + 0.15], "lado": 0.27, "alto": H})
        vig.append({"nombre": f"Viga_{i}", "material": "viga_gris",
                    "caja": [round(x - 0.125, 3), 3.40, ZP_I + T / 2, round(x + 0.125, 3), H, ZP_D - T / 2]})
    for lado, zc, x1 in (("Der", ZP_D - T / 2 - 0.125, X_OESTE), ("Izq", ZP_I + T / 2 + 0.125, X_ESC02)):
        vig.append({"nombre": f"VigaLongitudinal{lado}", "material": "viga_gris",
                    "caja": [X_ING, 3.20, round(zc - 0.125, 3), x1, H, round(zc + 0.125, 3)]})
    sal = 0.06
    for lado, zf, s, x1 in (("Der", ZF_D, 1, X_OESTE + T / 2), ("Izq", ZF_I, -1, X_ESC02 + T / 2)):
        zin, zout = sorted([zf + s * (T / 2), zf + s * (T / 2 + sal)])
        vig.append({"nombre": f"FranjaFachada{lado}", "caja": [X_ING, H - 0.45, zin, x1, H, zout]})
        for i, x in enumerate(EJES):
            if x <= x1:
                vig.append({"nombre": f"ColumnaFachada{lado}_{i}",
                            "caja": [round(x - 0.18, 3), 0.0, zin, round(x + 0.18, 3), H - 0.45, zout]})
    vig.append({"nombre": "FranjaFachadaOeste", "caja": [X_OESTE + T / 2, H - 0.45, Z_ESC02 - T / 2 - sal,
                                                         X_OESTE + T / 2 + sal, H, ZF_D + T / 2 + sal]})
    return col, vig


# Escalera 02 (extremo oeste, del 1er piso a la azotea del 3ro): la misma escalera de ida y vuelta que
# la 01 (huella, contrahuella, ancho), trasladada a su caja.
def escalera02(esc01):
    """Copia de la Escalera 01 en la caja de la 02. La caja es 16 cm más angosta: se ajusta x1 (el ojo
    entre los dos tramos queda de 17 cm). Sube del 1ro hasta la azotea oeste del 3ro."""
    x0, z0, x1 = X_ESC02 + T / 2, Z_ESC02 + T / 2, X_OESTE - T / 2
    c, hu, ini = esc01["caja"], esc01["hueco"], esc01["inicio"]
    es = {k: v for k, v in esc01.items() if k not in ("baja_a", "nota")}
    # En ESPEJO de la 01 (como el edificio): en la 01 el tramo que baja va por el lado de afuera (x0,
    # el extremo este); en la 02 también por el de afuera, que aquí es x1 (el extremo oeste).
    es.pop("tramo_a", None)
    es.update(nombre="Escalera02", salida=False,
              caja=[round(x0, 3), round(z0, 3), round(x1, 3), round(z0 + c[3] - c[1], 3)],
              hueco=[round(x0, 3), round(z0, 3), round(x1, 3), round(z0 + hu[3] - c[1], 3)],
              inicio=[round(x1 - (ini[0] - c[0]), 3), round(z0 + ini[1] - c[1], 3)])
    return es
