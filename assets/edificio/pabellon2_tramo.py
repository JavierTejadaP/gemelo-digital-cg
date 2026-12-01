"""Tramo del pabellón de Ciencias Físicas y Matemáticas II, desde la pasarela.

IMG_2007 (0–70 s) muestra la mampara, el borde libre de la pasarela y el acceso lateral.
IMG_2537 (0–82 s) sigue los dos tramos de la escalera hasta la galería del primer piso.
Los planos IMG_2539 e IMG_20261127_160104 muestran la galería y la conexión de ambos niveles.
Las medidas se estimaron de esas referencias. El origen local es el umbral de la pasarela.
"""
from collections import defaultdict
from pathlib import Path
import sys

import numpy as np
import trimesh

from geometria import caja, cuadro, tubo


ALTO = 3.60
ANCHO = 3.50
LARGO = 20.0
FONDO = 3.08
RELLANO = FONDO + 1.39


def escalera(piezas, alto):
    """Dos tramos en U y el descanso de retorno, en el sistema local de la caja."""
    n = 11
    # La primera pendiente entra hacia +Z local. La segunda vuelve al pasillo en -Z.
    for x0, x1, z0, z1, y0, y1 in (
        (0.02, 1.56, 0.0, FONDO, alto, alto / 2),
        (1.70, 3.24, FONDO, 0.0, alto / 2, 0.0),
    ):
        for k in range(n):
            za = z0 + (z1 - z0) * k / n
            zb = z0 + (z1 - z0) * (k + 1) / n
            y_peldano = y0 + (y1 - y0) * (k + 1) / n
            piezas["granito_escalera"].append(caja(x0, y_peldano - 0.27, min(za, zb), x1, y_peldano, max(za, zb)))
        base = caja(x0 + 0.015, -0.35, 0, x1 - 0.015, -0.17, FONDO)
        base.vertices[:, 1] += y0 + (base.vertices[:, 2] - z0) * (y1 - y0) / (z1 - z0)
        piezas["granito"].append(base)
        # Pasamanos tubular fijado al muro rojo en el lado exterior de cada tramo.
        x = x0 + 0.06 if x0 < 1 else x1 - 0.06
        piezas["aluminio"].append(tubo([x, y0 + 0.86, z0], [x, y1 + 0.86, z1], 0.025, 10))

    # El pretil inclinado sigue la pendiente superior. El pasamanos de abajo va en su otra cara.
    pretil = caja(1.55, -0.24, 0, 1.70, 0.89, FONDO)
    pretil.vertices[:, 1] += alto - pretil.vertices[:, 2] / FONDO * alto / 2
    piezas["parapeto"].append(pretil)
    pretil_bajo = caja(1.57, -0.23, 0, 1.69, 0.78, FONDO)
    pretil_bajo.vertices[:, 1] += pretil_bajo.vertices[:, 2] / FONDO * alto / 2
    piezas["parapeto"].append(pretil_bajo)
    piezas["aluminio"].append(tubo([1.75, 0.89, 0], [1.75, alto / 2 + 0.89, FONDO], 0.025, 10))
    piezas["granito"].append(caja(0, alto / 2 - 0.19, FONDO, 3.27, alto / 2, RELLANO))
    for x in (0.04, 0.65, 1.33):
        piezas["aluminio"].append(caja(x, alto / 2, RELLANO - 0.12, x + 0.035, alto / 2 + 0.92, RELLANO - 0.085))
    piezas["aluminio"].append(caja(0.0, alto / 2 + 0.90, RELLANO - 0.13, 1.43, alto / 2 + 0.94, RELLANO - 0.07))
    piezas["ladrillo"].extend([
        caja(-0.17, 0, 0, 0.0, alto + 2.70, RELLANO),
        caja(3.26, 0, 0, 3.44, alto + 2.70, RELLANO),
        caja(1.40, 0, RELLANO, 3.44, alto + 2.70, RELLANO + 0.18),
    ])
    piezas["parapeto"].extend([
        caja(0.0, alto + 2.66, 0, 3.44, alto + 2.85, 2.38),
        caja(-0.19, alto - 0.08, 0.02, 0.01, alto + 0.21, RELLANO - 0.02),
        caja(3.25, alto - 0.08, 0.02, 3.46, alto + 0.21, RELLANO - 0.02),
        caja(1.55, alto - 0.19, -0.17, 3.27, alto + 0.95, 0.0),
    ])


def situar_escalera(ancho, largo):
    """Borde derecho de la pasarela y principio de la caja, en la maqueta."""
    return ancho / 2, -largo + 4.20


def puntos_bajada(ancho, largo, alto):
    """Puntos del giro, los dos tramos y la salida por la galería, en la maqueta."""
    borde, inicio = situar_escalera(ancho, largo)
    # Caja local -> maqueta: girar 90° en Y y trasladar al borde derecho.
    def caja_a_maqueta(x, y, z):
        return borde + z, y, inicio - x

    giro = RELLANO - 0.65
    return [
        ("Giro a la derecha en la pasarela", (0.0, alto, inicio - 0.79)),
        ("Inicio Escalera Pabellon II", caja_a_maqueta(0.79, alto, 0.0)),
        ("Fin tramo A Pabellon II", caja_a_maqueta(0.79, alto / 2, FONDO)),
        ("Descanso A Pabellon II", caja_a_maqueta(0.79, alto / 2, giro)),
        ("Descanso B Pabellon II", caja_a_maqueta(2.47, alto / 2, giro)),
        ("Inicio tramo B Pabellon II", caja_a_maqueta(2.47, alto / 2, FONDO)),
        ("Pie Escalera Pabellon II", caja_a_maqueta(2.47, 0.0, 0.0)),
        ("Galeria Pabellon II", caja_a_maqueta(2.47, 0.0, -1.20)),
        ("Giro al patio Pabellon II", caja_a_maqueta(4.03, 0.0, -1.20)),
        ("Umbral patio Pabellon II", caja_a_maqueta(4.03, 0.0, -2.28)),
        ("Vereda Pabellon II", caja_a_maqueta(4.03, -0.11, -2.66)),
        ("SALIDA Patio Pabellon II (1er piso)", caja_a_maqueta(4.03, -0.11, -4.00)),
    ]


def agregar_tramo(escena, padre, datos, malla_de):
    """Inserta el tramo como nodo propio. El origen es el umbral del hall de Informática."""
    x, z = datos["origen"]
    alto, ancho, largo = datos["alto"], datos["ancho"], datos["largo"]
    raiz = "PabellonII_Tramo"
    T = np.eye(4)  # maqueta local -> edificio
    T[:3, 3] = [x, 0.0, z]
    escena.graph.update(frame_from=padre, frame_to=raiz, matrix=T)

    def agregar(nombre, piezas, desde_local=None):
        nombre = f"PabII_{nombre}"
        escena.graph.update(frame_from=raiz, frame_to=nombre, matrix=desde_local)
        for material, lista in piezas.items():
            nodo = f"{nombre}_{material}".replace(":", "_")
            escena.add_geometry(malla_de(lista, material), node_name=nodo, geom_name=nodo,
                                parent_node_name=nombre)

    b, inicio = situar_escalera(ancho, largo)
    # Caja local -> maqueta (Y arriba). El eje +Z de la caja apunta a +X, a la derecha.
    caja_escalera = np.array([[0, 0, 1, b], [0, 1, 0, 0], [-1, 0, 0, inicio], [0, 0, 0, 1]], float)
    puerta0, puerta1 = inicio + 3.32, inicio + 4.25
    fin_caja = inicio - 3.27
    cabezal = alto + 2.47
    techo = alto + 2.85
    pasarela = {
        "granito": [caja(-b, alto - 0.23, -largo, b, alto, 0.0)],
        "parapeto": [
            caja(-b, alto, -largo, -b + 0.16, alto + 0.95, 0.0),
            caja(b - 0.16, alto, -1.25, b, alto + 0.95, 0.0),
            caja(-b, alto, -largo, b, alto + 0.95, -largo + 0.16),
        ],
        "ladrillo": [
            caja(b, 0.0, puerta1, b + 0.18, techo, -1.25),
            caja(b, 0.0, inicio, b + 0.18, techo, puerta0),
            caja(b, 0.0, -largo, b + 0.18, techo, fin_caja),
            caja(b, 0.0, puerta0, b + 0.18, alto, puerta1),
        ],
        "madera_puerta": [caja(b + 0.02, alto, puerta0, b + 0.10, alto + 2.13, puerta1)],
        "crema": [caja(b - 0.025, cabezal, -largo, b + 0.30, techo, -1.25),
                   caja(b - 0.01, alto + 2.13, puerta0, b + 0.18, cabezal, puerta1)],
        "cartel:letrero_piso2_fm": [cuadro([b - 0.009, alto + 1.42, inicio + 0.36],
                                         [-1, 0, 0], 0.28, 0.32)],
    }
    for z_columna in (-2.6, -8.0, inicio + 1.3, -largo + 0.75):
        pasarela["parapeto"].append(caja(-b, -0.11, z_columna - 0.14,
                                        -b + 0.29, alto - 0.23, z_columna + 0.14))
    agregar("Pasarela_segundo_piso", pasarela)
    tramos = defaultdict(list)
    escalera(tramos, alto)
    agregar("Escalera_con_descanso", tramos, caja_escalera)
    agregar("Galeria_primer_piso", {
        "granito": [caja(-1.75, -0.14, -2.28, 4.92, 0.0, 1.30)],
        "parapeto": [caja(-1.16, 0.0, -2.25, -0.90, alto - 0.23, -1.99),
                     caja(4.48, 0.0, -2.25, 4.76, alto - 0.23, -1.99)],
        "crema": [caja(-1.45, 2.73, -2.26, 4.92, 3.07, -2.02)],
        "verde": [caja(0.89, 0.09, -2.28, 3.46, 2.24, -2.10)],
        "blanco": [cuadro([x, 1.42, -2.095], [0, 0, 1], 0.32, 0.45) for x in (1.79, 2.17)],
    }, caja_escalera)
    agregar("Vereda_del_patio", {
        "vereda": [caja(3.49, -0.21, -4.50, 4.48, -0.11, -2.28)],
    }, caja_escalera)


def construir():
    from generar_edificio import malla_de

    escena = trimesh.Scene()
    agregar_tramo(escena, escena.graph.base_frame,
                  {"origen": [0.0, 0.0], "alto": ALTO, "ancho": ANCHO, "largo": LARGO}, malla_de)
    suelo = malla_de([caja(-8.0, -0.24, -LARGO - 1, 8.1, -0.12, -0.82)], "pasto")
    escena.add_geometry(suelo, node_name="Patio", geom_name="Patio")
    return escena


if __name__ == "__main__":
    salida = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).with_suffix(".glb")
    escena = construir()
    escena.export(salida)
    print(f"{salida} | {len(escena.geometry)} mallas, {sum(len(m.faces) for m in escena.geometry.values())} triángulos")
