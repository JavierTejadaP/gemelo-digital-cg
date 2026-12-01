"""
Recorta texturas de las FOTOS DE CAMPO del 3er piso (24-27/11/2026) y las guarda en fotos/.

Uso:  python texturas_de_fotos.py "<carpeta InformaticaPabellon>"
Requiere: pip install pillow numpy opencv-python   (solo para preparar archivos; no es dependencia del programa)

Dos clases de textura:
  - MATERIALES (piso, pared, madera...): se repiten sobre la superficie. Al recorte se le quita su
    color medio y se le pone el color del material (así la luz de la foto no cambia el color) y se
    vuelve "sin costuras" (seamless) para que al repetirse no se noten los bordes.
  - CARTELES (SALIDA, extintor, vitrinas...): una sola copia pegada en un rectángulo (u, v de 0 a 1).
Las cajas de recorte están en FRACCIONES de la foto (0 = izquierda/arriba, 1 = derecha/abajo).
Las fotos con personas o nombres legibles se reducen para que no se lean.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageFilter, ImageOps

FOTOS = sys.argv[1] if len(sys.argv) > 1 else "."
DOCS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "docs")
LADO_MATERIAL = 1024   # px de los materiales repetibles (antes 512)
SALIDA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fotos")

# nombre: (archivo en TERCER PISO / SEGUNDO PISO, caja (x0, y0, x1, y1), color medio RGB 0-255)
MATERIALES = {
    "mayolica": ("TERCER PISO/IMG_20261127_154029.jpg", (0.00, 0.00, 0.75, 0.50), (232, 150, 40)),
    "madera":   ("TERCER PISO/IMG_20261125_190117.jpg", (0.12, 0.70, 0.32, 0.98), (110, 48, 28)),
    "ladrillo": ("SEGUNDO PISO/IMG_20261127_155859.jpg", (0.00, 0.38, 0.42, 0.55), (150, 58, 42)),
    "zocalo":   ("TERCER PISO/IMG_20261127_151020.jpg", (0.05, 0.62, 0.40, 0.85), (168, 164, 124)),   # verde oliva (video IMG_1933)
    "pared":    ("TERCER PISO/IMG_20261127_151142.jpg", (0.20, 0.20, 0.80, 0.80), (236, 229, 212)),
    # 28/11: concreto del parapeto de la terraza y tablas de la caseta del EFIN
    # tablas barnizadas de las puertas (hoja izquierda de Info2, debajo de la ventanita)
    "madera_puerta": ("TERCER PISO/IMG_20261127_151307.jpg", (0.04, 0.62, 0.40, 0.97), (112, 46, 26)),
    "concreto": ("TERCER PISO/IMG_1926.JPG", (0.20, 0.41, 0.60, 0.58), (209, 203, 180)),
    "madera_oscura": ("TERCER PISO/IMG_1887.JPG", (0.02, 0.60, 0.55, 0.98), (52, 34, 26)),
}

# nombre: (archivo, caja, alto máximo en px)
CARTELES = {
    "salida":         ("TERCER PISO/IMG_20261127_150514.jpg", (0.27, 0.04, 0.80, 0.63), 256),
    "zona_segura":    ("TERCER PISO/IMG_20261127_150518.jpg", (0.27, 0.10, 0.72, 0.62), 256),
    "extintor":       ("TERCER PISO/IMG_20261127_150409.jpg", (0.18, 0.08, 0.82, 0.80), 256),
    "aforo":          ("TERCER PISO/IMG_20261127_150634.jpg", (0.14, 0.08, 0.80, 0.67), 128),
    # Carteles de papel de las puertas del pasaje de la Dirección (video IMG_1892). Del cubículo solo el
    # encabezado: abajo tiene los nombres de los docentes (privacidad).
    # Carteles de la puerta del Lab C (fotos de LAB C, 27/11): medidas COVID y horario del laboratorio
    # Carteles pegados en el frente de la caseta del EFIN (FONDO (TECNICOS)/IMG_1887): botiquín,
    # primeros auxilios, aviso y una hoja, sobre la madera
    "reloj":            ("PASILLO/IMG_1860.MOV@0.0", (0.156, 0.30, 0.89, 0.49), 200),   # números del reloj
    "carteles_efin":    ("FONDO (TECNICOS)/IMG_1887.JPG", (0.21, 0.19, 0.50, 0.62), 400),
    "cartel_covid":     ("LAB C/IMG_20261127_152137.jpg", (0.20, 0.10, 0.94, 0.76), 300),
    "horario_labc":     ("LAB C/IMG_20261127_152139.jpg", (0.22, 0.14, 0.99, 0.90), 300),
    "cartel_banos":     ("DIRECCION DE ESCUELA/IMG_1892.MOV@15.0", (0.19, 0.10, 0.71, 0.65), 400),
    "cartel_direccion": ("DIRECCION DE ESCUELA/IMG_1892.MOV@21.0", (0.35, 0.33, 0.79, 0.52), 300),
    "cartel_cubiculo":  ("DIRECCION DE ESCUELA/IMG_1892.MOV@27.0", (0.14, 0.37, 0.90, 0.53), 300),
    "silencio":       ("TERCER PISO/IMG_20261127_150949.jpg", (0.06, 0.25, 0.96, 0.76), 128),
    "malla":          ("TERCER PISO/IMG_20261127_151825.jpg", (0.08, 0.17, 0.88, 0.78), 512),
    "vitrina_escuela": ("TERCER PISO/IMG_20261127_152158.jpg", (0.12, 0.06, 0.93, 0.95), 512),
    "vitrina_informatica": ("TERCER PISO/IMG_20261127_151150.jpg", (0.01, 0.10, 0.81, 0.83), 512),
    "vitrina_bienestar": ("TERCER PISO/IMG_20261127_150704.jpg", (0.10, 0.11, 0.78, 0.72), 512),
    "placa_1":        ("TERCER PISO/IMG_20261127_151425.jpg", (0.080, 0.049, 0.878, 0.947), 160),
    "placa_2":        ("TERCER PISO/IMG_20261127_151113.jpg", (0.116, 0.078, 0.837, 0.900), 160),
    "placa_3":        ("TERCER PISO/IMG_20261127_151125.jpg", (0.131, 0.038, 0.772, 0.677), 160),
    "placa_4":        ("TERCER PISO/IMG_20261127_150956.jpg", (0.161, 0.047, 0.859, 0.783), 160),  # XXVII
    "placa_5":        ("TERCER PISO/IMG_20261127_151010.jpg", (0.056, 0.083, 0.870, 0.751), 160),  # XXVI (doble)
    "placa_6":        ("TERCER PISO/IMG_20261127_151434.jpg", (0.092, 0.080, 0.893, 0.924), 160),  # XVII
    "placa_7":        ("TERCER PISO/IMG_20261127_151437.jpg", (0.221, 0.123, 0.766, 0.765), 160),  # XXV
    "placa_8":        ("TERCER PISO/IMG_20261127_151121.jpg", (0.094, 0.048, 0.777, 0.817), 160),  # XIV
    "plano_evacuacion": ("TERCER PISO/IMG_20261127_152231.jpg", (0.22, 0.14, 0.81, 0.70), 512),
    "dispensador":    ("TERCER PISO/IMG_20261127_151729.jpg", (0.10, 0.24, 0.86, 0.94), 256),
    "oster_logo":     ("TERCER PISO/IMG_20261127_151729.jpg", (0.389, 0.359, 0.571, 0.429), 64),
    "oster_etiqueta": ("TERCER PISO/IMG_20261127_151729.jpg", (0.267, 0.674, 0.708, 0.842), 128),
    "tablero":        ("TERCER PISO/IMG_20261127_151720.jpg", (0.29, 0.19, 0.62, 0.88), 256),
    "pizarra":        ("TERCER PISO/IMG_20261124_091256.jpg", (0.00, 0.15, 1.00, 0.70), 512),
    "puerta_aula":    ("TERCER PISO/IMG_20261125_190117.jpg", (0.10, 0.33, 0.89, 1.00), 512),
    "puerta_simple":  ("TERCER PISO/IMG_20261127_150606.jpg", (0.00, 0.00, 0.62, 1.00), 512),
    # Fotos del 28/11: placas de promociones del ingreso (nombres reducidos a 160 px) y aforo
    "promo_minsky":   ("TERCER PISO/IMG_1895.JPG", (0.00, 0.04, 0.99, 0.95), 160),  # XV
    "promo_kohonen":  ("TERCER PISO/IMG_1896.JPG", (0.19, 0.12, 0.86, 0.81), 160),  # XII
    "promo_brin":     ("TERCER PISO/IMG_1897.JPG", (0.17, 0.14, 0.86, 0.75), 160),  # X
    "promo_ritchie":  ("TERCER PISO/IMG_1898.JPG", (0.08, 0.15, 0.72, 0.77), 160),  # IX
    "promo_turing":   ("TERCER PISO/IMG_1899.JPG", (0.10, 0.11, 0.69, 0.75), 160),  # XV
    "promo_jobs":     ("TERCER PISO/IMG_1902.JPG", (0.17, 0.00, 0.78, 0.87), 160),  # XI
    "promo_knuth":    ("TERCER PISO/IMG_1903.JPG", (0.12, 0.10, 0.88, 0.71), 160),  # XIII
    "aforo_674":      ("TERCER PISO/IMG_1900.JPG", (0.16, 0.10, 0.65, 0.53), 128),
    # Chapas de las puertas (fotos 27/11): frente del cerrojo dorado, cerrojo plateado y pasador
    # Placas con el nombre del ambiente, encima de las puertas (fotos 25-27/11)
    "nombre_info2":    ("TERCER PISO/IMG_20261127_151307.jpg", (0.378, 0.212, 0.535, 0.266), 128),
    "nombre_info5":    ("TERCER PISO/IMG_20261125_190117.jpg", (0.44, 0.22, 0.58, 0.31), 128),
    "nombre_labc":     ("TERCER PISO/IMG_20261127_152133.jpg", (0.31, 0.18, 0.74, 0.56), 128),
    "nombre_salaprof": ("TERCER PISO/IMG_20261127_151327.jpg", (0.22, 0.18, 0.73, 0.55), 128),
    "nombre_direccion": ("TERCER PISO/IMG_20261127_152239.jpg", (0.40, 0.25, 0.59, 0.35), 128),
    "letrero_piso2":   ("SEGUNDO PISO/IMG_2535.JPG", (0.096, 0.12, 0.64, 0.51), 256),   # "2° PISO" del pabellón II (ladrillo)
    "letrero_piso2_fm": ("SEGUNDO PISO/IMG_1960.JPG", (0.315, 0.28, 0.637, 0.515), 256), # aforo 102 + "2° PISO" del principal
    "nombre_dpto":     ("DEPARTAMENTO ACADEMICO/IMG_2384.JPG", (0.30, 0.36, 0.73, 0.52), 128),
    "aforo_8":         ("COMITE CALIDAD/IMG_1880.JPG", (0.28, 0.40, 0.68, 0.76), 128),   # aforo del Comité (8)
    "nombre_comite":   ("TERCER PISO/IMG_1879.JPG", (0.45, 0.295, 0.59, 0.335), 64),
    # (calendario_unt.jpg se recortó a mano de una foto de la Secretaría enviada por Javier, que no
    #  está en InformaticaPabellon porque muestra personas; no se regenera con este script)
    "chapa_dorada":   ("TERCER PISO/IMG_20261127_150610.jpg", (0.25, 0.22, 0.67, 0.55), 256),
    "chapa_plateada": ("TERCER PISO/IMG_20261127_150624.jpg", (0.31, 0.39, 0.67, 0.62), 256),
    "pasador":        ("TERCER PISO/IMG_20261127_150828.jpg", (0.47, 0.08, 0.66, 0.72), 256),
    "manija_empotrada": ("TERCER PISO/IMG_20261127_151304.jpg", (0.36, 0.25, 0.56, 0.78), 256),
    # foto de la fachada del ingreso (26/12/2024) guardada en docs/ (ruta absoluta: no está en FOTOS)
    "letrero_escuela": (os.path.join(DOCS, "fachada_ingreso_2024.webp"), (0.425, 0.212, 0.783, 0.318), 256),
}


# Puertas: cada una con SU foto, enderezada con una homografía (OpenCV, solo para preparar archivos).
# Esquinas de las hojas en fracciones de la foto: (arriba-izq, arriba-der, abajo-der, abajo-izq).
# "dobles" salen de 1024 x 1280 (dos hojas) y las simples de 512 x 1280.
PUERTAS = {
    "puerta_info2":   ("TERCER PISO/IMG_20261127_151307.jpg", [(0.00, 0.255), (0.925, 0.255), (0.925, 1.0), (0.00, 1.0)], 2),
    "puerta_labc":    ("TERCER PISO/IMG_20261127_152129.jpg", [(0.11, 0.245), (0.885, 0.29), (0.89, 1.0), (0.10, 1.0)], 2),
    "puerta_lab1861": ("TERCER PISO/IMG_1861.JPG", [(0.04, 0.20), (0.88, 0.20), (0.85, 0.985), (0.06, 0.985)], 2),
    "puerta_metales": ("TERCER PISO/IMG_20261127_155317.jpg", [(0.20, 0.255), (0.88, 0.255), (0.88, 1.0), (0.20, 1.0)], 2),
    "puerta_155323":  ("TERCER PISO/IMG_20261127_155323.jpg", [(0.30, 0.32), (1.00, 0.32), (1.00, 1.0), (0.30, 1.0)], 2),
    "puerta_comite":  ("TERCER PISO/IMG_1879.JPG", [(0.27, 0.30), (0.73, 0.31), (0.73, 1.0), (0.27, 1.0)], 1),
    "puerta_papel":   ("TERCER PISO/IMG_1884.JPG", [(0.26, 0.36), (0.63, 0.36), (0.63, 1.0), (0.26, 1.0)], 1),
    "puerta_aforo21": ("TERCER PISO/IMG_20261127_150606.jpg", [(0.00, 0.00), (0.62, 0.00), (0.62, 1.0), (0.00, 1.0)], 1),
}


# Fondos de vitrina: la vitrina se MODELA por piezas (marco, vidrio, cresta en detalles.py) y la foto
# solo pone lo de adentro. Se endereza el fondo del recorte de la vitrina (fotos/<cartel>.jpg).
# Esquinas en PÍXELES de ese recorte: (arriba-izq, abajo-izq, abajo-der, arriba-der), y tamaño final.
FONDOS_VITRINA = {
    "vitrina_informatica_fondo": ("vitrina_informatica", (205, 115, 210, 935, 1400, 885, 1407, 128), (1520, 1000)),
    "vitrina_escuela_fondo":     ("vitrina_escuela", (52, 38, 52, 945, 1210, 968, 1213, 35), (1280, 1010)),
    "vitrina_bienestar_fondo":   ("vitrina_bienestar", (35, 58, 35, 975, 1490, 975, 1490, 58), (1520, 960)),
}


def fondo_vitrina(nombre, cartel, esquinas, tam):
    im = Image.open(os.path.join(SALIDA, cartel + ".jpg"))
    # QUAD: cada punto del rectángulo de salida se busca dentro del cuadrilátero de la foto
    im.transform(tam, Image.QUAD, esquinas, Image.BICUBIC).save(os.path.join(SALIDA, nombre + ".jpg"), quality=92)


_indice = {}   # nombre de archivo (en minúsculas) -> ruta completa, dentro de FOTOS


def buscar_foto(rel):
    """Ruta de la foto. Se busca por su NOMBRE de archivo en cualquier subcarpeta de FOTOS, así las
    fotos se pueden reordenar por ambiente (PASILLO, LAB A...) sin tocar este script; la carpeta
    escrita en 'rel' ("TERCER PISO/...") es solo de referencia. Una ruta completa (las imágenes de
    docs/) se usa tal cual."""
    if os.path.isabs(rel) and os.path.isfile(rel):
        return rel
    if not _indice:
        for raiz, _, archivos in os.walk(FOTOS):
            for a in archivos:
                _indice.setdefault(a.lower(), os.path.join(raiz, a))
    ruta = _indice.get(os.path.basename(rel).lower())
    if ruta is None:
        raise FileNotFoundError(os.path.basename(rel))
    return ruta


def puerta(nombre, rel, esquinas, hojas):
    import cv2                                       # solo aquí: preparar archivos
    im = np.asarray(ImageOps.exif_transpose(Image.open(buscar_foto(rel))).convert("RGB"))
    h, w = im.shape[:2]
    origen = np.float32([[x * w, y * h] for x, y in esquinas])
    W, H = 512 * hojas, 1280
    destino = np.float32([[0, 0], [W, 0], [W, H], [0, H]])
    M = cv2.getPerspectiveTransform(origen, destino)   # homografía 3x3: foto -> rectángulo
    recta = cv2.warpPerspective(im, M, (W, H), flags=cv2.INTER_AREA)
    Image.fromarray(recta).save(os.path.join(SALIDA, nombre + ".jpg"), quality=88)


def abrir(rel, caja):
    if "@" in rel:                                   # "VIDEO.MOV@15.0": el cuadro del segundo 15 de un video
        import cv2                                   # solo aquí: preparar archivos
        video, segundo = rel.split("@")
        v = cv2.VideoCapture(buscar_foto(video))
        v.set(cv2.CAP_PROP_POS_FRAMES, int(float(segundo) * v.get(cv2.CAP_PROP_FPS)))
        ok, cuadro = v.read()
        if not ok:
            raise FileNotFoundError(rel)
        im = Image.fromarray(cv2.cvtColor(cuadro, cv2.COLOR_BGR2RGB))
    else:
        im = ImageOps.exif_transpose(Image.open(buscar_foto(rel))).convert("RGB")
    w, h = im.size
    x0, y0, x1, y1 = caja
    return im.crop((int(x0 * w), int(y0 * h), int(x1 * w), int(y1 * h)))


def sin_costuras(a):
    """Mezcla la imagen con ella misma desplazada medio lado: en el centro manda la original y
    en los bordes la desplazada, cuyos bordes son el CENTRO de la original (continuos)."""
    n = a.shape[0]
    t = np.abs(np.linspace(-1, 1, n))                       # 1 en los bordes, 0 al centro
    peso = np.clip(np.maximum.outer(t, t) * 1.6 - 0.6, 0, 1)[..., None]
    corrida = np.roll(a, (n // 2, n // 2), axis=(0, 1))
    return a * (1 - peso) + corrida * peso


def con_juntas(nombre, n=2, ancho_junta=4, color_junta=(132, 130, 124)):
    """Convierte la textura repetible en n x n BALDOSAS (el piso es de baldosas de terrazo de 40 cm:
    con n = 2 la imagen cubre 0.80 m). Cada baldosa recibe un tono un poco distinto (como las
    reales) y se dibujan las juntas en el borde y cada L/n px. La junta del borde se parte en dos
    mitades (al inicio y al final), así al repetirse la textura sigue sin costuras."""
    ruta = os.path.join(SALIDA, nombre + ".jpg")
    a = np.asarray(Image.open(ruta), float)
    L = a.shape[0]
    paso = L // n
    gen = np.random.default_rng(7)                    # semilla fija: siempre la misma textura
    for i in range(n):
        for j in range(n):
            a[i * paso:(i + 1) * paso, j * paso:(j + 1) * paso] *= gen.uniform(0.985, 1.015)   # más, y se ve un tablero
    m = ancho_junta // 2
    for k in range(n):
        c = k * paso
        for desde, hasta in ((c - m, c + m),) if k else ((0, m), (L - m, L)):
            a[desde:hasta, :] = color_junta           # junta horizontal
            a[:, desde:hasta] = color_junta           # junta vertical
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(ruta, quality=88)


BALDOSA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fuentes", "baldosa_terrazo.jpg")


def terrazo_de_baldosa(lado=1024):
    """Textura del piso desde la foto de UNA baldosa de terrazo (fuentes/baldosa_terrazo.jpg, 01/12):
    1) se endereza la baldosa entre sus dos juntas (la foto está un poco en perspectiva);
    2) se quita la mancha de luz de la foto (la variación lenta), igual que en material();
    3) se arma un bloque de 2 x 2 con la MISMA baldosa girada 0°, 90°, 180° y 270° (así no se nota
       que se repite) y con_juntas() dibuja las juntas. La imagen cubre 0.80 m."""
    im = Image.open(BALDOSA).convert("RGB")
    # esquinas de la baldosa (px): arriba-izq, abajo-izq, abajo-der, arriba-der
    m = lado // 2
    # (unos px hacia adentro de las juntas: el borde biselado de la foto no debe entrar)
    b = im.transform((m, m), Image.QUAD, (200, 20, 250, 970, 1055, 970, 1080, 20), Image.BICUBIC)
    a = np.asarray(b, float)
    # Toda la variación lenta se quita (100 %): si quedara, al girar la baldosa sus manchas
    # formarían un dibujo en X que el piso real no tiene.
    # Solo quedan las PIEDRITAS: se resta todo lo que varía más lento que ~6 px (≈ 5 mm), calculado
    # sobre la baldosa extendida en espejo (sin el espejo, los bordes se aclaran). Si quedaran manchas
    # de luz, al girar la baldosa formarían líneas en X que parecen baldosas torcidas.
    r = m // 8
    espejo = Image.fromarray(np.pad(np.asarray(b), ((r, r), (r, r), (0, 0)), mode="reflect"))
    lenta = np.asarray(espejo.filter(ImageFilter.GaussianBlur(6)), float)[r:-r, r:-r]
    a = a - lenta + np.array([196.0, 194.0, 188.0])  # piedritas sobre el gris claro del terrazo (pasillo)
    bloque = np.zeros((lado, lado, 3))
    for k, (i, j) in enumerate(((0, 0), (0, 1), (1, 1), (1, 0))):
        bloque[i * m:(i + 1) * m, j * m:(j + 1) * m] = np.rot90(a, k)
    Image.fromarray(np.clip(bloque, 0, 255).astype(np.uint8)).save(os.path.join(SALIDA, "terrazo.jpg"), quality=90)
    con_juntas("terrazo")
    # Aulas y laboratorios (videos IMG_2256, IMG_2385, VID_155144): el mismo terrazo pero gris más
    # oscuro; se reutiliza la baldosa y se oscurece (no hay foto de cerca de ese piso).
    a = np.asarray(Image.open(os.path.join(SALIDA, "terrazo.jpg")), float)
    a = (a - a.mean()) * 1.35 + np.array([124.0, 122.0, 119.0])
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(SALIDA, "terrazo_aula.jpg"), quality=90)
    # Escaleras (videos IMG_1934-1952): terrazo beige claro
    a = np.asarray(Image.open(os.path.join(SALIDA, "terrazo.jpg")), float)
    a = (a - a.mean()) * 1.1 + np.array([206.0, 188.0, 160.0])
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(SALIDA, "terrazo_escalera.jpg"), quality=90)


def pastelero(lado=1024, n=4):
    """Piso de la azotea oeste: baldosas de arcilla (pastelero) de 25 cm, rojizas con unas más claras
    (fotos IMG_1973-1977). Las fotos están muy inclinadas para recortarlas, así que la textura se
    GENERA: n x n baldosas con tono propio, grano fino y juntas de mortero (cubre 1.0 m)."""
    gen = np.random.default_rng(11)
    paso = lado // n
    a = np.zeros((lado, lado, 3))
    for i in range(n):
        for j in range(n):
            base = np.array([182.0, 112.0, 86.0]) if gen.random() < 0.7 else np.array([196.0, 150.0, 122.0])
            a[i * paso:(i + 1) * paso, j * paso:(j + 1) * paso] = base * gen.uniform(0.90, 1.08)
    a += gen.normal(0, 7, (lado, lado, 1))            # grano de la arcilla
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(SALIDA, "pastelero.jpg"), quality=90)
    con_juntas("pastelero", n=n, ancho_junta=8, color_junta=(150, 140, 128))


def material(nombre, rel, caja, color):
    im = abrir(rel, caja).resize((LADO_MATERIAL, LADO_MATERIAL), Image.LANCZOS)
    a = np.asarray(im, float)
    # Se quita la variación LENTA (luz y sombra de la foto: la imagen muy borrosa) y queda solo el
    # detalle fino (granos, juntas, vetas) alrededor del color del material.
    lenta = np.asarray(im.filter(ImageFilter.GaussianBlur(LADO_MATERIAL / 10)), float)
    # Se quita el 75 % de la variación lenta (no el 100 %): queda algo de manchas y desgaste reales,
    # que hacen que la pared o el piso no se vean "de plástico".
    media = lenta.mean(axis=(0, 1))
    a = a - 0.75 * (lenta - media) - media + np.array(color, float)
    a = sin_costuras(a)
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(SALIDA, nombre + ".jpg"), quality=88)


# Placas de puertas SIN foto: se GENERAN con el estilo de las reales (letras doradas con serifa sobre
# fondo negro y filete dorado). Son una recreación, no una foto: así se indica en el registro de IA.
PLACAS_GENERADAS = {
    "nombre_info3": ["Aula", "Info 3"],
    "nombre_labcomputo": ["LAB. DE", "CÓMPUTO"],
    "nombre_laba": ['LAB "A"'],
    "nombre_oflab": ["OF. LABORATORIO", "DE CÓMPUTO"],
    "nombre_secretaria": ["SECRETARÍA"],
    "nombre_cubiculos": ["CUBÍCULOS"],
}


def placa_generada(nombre, lineas):
    from PIL import ImageDraw, ImageFont
    W, H = 400, 160
    im = Image.new("RGB", (W, H), (18, 18, 20))
    d = ImageDraw.Draw(im)
    d.rectangle([6, 6, W - 7, H - 7], outline=(196, 160, 82), width=3)
    tam = 58 if len(lineas) == 1 else 46
    f = ImageFont.truetype("C:/Windows/Fonts/timesbd.ttf", tam)
    while max(d.textlength(x, font=f) for x in lineas) > W - 50:   # que entre con margen
        tam -= 2
        f = ImageFont.truetype("C:/Windows/Fonts/timesbd.ttf", tam)
    alto_total = len(lineas) * (tam + 6)
    y = (H - alto_total) / 2
    for linea in lineas:
        ancho = d.textlength(linea, font=f)
        d.text(((W - ancho) / 2, y), linea, font=f, fill=(214, 178, 96))
        y += tam + 6
    im.save(os.path.join(SALIDA, nombre + ".jpg"), quality=90)


# Zonas con NOMBRES DE PERSONAS que se difuminan (fracciones del recorte: x0, y0, x1, y1). Privacidad.
TAPAR = {"horario_labc": [(0.15, 0.42, 0.31, 0.50)]}


# Carteles de papel de las puertas de los cubículos (fotos de CUBIL N2, N3 y 5): los reales llevan los
# NOMBRES de los docentes, así que se GENERAN con el mismo formato pero solo el encabezado y el número.
CARTELES_CUBICULO = {"cartel_cub02": "02", "cartel_cub03": "03", "cartel_cub05": "05"}


def cartel_cubiculo(nombre, numero):
    from PIL import ImageDraw, ImageFont
    W, H = 420, 300
    im = Image.new("RGB", (W, H), (246, 246, 242))
    d = ImageDraw.Draw(im)
    d.rectangle([28, 28, W - 29, H - 29], outline=(20, 20, 20), width=3)
    f1 = ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf", 24)
    for k, t in enumerate(("CUBÍCULO Y/O AMBIENTE", f"N° {numero}")):
        w = d.textlength(t, font=f1)
        y = 62 + 44 * k
        d.text(((W - w) / 2, y), t, font=f1, fill=(20, 20, 20))
        d.line([((W - w) / 2, y + 29), ((W + w) / 2, y + 29)], fill=(20, 20, 20), width=2)
    im.save(os.path.join(SALIDA, nombre + ".jpg"), quality=90)


# Los 4 carteles del frente del EFIN por SEPARADO (antes iban en una sola imagen con la madera de fondo):
# se recortan de fotos/carteles_efin.jpg (fracciones x0, y0, x1, y1 de esa imagen).
EFIN_SUELTOS = {"efin_botiquin": (0.05, 0.08, 0.30, 0.40), "efin_primeros_auxilios": (0.04, 0.42, 0.30, 0.74),
                "efin_gel": (0.53, 0.40, 0.78, 0.70), "efin_covid": (0.50, 0.71, 0.80, 0.93)}


def carteles_efin_sueltos():
    im = Image.open(os.path.join(SALIDA, "carteles_efin.jpg"))
    w, h = im.size
    for n, (x0, y0, x1, y1) in EFIN_SUELTOS.items():
        im.crop((int(x0 * w), int(y0 * h), int(x1 * w), int(y1 * h))).save(os.path.join(SALIDA, n + ".jpg"), quality=90)


def cartel(nombre, rel, caja, alto):
    im = abrir(rel, caja)
    for x0, y0, x1, y1 in TAPAR.get(nombre, []):
        w, h = im.size
        zona = (int(x0 * w), int(y0 * h), int(x1 * w), int(y1 * h))
        im.paste(im.crop(zona).filter(ImageFilter.GaussianBlur(12)), zona[:2])
    # Alta resolución (x2), salvo las placas con nombres de personas (privacidad: no se deben leer).
    if not nombre.startswith(("placa_", "promo_", "aforo")):
        alto *= 2
    im.thumbnail((alto * 4, alto), Image.LANCZOS)
    im.save(os.path.join(SALIDA, nombre + ".jpg"), quality=88)


def hacer(funcion, nombre, *datos):
    """Llama a la función; si su foto ya no está, avisa y deja la textura que ya existía."""
    try:
        funcion(nombre, *datos)
    except FileNotFoundError as e:
        print(f"AVISO: no se encontró la foto {e} para '{nombre}': se conserva fotos/{nombre}.jpg")


if __name__ == "__main__":
    os.makedirs(SALIDA, exist_ok=True)
    for n, (rel, caja, color) in MATERIALES.items():
        hacer(material, n, rel, caja, color)
    terrazo_de_baldosa()                              # piso: baldosas de 40 x 40 cm (foto de Javier)
    pastelero()                                       # azotea oeste (generada)
    for n, (rel, caja, alto) in CARTELES.items():
        hacer(cartel, n, rel, caja, alto)
    carteles_efin_sueltos()
    for n, (cartel_base, esquinas, tam) in FONDOS_VITRINA.items():   # después de los carteles
        fondo_vitrina(n, cartel_base, esquinas, tam)
    for n, numero in CARTELES_CUBICULO.items():
        cartel_cubiculo(n, numero)
    for n, lineas in PLACAS_GENERADAS.items():
        placa_generada(n, lineas)
    for n, (rel, esquinas, hojas) in PUERTAS.items():
        hacer(puerta, n, rel, esquinas, hojas)
    print(len(MATERIALES), "materiales y", len(CARTELES), "carteles en", SALIDA)
