"""
Objetos del 3er piso sacados de las FOTOS DE CAMPO (24-27/11/2026, carpeta TERCER PISO).

Cada función devuelve {material: [mallas]} en coordenadas LOCALES del objeto. Convenciones:
  - Origen en el piso (y = 0).
  - Objetos de pared: la pared es el plano z = 0 y el objeto sale hacia +Z (su cara mira a +Z).
    En armar_json.py el 'rumbo' gira +Z hacia el pasillo o el aula (M = T · R_y(rumbo)).
  - Material "cartel:<nombre>" = foto recortada en assets/texturas/fotos/<nombre>.jpg.
Las medidas salen de las fotos tomando como escala el zócalo (1.20 m), las puertas (2.13 m) y
las carpetas (tablero de 55 cm); los carteles conservan la proporción de su recorte.
"""
from collections import defaultdict

import numpy as np
import trimesh

from laboratorios import MODELOS as MODELOS_LABORATORIOS
from exterior import MODELOS_CAMPUS, cobertizo_exterior, letrero_escuela, mesa_exterior
from geometria import caja, cilindro, cuadro, girada, prisma, rect_redondeado, tubo

FRENTE = (0, 0, 1)   # normal de la cara visible de los objetos de pared


def _cartel(p, nombre, ancho, alto, yc, z=0.006):
    """Foto pegada a z (delante de la pared) con su centro a la altura yc."""
    p["cartel:" + nombre].append(cuadro([0, yc, z], FRENTE, ancho, alto))


def _con_placa(nombre, ancho, alto, yc, fondo="negro", grosor=0.01):
    """Cartel sobre una placa delgada (acrílico, lámina) del mismo tamaño."""
    def modelo():
        p = defaultdict(list)
        p[fondo].append(caja(-ancho / 2, yc - alto / 2, 0, ancho / 2, yc + alto / 2, grosor))
        _cartel(p, nombre, ancho, alto, yc, grosor + 0.001)
        return p
    return modelo


def _disco_con_foto(centro, r, uv_centro, uv_radio, lados=24):
    """Disco plano que mira a +Z (abanico de triángulos desde el centro) con su trozo de foto:
    el vértice en el ángulo t toma (u, v) = uv_centro + uv_radio · (cos t, sin t)."""
    t = np.linspace(0, 2 * np.pi, lados, endpoint=False)
    v = np.vstack([centro, np.c_[centro[0] + r * np.cos(t), centro[1] + r * np.sin(t), np.full(lados, centro[2])]])
    caras = [[0, 1 + i, 1 + (i + 1) % lados] for i in range(lados)]   # antihorario visto desde +Z
    m = trimesh.Trimesh(vertices=v, faces=caras, process=False)
    (uc, vc), (ru, rv) = uv_centro, uv_radio
    m.metadata["uv"] = np.vstack([[uc, vc], np.c_[uc + ru * np.cos(t), vc + rv * np.sin(t)]])
    return m


def _placa_egresados(nombre, ancho, alto, yc, tramos=((0.0, 1.0),), medallon=None):
    """Placa de promoción (fotos placa_1..8): lámina de granito negro de 1 cm SEPARADA 2 cm de la
    pared por 4 tornillos separadores de cabeza plateada (uno en cada esquina, como en las fotos).
    'tramos' = qué parte de la foto (u0, u1) es cada panel. La placa doble (XXVI "Tim Berners-Lee")
    tiene 2 tramos: entre ellos, en la foto, se ve la pared, y en 3D queda ese mismo hueco.
    'medallon' = (u, v, radio en m): disco de 6 mm encima de los paneles, con su trozo de foto."""
    def modelo():
        p = defaultdict(list)
        z0, z1 = 0.02, 0.03                 # cara de atrás y de adelante de la lámina
        for u0, u1 in tramos:
            w = (u1 - u0) * ancho                        # ancho del panel
            xc = -ancho / 2 + (u0 + u1) / 2 * ancho      # su centro (la foto va de -ancho/2 a +ancho/2)
            p["negro"].append(caja(xc - w / 2, yc - alto / 2, z0, xc + w / 2, yc + alto / 2, z1))
            p["cartel:" + nombre].append(cuadro([xc, yc, z1 + 0.0005], FRENTE, w, alto, u0, u1))
            # Separadores: vástago de la pared a la lámina y cabeza plateada delante de la foto
            for sx in (-1, 1):
                for sy in (-1, 1):
                    x, y = xc + sx * (w / 2 - 0.035), yc + sy * (alto / 2 - 0.035)
                    p["aluminio"].append(tubo([x, y, 0.0], [x, y, z0], 0.005, 8))
                    p["aluminio"].append(tubo([x, y, z1 + 0.001], [x, y, z1 + 0.007], 0.011, 12))
        if medallon:
            u, v, r = medallon
            x, y = -ancho / 2 + u * ancho, yc - alto / 2 + v * alto
            p["negro"].append(tubo([x, y, z1 + 0.001], [x, y, z1 + 0.006], r, 24))
            p["cartel:" + nombre].append(_disco_con_foto([x, y, z1 + 0.007], r, (u, v), (r / ancho, r / alto)))
        return p
    return modelo


def modelo_vitrina_informatica():
    """Vitrina "INFORMATICA" (foto vitrina_informatica.jpg) armada por PIEZAS, como la real:
    gabinete de madera pintada gris azulado, puerta de 4 listones con moldura, vidrio de verdad,
    fondo rojo con los papeles (la foto ENDEREZADA: vitrina_informatica_fondo.jpg), cresta
    ondulada arriba, 2 bisagras y la chapa. Medidas sacadas de la foto (1 px ≈ 1 mm)."""
    p = defaultdict(list)
    W, H, yc = 1.40, 0.94, 1.50          # gabinete: ancho, alto y altura del centro
    y0, y1 = yc - H / 2, yc + H / 2
    pintura = "gris_vitrina"
    # 1) Gabinete: tablero de fondo (z 0..1.2 cm) y 4 costados de 2 cm (z 1.2..7 cm)
    t = 0.02
    p[pintura] += [caja(-W / 2, y0, 0.0, W / 2, y1, 0.012),
                   caja(-W / 2, y1 - t, 0.012, W / 2, y1, 0.07), caja(-W / 2, y0, 0.012, W / 2, y0 + t, 0.07),
                   caja(-W / 2, y0 + t, 0.012, -W / 2 + t, y1 - t, 0.07),
                   caja(W / 2 - t, y0 + t, 0.012, W / 2, y1 - t, 0.07)]
    # 2) Puerta: listones de 7.5 cm a los lados y 6 cm arriba y abajo (z 7..9.5 cm)
    rs, rt, z0, z1 = 0.075, 0.06, 0.07, 0.095
    xi, yi0, yi1 = W / 2 - rs, y0 + rt, y1 - rt    # borde del hueco que deja ver el fondo
    p[pintura] += [caja(-W / 2, yi1, z0, W / 2, y1, z1), caja(-W / 2, y0, z0, W / 2, yi0, z1),
                   caja(-W / 2, yi0, z0, -xi, yi1, z1), caja(xi, yi0, z0, W / 2, yi1, z1)]
    # 3) Moldura de 1.2 cm alrededor del hueco, sobre los listones (da el relieve del marco)
    b, zm = 0.012, 0.103
    p[pintura] += [caja(-xi - b, yi1, z1, xi + b, yi1 + b, zm), caja(-xi - b, yi0 - b, z1, xi + b, yi0, zm),
                   caja(-xi - b, yi0, z1, -xi, yi1, zm), caja(xi, yi0, z1, xi + b, yi1, zm)]
    # 4) Vidrio de 4 mm, metido 1 cm dentro de los listones (sus bordes no se ven)
    p["vidrio"].append(caja(-xi - 0.01, yi0 - 0.01, 0.081, xi + 0.01, yi1 + 0.01, 0.085))
    # 5) Fondo: la foto enderezada, 1 mm delante del tablero, del tamaño del hueco de la puerta
    p["cartel:vitrina_informatica_fondo"].append(cuadro([0, yc, 0.013], FRENTE, 2 * xi, yi1 - yi0))
    # 6) Cresta ondulada sobre el gabinete (3 lomas). La curva es NO convexa, así que se arma con
    #    tiras verticales (cada una un trapecio convexo). Cada tira se hace con prisma() en el plano
    #    XZ y se gira -90° en X: (x, y, z) -> (x, z, -y); así su altura queda en Y y su grosor en Z.
    wc = 0.92 * W
    alto_cresta = lambda x: 0.022 + 0.03 * (0.5 + 0.5 * np.cos(2 * np.pi * x / (wc / 3)))
    xs = np.linspace(-wc / 2, wc / 2, 37)
    for xa, xb in zip(xs, xs[1:]):
        tira = prisma([[xa, 0.0], [xb, 0.0], [xb, alto_cresta(xb)], [xa, alto_cresta(xa)]], -0.025, 0.0)
        p[pintura].append(girada(tira, grados_x=-90, mover=(0, y1, 0)))
    # 7) Bisagras (arriba, sobre el listón) y chapa redonda al centro del listón de abajo
    for xb in (-0.38, 0.42):
        p["aluminio"].append(caja(xb - 0.035, y1 - 0.016, z1, xb + 0.035, y1 - 0.004, z1 + 0.004))
    p["laton"].append(tubo([0, y0 + rt / 2, z1], [0, y0 + rt / 2, z1 + 0.008], 0.011, 12))
    p["negro"].append(tubo([0, y0 + rt / 2, z1 + 0.008], [0, y0 + rt / 2, z1 + 0.009], 0.003, 6))
    return p


def _vitrina_corrediza(fondo, W, H, yc, marco, cruce=-0.01):
    """Vitrina de marco de aluminio (o pintado de negro) con DOS VIDRIOS CORREDIZOS (fotos
    vitrina_escuela.jpg y vitrina_bienestar.jpg), armada por piezas:
      - marco perimetral de 9.5 cm de fondo: 4 cm a los lados, 3 cm arriba y 6 cm abajo (el riel);
      - fondo: la foto ENDEREZADA (<fondo>.jpg), 1 mm delante del tablero;
      - dos vidrios en DOS rieles (uno detrás del otro, 1 cm de separación) que se cruzan en 'cruce',
        cada uno con su perfil vertical en el borde donde se cruzan (los dos perfiles de la foto);
      - el canal del riel abajo y la chapa al centro del marco inferior."""
    def modelo():
        p = defaultdict(list)
        y0, y1 = yc - H / 2, yc + H / 2
        lado, sup, inf, zf = 0.04, 0.03, 0.06, 0.095
        xi, yi0, yi1 = W / 2 - lado, y0 + inf, y1 - sup      # borde del hueco
        # Tablero de fondo y marco perimetral (de z = 1.2 cm hasta el frente, z = 9.5 cm)
        p[marco] += [caja(-W / 2, y0, 0.0, W / 2, y1, 0.012),
                     caja(-W / 2, yi1, 0.012, W / 2, y1, zf), caja(-W / 2, y0, 0.012, W / 2, yi0, zf),
                     caja(-W / 2, yi0, 0.012, -xi, yi1, zf), caja(xi, yi0, 0.012, W / 2, yi1, zf)]
        p["cartel:" + fondo].append(cuadro([0, (yi0 + yi1) / 2, 0.013], FRENTE, 2 * xi, yi1 - yi0))
        # Vidrios: el izquierdo en el riel de atrás, el derecho en el de adelante. Sus bordes de
        # arriba, abajo y de afuera quedan metidos 5 mm en el marco (no se ven).
        m, a, s = 0.005, 0.0225, 0.014       # metido en el marco, medio cruce, ancho del perfil
        for x_a, x_b, perfil, (za, zb) in ((-xi - m, cruce + a, (cruce + a - s, cruce + a), (0.068, 0.076)),
                                           (cruce - a, xi + m, (cruce - a, cruce - a + s), (0.080, 0.088))):
            p["vidrio"].append(caja(x_a, yi0 - m, za + 0.002, x_b, yi1 + m, zb - 0.002))
            p[marco].append(caja(perfil[0], yi0 - m, za, perfil[1], yi1 + m, zb))
        # Canal del riel: perfil de 1.2 cm sobre el marco de abajo (1 mm más angosto que el hueco,
        # para que sus costados no queden en el mismo plano que los del marco: z-fighting)
        p[marco].append(caja(-xi + 0.001, yi0, 0.062, xi - 0.001, yi0 + 0.012, 0.064))
        p[marco].append(caja(-xi + 0.001, yi0, 0.090, xi - 0.001, yi0 + 0.012, 0.092))
        # Chapa redonda al centro del marco de abajo, con su ojo de llave
        yc_chapa = y0 + inf / 2
        p["aluminio"].append(tubo([cruce, yc_chapa, zf], [cruce, yc_chapa, zf + 0.008], 0.011, 12))
        p["negro"].append(tubo([cruce, yc_chapa, zf + 0.008], [cruce, yc_chapa, zf + 0.009], 0.003, 6))
        return p
    return modelo


def modelo_gabinete_incendio():
    """Gabinete contra incendio (plano del 3ro): caja roja de 0.80 x 1.10 m y 25 cm de fondo, puerta
    con marco rojo y VIDRIO; adentro, la manguera blanca enrollada en su carrete; letrero arriba.
    Contra la pared (z = 0), mira a +Z."""
    p = defaultdict(list)
    W, y0, y1, D = 0.80, 0.90, 2.00, 0.25
    p["rojo"] += [caja(-W / 2, y0, 0.0, W / 2, y0 + 0.04, D), caja(-W / 2, y1 - 0.04, 0.0, W / 2, y1, D),
                  caja(-W / 2, y0 + 0.04, 0.0, -W / 2 + 0.04, y1 - 0.04, D),
                  caja(W / 2 - 0.04, y0 + 0.04, 0.0, W / 2, y1 - 0.04, D),
                  caja(-W / 2 + 0.04, y0 + 0.04, 0.0, W / 2 - 0.04, y1 - 0.04, 0.01)]        # caja abierta
    p["rojo"] += [caja(-W / 2, y0, D, W / 2, y0 + 0.06, D + 0.02), caja(-W / 2, y1 - 0.06, D, W / 2, y1, D + 0.02),
                  caja(-W / 2, y0 + 0.06, D, -W / 2 + 0.06, y1 - 0.06, D + 0.02),
                  caja(W / 2 - 0.06, y0 + 0.06, D, W / 2, y1 - 0.06, D + 0.02)]              # marco de la puerta
    p["vidrio"].append(caja(-W / 2 + 0.05, y0 + 0.05, D + 0.006, W / 2 - 0.05, y1 - 0.05, D + 0.012))
    yc = (y0 + y1) / 2 + 0.05
    p["gris_oscuro"].append(tubo([0, yc, 0.01], [0, yc, 0.20], 0.04, 10))                     # eje del carrete
    for k in range(3):                                                                        # manguera
        _anillo(p, "blanco", (0.0, yc, 0.06 + 0.045 * k), 0.24 - 0.02 * k, 0.018, 12)
    p["blanco"].append(caja(-0.28, y1 + 0.04, 0.0, 0.28, y1 + 0.16, 0.01))                   # letrero
    p["rojo"].append(caja(-0.25, y1 + 0.07, 0.01, 0.25, y1 + 0.13, 0.012))
    return p


def modelo_tablero():
    """Tablero eléctrico gris empotrado-saliente (IMG_..._151720): 45 x 125 cm, 12 cm de fondo."""
    p = defaultdict(list)
    p["aluminio"].append(caja(-0.225, 0.85, 0, 0.225, 2.10, 0.12))
    _cartel(p, "tablero", 0.45, 1.25, 1.475, 0.121)
    return p


def modelo_dispensador():
    """Mesita de madera con repisa y bandeja naranja, y encima el dispensador de mesa Oster
    (IMG_..._151725-151811), armado pieza por pieza (no es una foto pegada):
      - cuerpo blanco de 0.30 x 0.32 x 0.40 m con esquinas redondeadas (radio 4 cm);
      - arriba, la tapa con la boca donde se pone el bidón (en las fotos NO hay bidón);
      - al frente, el nicho gris oscuro con los dos caños (rojo = caliente, azul = fría) y sus
        palancas blancas, los dos focos indicadores y la rejilla de goteo;
      - el logo y la etiqueta azul, recortados de la foto, como placas aparte."""
    p = defaultdict(list)
    zc = 0.26                                            # centro de la mesa (pegada a la pared)
    p["madera_clara"] += [caja(-0.28, 0.72, zc - 0.22, 0.28, 0.75, zc + 0.22),   # tablero
                          caja(-0.26, 0.20, zc - 0.20, 0.26, 0.22, zc + 0.20)]   # repisa de abajo
    for sx in (-0.25, 0.25):
        for sz in (zc - 0.19, zc + 0.19):
            p["madera_clara"].append(caja(sx - 0.02, 0, sz - 0.02, sx + 0.02, 0.72, sz + 0.02))
    p["naranja"].append(caja(-0.24, 0.75, zc - 0.19, 0.24, 0.77, zc + 0.19))   # bandeja
    # Cuerpo: prisma de base redondeada (planta en x, z) entre y = 0.78 y 1.17
    y0, y1, fondo = 0.78, 1.17, 0.32
    zf = zc + fondo / 2                                  # cara de adelante
    p["blanco"].append(prisma(rect_redondeado(0.30, fondo, 0.04, cz=zc, pasos=4), y0, y1))
    p["blanco"].append(prisma(rect_redondeado(0.28, fondo - 0.02, 0.035, cz=zc, pasos=4), y1, y1 + 0.015))  # tapa
    p["blanco"].append(cilindro(0, y1 + 0.015, zc, 0.10, 0.012, 32))              # anillo de la boca
    p["negro"].append(cilindro(0, y1 + 0.016, zc, 0.065, 0.012, 32))             # agujero
    # Nicho del frente (gris oscuro) con su borde blanco que sobresale
    nx, ny0, ny1 = 0.105, 0.84, 1.03
    p["gris_oscuro"].append(caja(-nx, ny0, zf - 0.002, nx, ny1, zf + 0.002))
    p["blanco"] += [caja(-nx - 0.012, ny1, zf, nx + 0.012, ny1 + 0.012, zf + 0.012),
                    caja(-nx - 0.012, ny0 - 0.012, zf, -nx, ny1, zf + 0.012),
                    caja(nx, ny0 - 0.012, zf, nx + 0.012, ny1, zf + 0.012)]
    # Caños: base de color (rojo / azul) y palanca blanca encima
    for x, color in ((-0.05, "rojo"), (0.05, "bidon")):
        p[color].append(tubo([x, 0.985, zf], [x, 0.985, zf + 0.045], 0.016, 16))
        p["blanco"] += [tubo([x, 0.985, zf + 0.045], [x, 0.955, zf + 0.05], 0.010, 12),   # pico
                        caja(x - 0.012, 1.0, zf + 0.02, x + 0.012, 1.01, zf + 0.06)]       # palanca
    # Focos indicadores (rojo y verde)
    p["rojo"].append(caja(-0.036, 1.105, zf, -0.024, 1.117, zf + 0.004))
    p["verde"].append(caja(0.024, 1.105, zf, 0.036, 1.117, zf + 0.004))
    # Rejilla de goteo: bandeja gris con ranuras negras, sobresale del nicho
    p["aluminio"].append(caja(-0.10, 0.785, zf - 0.02, 0.10, 0.80, zf + 0.06))
    for k in range(7):
        x = -0.075 + k * 0.025
        p["negro"].append(caja(x - 0.004, 0.80, zf - 0.005, x + 0.004, 0.801, zf + 0.05))
    # Logo y etiqueta (recortes de la foto) pegados al frente
    p["cartel:oster_logo"].append(cuadro([0, 1.08, zf + 0.001], FRENTE, 0.10, 0.03))
    p["cartel:oster_etiqueta"].append(cuadro([0, 0.885, zf + 0.0025], FRENTE, 0.17, 0.065))
    return p


def modelo_maceta():
    """Maceta de barro en soporte de fierro con planta (IMG_..._151442, 151841)."""
    p = defaultdict(list)
    for k in range(3):                                   # 3 patas abiertas
        t = np.radians(90 + 120 * k)
        p["negro"].append(tubo([0.13 * np.cos(t), 0.25, 0.13 * np.sin(t)],
                               [0.20 * np.cos(t), 0.0, 0.20 * np.sin(t)], 0.006, 6))
    p["negro"].append(tubo([0.13, 0.25, 0], [-0.13, 0.25, 0], 0.006, 6))
    p["barro"] += [cilindro(0, 0.25, 0, 0.14, 0.06), cilindro(0, 0.31, 0, 0.17, 0.24)]
    p["tierra"].append(cilindro(0, 0.55, 0, 0.155, 0.003))   # 3 mm SOBRE la maceta (no en su mismo plano)
    hoja = caja(-0.035, -0.004, 0, 0.035, 0.004, 0.55)   # hoja larga y angosta
    for k in range(11):                                  # hojas en abanico, inclinadas hacia afuera
        p["hoja"].append(girada(hoja, grados_y=k * 360 / 11 + 7 * (k % 3), grados_x=-(30 + 12 * (k % 3)),
                                mover=(0, 0.55, 0)))
    return p


def modelo_banca():
    """Banca de madera (IMG_..._151040): 1.20 x 0.35 m, asiento a 45 cm."""
    p = defaultdict(list)
    p["madera"].append(caja(-0.60, 0.42, 0.02, 0.60, 0.46, 0.37))
    for sx in (-0.52, 0.52):
        p["madera"] += [caja(sx - 0.03, 0, 0.04, sx + 0.03, 0.42, 0.08),
                        caja(sx - 0.03, 0, 0.31, sx + 0.03, 0.42, 0.35),
                        caja(sx - 0.03, 0.12, 0.08, sx + 0.03, 0.16, 0.31)]
    return p


def modelo_banca_larga():
    """Banca larga de madera del hall y del pasillo (IMG_1929-1932): 2.00 x 0.30 m, asiento a
    45 cm; dos patas de tablón con corte en V abajo (dos 'pies') y un travesaño entre ellas."""
    p = defaultdict(list)
    p["madera_clara"].append(caja(-1.00, 0.41, 0.02, 1.00, 0.45, 0.32))          # asiento
    for sx in (-0.80, 0.80):
        p["madera_clara"] += [caja(sx - 0.025, 0.22, 0.04, sx + 0.025, 0.41, 0.30),  # tablón
                              caja(sx - 0.025, 0.0, 0.04, sx + 0.025, 0.22, 0.12),   # pie de atrás
                              caja(sx - 0.025, 0.0, 0.22, sx + 0.025, 0.22, 0.30)]   # pie de adelante
    p["madera_clara"].append(caja(-0.80, 0.26, 0.15, 0.80, 0.32, 0.19))          # travesaño
    return p


def modelo_tacho():
    """Tacho verde con tapa vaivén (IMG_..._150650)."""
    p = defaultdict(list)
    p["verde"] += [cilindro(0, 0, 0, 0.19, 0.62), cilindro(0, 0.62, 0, 0.20, 0.06),
                   cilindro(0, 0.68, 0, 0.13, 0.12, 4)]
    p["negro"].append(cilindro(0, 0.40, 0, 0.195, 0.02))  # bolsa sujeta al borde
    return p


def modelo_extintor():
    """Extintor PQS colgado de su gancho y su cartel encima (IMG_..._150409, 151427)."""
    p = defaultdict(list)
    p["aluminio"].append(caja(-0.03, 1.38, 0, 0.03, 1.45, 0.06))        # gancho
    p["rojo"].append(cilindro(0, 0.92, 0.10, 0.08, 0.45))              # cilindro
    p["negro"] += [cilindro(0, 1.37, 0.10, 0.03, 0.08),                # válvula
                   tubo([0.03, 1.40, 0.10], [0.12, 1.25, 0.12], 0.012),  # manguera
                   tubo([0.12, 1.25, 0.12], [0.12, 1.00, 0.14], 0.012)]
    _cartel(p, "extintor", 0.22, 0.33, 1.85)
    return p


def modelo_luz_emergencia():
    """Luz de emergencia blanca con dos focos (IMG_..._151251)."""
    p = defaultdict(list)
    p["blanco"].append(caja(-0.16, 2.06, 0, 0.16, 2.18, 0.09))
    for sx in (-0.09, 0.09):
        p["blanco"].append(tubo([sx, 2.12, 0.09], [sx, 2.12, 0.14], 0.035, 10))
    p["rojo"].append(caja(-0.01, 2.07, 0.09, 0.01, 2.09, 0.095))       # piloto
    return p


def modelo_reloj():
    """Reloj digital (video IMG_1860): caja negra de 0.50 x 0.17 m con la foto de su frente (números
    rojos, fecha y temperatura), a ~2.0 m."""
    p = defaultdict(list)
    p["negro"].append(caja(-0.25, 1.98, 0, 0.25, 2.15, 0.035))
    _cartel(p, "reloj", 0.48, 0.15, 2.065, 0.036)
    return p


def modelo_pizarra():
    """Pizarra acrílica con marco de aluminio (IMG_20261124_091256): 3.40 x 1.40 m."""
    p = defaultdict(list)
    p["aluminio"] += [caja(-1.73, 0.88, 0, 1.73, 2.32, 0.02),
                      caja(-1.73, 0.86, 0, 1.73, 0.90, 0.10)]          # canaleta de plumones
    _cartel(p, "pizarra", 3.40, 1.40, 1.60, 0.021)
    # Écran DESPLEGADO (videos de Info 2 y Lab A): caja negra arriba, tela blanca de 1.80 x 1.24 m hacia
    # la izquierda de la pizarra (tapa su parte de arriba) y la varilla negra de abajo.
    p["negro"] += [caja(-1.55, 2.62, 0.04, 0.35, 2.72, 0.13), caja(-1.52, 1.34, 0.07, 0.32, 1.38, 0.10)]
    p["blanco"].append(caja(-1.50, 1.38, 0.08, 0.30, 2.62, 0.085))
    return p


def modelo_proyector():
    """Proyector colgado del techo con su tubo (IMG_..._124305)."""
    p = defaultdict(list)
    p["blanco"].append(caja(-0.17, 2.50, -0.15, 0.17, 2.62, 0.15))
    p["negro"] += [tubo([0, 2.62, 0], [0, 3.0, 0], 0.025), cilindro(-0.09, 2.53, -0.155, 0.04, 0.06)]
    return p


def modelo_ventilador():
    """Ventilador de pared metálico negro (videos de Info 2 y Lab A): soporte en la pared, brazo y
    cabeza de 0.45 m de diámetro, a ~2.4 m. Mira a +Z."""
    p = defaultdict(list)
    p["negro"] += [caja(-0.06, 2.30, 0.0, 0.06, 2.50, 0.03), tubo([0, 2.40, 0.03], [0, 2.40, 0.16], 0.02, 8)]
    _cabeza_ventilador(p, (0.0, 2.40, 0.36), 0.22)
    return p


def modelo_fluorescente():
    """Equipo fluorescente de 1.20 m colgado bajo el techo (fotos del pasillo y aulas)."""
    p = defaultdict(list)
    p["blanco"].append(caja(-0.62, 2.95, -0.08, 0.62, 2.99, 0.08))
    p["luz"].append(caja(-0.60, 2.93, -0.05, 0.60, 2.95, 0.05))
    return p


def modelo_tuberia():
    """Tramo de 3.5 m de las tuberías que corren bajo el techo del pasillo en los pisos 1 y 2
    (videos IMG_2002 e IMG_1970): un tubo grueso, uno delgado y una abrazadera colgada del techo.
    A lo largo del eje X local; se ponen uno tras otro a lo largo del pasillo."""
    p = defaultdict(list)
    p["negro"] += [tubo([-1.75, 2.62, 0.0], [1.75, 2.62, 0.0], 0.05, 10),
                   tubo([-1.75, 2.62, 0.14], [1.75, 2.62, 0.14], 0.03, 8),
                   caja(-0.02, 2.55, -0.08, 0.02, 2.58, 0.20),                 # abrazadera
                   caja(-0.01, 2.58, 0.05, 0.01, 3.0, 0.07)]                   # colgador
    return p


def modelo_plafon():
    """Plafón cuadrado de 60 x 60 cm pegado al techo (pisos 1 y 2, videos IMG_2002 e IMG_1970)."""
    p = defaultdict(list)
    p["blanco"].append(caja(-0.30, 2.94, -0.30, 0.30, 3.0, 0.30))
    p["luz"].append(caja(-0.27, 2.93, -0.27, 0.27, 2.94, 0.27))
    return p


def modelo_sofa():
    """Sofá de cuero negro de 3 cuerpos de la Sala de Profesores (video IMG_1893): 1.90 x 0.85 m.
    Respaldar contra la pared (z = 0), asiento hacia +Z."""
    p = defaultdict(list)
    p["negro"] += [caja(-0.95, 0.10, 0.0, 0.95, 0.45, 0.85),        # base y cojines del asiento
                   caja(-0.95, 0.45, 0.0, 0.95, 0.85, 0.22),        # respaldar
                   caja(-0.95, 0.10, 0.0, -0.78, 0.65, 0.85),       # brazos
                   caja(0.78, 0.10, 0.0, 0.95, 0.65, 0.85)]
    p["metal"] += [cilindro(sx, 0.0, sz, 0.02, 0.10, 8) for sx in (-0.85, 0.85) for sz in (0.1, 0.75)]
    return p


def _anillo(p, mat, c, r, grosor=0.006, lados=20, caras=3):
    """Aro de alambre en el plano XY (eje Z), centro c = (x, y, z): 'lados' tubitos en polígono."""
    t = np.linspace(0, 2 * np.pi, lados + 1)
    pts = [[c[0] + r * np.cos(a), c[1] + r * np.sin(a), c[2]] for a in t]
    p[mat] += [tubo(a, b, grosor, caras) for a, b in zip(pts, pts[1:])]


def _cabeza_ventilador(p, c, r=0.22, mat="negro"):
    """Cabeza de ventilador que mira a +Z: motor detrás, 3 aspas inclinadas y la rejilla (3 aros
    adelante y atrás, unidos por 12 rayos). c = centro de las aspas."""
    x, y, z = c
    p[mat].append(tubo([x, y, z - 0.16], [x, y, z - 0.03], 0.075, 14))                    # motor
    p[mat].append(tubo([x, y, z - 0.03], [x, y, z + 0.01], 0.035, 10))                    # buje
    for k in range(3):                                                                    # aspas
        aspa = girada(caja(0.03, -0.055, -0.004, r - 0.03, 0.055, 0.004), grados_x=18)
        aspa.apply_transform(trimesh.transformations.rotation_matrix(np.radians(120 * k), [0, 0, 1]))
        aspa.apply_translation([x, y, z])
        p["gris_oscuro"].append(aspa)
    for zz in (z - 0.06, z + 0.06):                                                       # rejilla
        for rr in (r * 0.5, r):
            _anillo(p, mat, (x, y, zz), rr, 0.004, 12)
    for k in range(8):
        a = 2 * np.pi * k / 8
        q = [x + r * np.cos(a), y + r * np.sin(a)]
        p[mat] += [tubo([x, y, z + 0.07], [q[0], q[1], z + 0.06], 0.003, 3),
                   tubo([q[0], q[1], z - 0.06], [q[0], q[1], z + 0.06], 0.004, 3)]


def _monitor(p, x, y, z, ancho=0.52, alto=0.31, mira=1.0):
    """Monitor plano (videos de los labs): pantalla oscura con marco negro, carcasa trasera más
    angosta, cuello y base. La pantalla mira a +Z si mira = +1 (a -Z si -1); (x, y, z) = centro del
    borde de abajo de la pantalla, en la cara de atrás del marco."""
    s = mira
    zb, zf = sorted([z, z + 0.018 * s])
    p["negro"].append(caja(x - ancho / 2, y, zb, x + ancho / 2, y + alto, zf))                       # marco
    zp = z + 0.0185 * s
    p["pantalla"].append(caja(x - ancho / 2 + 0.012, y + 0.02, min(zp, zp + 0.001 * s),
                              x + ancho / 2 - 0.012, y + alto - 0.012, max(zp, zp + 0.001 * s)))     # pantalla
    zc0, zc1 = sorted([z, z - 0.04 * s])
    p["negro"].append(caja(x - ancho * 0.3, y + 0.06, zc0, x + ancho * 0.3, y + alto - 0.06, zc1))   # carcasa
    zq0, zq1 = sorted([z - 0.06 * s, z - 0.03 * s])
    p["negro"].append(caja(x - 0.025, y - 0.10, zq0, x + 0.025, y + 0.10, zq1))                     # cuello
    zb0, zb1 = sorted([z - 0.13 * s, z + 0.03 * s])
    p["negro"].append(caja(x - 0.11, y - 0.11, zb0, x + 0.11, y - 0.10, zb1))                       # base


def _silla_negra(p, x, z):
    """Silla apilable del Lab A (IMG_..._155256, 155342): asiento y respaldo negros sobre un
    marco de tubo negro. Quien se sienta mira a -Z (hacia la mesa); el respaldo queda en +Z."""
    p["negro"] += [caja(x - 0.21, 0.44, z - 0.21, x + 0.21, 0.47, z + 0.20),            # asiento
                   caja(x - 0.20, 0.62, z + 0.20, x + 0.20, 0.88, z + 0.23)]            # respaldo
    for sx in (-0.19, 0.19):
        p["negro"] += [tubo([x + sx, 0.0, z - 0.19], [x + sx, 0.44, z - 0.17], 0.011, 6),   # patas delanteras
                       tubo([x + sx, 0.0, z + 0.24], [x + sx, 0.88, z + 0.215], 0.011, 6)]  # traseras + respaldo


def modelo_mesa_computo_doble():
    """Mesa de cómputo del Lab A para DOS alumnos (IMG_..._155256, 155315, 155320, 155342, 155344):
    tablero blanco de 1.50 x 0.60 m con canto oscuro a 0.755 m; costados, divisor central y faldón
    blancos; 2 bandejas de teclado; postes grises al frente. Encima: 2 monitores con pie en V,
    2 CPU (HP Z2) al centro y un UPS. Delante, 2 sillas negras. Pegada a la pared: el alumno
    mira a -Z local (a la pared) y las sillas quedan en +Z."""
    p = defaultdict(list)
    W, D, yt = 1.50, 0.60, 0.755
    # Tablero (2.5 cm) y canto oscuro de 1 cm alrededor
    p["blanco"].append(caja(-W / 2 + 0.01, yt - 0.025, -D / 2 + 0.01, W / 2 - 0.01, yt, D / 2 - 0.01))
    p["gris_oscuro"] += [caja(-W / 2, yt - 0.025, -D / 2, W / 2, yt, -D / 2 + 0.01),
                         caja(-W / 2, yt - 0.025, D / 2 - 0.01, W / 2, yt, D / 2),
                         caja(-W / 2, yt - 0.025, -D / 2 + 0.01, -W / 2 + 0.01, yt, D / 2 - 0.01),
                         caja(W / 2 - 0.01, yt - 0.025, -D / 2 + 0.01, W / 2, yt, D / 2 - 0.01)]
    # Costados, divisor central y faldón (melamina blanca de 2.5 cm), bajo el tablero
    yb = yt - 0.025
    p["blanco"] += [caja(-W / 2 + 0.02, 0.0, -D / 2 + 0.03, -W / 2 + 0.045, yb, D / 2 - 0.05),
                    caja(W / 2 - 0.045, 0.0, -D / 2 + 0.03, W / 2 - 0.02, yb, D / 2 - 0.05),
                    caja(-0.0125, 0.0, -D / 2 + 0.03, 0.0125, yb, D / 2 - 0.05),
                    caja(-W / 2 + 0.045, 0.15, -D / 2 + 0.035, W / 2 - 0.045, yb, -D / 2 + 0.055)]   # faldón
    # Postes grises al frente (esquinas y centro), delante de los costados
    p["gris_oscuro"] += [caja(x - 0.015, 0.0, D / 2 - 0.05, x + 0.015, yb, D / 2 - 0.02)
                         for x in (-W / 2 + 0.035, 0.0, W / 2 - 0.035)]
    for s in (-1, 1):                           # s = -1 puesto izquierdo, +1 derecho
        xc = s * W / 4                          # centro de cada puesto
        # Bandeja del teclado (entre el costado y el divisor) con su canto, y teclado y mouse encima
        p["blanco"].append(caja(xc - 0.33, 0.62, -0.12, xc + 0.33, 0.635, 0.24))
        p["gris_oscuro"].append(caja(xc - 0.33, 0.62, 0.24, xc + 0.33, 0.635, 0.25))
        p["negro"] += [caja(xc - 0.22, 0.635, 0.02, xc + 0.18, 0.655, 0.16),          # teclado
                       caja(xc + 0.22, 0.635, 0.06, xc + 0.28, 0.66, 0.15)]           # mouse
        # Monitor: pantalla de 0.54 x 0.32 m, cuello y pie en V (dos patas abiertas hacia adelante)
        xm = s * 0.48
        _monitor(p, xm, yt + 0.11, -0.17, 0.54, 0.32, mira=1.0)
        p["gris_oscuro"] += [tubo([xm, yt + 0.006, -0.14], [xm + d * 0.20, yt + 0.006, 0.0], 0.008, 6)
                             for d in (-1, 1)]
        # CPU HP Z2 (0.17 x 0.37 x 0.38 m) parada al centro de la mesa, el frente hacia el alumno
        xt = s * 0.11
        p["negro"].append(caja(xt - 0.085, yt, -0.26, xt + 0.085, yt + 0.37, 0.12))
        p["gris_oscuro"].append(caja(xt - 0.06, yt + 0.03, 0.12, xt + 0.06, yt + 0.15, 0.122))   # rejilla
        _silla_negra(p, xc, 0.62)
    # UPS pequeño entre los CPU, con su luz roja
    p["negro"].append(caja(-0.025, yt, 0.13, 0.025, yt + 0.13, 0.28))
    p["rojo"].append(caja(-0.008, yt + 0.09, 0.28, 0.008, yt + 0.105, 0.282))
    return p


def modelo_muebles_guardados():
    """Muebles viejos guardados al fondo del pasaje de la Dirección (IMG_2343, IMG_2344 y video
    IMG_1892 a los 30 s): escritorio de melamina oscura con canto de madera y repisa abajo; encima,
    un estante volteado y un tablero negro apoyados hacia la pared, un tubo plateado enrollado; al
    costado, una plancha transparente apoyada en el muro. Contra la pared (z = 0), mira a +Z."""
    p = defaultdict(list)
    # Escritorio de 0.70 x 0.45 m a 0.75 m: tablero, costados y repisa
    p["gris_oscuro"] += [caja(-0.35, 0.72, 0.0, 0.35, 0.75, 0.45),
                         caja(-0.35, 0.0, 0.02, -0.32, 0.72, 0.43), caja(0.32, 0.0, 0.02, 0.35, 0.72, 0.43),
                         caja(-0.32, 0.10, 0.02, 0.32, 0.12, 0.40)]
    p["madera"].append(caja(-0.35, 0.72, 0.45, 0.35, 0.75, 0.46))                     # canto de madera
    # Estante volteado (marco abierto de 0.30 x 0.45 x 0.25 m) inclinado 8° hacia la pared
    estante = [caja(-0.30, 0.0, 0.0, -0.28, 0.45, 0.25), caja(-0.02, 0.0, 0.0, 0.0, 0.45, 0.25),
               caja(-0.28, 0.20, 0.0, -0.02, 0.22, 0.25)]
    p["gris_oscuro"] += [girada(m, grados_x=-8, mover=(0.0, 0.751, 0.08)) for m in estante]
    p["madera"].append(girada(caja(-0.30, 0.45, 0.0, 0.0, 0.47, 0.25), grados_x=-8, mover=(0.0, 0.751, 0.08)))
    # Tablero negro de 0.36 x 0.30 m apoyado contra el estante, y el tubo plateado enrollado (2 vueltas)
    p["negro"].append(girada(caja(0.0, 0.0, 0.0, 0.33, 0.30, 0.012), grados_x=-12, mover=(0.0, 0.751, 0.22)))
    t = np.linspace(0, 2 * np.pi, 13)
    for cx in (0.09, 0.24):
        anillo = [[cx + 0.075 * np.cos(a), 0.765, 0.33 + 0.05 * np.sin(a)] for a in t]
        p["aluminio"] += [tubo(q0, q1, 0.012, 6) for q0, q1 in zip(anillo, anillo[1:])]
    # Plancha transparente (acrílico) apoyada en el muro del costado
    p["vidrio"].append(girada(caja(-0.003, 0.0, 0.0, 0.003, 0.90, 0.55), mover=(0.37, 0.0, 0.03)))
    return p


def modelo_escritorio_cubiculo():
    """Escritorio de docente de los cubículos (video IMG_1888 del Cubículo 5): metálico gris de
    1.20 x 0.60 m con tablero negro a 0.75 m, cajonera a la derecha, monitor y teclado, y silla negra.
    Quien lo usa mira a -Z local (la silla queda en +Z), como las mesas de cómputo."""
    p = defaultdict(list)
    p["negro"].append(caja(-0.60, 0.72, -0.30, 0.60, 0.75, 0.30))                       # tablero
    p["gris_metal"] += [caja(-0.60, 0.0, -0.30, -0.57, 0.72, 0.28),                      # costado izq.
                        caja(-0.57, 0.20, -0.30, 0.18, 0.72, -0.28),                     # faldón
                        caja(0.18, 0.0, -0.30, 0.60, 0.72, 0.28)]                        # cajonera
    p["negro"] += [caja(0.22, y, 0.28, 0.56, y + 0.005, 0.282) for y in (0.24, 0.46, 0.66)]  # juntas de cajones
    p["laton"] += [caja(0.35, y, 0.282, 0.43, y + 0.015, 0.29) for y in (0.34, 0.56, 0.68)]  # tiradores
    p["negro"] += [caja(-0.30, 0.82, -0.22, 0.20, 1.12, -0.20), caja(-0.07, 0.75, -0.22, -0.03, 0.83, -0.18),
                   caja(-0.15, 0.75, -0.25, 0.05, 0.76, -0.15),                          # monitor y pie
                   caja(-0.28, 0.75, -0.02, 0.12, 0.77, 0.12)]                           # teclado
    p["luz"].append(caja(-0.28, 0.84, -0.199, 0.18, 1.10, -0.198))
    _silla_negra(p, -0.10, 0.62)
    return p


def modelo_estante_libros():
    """Estante de madera rojiza con libros y archivadores (video IMG_1888): 0.90 x 0.35 x 1.80 m,
    5 repisas; contra la pared (z = 0), mira a +Z."""
    p = defaultdict(list)
    W, D, Ht = 0.90, 0.35, 1.80
    p["madera"] += [caja(-W / 2, 0.0, 0.0, -W / 2 + 0.02, Ht, D), caja(W / 2 - 0.02, 0.0, 0.0, W / 2, Ht, D),
                    caja(-W / 2 + 0.02, 0.0, 0.0, W / 2 - 0.02, Ht, 0.01)]               # costados y fondo
    gen = np.random.default_rng(5)
    colores = ["azul_oscuro", "rojo", "blanco", "amarillo", "verde", "negro"]
    for k in range(5):
        y = 0.05 + k * 0.36
        p["madera"].append(caja(-W / 2 + 0.02, y - 0.02, 0.01, W / 2 - 0.02, y, D))     # repisa
        x = -W / 2 + 0.04
        while x < W / 2 - 0.10 and k < 4:                                                 # libros
            a = gen.uniform(0.03, 0.07)
            p[colores[gen.integers(len(colores))]].append(caja(x, y, 0.04, x + a, y + gen.uniform(0.20, 0.30), D - 0.05))
            x += a + 0.003
    return p


def modelo_cuarto_deposito():
    """Cuartito cerrado dentro del cubículo 308 (rectángulo del plano del 3ro: ~2.4 x 3.5 m), con su
    puerta de madera cerrada al frente (+Z local). Pared crema con zócalo, del alto del piso."""
    p = defaultdict(list)
    W, D = 2.40, 3.50
    p["zocalo"].append(caja(-W / 2, 0.0, 0.0, W / 2, 1.20, D))
    p["pared"].append(caja(-W / 2, 1.20, 0.0, W / 2, 3.40, D))
    p["madera_puerta"].append(caja(-0.40, 0.0, D, 0.40, 2.10, D + 0.03))
    p["laton"].append(caja(0.28, 1.00, D + 0.03, 0.34, 1.04, D + 0.06))
    return p


def modelo_canaleta():
    """Tramo de 1.5 m de la canaleta blanca de cables pegada a la pared a 0.35 m, con un tomacorriente
    doble al centro (video IMG_2385 de Info 2 y los laboratorios). Contra la pared (z = 0), mira a +Z."""
    p = defaultdict(list)
    p["blanco"] += [caja(-0.75, 0.33, 0.0, 0.75, 0.39, 0.035),                       # canaleta
                    caja(-0.06, 0.30, 0.0, 0.06, 0.42, 0.05)]                         # caja del tomacorriente
    p["negro"] += [caja(x - 0.006, 0.355, 0.05, x + 0.006, 0.375, 0.052) for x in (-0.03, -0.018, 0.018, 0.03)]
    return p


def modelo_jardinera():
    """Tramo de 3.4 m de la jardinera de concreto de la azotea oeste (fotos IMG_1974-1976): cajón de
    0.60 m de ancho y 0.50 m de alto contra el parapeto (z = 0), con tierra, 3 arbustos y racimos de
    flores rojas encima y colgando hacia afuera. Mira a +Z local."""
    p = defaultdict(list)
    L, A, h = 3.4, 0.60, 0.50
    p["parapeto"] += [caja(-L / 2, 0.0, 0.0, L / 2, 0.08, A),                         # fondo
                      caja(-L / 2, 0.08, A - 0.08, L / 2, h, A),                      # pared del frente
                      caja(-L / 2, 0.08, 0.0, -L / 2 + 0.08, h, A - 0.08),            # extremos
                      caja(L / 2 - 0.08, 0.08, 0.0, L / 2, h, A - 0.08)]
    p["tierra"].append(caja(-L / 2 + 0.08, 0.08, 0.0, L / 2 - 0.08, h - 0.06, A - 0.08))
    gen = np.random.default_rng(3)                     # siempre los mismos arbustos
    for xb in (-1.05, 0.0, 1.05):
        for k in range(3):                             # arbusto: 3 bloques verdes girados
            w = gen.uniform(0.32, 0.42)      # girado cabe en el cajón: no atraviesa el parapeto
            p["hoja"].append(girada(caja(-w / 2, 0, -w / 2, w / 2, gen.uniform(0.35, 0.55), w / 2),
                                    grados_y=gen.uniform(0, 90), mover=(xb + gen.uniform(-0.15, 0.15), h - 0.06, 0.30)))
        for k in range(9):                             # flores: racimos rojos arriba y hacia afuera
            s = gen.uniform(0.10, 0.18)
            x, y, z = xb + gen.uniform(-0.35, 0.35), h + gen.uniform(0.15, 0.50), gen.uniform(0.12, 0.48)
            p["rojo"].append(girada(caja(-s / 2, 0, -s / 2, s / 2, s, s / 2), grados_y=gen.uniform(0, 90), mover=(x, y, z)))
    return p


def modelo_varillas():
    """Varillas de fierro que asoman de la losa de la azotea para columnas futuras (fotos IMG_1973-1977):
    4 varillas de 5/8" en un cuadrado de 20 cm, de 0.6-0.75 m, un poco dobladas, oxidadas."""
    p = defaultdict(list)
    for i, (sx, sz) in enumerate(((-0.1, -0.1), (0.1, -0.1), (-0.1, 0.1), (0.1, 0.1))):
        alto = 0.60 + 0.05 * i
        p["metal"].append(tubo([sx, 0.0, sz], [sx * 1.3, alto, sz * 1.3], 0.008, 6))
    return p


def modelo_camara_seguridad():
    """Cámara de seguridad tipo domo en la pared, junto al techo (fotos del Lab C): soporte blanco
    en L y domo de 10 cm con la cúpula negra hacia abajo, a 3.0 m. Mira a +Z local."""
    p = defaultdict(list)
    p["blanco"] += [caja(-0.04, 2.95, 0.0, 0.04, 3.10, 0.02),                     # placa en la pared
                    caja(-0.025, 3.04, 0.02, 0.025, 3.07, 0.14),                  # brazo
                    cilindro(0.0, 2.97, 0.16, 0.06, 0.07, 16)]                    # cuerpo del domo
    p["negro"].append(cilindro(0.0, 2.93, 0.16, 0.045, 0.04, 16))                 # cúpula
    return p


def modelo_parlante():
    """Parlante grande del Lab A (video IMG_2395 a los 86-97 s y VID_155144 a los 19 s): caja negra de
    0.45 x 0.70 x 0.35 m colgada alto (2.1-2.8 m) en un soporte de pared, con el tubo del cable que
    baja por la pared. Mira a +Z local."""
    p = defaultdict(list)
    p["negro"] += [caja(-0.225, 2.10, 0.08, 0.225, 2.80, 0.43),                    # caja
                   caja(-0.05, 2.30, 0.0, 0.05, 2.40, 0.08)]                         # soporte
    p["gris_oscuro"] += [caja(-0.18, 2.16, 0.43, 0.18, 2.74, 0.435)]                 # rejilla del frente
    p["blanco"].append(caja(-0.012, 0.30, 0.0, 0.012, 2.10, 0.02))                   # tubo del cable
    return p

def cilindro_z(x, y, z, r, largo, lados=16):
    """Cilindro con eje en Z (de z a z + largo): parlantes, perillas que miran al frente."""
    return tubo([x, y, z], [x, y, z + largo], r, lados)


def modelo_escritorio_secretaria():
    """Escritorio de Jackeline (video IMG_2334, 19-23 s): EN L, todo de madera rojiza, con la esquina
    curva; tablero principal de 1.40 x 0.70 m y ala de 1.00 x 0.55 m a la derecha. Monitor, teclado,
    impresora y papeles encima; cajonera bajo el tablero principal; silla giratoria negra.
    Quien lo usa mira a -Z local (hacia la puerta). La silla queda donde se sienta Jackeline."""
    p = defaultdict(list)
    yt = 0.75
    p["madera"] += [caja(-0.70, yt - 0.03, -0.35, 0.70, yt, 0.35),                       # tablero principal
                    caja(0.70, yt - 0.03, -0.35, 1.25, yt, 0.65),                          # ala derecha
                    caja(-0.70, 0.0, -0.35, -0.67, yt - 0.03, 0.35),                       # costado izq.
                    caja(1.22, 0.0, -0.35, 1.25, yt - 0.03, 0.65),                         # costado del ala
                    caja(-0.67, 0.10, -0.35, 1.22, yt - 0.03, -0.32),                      # faldón del frente
                    caja(0.25, 0.0, -0.32, 0.67, yt - 0.03, 0.30)]                         # cajonera
    # Esquina CURVA entre el tablero y el ala (cuarto de círculo, prisma convexo)
    t = np.linspace(0, np.pi / 2, 7)
    p["madera"].append(prisma([[0.70, 0.35]] + [[0.70 - 0.30 * np.cos(a), 0.35 + 0.30 * np.sin(a)] for a in t],
                              yt - 0.03, yt))
    p["negro"] += [caja(0.30, y, 0.30, 0.62, y + 0.006, 0.302) for y in (0.24, 0.46)]       # juntas
    p["negro"] += [caja(0.40, y, 0.302, 0.52, y + 0.016, 0.32) for y in (0.34, 0.56)]       # tiradores
    _monitor(p, -0.05, yt + 0.11, -0.25, 0.50, 0.30, mira=1.0)
    p["negro"] += [caja(-0.27, yt, -0.05, 0.17, yt + 0.02, 0.10),                          # teclado
                   caja(0.82, yt, -0.25, 1.18, yt + 0.21, 0.12)]                           # impresora
    p["blanco"] += [caja(-0.62, yt, 0.05, -0.34, yt + 0.01, 0.30),                         # papeles
                    caja(0.85, yt + 0.21, -0.22, 1.15, yt + 0.22, 0.08),
                    caja(0.80, yt, 0.25, 1.15, yt + 0.03, 0.55)]
    p["negro"] += [caja(-0.25, 0.40, 0.55, 0.25, 0.50, 1.00), caja(-0.25, 0.50, 0.97, 0.25, 1.05, 1.03)]  # silla
    p["metal"].append(cilindro(0.0, 0.0, 0.78, 0.28, 0.03, 10))
    p["metal"].append(cilindro(0.0, 0.03, 0.78, 0.03, 0.37, 8))
    return p


def modelo_escritorio_negro():
    """Escritorio de la otra secretaria (video IMG_2334, 27-37 s): negro, 1.20 x 0.60 m, con costados
    llenos y una repisa abajo; papeles y fólderes encima; silla negra. Mira a -Z local."""
    p = defaultdict(list)
    yt = 0.75
    p["negro"] += [caja(-0.60, yt - 0.025, -0.30, 0.60, yt, 0.30),
                   caja(-0.60, 0.0, -0.30, -0.575, yt - 0.025, 0.30), caja(0.575, 0.0, -0.30, 0.60, yt - 0.025, 0.30),
                   caja(-0.575, 0.15, -0.30, 0.575, yt - 0.025, -0.28),                    # faldón
                   caja(-0.575, 0.10, -0.28, 0.575, 0.12, 0.25)]                           # repisa abajo
    p["blanco"] += [caja(-0.45, yt, -0.15, -0.05, yt + 0.04, 0.15)]                        # papeles
    p["amarillo"] += [caja(0.05, yt, -0.10, 0.40, yt + 0.03, 0.15)]                        # fólderes
    p["negro"] += [caja(-0.25, 0.40, 0.45, 0.25, 0.50, 0.90), caja(-0.25, 0.50, 0.87, 0.25, 1.05, 0.93)]  # silla
    p["metal"].append(cilindro(0.0, 0.0, 0.68, 0.26, 0.03, 10))
    p["metal"].append(cilindro(0.0, 0.03, 0.68, 0.03, 0.37, 8))
    return p


def modelo_mesa_blanca():
    """Mesa de la Secretaría (foto IMG_2292): tablero blanco de 1.55 x 0.75 m con canto de madera, patas
    cuadradas y faldón de madera rojiza, y su silla de madera. Centrada en el origen; la silla queda en
    +Z local (quien se sienta mira a -Z)."""
    p = defaultdict(list)
    W, D, yt = 1.55, 0.75, 0.76
    p["blanco"].append(caja(-W / 2 + 0.01, yt - 0.005, -D / 2 + 0.01, W / 2 - 0.01, yt, D / 2 - 0.01))
    p["madera"] += [caja(-W / 2, yt - 0.035, -D / 2, W / 2, yt - 0.005, D / 2)]                 # canto y base
    p["madera"] += [caja(sx * (W / 2 - 0.08) - 0.03, 0.0, sz * (D / 2 - 0.07) - 0.03,
                         sx * (W / 2 - 0.08) + 0.03, yt - 0.035, sz * (D / 2 - 0.07) + 0.03)
                    for sx in (-1, 1) for sz in (-1, 1)]                                       # patas
    p["madera"] += [caja(-W / 2 + 0.05, yt - 0.15, D / 2 - 0.10, W / 2 - 0.05, yt - 0.035, D / 2 - 0.08),
                    caja(-W / 2 + 0.05, yt - 0.15, -D / 2 + 0.08, W / 2 - 0.05, yt - 0.035, -D / 2 + 0.10)]  # faldón
    # silla de madera: asiento, respaldo alto lleno y 4 patas
    x, z = -0.35, D / 2 + 0.05
    p["madera_oscura"] += [caja(x - 0.21, 0.44, z, x + 0.21, 0.47, z + 0.40),
                           caja(x - 0.21, 0.47, z + 0.38, x + 0.21, 1.00, z + 0.41)]
    p["madera_oscura"] += [caja(x + sx * 0.18 - 0.02, 0.0, z + sz - 0.02, x + sx * 0.18 + 0.02, 0.44, z + sz + 0.02)
                           for sx in (-1, 1) for sz in (0.03, 0.38)]
    return p

def modelo_mesa_hervidor():
    """Mesita junto al escritorio negro (video IMG_2334, 36-38 s): 0.60 x 0.50 m con MANTEL PLATEADO
    de raso que cae hasta casi el piso; encima el hervidor metálico, papeles y una caja azul."""
    p = defaultdict(list)
    p["mantel_plateado"] += [caja(-0.31, 0.68, -0.01, 0.31, 0.72, 0.51),
                             caja(-0.31, 0.08, 0.50, 0.31, 0.68, 0.52), caja(-0.31, 0.08, -0.02, 0.31, 0.68, 0.0),
                             caja(-0.32, 0.08, -0.02, -0.30, 0.68, 0.52), caja(0.30, 0.08, -0.02, 0.32, 0.68, 0.52)]
    p["aluminio"].append(cilindro(-0.15, 0.72, 0.25, 0.08, 0.22, 16))      # hervidor
    p["negro"].append(caja(-0.16, 0.94, 0.17, -0.14, 0.97, 0.33))          # su asa
    p["blanco"].append(caja(0.0, 0.72, 0.12, 0.27, 0.76, 0.40))             # papeles
    p["bidon"].append(caja(0.05, 0.72, 0.0, 0.28, 0.98, 0.08))             # caja azul apoyada en la pared
    return p


def modelo_armario_madera():
    """Armario alto de madera rojiza de 2 puertas (video IMG_2334, 20-21 s y 48 s) con un TROFEO dorado
    encima: 0.90 x 0.45 x 1.85 m. Contra la pared (z = 0), mira a +Z."""
    p = defaultdict(list)
    p["madera"].append(caja(-0.45, 0.0, 0.0, 0.45, 1.85, 0.45))
    p["negro"].append(caja(-0.004, 0.05, 0.45, 0.004, 1.80, 0.452))                       # junta
    p["laton"] += [caja(sx - 0.01, 0.95, 0.452, sx + 0.01, 1.08, 0.47) for sx in (-0.04, 0.04)]
    p["laton"] += [cilindro(0.0, 1.85, 0.22, 0.09, 0.06, 12), tubo([0, 1.91, 0.22], [0, 2.10, 0.22], 0.015, 8),
                   cilindro(0.0, 2.10, 0.22, 0.07, 0.12, 12), cilindro(0.0, 2.22, 0.22, 0.035, 0.08, 10)]
    return p


def modelo_botiquin():
    """Botiquín blanco de pared con la cruz roja (video IMG_2334, 63 s), a 1.5 m: 0.30 x 0.36 x 0.12 m."""
    p = defaultdict(list)
    p["blanco"].append(caja(-0.15, 1.32, 0.0, 0.15, 1.68, 0.12))
    p["rojo"] += [caja(-0.025, 1.43, 0.12, 0.025, 1.57, 0.123), caja(-0.07, 1.475, 0.12, 0.07, 1.525, 0.123)]
    return p


def modelo_estante_metalico():
    """Estante metálico blanco de 5 repisas con archivadores de palanca (foto 17): 0.90 x 0.35 x 2.0."""
    p = defaultdict(list)
    for sx in (-0.45, 0.45):
        for sz in (0.02, 0.33):
            p["aluminio"].append(caja(sx - 0.015, 0.0, sz - 0.015, sx + 0.015, 2.0, sz + 0.015))
    colores = ["blanco", "negro", "azul_oscuro", "blanco", "amarillo"]
    for k, y in enumerate((0.05, 0.45, 0.85, 1.25, 1.65)):
        p["aluminio"].append(caja(-0.45, y - 0.02, 0.0, 0.45, y, 0.35))
        for j in range(10):
            x = -0.42 + j * 0.08
            p[colores[(j + k) % len(colores)]].append(caja(x, y, 0.04, x + 0.07, y + 0.32, 0.31))
    return p


def modelo_cenefa_azul():
    """Cenefa de tela azul plisada sobre las ventanas altas del pasillo, por dentro de la Secretaría
    (fotos 15 y 19): 2.45 m de largo, de 2.70 a 3.45 m de alto; pliegues cada 8 cm."""
    p = defaultdict(list)
    largo = 2.45
    p["morado"].append(caja(-largo / 2, 2.70, 0.0, largo / 2, 3.45, 0.03))
    for k in range(int(largo / 0.08)):
        x = -largo / 2 + 0.04 + k * 0.08
        p["morado"].append(caja(x - 0.015, 2.68, 0.03, x + 0.015, 3.45, 0.05))
    return p


def modelo_cortina_azul_paño():
    """Paño de cortina azul plisada de 0.35 m, del piso alto (0.9 m) al techo (fotos 15 y 18)."""
    p = defaultdict(list)
    p["morado"].append(caja(-0.175, 0.85, 0.0, 0.175, 3.45, 0.04))
    for k in range(5):
        x = -0.15 + k * 0.075
        p["morado"].append(caja(x - 0.012, 0.85, 0.04, x + 0.012, 3.45, 0.06))
    return p


def modelo_armario_metal():
    """Armario metálico gris de 2 puertas (IMG_..._114927): 0.90 x 0.45 x 1.85 m, con 2 hojas pegadas."""
    p = defaultdict(list)
    p["gris_metal"].append(caja(-0.45, 0.0, 0.0, 0.45, 1.85, 0.45))
    p["negro"].append(caja(-0.005, 0.05, 0.45, 0.005, 1.80, 0.452))                      # junta de las puertas
    p["laton"].append(caja(0.03, 0.95, 0.452, 0.06, 1.05, 0.47))                            # chapa
    return p


def modelo_armario_afiches():
    """El mismo armario gris, pero con los afiches pegados en la ESPALDA (video IMG_2334, 61-62 s):
    en la Secretaría está de canto junto a la puerta, como biombo, con la espalda hacia la puerta."""
    p = modelo_armario_metal()
    p["blanco"] += [caja(-0.40, 1.00, -0.003, -0.08, 1.45, 0.0), caja(0.0, 0.95, -0.003, 0.34, 1.45, 0.0)]
    p["amarillo"].append(caja(-0.37, 1.30, -0.004, -0.11, 1.40, -0.003))
    return p


def modelo_mesa_tv():
    """Mesita con mantel azul oscuro y televisor de tubo negro (IMG_..._114915)."""
    p = defaultdict(list)
    p["azul_oscuro"].append(caja(-0.40, 0.0, -0.30, 0.40, 0.70, 0.30))
    p["negro"] += [caja(-0.30, 0.70, -0.25, 0.30, 1.15, 0.20), caja(-0.25, 0.75, 0.20, 0.25, 1.10, 0.21)]
    return p


def modelo_ventilador_pie():
    """Ventilador de pie negro (fotos de los labs): base en cruz, tubo de 1.2 m y cabeza de 0.45 m.
    Mira a +Z."""
    p = defaultdict(list)
    for a in (0, 90):
        p["negro"].append(girada(caja(-0.25, 0.0, -0.025, 0.25, 0.04, 0.025), grados_y=a))
    p["negro"] += [tubo([0, 0.04, 0], [0, 1.20, 0], 0.018, 8), tubo([0, 1.20, 0], [0, 1.25, -0.10], 0.03, 8)]
    _cabeza_ventilador(p, (0.0, 1.32, 0.12), 0.22)
    return p


def modelo_archivador():
    """Archivador metálico de 4 cajones con mantel rojo encima (IMG_..._114927, 114940): 0.47 x 0.62 x 1.32."""
    p = defaultdict(list)
    p["gris_metal"].append(caja(-0.235, 0.0, 0.0, 0.235, 1.32, 0.62))
    for k in range(4):
        y = 0.05 + k * 0.32
        p["negro"].append(caja(-0.215, y + 0.28, 0.62, 0.215, y + 0.29, 0.622))          # rendija del cajón
        p["laton"].append(caja(-0.06, y + 0.18, 0.62, 0.06, y + 0.20, 0.64))             # jalador
    p["rojo"] += [caja(-0.26, 1.32, -0.02, 0.26, 1.335, 0.64), caja(-0.26, 1.15, 0.63, 0.26, 1.335, 0.645)]
    return p


def modelo_bidon_bandejas():
    """Encima del archivador: bidón de agua de 20 L y bandejas de papeles (IMG_..._114940)."""
    p = defaultdict(list)
    p["bidon"] += [cilindro(0.10, 1.335, 0.30, 0.13, 0.42, 20), cilindro(0.10, 1.755, 0.30, 0.05, 0.05, 10)]
    p["negro"] += [caja(-0.22, 1.335 + k * 0.08, 0.10, -0.02, 1.345 + k * 0.08, 0.45) for k in range(3)]
    return p


def modelo_estante_archivos():
    """Estante de melamina con archivadores de palanca de colores (IMG_..._114940): 0.80 x 0.35 x 2.00."""
    p = defaultdict(list)
    p["madera_clara"] += [caja(-0.40, 0.0, 0.0, -0.38, 2.0, 0.35), caja(0.38, 0.0, 0.0, 0.40, 2.0, 0.35),
                          caja(-0.40, 0.0, 0.0, 0.40, 2.0, 0.02)]
    colores = ["amarillo", "azul_oscuro", "rojo", "verde", "blanco", "amarillo", "negro"]
    for k, y in enumerate((0.05, 0.45, 0.85, 1.25, 1.65)):
        p["madera_clara"].append(caja(-0.38, y - 0.03, 0.02, 0.38, y, 0.35))
        for j in range(9):
            x = -0.35 + j * 0.08
            p[colores[(j + k) % len(colores)]].append(caja(x, y, 0.05, x + 0.07, y + 0.33, 0.32))
    return p


def modelo_ventilador_techo():
    """Ventilador de techo de 3 aspas (IMG_..._114924), colgado a 2.75 m."""
    p = defaultdict(list)
    p["blanco"] += [tubo([0, 3.0, 0], [0, 2.80, 0], 0.02), cilindro(0, 2.70, 0, 0.10, 0.10, 12)]
    for k in range(3):
        a = np.radians(120 * k)
        d = np.array([np.cos(a), 0, np.sin(a)])
        q = np.array([-d[2], 0, d[0]])
        c = d * 0.45
        v = [c - d * 0.35 - q * 0.06, c + d * 0.35 - q * 0.06, c + d * 0.35 + q * 0.06, c - d * 0.35 + q * 0.06]
        import trimesh
        m = trimesh.Trimesh([[x[0], 2.74, x[2]] for x in v] + [[x[0], 2.75, x[2]] for x in v],
                            [[0, 1, 2], [0, 2, 3], [4, 6, 5], [4, 7, 6], [0, 4, 5], [0, 5, 1], [2, 6, 7], [2, 7, 3]])
        p["blanco"].append(m)
    return p


def modelo_mesa_reuniones():
    """Mesa larga de la Sala de Profesores con mantel marrón y 8 sillas (IMG_..._151329)."""
    p = defaultdict(list)
    p["mantel"] += [caja(-0.55, 0.74, -1.65, 0.55, 0.77, 1.65),          # mantel encima
                    caja(-0.56, 0.52, -1.66, 0.56, 0.77, 1.66)]          # faldón que cuelga
    for sx in (-0.45, 0.45):
        for sz in (-1.55, 1.55):
            p["madera"].append(caja(sx - 0.03, 0, sz - 0.03, sx + 0.03, 0.52, sz + 0.03))
    for lado in (-1, 1):                                 # 4 sillas por lado mirando a la mesa
        for sz in (-1.2, -0.4, 0.4, 1.2):
            x = lado * 0.80
            p["madera"] += [caja(x - 0.21, 0.43, sz - 0.21, x + 0.21, 0.47, sz + 0.21),
                            caja(x + lado * 0.19 - 0.02, 0.47, sz - 0.20, x + lado * 0.19 + 0.02, 0.95, sz + 0.20)]
            for dx in (-0.18, 0.18):
                for dz in (-0.18, 0.18):
                    p["madera"].append(caja(x + dx - 0.015, 0, sz + dz - 0.015, x + dx + 0.015, 0.43, sz + dz + 0.015))
    return p


def modelo_mesita():
    """Mesita con mantel junto a la ventana de la Sala de Profesores (IMG_..._151321)."""
    p = defaultdict(list)
    p["mantel"].append(caja(-0.40, 0.35, -0.40, 0.40, 0.75, 0.40))
    p["blanco"].append(cilindro(0, 0.75, 0, 0.12, 0.45))               # bidón de agua
    return p


def modelo_corcho():
    """Panel de paño vino con marco de madera de la Sala de Profesores (IMG_..._151334): 0.90 x 1.10 m."""
    p = defaultdict(list)
    p["madera"].append(caja(-0.45, 1.00, 0, 0.45, 2.10, 0.03))
    p["vino"].append(caja(-0.40, 1.05, 0, 0.40, 2.05, 0.035))
    return p


def modelo_panel_feria_ficba():
    """Panel rígido de la feria. La imagen es el frente rectificado de IMG_2442 (12 s)."""
    w, h = 2.13, 1.43
    p = {
        "negro": [caja(-w / 2, 0, 0, w / 2, h, 0.018)],
        "cartel:feria_ficba": [cuadro([0, h / 2, 0.019], FRENTE, w, h)],
    }
    inclinacion = trimesh.transformations.rotation_matrix(np.radians(-5), [1, 0, 0])
    for mallas in p.values():
        for malla in mallas:
            malla.apply_transform(inclinacion)
            malla.apply_translation([0, 0, 0.13])
    return p


MODELOS = {
    **MODELOS_LABORATORIOS,
    **MODELOS_CAMPUS,
    "panel_feria_ficba": modelo_panel_feria_ficba,
    "tablero": modelo_tablero,
    "dispensador": modelo_dispensador,
    "maceta": modelo_maceta,
    "banca": modelo_banca,
    "banca_larga": modelo_banca_larga,
    "tacho": modelo_tacho,
    "extintor": modelo_extintor,
    "luz_emergencia": modelo_luz_emergencia,
    "reloj": modelo_reloj,
    "pizarra": modelo_pizarra,
    "proyector": modelo_proyector,
    "ventilador": modelo_ventilador,
    "fluorescente": modelo_fluorescente,
    "tuberia": modelo_tuberia,
    "escritorio_secretaria": modelo_escritorio_secretaria,
    "armario_metal": modelo_armario_metal,
    "cenefa_azul": modelo_cenefa_azul,
    "cortina_azul_paño": modelo_cortina_azul_paño,
    "mesa_hervidor": modelo_mesa_hervidor,
    "estante_metalico": modelo_estante_metalico,
    "mesa_blanca": modelo_mesa_blanca,
    "mesa_tv": modelo_mesa_tv,
    "ventilador_pie": modelo_ventilador_pie,
    "mesa_computo_doble": modelo_mesa_computo_doble,
    "parlante": modelo_parlante,
    "muebles_guardados": modelo_muebles_guardados,
    "camara_seguridad": modelo_camara_seguridad,
    "jardinera": modelo_jardinera,
    "efin_botiquin": _con_placa("efin_botiquin", 0.18, 0.26, 1.45, "blanco", 0.004),
    "efin_primeros_auxilios": _con_placa("efin_primeros_auxilios", 0.19, 0.26, 1.45, "blanco", 0.03),
    "efin_gel": _con_placa("efin_gel", 0.18, 0.24, 1.45, "blanco", 0.004),
    "efin_covid": _con_placa("efin_covid", 0.22, 0.18, 1.45, "blanco", 0.002),
    "canaleta": modelo_canaleta,
    "armario_afiches": modelo_armario_afiches,
    "escritorio_negro": modelo_escritorio_negro,
    "armario_madera": modelo_armario_madera,
    "botiquin": modelo_botiquin,
    "gabinete_incendio": modelo_gabinete_incendio,
    "letrero_piso2": _con_placa("letrero_piso2", 0.30, 0.38, 1.75, "blanco", 0.004),
    "letrero_piso2_fm": _con_placa("letrero_piso2_fm", 0.62, 0.34, 1.75, "pared", 0.002),
    "carteles_efin": _con_placa("carteles_efin", 0.72, 0.80, 1.45, "madera_oscura", 0.004),
    "varillas": modelo_varillas,
    "escritorio_cubiculo": modelo_escritorio_cubiculo,
    "estante_libros": modelo_estante_libros,
    "cuarto_deposito": modelo_cuarto_deposito,
    "archivador": modelo_archivador,
    "bidon_bandejas": modelo_bidon_bandejas,
    "estante_archivos": modelo_estante_archivos,
    "ventilador_techo": modelo_ventilador_techo,
    "sofa": modelo_sofa,
    "plafon": modelo_plafon,
    "mesa_reuniones": modelo_mesa_reuniones,
    "mesita": modelo_mesita,
    # carteles y vitrinas (ancho x alto en m, altura del centro); proporción = la del recorte
    "cartel_salida": _con_placa("salida", 0.24, 0.36, 1.90, "blanco", 0.004),
    "zona_segura": _con_placa("zona_segura", 0.20, 0.31, 1.60, "blanco", 0.004),
    "silencio": _con_placa("silencio", 0.60, 0.26, 1.85, "blanco", 0.002),
    "malla": _con_placa("malla", 1.90, 1.09, 1.55, "blanco", 0.015),
    "plano_evacuacion": _con_placa("plano_evacuacion", 0.70, 0.50, 1.50, "blanco", 0.01),
    "placa_1": _placa_egresados("placa_1", 0.39, 0.58, 1.55),
    "placa_2": _placa_egresados("placa_2", 0.39, 0.59, 1.55),
    "placa_3": _placa_egresados("placa_3", 0.33, 0.44, 1.55),
    "placa_4": _placa_egresados("placa_4", 0.31, 0.44, 1.55),
    "placa_5": _placa_egresados("placa_5", 0.77, 0.47, 1.55,
                                tramos=((0.0, 0.494), (0.512, 1.0)), medallon=(0.508, 0.40, 0.072)),
    "placa_6": _placa_egresados("placa_6", 0.39, 0.55, 1.55),
    "placa_7": _placa_egresados("placa_7", 0.33, 0.52, 1.55),
    "placa_8": _placa_egresados("placa_8", 0.355, 0.535, 1.55),
    # placas de promociones del ingreso (fotos 28/11, IMG_1894-1903): alto 0.75 m (Steve Jobs 1.10),
    # ancho = alto x proporción del recorte
    "promo_minsky": _con_placa("promo_minsky", 0.61, 0.75, 1.55),
    "promo_kohonen": _con_placa("promo_kohonen", 0.55, 0.75, 1.55),
    "promo_brin": _con_placa("promo_brin", 0.64, 0.75, 1.55),
    "promo_ritchie": _con_placa("promo_ritchie", 0.58, 0.75, 1.55),
    "promo_turing": _con_placa("promo_turing", 0.52, 0.75, 1.55),
    "promo_jobs": _con_placa("promo_jobs", 0.58, 1.10, 1.55),
    "promo_knuth": _con_placa("promo_knuth", 0.70, 0.75, 1.55),
    # letrero de la fachada del ingreso (docs/fachada_ingreso_2024.webp): 3.20 x 1.26 m
    "letrero_escuela": letrero_escuela,
    "mesa_exterior": mesa_exterior,
    "cobertizo_exterior": cobertizo_exterior,
    "aforo_674": _con_placa("aforo_674", 0.30, 0.20, 1.95, "blanco", 0.004),
    "calendario_unt": _con_placa("calendario_unt", 0.42, 0.60, 1.55, "blanco", 0.003),
    "corcho": modelo_corcho,
    "vitrina_escuela": _vitrina_corrediza("vitrina_escuela_fondo", 1.20, 0.99, 1.50, "aluminio"),
    "vitrina_informatica": modelo_vitrina_informatica,
    "vitrina_bienestar": _vitrina_corrediza("vitrina_bienestar_fondo", 1.20, 0.81, 1.50, "negro"),
}
