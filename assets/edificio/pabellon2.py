"""
Pabellón "Facultad de CC.SS. Físicas y Matemáticas II" (el que está al otro lado de la PASARELA del
2do piso del edificio principal). Digitalizado de sus planos de evacuación (SE-FM-II-1.2.11-b, 1er
nivel, foto PRIMER PISO/IMG_2539; 2do nivel, foto SEGUNDO PISO/IMG_20261127_160104), esc. 1/100.

Escala: las láminas son del mismo tamaño que las del edificio principal; el ancho de la lámina en la
foto equivale a ~112.5 m, así que (fotos reducidas a 1600 px de ancho) ~13.5 px/m en la del 1ro y
~12.8 px/m en la del 2do.
UBICACIÓN (ESTIMADA, vista aérea docs/vista_aerea_google_2026.webp): la pasarela del 2do piso llega
al PASADIZO que pasa entre el bloque de Escuela/Estadística y el de Cubículos (abajo en el plano,
donde está la "S"); en el plano, "arriba" es alejarse del edificio principal (-Z) y "derecha" es +X.
Por eso X = X_PASARELA + (x_px - x_pasadizo)/s y Z = Z_FIN_PASARELA + (y_px - y_borde)/s.
CONFIRMAR con wincha o con una foto aérea mejor.
Solo la estructura (bloques, divisiones principales, puertas, ventanas, losas y techos), sin muebles.
"""
from pisos12 import _ab, muro

H, T = 3.60, 0.18


class PlanoII:
    """px de UNA foto de plano -> m del modelo (una traslación y una escala, sin rotación)."""
    def __init__(self, s, xc, yb, X0, Z0):
        self.s, self.xc, self.yb, self.X0, self.Z0 = s, xc, yb, X0, Z0

    def X(self, xp):
        return round(self.X0 + (xp - self.xc) / self.s, 3)

    def Z(self, yp):
        return round(self.Z0 + (yp - self.yb) / self.s, 3)


def ventanas(largo, puertas):
    """Una ventana de 1.8 m cada ~3.5 m del muro, si no cae sobre una puerta."""
    lista, s = [], 0.8
    while s + 1.8 < largo - 0.5:
        if all(s + 1.8 < a - 0.3 or s > a + w + 0.3 for a, w in puertas):
            lista.append(_ab(s, 1.8, "ventana", 1.0, 2.6))
        s += 3.5
    return lista


class PisoII:
    def __init__(self, P, nombre):
        self.P, self.pre = P, nombre
        self.muros, self.ambientes, self.techos, self.barandas = [], [], [], []

    def bloque(self, nombre, x0, y0, x1, y1, puertas=None, divisiones=(), con_ventanas=True):
        """Bloque cerrado: 4 muros de ladrillo (con puertas y ventanas), divisiones interiores de
        pared, su losa (ambiente) y su techo. puertas = {"N"|"S"|"E"|"O": [(a_px, b_px), ...]}
        ("N" = arriba en el plano, lejos del edificio principal)."""
        P, puertas = self.P, puertas or {}
        X0, X1, Zs, Zn = P.X(x0), P.X(x1), P.Z(y1), P.Z(y0)        # Zs: borde de abajo (más cerca)
        lados = {"S": ([X0, Zs], [X1, Zs], lambda v: P.X(v)), "N": ([X0, Zn], [X1, Zn], lambda v: P.X(v)),
                 "O": ([X0, Zn], [X0, Zs], lambda v: P.Z(v)), "E": ([X1, Zn], [X1, Zs], lambda v: P.Z(v))}
        for lado, (a, b, conv) in lados.items():
            largo = abs(b[0] - a[0]) + abs(b[1] - a[1])
            inicio = a[0] if lado in "SN" else a[1]
            ps = [(round(min(conv(p), conv(q)) - inicio, 3), round(abs(conv(q) - conv(p)), 3))
                  for p, q in puertas.get(lado, [])]
            ab = [_ab(s, w, "puerta") for s, w in ps]
            if con_ventanas:
                ab += ventanas(largo, ps)
            self.muros.append(muro(f"{nombre}_{lado}", a, b, ab, "ladrillo"))
        for k, (tipo, v, a, b) in enumerate(divisiones):
            if tipo == "v":
                self.muros.append(muro(f"{nombre}_Div{k}", [P.X(v), P.Z(a)], [P.X(v), P.Z(b)]))
            else:
                self.muros.append(muro(f"{nombre}_Div{k}", [P.X(a), P.Z(v)], [P.X(b), P.Z(v)]))
        self.ambientes.append({"nombre": nombre, "rect": [X0, Zn, X1, Zs]})
        self.techos.append({"nombre": f"Techo_{nombre}", "material": "techo",
                            "caja": [X0 - T / 2, H, Zn - T / 2, X1 + T / 2, H + 0.15, Zs + T / 2]})

    def losa(self, nombre, x0, y0, x1, y1):
        """Piso abierto (pasadizo, corredor, puente): solo la losa, sin muros."""
        P = self.P
        self.ambientes.append({"nombre": nombre, "rect": [P.X(x0), P.Z(y0), P.X(x1), P.Z(y1)]})


def pabellon2(X_PASARELA, Z_FIN_PASARELA):
    """Devuelve (piso1, piso2) del pabellón II, cada uno con muros, ambientes, techos y barandas."""
    # --- 1er nivel (foto IMG_2539) ---
    p1 = PisoII(PlanoII(13.5, 895, 1000, X_PASARELA, Z_FIN_PASARELA), "PabII_Piso1")
    p1.bloque("Aulas", 540, 372, 1022, 530, {"S": [(690, 705), (840, 855), (1000, 1015)]},
              [("v", 712, 372, 530), ("v", 860, 372, 530)])             # Sala audiovisuales | MEC 01 | Aula F-3
    p1.bloque("EscaleraAulas", 1022, 455, 1080, 530, {"S": [(1032, 1070)]}, con_ventanas=False)
    p1.bloque("SSHH", 1080, 410, 1228, 528, {"S": [(1090, 1102), (1200, 1212)]}, [("v", 1155, 410, 528)])
    p1.bloque("CopiasEscalera", 478, 590, 598, 668, {"S": [(560, 585)]})
    p1.bloque("Decanato", 362, 737, 600, 968, {"E": [(840, 860)], "N": [(410, 425)]},
              [("h", 818, 362, 600), ("v", 475, 737, 818)])               # recibo, mesa de partes, decanato
    p1.bloque("EscaleraDecanato", 600, 855, 650, 935, {"N": [(608, 642)]}, con_ventanas=False)
    p1.bloque("EscuelaEstadistica", 763, 660, 878, 1000, {"E": [(700, 712), (820, 832), (930, 942)]},
              [("h", 760, 763, 878), ("h", 850, 763, 878)])               # escuela, SSHH, dpto. académico
    p1.bloque("Cubiculos", 912, 657, 1028, 995, {"O": [(700, 712), (760, 772), (900, 912)]},
              [("h", 805, 912, 1028), ("h", 845, 912, 1028)])
    p1.losa("CorredorAulas", 360, 533, 1300, 585)
    p1.losa("Pasadizo", 878, 588, 912, 1000)
    p1.losa("PasadizoDecanato", 600, 835, 763, 855)
    # --- 2do nivel (foto IMG_20261127_160104) ---
    p2 = PisoII(PlanoII(12.8, 885, 985, X_PASARELA, Z_FIN_PASARELA), "PabII_Piso2")
    p2.bloque("Aulas", 545, 292, 1020, 525, {"S": [(690, 705), (830, 845), (985, 1000)]},
              [("v", 712, 292, 525), ("v", 855, 292, 525)])             # Aulas F-7, F-8 y F-9
    p2.bloque("EscaleraAulas", 1020, 455, 1070, 525, {"S": [(1028, 1062)]}, con_ventanas=False)
    p2.bloque("SSHH", 1070, 412, 1220, 525, {"S": [(1080, 1092), (1185, 1197)]}, [("v", 1150, 412, 525)])
    p2.bloque("EscaleraIzq", 485, 580, 598, 655, {"S": [(560, 585)]}, con_ventanas=False)
    p2.bloque("Hemeroteca", 475, 722, 598, 800, {"S": [(555, 570)]})
    p2.bloque("DptoFisica", 370, 800, 598, 945, {"E": [(818, 835)]}, [("v", 475, 800, 945)])
    p2.bloque("SeminarioEstadistica", 755, 650, 865, 985, {"E": [(690, 702), (870, 882)]},
              [("h", 760, 755, 865), ("h", 855, 755, 865)])
    p2.bloque("Cubiculos", 905, 650, 1022, 985, {"O": [(690, 702), (900, 912)]},
              [("h", 800, 905, 1022), ("h", 840, 905, 1022)])
    p2.losa("Pasadizo", 865, 650, 905, 985)
    p2.losa("Puente", 598, 802, 755, 840)
    P = p2.P
    for k, yp in enumerate((802, 840)):                                   # barandas del puente
        p2.barandas.append({"nombre": f"BarandaPuente_{k}", "desde": [P.X(598), P.Z(yp)], "hasta": [P.X(755), P.Z(yp)]})
    return p1, p2
