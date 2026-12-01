"""Maqueta aislada del pabellón de Ciencias Físicas y Matemáticas II.

IMG_2007 (0–70 s) muestra la mampara, el borde libre de la pasarela y el acceso lateral.
IMG_2537 (0–82 s) sigue los dos tramos de la escalera hasta la galería del primer piso.
Los planos IMG_2539 e IMG_20261127_160104 muestran la galería y la conexión de ambos niveles.
Las medidas se estimaron de esas referencias. El origen local es el umbral de la pasarela.
"""
from collections import defaultdict
from pathlib import Path
import sys

import trimesh

from generar_edificio import malla_de, matriz_mueble
from geometria import caja, cuadro, tubo


ALTO = 3.60
ANCHO = 3.50
LARGO = 15.50
FONDO = 3.08
RELLANO = FONDO + 1.39


def escalera(piezas):
    """Dos tramos en U y el descanso de retorno, en el sistema local de la caja."""
    n = 11
    # La primera pendiente entra hacia +Z local. La segunda vuelve al pasillo en -Z.
    for x0, x1, z0, z1, y0, y1 in (
        (0.02, 1.56, 0.0, FONDO, ALTO, ALTO / 2),
        (1.70, 3.24, FONDO, 0.0, ALTO / 2, 0.0),
    ):
        for k in range(n):
            za = z0 + (z1 - z0) * k / n
            zb = z0 + (z1 - z0) * (k + 1) / n
            alto = y0 + (y1 - y0) * (k + 1) / n
            piezas["granito_escalera"].append(caja(x0, alto - 0.27, min(za, zb), x1, alto, max(za, zb)))
        # Pasamanos tubular fijado al muro rojo en el lado exterior de cada tramo.
        x = x0 + 0.06 if x0 < 1 else x1 - 0.06
        piezas["aluminio"].append(tubo([x, y0 + 0.86, z0], [x, y1 + 0.86, z1], 0.025, 10))

    # El pretil inclinado sigue la pendiente superior. El pasamanos de abajo va en su otra cara.
    pretil = caja(1.55, -0.24, 0, 1.70, 0.89, FONDO)
    pretil.vertices[:, 1] += ALTO - pretil.vertices[:, 2] / FONDO * ALTO / 2
    piezas["parapeto"].append(pretil)
    pretil_bajo = caja(1.57, -0.23, 0, 1.69, 0.78, FONDO)
    pretil_bajo.vertices[:, 1] += pretil_bajo.vertices[:, 2] / FONDO * ALTO / 2
    piezas["parapeto"].append(pretil_bajo)
    piezas["aluminio"].append(tubo([1.75, 0.89, 0], [1.75, ALTO / 2 + 0.89, FONDO], 0.025, 10))
    piezas["granito"].append(caja(0, ALTO / 2 - 0.19, FONDO, 3.27, ALTO / 2, RELLANO))
    piezas["parapeto"].append(caja(-0.13, ALTO / 2, RELLANO - 0.13, 1.37, ALTO / 2 + 0.93, RELLANO))
    piezas["ladrillo"].extend([
        caja(-0.17, 0, 0, 0.0, 6.30, RELLANO),
        caja(3.26, 0, 0, 3.44, 6.30, RELLANO),
        caja(1.40, 0, RELLANO, 3.44, 6.30, RELLANO + 0.18),
    ])
    piezas["parapeto"].extend([
        caja(0.0, 6.26, 0, 3.44, 6.45, 2.38),
        caja(-0.19, 3.52, 0, 0.01, 3.81, RELLANO),
        caja(3.25, 3.52, 0, 3.46, 3.81, RELLANO),
    ])


def construir():
    escena = trimesh.Scene()

    def agregar(nombre, piezas, desde_local=None):
        escena.graph.update(frame_to=nombre, matrix=desde_local)
        for material, lista in piezas.items():
            nodo = f"{nombre}_{material}".replace(":", "_")
            escena.add_geometry(malla_de(lista, material), node_name=nodo, geom_name=nodo,
                                parent_node_name=nombre)

    b = ANCHO / 2
    caja_escalera = matriz_mueble(b, 0.0, -10.0, 90.0)   # caja local -> maqueta
    pasarela = {
        "granito": [caja(-b, ALTO - 0.21, -LARGO, b, ALTO, 0.0)],
        "parapeto": [caja(-b, ALTO, -LARGO, -b + 0.16, ALTO + 0.95, 0.0)],
        "ladrillo": [
            caja(b, 0.0, -5.75, b + 0.18, 6.40, 0.0),
            caja(b, 0.0, -10.0, b + 0.18, 6.40, -6.68),
            caja(b, 0.0, -LARGO, b + 0.18, 6.40, -13.27),
        ],
        "madera_puerta": [caja(b + 0.02, ALTO, -6.68, b + 0.1, 5.72, -5.75)],
        "crema": [caja(b - 0.025, 6.07, -LARGO, b + 0.30, 6.45, 0.0),
                   caja(b - 0.01, 5.73, -6.68, b + 0.18, 6.08, -5.75)],
        "cartel:letrero_piso2_fm": [cuadro([b - 0.009, 5.02, -9.64], [-1, 0, 0], 0.28, 0.32)],
    }
    for z in (-1.15, -5.95, -10.75, -15.2):
        pasarela["parapeto"].append(caja(-b, 0.0, z - 0.14, -b + 0.29, ALTO - 0.21, z + 0.14))
    agregar("Pasarela_segundo_piso", pasarela)
    tramos = defaultdict(list)
    escalera(tramos)
    agregar("Escalera_con_descanso", tramos, caja_escalera)
    agregar("Galeria_primer_piso", {
        "granito": [caja(-1.75, -0.14, -2.28, 4.92, 0.0, 1.30)],
        "parapeto": [caja(-1.16, 0.0, -2.25, -0.90, 3.60, -1.99),
                     caja(4.48, 0.0, -2.25, 4.76, 3.60, -1.99)],
        "crema": [caja(-1.45, 2.73, -2.26, 4.92, 3.07, -2.02)],
        "verde": [caja(0.89, 0.09, -2.28, 3.46, 2.24, -2.10)],
        "blanco": [cuadro([x, 1.42, -2.095], [0, 0, 1], 0.32, 0.45) for x in (1.79, 2.17)],
    }, caja_escalera)
    agregar("Patio", {
        "pasto": [caja(-8.0, -0.24, -16.0, 8.1, -0.09, -0.82)],
        "vereda": [caja(-1.80, -0.14, -15.98, -0.19, -0.019, -0.91)],
    })
    return escena


if __name__ == "__main__":
    salida = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).with_suffix(".glb")
    escena = construir()
    escena.export(salida)
    print(f"{salida} | {len(escena.geometry)} mallas, {sum(len(m.faces) for m in escena.geometry.values())} triángulos")
