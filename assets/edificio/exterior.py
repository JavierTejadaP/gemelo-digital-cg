"""Geometría del ingreso exterior, según IMG_20261130_162916 e IMG_2548."""
from collections import defaultdict

import numpy as np
import trimesh

from geometria import caja, cuadro, tubo


def mesa_exterior():
    """Mesa de picnic de madera con los dos bancos unidos a los caballetes."""
    piezas = []
    for i in range(5):
        z = -0.35 + i * 0.14
        piezas.append(caja(-0.78, 0.72, z, 0.78, 0.77, z + 0.134))
    for z in (-0.60, 0.36):
        piezas.append(caja(-0.78, 0.39, z, 0.78, 0.44, z + 0.24))
    for x in (-0.58, 0.58):
        piezas.append(caja(x - 0.05, 0.33, -0.61, x + 0.05, 0.40, 0.61))
        piezas.append(caja(x - 0.05, 0.65, -0.33, x + 0.05, 0.73, 0.33))
        for lado in (-1, 1):
            piezas.append(tubo([x, 0.02, lado * 0.56], [x, 0.72, lado * 0.22], 0.064, 4))
    return {"madera_clara": piezas}


def cobertizo_exterior():
    """Calamina y bastidor oscuro. El fondo apoya en el muro y el frente en dos postes."""
    d = defaultdict(list)
    d["calamina"].append(caja(-1.30, 2.04, -1.17, 1.30, 2.07, 1.17))
    for x in np.linspace(-1.24, 1.24, 17):
        d["calamina"].append(caja(x - 0.018, 2.069, -1.17, x + 0.018, 2.084, 1.17))
    for z in (-1.12, 0.0, 1.08):
        d["negro"].append(caja(-1.28, 1.98, z - 0.022, 1.28, 2.05, z + 0.022))
    for x in (-1.23, 1.23):
        d["negro"].append(caja(x - 0.025, 1.98, -1.17, x + 0.025, 2.05, 1.17))
        d["negro"].append(caja(x - 0.023, 0.0, 1.055, x + 0.023, 2.01, 1.105))
    return d


def texto_en_relieve(texto, x, y, ancho, alto):
    """Letras en el plano local XY, con huecos interiores y 9 mm de espesor en +Z."""
    from matplotlib.font_manager import FontProperties
    from matplotlib.textpath import TextPath
    from shapely import Polygon, constrained_delaunay_triangles

    fuente = FontProperties(family="DejaVu Sans", weight="bold")
    contornos = TextPath((0, 0), texto, prop=fuente).to_polygons()
    figura = Polygon()
    for contorno in contornos:
        if len(contorno) > 3:
            figura = figura.symmetric_difference(Polygon(contorno))
    triangulos = [list(t.exterior.coords)[:3] for t in constrained_delaunay_triangles(figura).geoms]
    vertices, caras = np.unique(np.array(triangulos).reshape(-1, 2), axis=0, return_inverse=True)
    minimo = vertices.min(axis=0)
    vertices = (vertices - minimo) / (vertices.max(axis=0) - minimo) * [ancho, alto] + [x, y]
    malla = trimesh.creation.extrude_triangulation(vertices, caras.reshape(-1, 3), height=0.009)
    malla.apply_translation([0, 0, 0.034])
    return malla


def letrero_escuela():
    """Placa, franja curva blanca y letras levantadas. El escudo usa el detalle de IMG_2548."""
    d = defaultdict(list)
    d["cartel_grafito"].append(caja(-1.65, -0.33, 0, 1.65, 0.68, 0.032))
    # Triángulos de una cinta entre el borde recto inferior y la curva del letrero.
    vertices, caras = [], []
    for t in np.linspace(0, 1, 25):
        x = -1.65 + 2.92 * t
        arriba = -0.32 + 0.985 * (1 - t) ** 2.2
        vertices.extend([[x, -0.33, 0.033], [x, arriba, 0.033]])
    for i in range(0, len(vertices) - 2, 2):
        caras.extend([[i, i + 2, i + 3], [i, i + 3, i + 1]])
    d["blanco"].append(trimesh.Trimesh(vertices=vertices, faces=caras, process=False))
    d["blanco"].extend([
        texto_en_relieve("ESCUELA PROFESIONAL", -0.72, 0.465, 1.66, 0.13),
        texto_en_relieve("DE INFORMÁTICA", -0.72, 0.29, 1.30, 0.134),
        texto_en_relieve("UNT", 0.47, -0.11, 0.47, 0.25),
        texto_en_relieve("Escuela de Informática", 1.08, 0.25, 0.51, 0.042),
        texto_en_relieve("UNT", 1.24, 0.15, 0.16, 0.047),
        caja(-0.72, 0.243, 0.034, 0.94, 0.256, 0.041),
        caja(1.005, -0.224, 0.034, 1.017, 0.56, 0.041),
    ])
    d["cartel:escudo_escuela"].append(cuadro([-1.325, -0.025, 0.035], [0, 0, 1], 0.48, 0.57))
    return d


def paños_vereda(rect, y, lado):
    """Paños de concreto separados por juntas, sobre una sola base."""
    x0, z0, x1, z1 = rect
    piezas = [caja(x0, -0.25, z0, x1, y - 0.006, z1)]
    for x in np.arange(x0, x1, lado):
        for z in np.arange(z0, z1, lado):
            piezas.append(caja(x + 0.005, y - 0.006, z + 0.005, min(x + lado, x1) - 0.005,
                               y, min(z + lado, z1) - 0.005))
    return piezas
