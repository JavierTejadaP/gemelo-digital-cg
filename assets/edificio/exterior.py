"""Geometría de la fachada, el parque y el patio de circulación."""
from collections import defaultdict

import numpy as np
import trimesh

from geometria import caja, cilindro, cuadro, prisma, tubo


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


def senal_informatica():
    """Poste galvanizado y placa con el frente de IMG_2549."""
    w, h, base = .88, 1.29, .71
    return {
        "gris_metal": [caja(-.026, 0, -.036, .026, base + .22, .015)],
        "aluminio": [caja(-w / 2, base, 0, w / 2, base + h, .038)],
        "cartel:guia_informatica": [cuadro([0, base + h / 2, .039], [0, 0, 1], w, h)],
    }


def directorio_facultad():
    w, h, y = .53, .72, 1.38
    return {
        "gris_metal": [caja(-w / 2, y - h / 2, 0, w / 2, y + h / 2, .012)],
        "cartel:directorio_fisica": [cuadro([0, y, .013], [0, 0, 1], w, h)],
    }


def lona_bicentenario():
    w, h, base = 2.42, 3.17, .26
    return {
        "azul_oscuro": [caja(-w / 2, base, 0, w / 2, base + h, .025)],
        "cartel:lona_bicentenario": [cuadro([0, base + h / 2, .026], [0, 0, 1], w, h)],
    }


def isla_parque():
    """Isla elevada de tierra con borde irregular, como en el Parque de la Ciencia."""
    n = 36
    vertices = [[0, .47, 0]]
    for radio, altura in ((.42, .36), (.79, .18), (1, -.015)):
        for i in range(n):
            t = 2 * np.pi * i / n
            r = radio * (1 + .095 * np.sin(5 * t) + .05 * np.cos(7 * t))
            vertices.append([5.8 * r * np.cos(t), altura, 2.85 * r * np.sin(t)])
    caras = [[0, 1 + (i + 1) % n, 1 + i] for i in range(n)]
    for a in (1, 1 + n):
        for i in range(n):
            j = (i + 1) % n
            caras.extend([[a + i, a + j, a + n + i], [a + j, a + n + j, a + n + i]])
    return {"tierra_parque": [trimesh.Trimesh(vertices, caras, process=False)]}


def follaje(centro, radios, fase, detalle=2):
    copa = trimesh.creation.icosphere(subdivisions=detalle)
    v = copa.vertices
    relieve = 1 + .11 * np.sin(7 * v[:, 0] + fase) * np.cos(8 * v[:, 2] - fase)
    copa.vertices = v * relieve[:, None] * radios + centro
    return copa


def arbol(alto, copa, claro):
    """Tronco, raíces visibles y ramas bajo varios grupos de follaje."""
    p = defaultdict(list)
    p["corteza"].extend([
        tubo([0, 0, 0], [.11, alto * .42, -.10], alto * .04, 10),
        tubo([.11, alto * .40, -.10], [-.17, alto * .71, .15], alto * .024, 8),
    ])
    for i in range(6):
        a = 2 * np.pi * i / 6
        dx, dz = np.cos(a), np.sin(a)
        p["corteza"].append(tubo([dx * .12, .15, dz * .12], [dx * .94, .015, dz * .94], .095, 7))
        final = [copa * .63 * dx, alto * (.76 + .065 * (i % 3)), copa * .57 * dz]
        p["corteza"].append(tubo([.11, alto * .39, -.10], final, alto * .013, 8))
        mat = ("copa_oscura", "hoja", claro)[i % 3]
        p[mat].append(follaje(final, [copa * .58, alto * .18, copa * .53], i, detalle=3))
    p[claro].append(follaje([.1, alto * .91, 0], [copa * .58, alto * .18, copa * .63], 2, detalle=3))
    return p


def arbol_ancho():
    return arbol(6.5, 3.0, "copa_clara")


def arbol_alto():
    return arbol(8.3, 3.1, "hoja")


def arbusto(flores):
    p = defaultdict(list)
    for i, (x, y, z) in enumerate(((-.26, .30, .08), (.22, .28, .17), (0, .48, -.16), (.02, .30, .28))):
        p["hoja" if i % 2 else "copa_clara"].append(follaje([x, y, z], [.34, .32, .26], i))
        if flores:
            for j in range(4):
                a = j * 2.4 + i
                p["flor_rosa"].append(follaje([x + .26 * np.cos(a), y + .20, z + .19 * np.sin(a)],
                                               [.072, .052, .062], j))
    return p


def agave():
    """Hojas acanaladas en roseta, con un nervio más claro."""
    p = defaultdict(list)
    for i in range(24):
        a = i * 2.4
        r, h = (.73, .42) if i < 12 else (.38, .72)
        d, ancho = np.array([np.cos(a), 0, np.sin(a)]), np.array([-np.sin(a), 0, np.cos(a)])
        centro = d * (r * .43) + [0, h * .31, 0]
        nervio = centro + [0, .052, 0]
        v = [[0, .06, 0], centro - .059 * ancho, nervio, centro + .059 * ancho, d * r + [0, h, 0]]
        for mat, caras in (("copa_oscura", [[0, 2, 1], [2, 4, 1]]),
                           ("agave_claro", [[0, 3, 2], [2, 3, 4]])):
            p[mat].append(trimesh.Trimesh(v, caras + [f[::-1] for f in caras], process=False))
    return p


def jardin_redondo():
    """Parterre de IMG_2543: adoquines azules y blancos y rocas sobre tierra."""
    p = defaultdict(list)
    p["tierra_parque"].append(cilindro(0, 0, 0, 1.78, .03, 48))
    p["pasto_patio"].append(cilindro(0, .03, 0, 1.18, .02, 48))
    for i in range(24):
        a = i * 2 * np.pi / 24
        b = a + 2 * np.pi / 24 - .025
        pol = [[r * np.cos(t), r * np.sin(t)] for r, t in ((1.18, a), (1.46, a), (1.46, b), (1.18, b))]
        p["azul_jardin" if i % 2 == 0 else "crema"].append(prisma(pol, .02, .11))
    for i in range(24):
        a = i * 2.39996
        r = 1.52 + .18 * (i % 3) / 2
        p["piedra_patio"].append(follaje([r * np.cos(a), .025, r * np.sin(a)], [.11, .065, .09], i))
    return p


def mastil_patio():
    return {"aluminio": [cilindro(0, .24, 0, .028, 6.20, 10)],
            "blanco": [prisma([[-.21, -.21], [.21, -.21], [.21, .21], [-.21, .21]], 0, .24)]}


def banca_parque():
    p = defaultdict(list)
    for x in (-.71, .71):
        p["parapeto"].append(caja(x - .07, 0, -.22, x + .07, .43, .23))
        p["gris_metal"].append(caja(x - .023, .38, -.23, x + .023, .89, -.18))
    for z in (-.17, -.015, .14):
        p["madera_clara"].append(caja(-.88, .43, z - .066, .88, .475, z + .066))
    for y in (.63, .77, .91):
        p["madera_clara"].append(caja(-.88, y - .052, -.23, .88, y + .052, -.19))
    return p


MODELOS_CAMPUS = {
    "senal_informatica": senal_informatica,
    "directorio_facultad": directorio_facultad,
    "lona_bicentenario": lona_bicentenario,
    "isla_parque": isla_parque,
    "arbol_alto": arbol_alto,
    "arbol_ancho": arbol_ancho,
    "arbusto_patio": lambda: arbusto(False),
    "arbusto_flor": lambda: arbusto(True),
    "agave": agave,
    "jardin_redondo": jardin_redondo,
    "mastil_patio": mastil_patio,
    "banca_parque": banca_parque,
}


def terreno_campus():
    # Parque hacia +Z; el patio de césped va al otro lado, junto a la pasarela.
    terreno = [
        {"nombre": "Terreno_Pasto", "rect": [-40, -45, 90, 40], "material": "tierra_parque"},
        {"nombre": "CespedPatio", "rect": [4.0, -25.0, 37.2, -11.12], "material": "pasto_patio", "y": -.116},
    ]
    for nombre, rect, y, paño in (
        ("Terreno_Vereda", [-15, -3.85, 0, 2.1], -.11, .92),
        ("VeredaFrenteIzq", [-2.68, -9.59, 3.516, -3.85], -.11, .96),
        ("VeredaExterior", [-3.60, 2.10, 3.516, 11.86], -.11, .94),
        ("PlataformaMesas", [.87, 1.96, 3.49, 9.36], -.02, .84),
        ("VeredaLateral", [3.516, 9.609, 78.5, 11.86], -.11, .96),
        ("CaminoParque", [-6.05, 11.86, -3.07, 29.6], -.11, .94),
        ("EnlaceParque", [-6.05, 5.3, -3.60, 11.86], -.11, .94),
        ("VeredaPatio", [3.516, -11.12, 42.6, -9.609], -.11, .94),
        ("EnlacePatio", [37.2, -28.899, 39.4, -11.12], -.11, .94),
        ("VeredaFondo", [77.49, -7.77, 79.8, 9.609], -.11, .94),
    ):
        terreno.append({"nombre": nombre, "rect": rect, "material": "vereda", "y": y, "paño": paño})
    return terreno


def objetos_campus(piso, mueble, espesor_muro):
    """Distribución de campo. Las masas vegetales se agrupan fuera de las veredas."""
    piso["detalles"].append(mueble("DirectorioFacultad", "directorio_facultad",
                                   -espesor_muro / 2 - .004, -1.39, -90))
    for k, (x, z) in enumerate(((3, 16.4), (16, 17.7), (28.2, 20), (55, 22), (68.7, 20.4), (10, 27))):
        piso["detalles"].append(mueble(f"IslaParque_{k}", "isla_parque", x, z, k * 18, y=-.112))
    for k, (x, z, y) in enumerate((
        (2.5, 16.2, .28), (10.3, 14.7, -.12), (15, 17.6, .27), (21.5, 25.5, -.12),
        (29.1, 20.2, .24), (35, 14.5, -.12), (46, 15.4, -.12), (49, 27, -.12),
        (55.7, 22, .25), (64, 13.7, -.12), (69, 20.4, .28), (75.3, 26, -.12),
        (7, 27, .12), (13, 28.2, .09), (-9.8, 9.1, -.12), (-11.7, 17.8, -.12),
        (5.2, -25.8, -.12), (16.2, -26.5, -.12), (29, -27.6, -.12),
    )):
        tipo = "arbol_alto" if k % 3 == 0 else "arbol_ancho"
        piso["mobiliario"].append(mueble(f"ArbolParque_{k}", tipo, x, z, k * 37, [.68, .68, 0], y=y))
    for k, (x, z, tipo, huella) in enumerate((
        (-2.80, 13.12, "senal_informatica", [.08, .09, 0]),
        (3.5, 13.49, "banca_parque", [1.76, .47, 0]),
        (20.8, 13.39, "banca_parque", [1.76, .47, 0]),
        (34.0, -13.18, "banca_parque", [1.76, .47, 0]),
        (34.7, -15.55, "jardin_redondo", [3.56, 3.56, 0]),
    )):
        piso["mobiliario"].append(mueble(f"EquipamientoCampus_{k}", tipo, x, z, 0, huella, y=-.115))
    detalle = piso["detalles"]
    detalle.append(mueble("FlorDelParterre", "arbusto_flor", 34.7, -15.55, 0, y=-.065))
    for k, x in enumerate((14.8, 23.3, 30.5)):
        piso["mobiliario"].append(mueble(f"MastilPatio_{k}", "mastil_patio", x, -18.2, 0,
                                         [.42, .42, 0], y=-.115))
    for k, x in enumerate((6.5, 10.6, 15.1, 19.0, 23.6, 27.7, 31.8, 35.9)):
        z = -11.83 - .16 * (k % 3)
        piso["mobiliario"].append(mueble(f"ArbustoPatio_{k}", "arbusto_patio", x, z, k * 47,
                                         [1.2, 1.1, 0], y=-.115))
    for k, (x, z) in enumerate(((32.5, -13.3), (31.6, -13.7), (35.8, -13.5), (36.4, -14.7),
                                (4.3, -12.4), (5.15, -12.82), (-2.2, 12.65), (-1.25, 13.05))):
        piso["mobiliario"].append(mueble(f"Agave_{k}", "agave", x, z, k * 47, [1.32, 1.32, 0], y=-.115))
    for k, (x, z) in enumerate(((-1.84, 14.1), (.3, 13.55), (21, 14.2), (29.6, 14.1),
                                (34.4, -12.1), (9.4, -13.1), (29.1, -21.6))):
        piso["mobiliario"].append(mueble(f"MacizoFloral_{k}", "arbusto_flor", x, z, k * 75,
                                         [1.2, 1.1, 0], y=-.115))
