"""
Genera un modelo glTF (.glb) del edificio a partir de un JSON de medidas.

Uso:  python generar_edificio.py edificio_borrador.json edificio_borrador.glb
Requiere: pip install trimesh numpy pillow matplotlib "shapely>=2.1"

Convenciones (las del curso): mano derecha, Y hacia arriba, metros.
X = a lo largo del pasillo, Z = transversal. Cada elemento es un nodo del
grafo de escena: Edificio -> Piso3 (trasladado en Y) -> {Muros, Ambientes, ...} -> elemento.
Todo se arma con cajas (prismas) para que sea fácil de explicar y de corregir:
si cambias una medida en el JSON, vuelves a ejecutar y el modelo se regenera.

TEXTURAS (fotos de campo, ver assets/texturas/texturas_de_fotos.py):
  - Materiales repetibles (pared, zócalo, piso, madera...): (u, v) por "mapeo de caja": cada cara
    toma las dos coordenadas del plano al que más se parece (piso: x, z; muro a lo largo de X: x, y;
    muro a lo largo de Z: z, y) divididas entre el tamaño en metros de una copia de la foto.
  - Carteles ("cartel:<nombre>"): una sola foto en un rectángulo, (u, v) de 0 a 1.
"""
import json
import os
import sys
from collections import defaultdict

import numpy as np
import trimesh
from exterior import paños_vereda
from pabellon2_tramo import agregar_tramo
from PIL import Image
from trimesh.visual.material import PBRMaterial

import detalles
from geometria import caja, caja_en_muro, cuadro, prisma, rect_redondeado, tubo

CARPETA_FOTOS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "texturas", "fotos")

# baseColor RGBA (aprox. a las fotos), rugosidad, textura (o None) y metros (u, v) de una copia
MATERIALES = {
    "pared":    ([0.93, 0.90, 0.82, 1.0], 0.9, "pared", (1.5, 1.5)),
    "zocalo":   ([0.66, 0.64, 0.49, 1.0], 0.8, "zocalo", (1.5, 1.5)),
    "mayolica": ([0.93, 0.58, 0.12, 1.0], 0.3, "mayolica", (0.9, 0.9)),   # caja de escalera
    "ladrillo": ([0.68, 0.22, 0.15, 1.0], 0.95, "ladrillo", (1.2, 0.6)),
    "granito":  ([0.80, 0.80, 0.78, 1.0], 0.3, "terrazo", (0.8, 0.8)),   # terrazo pulido; la foto = 2 x 2 baldosas de 40 cm
    "madera":   ([0.55, 0.25, 0.14, 1.0], 0.7, "madera", (0.43, 0.88)),
    "madera_puerta": ([0.50, 0.22, 0.12, 1.0], 0.5, "madera_puerta", (0.45, 1.10)),  # tablas barnizadas
    "negro":    ([0.08, 0.08, 0.08, 1.0], 0.5, None, None),
    "vidrio":   ([0.55, 0.66, 0.70, 0.12], 0.05, None, None),   # casi transparente (se veía lechoso)
    "verde":    ([0.10, 0.40, 0.30, 1.0], 0.6, None, None),
    "barro":    ([0.50, 0.30, 0.18, 1.0], 0.9, None, None),
    "parapeto": ([0.82, 0.79, 0.68, 1.0], 0.9, "concreto", (1.2, 0.5)),
    "reja":     ([0.10, 0.10, 0.10, 0.55], 0.5, None, None),
    "rojo":     ([0.75, 0.08, 0.06, 1.0], 0.4, None, None),
    "crema":    ([0.90, 0.85, 0.74, 1.0], 0.6, None, None),   # tablero y asiento de las carpetas
    "metal":    ([0.17, 0.09, 0.08, 1.0], 0.5, None, None),   # tubos de las carpetas
    "aluminio": ([0.78, 0.78, 0.76, 1.0], 0.4, None, None),   # marcos de ventanas, vitrinas
    "blanco":   ([0.93, 0.93, 0.92, 1.0], 0.5, None, None),
    "naranja":  ([0.95, 0.40, 0.08, 1.0], 0.5, None, None),
    "tierra":   ([0.25, 0.17, 0.10, 1.0], 1.0, None, None),
    "hoja":     ([0.18, 0.42, 0.20, 1.0], 0.6, None, None),
    "mantel":   ([0.28, 0.09, 0.08, 1.0], 0.9, None, None),   # vino oscuro (video IMG_1893)
    "vino":     ([0.30, 0.03, 0.08, 1.0], 0.9, None, None),   # paño de los paneles de la Sala de Profesores
    "luz":      ([1.00, 1.00, 0.97, 1.0], 0.2, None, None),
    "laton":    ([0.78, 0.60, 0.25, 1.0], 0.3, None, None),   # chapas de las puertas
    "cortina":  ([0.84, 0.70, 0.62, 1.0], 1.0, None, None),   # crema rosado (videos de Info 2 y Lab A)
    "madera_clara": ([0.80, 0.58, 0.32, 1.0], 0.6, None, None),  # mesita del dispensador (pino)
    "bidon":    ([0.40, 0.62, 0.85, 0.75], 0.2, None, None),  # plástico azul del bidón de agua
    "calamina": ([0.80, 0.81, 0.82, 1.0], 0.35, None, None),  # techo metálico de la terraza
    "pasto":    ([0.33, 0.45, 0.22, 1.0], 1.0, None, None),   # áreas verdes alrededor (vista aérea)
    "cartel_grafito": ([0.09, 0.10, 0.11, 1.0], 0.80, None, None),
    "vereda":       ([.70, .67, .62, 1], .91, "concreto", (1.6, 1.6)),
    "tierra_parque": ([.36, .27, .17, 1.0], .99, "tierra_parque", (2.3, 2.3)),
    "pasto_patio":   ([.27, .48, .17, 1.0], .95, "cesped_patio", (1.35, 1.35)),
    "corteza":       ([.32, .22, .15, 1], .98, None, None),
    "copa_oscura":   ([.085, .255, .118, 1], .92, None, None),
    "copa_clara":    ([.29, .49, .17, 1], .88, None, None),
    "agave_claro":   ([.50, .64, .46, 1], .76, None, None),
    "flor_rosa":     ([.79, .12, .30, 1], .87, None, None),
    "azul_jardin":   ([.09, .45, .72, 1], .75, None, None),
    "piedra_patio":  ([.44, .34, .25, 1], .90, None, None),
    "madera_oscura": ([0.20, 0.12, 0.08, 1.0], 0.6, "madera_oscura", (0.8, 1.0)),  # tablas de la caseta del EFIN
    "techo":    ([0.93, 0.93, 0.91, 1.0], 0.9, None, None),  # losa del techo, pintada de blanco (videos)
    "viga_gris": ([0.74, 0.75, 0.76, 1.0], 0.8, None, None), # vigas del pasillo, gris claro (videos)
    "gris_oscuro": ([0.22, 0.23, 0.24, 1.0], 0.4, None, None),  # nicho del dispensador
    "pastelero": ([0.71, 0.44, 0.34, 1.0], 0.9, "pastelero", (1.0, 1.0)),   # azotea oeste: baldosas de 25 cm
    "granito_aula": ([0.62, 0.61, 0.59, 1.0], 0.35, "terrazo_aula", (0.8, 0.8)),   # piso de aulas y labs (videos)
    "granito_escalera": ([0.80, 0.73, 0.62, 1.0], 0.35, "terrazo_escalera", (0.8, 0.8)),   # peldaños beige (videos)
    "pantalla": ([0.06, 0.08, 0.11, 1.0], 0.08, None, None),   # pantalla apagada
    "morado":   ([0.24, 0.16, 0.33, 1.0], 0.9, None, None),   # cortinas de la Secretaría (video IMG_2334)
    "mantel_plateado": ([0.80, 0.80, 0.83, 1.0], 0.25, None, None),
    "gris_vitrina": ([0.45, 0.51, 0.55, 1.0], 0.6, None, None),  # madera pintada de las vitrinas (fotos)
    "gris_metal": ([0.42, 0.45, 0.47, 1.0], 0.45, None, None),  # armario y archivadores (Secretaría)
    "azul_oscuro": ([0.08, 0.13, 0.25, 1.0], 0.9, None, None),  # cortinas y mantel de la Secretaría
    "amarillo": ([0.85, 0.70, 0.15, 1.0], 0.6, None, None),     # archivadores de palanca
}
_hechos = {}

# Mapas de normales (normal mapping): relieve sacado de la MISMA foto. Fuerza = cuánto se inclina la
# normal por cada unidad de cambio de brillo (0 = plano). Las juntas oscuras quedan hundidas.
RELIEVE = {"ladrillo": 6.0, "mayolica": 4.0, "concreto": 4.0, "pared": 2.0, "zocalo": 2.0,
           "terrazo": 1.5, "terrazo_aula": 1.5, "terrazo_escalera": 1.5, "pastelero": 2.0, "madera": 2.5, "madera_puerta": 2.0, "madera_oscura": 2.5}


def mapa_normales(img, fuerza):
    """Foto -> mapa de normales en el espacio TANGENTE (x = +u, y = +v, z = sale de la superficie).
    1) altura h = brillo (0..1) sin la sombra grande (se le resta su versión muy desenfocada);
    2) pendientes dh/du, dh/dv con diferencias centrales (np.gradient), en texeles;
    3) n = normalize(-fuerza·dh/du, -fuerza·dh/dv, 1);  4) se guarda como color: rgb = n·0.5 + 0.5.
    La fila 0 de la imagen es ARRIBA y v crece hacia arriba (el motor voltea al cargar): dh/dv = -dh/dfila."""
    from PIL import ImageFilter
    gris = img.convert("L")
    h = np.asarray(gris.filter(ImageFilter.GaussianBlur(1.2)), dtype=np.float32) / 255.0
    h -= np.asarray(gris.filter(ImageFilter.GaussianBlur(24)), dtype=np.float32) / 255.0
    dfila, du = np.gradient(h)
    dv = -dfila
    n = np.dstack([-fuerza * du * 8.0, -fuerza * dv * 8.0, np.ones_like(h)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    # Se guarda en JPEG (calidad 92) para que el .glb no se triplique; el error es de ±1-2 en 255.
    import io
    buf = io.BytesIO()
    Image.fromarray(np.uint8(np.round((n * 0.5 + 0.5) * 255)), "RGB").save(buf, "JPEG", quality=92)
    return Image.open(io.BytesIO(buf.getvalue()))


def material(nombre):
    """PBRMaterial de glTF. Con textura, el color base es blanco: el color lo pone la foto
    (en el programa: Kd = Kd_material · color_textura). Se crea UNA vez por nombre."""
    if nombre in _hechos:
        return _hechos[nombre]
    if nombre.startswith("cartel:"):
        color, rug, tex = [1.0, 1.0, 1.0, 1.0], 0.6, nombre[len("cartel:"):]
    else:
        color, rug, tex, _ = MATERIALES[nombre]
    img = Image.open(os.path.join(CARPETA_FOTOS, tex + ".jpg")) if tex else None
    normales = mapa_normales(img, RELIEVE[tex]) if tex in RELIEVE else None
    _hechos[nombre] = PBRMaterial(
        name=nombre.replace(":", "_"), baseColorFactor=[1.0, 1.0, 1.0, color[3]] if img else color,
        baseColorTexture=img, normalTexture=normales, roughnessFactor=rug, metallicFactor=0.0,
        alphaMode="BLEND" if color[3] < 1 else "OPAQUE", doubleSided=True)
    return _hechos[nombre]


def uv_caja(malla, tam):
    """Mapeo de caja: cada triángulo usa el plano XZ, XY o ZY según el eje dominante de su normal."""
    malla.unmerge_vertices()                         # 3 vértices propios por triángulo
    v = malla.vertices[malla.faces]                  # (triángulos, 3, xyz)
    eje = np.abs(malla.face_normals).argmax(axis=1)  # 0 = mira a X, 1 = a Y, 2 = a Z
    uv = np.where((eje == 0)[:, None, None], v[:, :, [2, 1]],
                  np.where((eje == 1)[:, None, None], v[:, :, [0, 2]], v[:, :, [0, 1]]))
    return (uv / np.array(tam)).reshape(-1, 2)


def malla_de(lista, mat):
    """Junta las piezas de UN material en una malla con su material y sus (u, v)."""
    lista = [p for p in lista if p is not None]
    if not lista:
        return None
    if mat.startswith("cartel:"):                    # rectángulos con (u, v) propios
        verts, caras, uv = [], [], []
        for q in lista:
            caras.append(q.faces + sum(len(x) for x in verts))
            verts.append(q.vertices)
            uv.append(q.metadata["uv"])
        malla = trimesh.Trimesh(np.vstack(verts), np.vstack(caras), process=False)
        malla.visual = trimesh.visual.TextureVisuals(uv=np.vstack(uv), material=material(mat))
        return malla
    malla = trimesh.util.concatenate(lista)
    tam = MATERIALES[mat][3]
    uv = uv_caja(malla, tam) if tam else None
    malla.visual = trimesh.visual.TextureVisuals(uv=uv, material=material(mat))
    return malla


ZOCALO_GRANITO = 0.10   # contrazócalo de granito al pie de los muros (fotos del pasillo)


def tramo_con_zocalo(piezas, mat, a, b, s0, s1, y0, y1, esp, zoc):
    """Un trozo de muro; si es 'pared' se parte en zócalo (abajo) y pared (arriba), y si llega al
    piso lleva el contrazócalo de granito, 1.2 cm más grueso que el muro a cada lado."""
    if mat == "pared" and y0 == 0.0:
        piezas["granito"].append(caja_en_muro(a, b, s0, s1, 0.0, ZOCALO_GRANITO, esp + 0.024))
    if mat == "pared" and y0 < zoc < y1:
        piezas["zocalo"].append(caja_en_muro(a, b, s0, s1, y0, zoc, esp))
        piezas["pared"].append(caja_en_muro(a, b, s0, s1, zoc, y1, esp))
    else:
        piezas["zocalo" if (mat == "pared" and y1 <= zoc) else mat].append(
            caja_en_muro(a, b, s0, s1, y0, y1, esp))


def marco_ventana(piezas, a, b, s0, s1, y0, y1, paso, travesano=None):
    """Marco de aluminio (5 cm) alrededor del vidrio, parantes cada ~'paso' m y un travesaño."""
    e, g = 0.05, 0.08
    piezas["aluminio"] += [caja_en_muro(a, b, s0, s1, y0, y0 + e, g), caja_en_muro(a, b, s0, s1, y1 - e, y1, g),
                           caja_en_muro(a, b, s0, s0 + e, y0, y1, g), caja_en_muro(a, b, s1 - e, s1, y0, y1, g)]
    n = max(1, round((s1 - s0) / paso))
    for i in range(1, n):
        s = s0 + i * (s1 - s0) / n
        piezas["aluminio"].append(caja_en_muro(a, b, s - e / 2, s + e / 2, y0, y1, g))
    if travesano:
        piezas["aluminio"].append(caja_en_muro(a, b, s0, s1, travesano - e / 2, travesano + e / 2, g))
    piezas["vidrio"].append(caja_en_muro(a, b, s0, s1, y0, y1, 0.01))


def lado_interior(a, b):
    """+1 o -1: hacia dónde queda el centro del piso (z = 0 o x hacia adentro) desde el muro."""
    if abs(b[0] - a[0]) > abs(b[1] - a[1]):          # muro a lo largo de X: mira su z
        return -1.0 if a[1] > 0 else 1.0
    return -1.0 if a[0] > 20 else 1.0                # muros a lo largo de Z: el fondo está en x ≈ 49


def cortina_plisada(piezas, tela, a, b, c0, c1, y0, y1, d):
    """Paño de cortina con PLIEGUES (videos de Info 2 y Lab A): tiras verticales de 7 cm, una sí y
    otra no corridas 3 cm hacia el cuarto, con una barra metálica arriba. Así la luz hace franjas
    claras y oscuras como en la tela real, en vez de una tabla lisa."""
    ancho = 0.10                                 # pliegues de 10 cm (menos triángulos)
    n = max(2, round((c1 - c0) / ancho))
    lado = 1.0 if d >= 0 else -1.0
    for k in range(n):
        s = c0 + k * (c1 - c0) / n
        corr = d + lado * (0.03 if k % 2 else 0.0)
        piezas[tela].append(caja_en_muro(a, b, s, s + (c1 - c0) / n + 0.005, y0, y1 - 0.05, 0.012, corr))
    piezas["gris_metal"].append(caja_en_muro(a, b, c0 - 0.05, c1 + 0.05, y1 - 0.05, y1 - 0.02, 0.025, d + lado * 0.015))


def reja_con_diseno(piezas, a, b, s0, s1, y0, y1):
    """Reja de la caja de la Escalera 01 (video IMG_1890 a los 20 s, IMG_2403): marco y barras
    verticales de fierro negro cada ~12 cm, travesaños cada ~30 cm y, entre ellos, barritas cortas
    alternadas como ladrillos; una plancha negra de 12 cm a 1.0 m (donde va la chapa)."""
    g = 0.025
    piezas["negro"] += [caja_en_muro(a, b, s0, s1, y0, y0 + 0.03, g), caja_en_muro(a, b, s0, s1, y1 - 0.03, y1, g),
                        caja_en_muro(a, b, s0, s0 + 0.03, y0, y1, g), caja_en_muro(a, b, s1 - 0.03, s1, y0, y1, g)]
    nv = max(2, round((s1 - s0) / 0.12))
    for i in range(1, nv):
        si = s0 + i * (s1 - s0) / nv
        piezas["negro"].append(caja_en_muro(a, b, si - 0.006, si + 0.006, y0, y1, g * 0.8))
    filas = max(2, round((y1 - y0) / 0.30))
    for k in range(filas + 1):
        yk = y0 + k * (y1 - y0) / filas
        piezas["negro"].append(caja_en_muro(a, b, s0, s1, yk - 0.008, yk + 0.008, g * 0.8))
    if y0 < 1.0 < y1:
        piezas["negro"].append(caja_en_muro(a, b, s0, s1, 0.94, 1.06, g * 1.2))


def hojas_vidrio(piezas, a, b, ab):
    """Dos hojas de vidrio con marco de aluminio de 5 cm y un travesaño a media altura, abiertas
    hacia 'abre' (+1/-1 en la normal del muro) unos 'abierta' grados (mampara del ingreso, video
    IMG_1890). Cada hoja se arma en su sistema local (x = de la bisagra al canto, y = arriba) y se
    lleva al mundo con M = [d | arriba | normal | bisagra]."""
    a2, b2 = np.array(a, float), np.array(b, float)
    u = (b2 - a2) / np.linalg.norm(b2 - a2)
    n = np.array([-u[1], u[0]])
    s0, s1, alto = ab["pos"], ab["pos"] + ab["ancho"], ab["y1"]
    w, th, lado = (s1 - s0) / 2, np.radians(ab.get("abierta", 70.0)), ab.get("abre", 1.0)
    for bis, hacia in ((s0, u), (s1, -u)):
        p = a2 + u * bis
        d = np.cos(th) * hacia + np.sin(th) * n * lado                 # bisagra -> canto libre
        T = np.eye(4)
        T[:3, 0], T[:3, 1], T[:3, 2], T[:3, 3] = [d[0], 0, d[1]], [0, 1, 0], [-d[1], 0, d[0]], [p[0], 0.0, p[1]]
        e, m = 0.04, 0.05
        for c in (caja(0, 0.01, -e / 2, m, alto, e / 2), caja(w - m, 0.01, -e / 2, w, alto, e / 2),
                  caja(m, 0.01, -e / 2, w - m, 0.12, e / 2), caja(m, alto - m, -e / 2, w - m, alto, e / 2),
                  caja(m, 1.05, -e / 2, w - m, 1.12, e / 2)):          # marco y travesaño
            c.apply_transform(T); piezas["aluminio"].append(c)
        v = caja(m - 0.01, 0.12, -0.004, w - m + 0.01, alto - m, 0.004)
        v.apply_transform(T); piezas["vidrio"].append(v)


def puerta(piezas, a, b, ab, esp):
    """Marco de madera y hoja(s) entreabiertas hacia la habitación. Si el vano mide más de 1.20 m
    es de dos hojas (aulas, Lab C)."""
    a2, b2 = np.array(a, float), np.array(b, float)
    u = (b2 - a2) / np.linalg.norm(b2 - a2)          # a lo largo del muro, en (x, z)
    a_lo_largo_de_x = abs(u[0]) > abs(u[1])
    n = np.array([0.0, 1.0]) if a_lo_largo_de_x else np.array([1.0, 0.0])   # perpendicular
    s0, s1, y1 = ab["pos"], ab["pos"] + ab["ancho"], ab["y1"]
    base = a2 + u * s0
    hacia = 1.0 if (base[1] if a_lo_largo_de_x else base[0]) >= 0 else -1.0  # lejos del pasillo
    hacia = ab.get("abre", hacia)                    # o el lado que diga el JSON (puertas interiores)
    m = 0.06                                         # ancho del marco
    piezas["madera"] += [caja_en_muro(a, b, s0 - m, s0, 0, y1 + m, esp + 0.04),
                         caja_en_muro(a, b, s1, s1 + m, 0, y1 + m, esp + 0.04),
                         # cabezal 1 cm más abajo que y1: así su cara de abajo no coincide con la de la
                         # viga del pasillo (que empieza en y1) y no hay z-fighting
                         caja_en_muro(a, b, s0 - m, s1 + m, y1 - 0.01, y1 + m, esp + 0.04)]
    # Encima de la puerta (fotos 151307, IMG_1879 y la del Comité): si el vano es más alto que la hoja
    # ("alto_hoja"), sobre ella va un travesaño de madera y un VIDRIO superior de 2 paños con parante al
    # centro, todo dentro del mismo marco (que ya llega a y1, el alto del vano).
    ha = ab.get("alto_hoja", y1)
    if ha < y1 - 0.1:
        piezas["madera"].append(caja_en_muro(a, b, s0, s1, ha, ha + 0.07, esp + 0.04))      # travesaño
        sm = (s0 + s1) / 2
        piezas["madera"].append(caja_en_muro(a, b, sm - 0.03, sm + 0.03, ha + 0.07, y1, esp + 0.04))  # parante
        piezas["vidrio"].append(caja_en_muro(a, b, s0, s1, ha + 0.07, y1, 0.01))
        for c0, c1 in ((s0, sm - 0.03), (sm + 0.03, s1)):                                   # junquillo blanco
            for yy0, yy1 in ((ha + 0.07, ha + 0.10), (y1 - 0.03, y1)):
                piezas["aluminio"].append(caja_en_muro(a, b, c0, c1, yy0, yy1, 0.03))
        # Lo que cubre el vidrio de arriba en el 2do piso (fotos de SEGUNDO PISO): "reja" = barrotes
        # verticales y horizontales de fierro blanco (puertas dobles); "persiana" = tablillas
        # horizontales (puertas simples). Más gruesas que el vidrio: no comparten cara con él.
        y_a, y_b = ha + 0.10, y1 - 0.03
        if ab.get("sobre") == "reja":
            nb = max(2, round((s1 - s0) / 0.14))          # (no "n": es la normal del muro)
            for i in range(1, nb):
                si = s0 + i * (s1 - s0) / nb
                piezas["blanco"].append(caja_en_muro(a, b, si - 0.008, si + 0.008, y_a, y_b, 0.03))
            ym = (y_a + y_b) / 2
            piezas["blanco"].append(caja_en_muro(a, b, s0, s1, ym - 0.008, ym + 0.008, 0.03))
        elif ab.get("sobre") == "persiana":
            yy = y_a + 0.03
            while yy < y_b - 0.02:
                piezas["blanco"].append(caja_en_muro(a, b, s0, s1, yy - 0.012, yy + 0.012, 0.025))
                yy += 0.07
    # Placa con el nombre del ambiente, sobre el travesaño (como en las fotos), del lado del pasillo
    if ab.get("placa"):
        pw, ph = ab.get("tam_placa", [0.40, 0.16])
        sm = (s0 + s1) / 2
        lado = -hacia                                # hacia el pasillo (al revés de donde abre la hoja)
        desf = lado * (esp / 2 + 0.035)
        piezas["negro"].append(caja_en_muro(a, b, sm - pw / 2, sm + pw / 2, ha + 0.04, ha + 0.04 + ph, 0.012, desf))
        p_med = a2 + u * sm + n * (desf + lado * 0.0065)
        normal = np.array([n[0] * lado, 0.0, n[1] * lado])
        piezas["cartel:" + ab["placa"]].append(cuadro([p_med[0], ha + 0.04 + ph / 2, p_med[1]], normal, pw, ph))
    hojas = ab.get("hojas", 2 if ab["ancho"] > 1.2 else 1)   # el JSON puede forzarlo (foto)
    w = ab["ancho"] / hojas
    # La hoja se ARMA con piezas, como la real (fotos de las puertas): tablero de madera con la
    # textura del material (tablas verticales, sacada de las fotos), ventanita de VIDRIO de verdad
    # (transparente, con marco) si la puerta la tiene, chapa y, si corresponde, el cartel de aforo.
    ventana = ab.get("ventanita")        # [ancho, alto, altura del centro] en m, o None
    th = np.radians(ab.get("abierta", 70.0))   # hojas ENTREABIERTAS hacia la habitación
    up = np.array([0.0, 1.0, 0.0])
    e = 0.04                             # grosor de la hoja
    moviles = []
    for k in range(hojas):
        geometria_hoja = defaultdict(list)
        al_fin = (k == 1) or (hojas == 1 and ab.get("bisagra") == "fin")   # bisagra en s1 en vez de s0
        bisagra = a2 + u * (s1 if al_fin else s0)
        adentro = -u if al_fin else u               # cerrada, la hoja va de la bisagra hacia el otro lado
        d = np.cos(th) * adentro + np.sin(th) * n * hacia   # dirección bisagra -> canto libre (x, z)
        d3 = np.array([d[0], 0.0, d[1]])
        nc = np.array([-d[1], 0.0, d[0]])           # normal de la cara que mira al pasillo
        if nc[0] * (-n[0] * hacia) + nc[2] * (-n[1] * hacia) < 0:
            nc = -nc
        # Sistema LOCAL de la hoja: x = de la bisagra al canto libre, y = arriba, z = hacia el pasillo;
        # origen en la bisagra, a nivel del piso. M = [d3 | up | nc | bisagra].
        T = np.eye(4)
        T[:3, 0], T[:3, 1], T[:3, 2], T[:3, 3] = d3, up, nc, [bisagra[0], 0.0, bisagra[1]]
        def pieza(mat, x0, y0, z0, x1, y1_, z1):
            c = caja(x0, y0, z0, x1, y1_, z1)
            if c is not None:
                c.apply_transform(T)
                geometria_hoja[mat].append(c)
        alto = ha - 0.01                             # la hoja llega hasta el travesaño
        if ventana:
            vw, vh, vy = ventana
            vx0, vx1 = w / 2 - vw / 2, w / 2 + vw / 2         # centrada en la hoja
            vy0, vy1 = vy - vh / 2, vy + vh / 2
            pieza("madera_puerta", 0, 0.01, -e / 2, w, vy0, e / 2)          # abajo de la ventana
            pieza("madera_puerta", 0, vy1, -e / 2, w, alto, e / 2)          # arriba
            pieza("madera_puerta", 0, vy0, -e / 2, vx0, vy1, e / 2)         # a los lados
            pieza("madera_puerta", vx1, vy0, -e / 2, w, vy1, e / 2)
            pieza("vidrio", vx0, vy0, -0.004, vx1, vy1, 0.004)              # el vidrio
            for lado in (1, -1):                                            # junquillo (marco) en las 2 caras
                z0, z1 = (e / 2, e / 2 + 0.012) if lado > 0 else (-e / 2 - 0.012, -e / 2)
                pieza("madera_oscura", vx0 - 0.02, vy0 - 0.02, z0, vx1 + 0.02, vy0, z1)
                pieza("madera_oscura", vx0 - 0.02, vy1, z0, vx1 + 0.02, vy1 + 0.02, z1)
                pieza("madera_oscura", vx0 - 0.02, vy0, z0, vx0, vy1, z1)
                pieza("madera_oscura", vx1, vy0, z0, vx1 + 0.02, vy1, z1)
        else:
            pieza("madera_puerta", 0, 0.01, -e / 2, w, alto, e / 2)
        # Chapas (fotos 150606-150624): cerrojo SOBREPUESTO dorado junto al canto libre a 1.05 m
        # (caja de 0.13 x 0.09 x 0.035 con la foto de su frente) en la cara del pasillo y el cilindro
        # de la llave del otro lado; en algunas, un cerrojo plateado más abajo (0.65 m).
        def chapa(foto, xc, yc, ancho, alto):
            pieza("laton" if foto == "chapa_dorada" else "aluminio",
                  xc - ancho / 2, yc - alto / 2, e / 2, xc + ancho / 2, yc + alto / 2, e / 2 + 0.035)
            centro = T[:3, :3] @ np.array([xc, yc, e / 2 + 0.0355]) + T[:3, 3]
            geometria_hoja["cartel:" + foto].append(cuadro(centro, nc, ancho, alto))
        if k == 0:                                 # en las dobles, la chapa va en una sola hoja
            chapa("chapa_dorada", w - 0.09, 1.05, 0.13, 0.09)
            pieza("laton", w - 0.11, 1.03, -e / 2 - 0.012, w - 0.07, 1.07, -e / 2)   # cilindro, otra cara
            if ab.get("chapa_baja"):
                chapa("chapa_plateada", w - 0.09, 0.65, 0.12, 0.07)
        if hojas == 2:
            # Pasador de latón arriba (150828) y manija empotrada al centro (151304), en el canto libre
            pf = T[:3, :3] @ np.array([w - 0.06, alto - 0.12, e / 2 + 0.003]) + T[:3, 3]
            geometria_hoja["cartel:pasador"].append(cuadro(pf, nc, 0.05, 0.16))
            pm = T[:3, :3] @ np.array([w - 0.06, 1.0, e / 2 + 0.003]) + T[:3, 3]
            geometria_hoja["cartel:manija_empotrada"].append(cuadro(pm, nc, 0.05, 0.13))
        # Cartel de aforo (foto del cartel) en la cara del pasillo, solo en la primera hoja
        if ab.get("aforo") and k == 0:
            geometria_hoja["cartel:" + ab.get("foto_aforo", "aforo")].append(cuadro(T[:3, :3] @ np.array([w / 2, 1.78, e / 2 + 0.002]) + T[:3, 3],
                                                 nc, 0.24, 0.20))
            ab["chapa_baja"] = True                 # las de aforo tienen también el cerrojo plateado
        # Carteles de papel pegados en la hoja, del mismo lado: [foto, ancho, alto, altura del centro]
        # (x = 0.5 -> centrado en la hoja). 2 mm delante de la madera para que no haya z-fighting.
        for foto, ancho_c, alto_c, y_c in (ab.get("carteles_hoja", []) if k == 0 else []):
            centro = T[:3, :3] @ np.array([w / 2, y_c, e / 2 + 0.002]) + T[:3, 3]
            geometria_hoja["cartel:" + foto].append(cuadro(centro, nc, ancho_c, alto_c))
        # Hoja local con origen en la bisagra y ejes paralelos a los del piso.
        pivote = T[:3, 3].copy()
        for lista in geometria_hoja.values():
            for pieza_hoja in lista:
                pieza_hoja.apply_translation(-pivote)
        # Y positivo gira (x, z) hacia (z, -x). Guardamos cuánto falta para cerrar.
        giro = np.degrees(np.arctan2(d[1] * adentro[0] - d[0] * adentro[1], d @ adentro))
        moviles.append((geometria_hoja, pivote, giro))
    return moviles


def piezas_muro(m, zoc, hojas):
    piezas = defaultdict(list)
    a, b = m["desde"], m["hasta"]
    largo = float(np.linalg.norm(np.subtract(b, a)))
    H, esp, mat = m["alto"], m["espesor"], m["material"]
    if "franja_vidrio" in m:
        # Franja de ventanas altas a lo largo de todo el muro (fotos del pasillo): el muro con sus
        # puertas se arma solo hasta y0; encima van vidrios con marco (y0..y1) y luego la viga.
        y0, y1 = m["franja_vidrio"]
        bajo = {k: v for k, v in m.items() if k != "franja_vidrio"}   # copia sin la franja
        bajo["alto"] = y0
        piezas = piezas_muro(bajo, zoc, hojas)
        # Ventanas altas en los tramos SIN puerta alta (las puertas traen su propio vidrio superior)
        altas = sorted((o["pos"], o["pos"] + o["ancho"]) for o in m["aberturas"] if o["y1"] >= y0)
        cursor = 0.0
        for p0, p1 in altas + [(largo, largo)]:
            if p0 - cursor > 0.3:
                marco_ventana(piezas, a, b, cursor, p0, y0, y1, 1.2)
            elif p0 > cursor:                       # 1 cm dentro del marco de la puerta (z-fighting)
                piezas["pared"].append(caja_en_muro(a, b, cursor, p0 - 0.01, y0, y1, esp))
            cursor = max(cursor, p1 + 0.06)
        piezas["pared"].append(caja_en_muro(a, b, 0, largo, y1, H, esp + 0.07))   # viga del muro
        return piezas
    if mat == "vidrio":                              # mampara: parantes y travesaños de aluminio
        # Paños de vidrio SOLO fuera de los vanos (y encima de ellos): antes el vidrio y un parante
        # cruzaban el vano de la puerta, como si hubiera otra puerta cerrada detrás de las hojas.
        cur = 0.0
        for h0, h1, hy in sorted((o["pos"], o["pos"] + o["ancho"], o["y1"]) for o in m["aberturas"] if o["y0"] < 0.05) + [(largo, largo, H)]:
            if h0 - cur > 0.05:
                marco_ventana(piezas, a, b, cur, h0, 0.0, H, 1.0, travesano=2.18)
            if h1 > h0 and H - hy > 0.1:
                marco_ventana(piezas, a, b, h0, h1, hy, H, 1.0)
            cur = max(cur, h1)
    llenos = []                                      # trozos de muro lleno (s0, s1, y0, y1)
    def lleno(s0, s1, y0, y1):
        tramo_con_zocalo(piezas, mat, a, b, s0, s1, y0, y1, esp, zoc)
        llenos.append((s0, s1, y0, y1))
    cursor = 0.0
    # El número usa el orden original, igual que grafo_nav.cpp, incluso si el muro se corta ordenado.
    pasos = [ab for ab in m["aberturas"]
             if ab["y0"] < 0.05 and ab["tipo"] in ("puerta", "vano", "reja")]
    numero = {id(ab): k for k, ab in enumerate(pasos, 1)}
    for ab in sorted(m["aberturas"], key=lambda o: o["pos"]):
        s0, s1 = ab["pos"], ab["pos"] + ab["ancho"]
        # En las puertas el muro se mete 1 cm DENTRO del marco: si terminara justo en s0 (o s1, o y1),
        # su cara quedaría en el mismo plano que la cara interior del marco y el z-buffer no sabría
        # cuál dibujar (z-fighting: las dos se alternan y "parpadean").
        h = 0.01 if ab["tipo"] == "puerta" else 0.0
        if s0 - h > cursor:                                # muro lleno antes del vano
            lleno(cursor, s0 - h, 0.0, H)
        if ab["y0"] > 0:                                   # antepecho (debajo del vano)
            lleno(s0, s1, 0.0, ab["y0"])
        if ab["y1"] + h < H:                               # dintel (encima del vano)
            lleno(s0 - h, s1 + h, ab["y1"] + h, H)
        if ab.get("hojas_vidrio"):
            hojas_vidrio(piezas, a, b, ab)
        if ab["tipo"] == "reja" and ab.get("diseno"):     # reja de fierro negro con dibujo (fotos)
            if "direccion_abierta" in ab:
                # La hoja sale hacia la terraza desde la bisagra y deja libre el vano completo.
                u = (np.asarray(b) - a) / largo
                bisagra = a + u * s0
                canto = bisagra + np.asarray(ab["direccion_abierta"]) * (s1 - s0)
                reja_con_diseno(piezas, bisagra, canto, 0.0, s1 - s0, ab["y0"], ab["y1"])
            else:
                reja_con_diseno(piezas, a, b, s0, s1, ab["y0"], ab["y1"])
        elif ab["tipo"] == "reja":                        # reja metálica (semitransparente)
            piezas["reja"].append(caja_en_muro(a, b, s0, s1, ab["y0"], ab["y1"], 0.03))
        if ab["tipo"] in ("ventana", "ventana_alta"):      # vidrio con marco de aluminio
            alto = ab["y1"] - ab["y0"]
            marco_ventana(piezas, a, b, s0, s1, ab["y0"], ab["y1"], 1.0,
                          travesano=ab["y0"] + 0.65 * alto if alto > 1.0 else None)
            if mat == "ladrillo" and m["nombre"].startswith("Fachada"):   # cortinas recogidas, por dentro
                d = lado_interior(a, b) * (esp / 2 + 0.06)
                tela = ab.get("cortina", "cortina")     # color de la tela (la Secretaría las tiene azules)
                ytop = min(ab["y1"] + 0.10, H)
                if ab.get("cenefa_alta"):
                    # Ventana alta casi tapada por una cenefa (fotos de la Secretaría): solo la tela de
                    # arriba, que deja ver una franja de vidrio abajo.
                    piezas[tela].append(caja_en_muro(a, b, s0 - 0.05, s1 + 0.05, ab["y0"] + 0.30, ytop, 0.05, d))
                else:
                    # Cortinas a los lados; "cortina_larga": casi cerradas (cada paño cubre 40 % del ancho)
                    paño = 0.4 * (s1 - s0) if ab.get("cortina_larga") else 0.40
                    for c0, c1 in ((s0 - 0.05, s0 + paño), (s1 - paño, s1 + 0.05)):
                        cortina_plisada(piezas, tela, a, b, c0, c1, ab["y0"] - 0.10, ytop, d)
                    if "cortina" in ab:                  # cenefa: franja de tela sobre la ventana
                        piezas[tela].append(caja_en_muro(a, b, s0 - 0.05, s1 + 0.05, ab["y1"] - 0.25, ytop, 0.05, d))
            if ab.get("reja_exterior"):
                exterior = -lado_interior(a, b) * (esp / 2 + .028)
                n = round((s1 - s0) / .18)
                for i in range(n + 1):
                    x = s0 + (s1 - s0) * i / n
                    piezas["gris_oscuro"].append(caja_en_muro(a, b, x - .009, x + .009,
                                                              ab["y0"], ab["y1"], .022, exterior))
                for y in (ab["y0"] + .03, (ab["y0"] + ab["y1"]) / 2, ab["y1"] - .03):
                    piezas["gris_oscuro"].append(caja_en_muro(a, b, s0, s1, y - .009, y + .009, .022, exterior))
                piezas["parapeto"].append(caja_en_muro(a, b, s0, s1, .06, ab["y0"], .024, exterior))
            if ab.get("rejilla"):
                # Reja blanca de diseño geométrico (fotos 114915, 114917): barras horizontales cada
                # ~0.33 m y verticales cortas alternadas, como ladrillos.
                filas = max(2, round((ab["y1"] - ab["y0"]) / 0.33))
                alto_f = (ab["y1"] - ab["y0"]) / filas
                for k in range(1, filas):
                    yk = ab["y0"] + k * alto_f
                    piezas["blanco"].append(caja_en_muro(a, b, s0, s1, yk - 0.012, yk + 0.012, 0.03))
                for k in range(filas):
                    sk = s0 + (s1 - s0) * (0.33 if k % 2 == 0 else 0.66)
                    piezas["blanco"].append(caja_en_muro(a, b, sk - 0.012, sk + 0.012, ab["y0"] + k * alto_f,
                                                         ab["y0"] + (k + 1) * alto_f, 0.03))
        if ab["tipo"] == "puerta":
            for k, (geometria, pivote, giro) in enumerate(puerta(piezas, a, b, ab, esp), 1):
                if id(ab) in numero:
                    nombre = f'{m["nombre"]}/puerta{numero[id(ab)]}#hoja{k}:{giro:.4f}'
                    hojas.append((nombre, geometria, pivote))
                else:
                    for mat, lista in geometria.items():
                        for pieza in lista:
                            piezas[mat].append(pieza.apply_translation(pivote))
        cursor = max(cursor, s1 + h)
    if cursor < largo:
        lleno(cursor, largo, 0.0, H)
    if mat == "ladrillo" and m["nombre"].startswith("Fachada"):
        # Las fachadas son de ladrillo solo por FUERA; por dentro están tarrajeadas y pintadas crema
        # (videos del aula y de la Sala de Profesores): una capa de 2 cm de "pared" en la cara interior.
        d = lado_interior(a, b) * (esp / 2 + 0.01)
        for s0, s1, y0, y1 in llenos:
            piezas["pared"].append(caja_en_muro(a, b, s0, s1, y0, y1, 0.02, d))
    if "revestimiento" in m:
        # Muro con otro acabado en UNA cara (p. ej. la caja de escalera: ladrillo afuera, mayólica
        # adentro). "lado_revestimiento" = +1 o -1 (hacia +Z/+X o -Z/-X); si falta, hacia el centro.
        d = m.get("lado_revestimiento", lado_interior(a, b)) * (esp / 2 + 0.01)
        for s0, s1, y0, y1 in llenos:
            piezas[m["revestimiento"]].append(caja_en_muro(a, b, s0, s1, y0, y1, 0.02, d))
    return piezas


def piezas_baranda(br):
    piezas = defaultdict(list)
    a, b = br["desde"], br["hasta"]
    largo = float(np.linalg.norm(np.subtract(b, a)))
    piezas["parapeto"].append(caja_en_muro(a, b, 0, largo, 0.0, 1.0, 0.15))
    piezas["negro"].append(caja_en_muro(a, b, 0, largo, 1.42, 1.47, 0.05))      # pasamanos
    for s in np.arange(0.1, largo, 1.5):                                         # parantes
        piezas["negro"].append(caja_en_muro(a, b, s, s + 0.05, 1.0, 1.42, 0.05))
    return piezas


def baranda_madera(piezas, p0, p1, alto=0.90, paso=0.85):
    """Pasamanos de madera a 'alto' sobre la línea p0 -> p1 (borde de los peldaños o del piso),
    sobre parantes de fierro negro cada ~'paso' m (fotos de la escalera, IMG_1934-1943)."""
    p0, p1 = np.array(p0, float), np.array(p1, float)
    arriba = np.array([0.0, alto, 0.0])
    piezas["madera"].append(tubo(p0 + arriba, p1 + arriba, 0.04, 4))     # sección cuadrada
    n = max(1, round(np.linalg.norm(p1 - p0) / paso))
    for i in range(n + 1):
        q = p0 + (p1 - p0) * i / n
        piezas["negro"].append(tubo(q, q + arriba, 0.012, 6))


def tramo(piezas, x0, x1, z_ini, dz, y_ini, n, r, h):
    """n peldaños entre x0 y x1 que avanzan en dz (±1) y bajan r cada uno. Cada peldaño es un
    bloque de 'r + 20 cm' de alto: juntos forman la losa inclinada en diente de sierra.
    Al borde de cada huella va la tira metálica antideslizante de las fotos."""
    for k in range(n):
        za, zb = sorted([z_ini + dz * k * h, z_ini + dz * (k + 1) * h])
        top = y_ini - (k + 1) * r
        piezas["granito_escalera"].append(caja(x0, top - r - 0.20, za, x1, top, zb))
        zn = z_ini + dz * k * h                                          # borde de la huella
        piezas["aluminio"].append(caja(x0, top, min(zn, zn + dz * 0.04), x1, top + 0.005, max(zn, zn + dz * 0.04)))
    for x in (x0 + 0.05, x1 - 0.05):                                     # pasamanos a ambos lados
        baranda_madera(piezas, [x, y_ini, z_ini], [x, y_ini - n * r, z_ini + dz * n * h])


def escalera_u(es, H, hay_piso_abajo=False, hay_piso_arriba=False):
    """Escalera de ida y vuelta (fotos 28/11): desde el piso baja el tramo A hacia la fachada,
    descanso junto a la ventana, y el tramo B vuelve al piso de abajo. Caja forrada de mayólica.
    'caja' = interior [x0, z0, x1, z1] (z0 = muro del descanso); el tramo A va del lado de x1, o del
    de x0 si es["tramo_a"] == "x0"."""
    piezas = defaultdict(list)
    x0, z0, x1, z1 = es["caja"]
    n, r, h, w, d = es["peldanos"], es["contrahuella"], es["huella"], es["ancho"], es["descanso"]
    zl = z0 + d                       # borde del descanso
    zs = zl + n * h                   # donde empieza a bajar el tramo A (borde del hueco del piso)
    yd = -n * r                       # nivel del descanso
    a0 = x0 if es.get("tramo_a") == "x0" else x1 - w                      # carril del tramo A
    b0 = x1 - w if a0 == x0 else x0                                       # carril del tramo B
    tramo(piezas, a0, a0 + w, zs, -1, 0.0, n, r, h)                       # tramo A
    piezas["granito_escalera"].append(caja(x0, yd - 0.20, z0, x1, yd, zl))   # descanso
    tramo(piezas, b0, b0 + w, zl, +1, yd, n, r, h)                        # tramo B
    # Baranda en el borde del hueco: siempre sobre el ojo; también sobre el tramo B si no hay piso
    # arriba (si lo hay, por ahí llega el tramo B de la escalera que baja desde arriba).
    ojo0, ojo1 = x0 + w, x1 - w
    if not hay_piso_arriba:
        ojo0, ojo1 = (x0 + w, x1) if a0 == x0 else (x0, x1 - w)
    baranda_madera(piezas, [ojo0, 0.0, zs], [ojo1, 0.0, zs])
    if hay_piso_abajo:                # el piso de abajo ya tiene su losa y los muros de la caja
        return piezas
    piezas["granito"].append(caja(x0, -H - 0.1, z0, x1, -H, zs))          # piso de abajo (bajo el hueco)
    # Muros de la caja por debajo del piso, de mayólica; el de la fachada con ventana en el descanso
    piezas["mayolica"] += [caja(x0 - 0.18, -H, z0, x0, 0, zs), caja(x1, -H, z0, x1 + 0.18, 0, zs),
                           caja(x0, -H, z0 - 0.18, x1, yd + 0.80, z0),
                           caja(x0, yd + 0.80, z0 - 0.18, x0 + 0.30, 0, z0),
                           caja(x1 - 0.30, yd + 0.80, z0 - 0.18, x1, 0, z0)]
    a, b = [x0, z0 - 0.09], [x1, z0 - 0.09]
    marco_ventana(piezas, a, b, 0.30, x1 - x0 - 0.30, yd + 0.80, 0.0, 1.0)
    return piezas


def techo_metalico(t):
    """Techo de calamina sobre la terraza del ingreso (IMG_1907-1925): plancha inclinada (del muro
    hacia afuera), ondas cada 20 cm, correas y marco de fierro negro y 2 parantes en las esquinas
    de afuera que bajan al parapeto. 'rect' = [x0, z0, x1, z1] con el muro en x1."""
    piezas = defaultdict(list)
    x0, z0, x1, z1 = t["rect"]
    y_afuera, y_muro = t["alto"]
    v = [[x1, y_muro, z0], [x1, y_muro, z1], [x0, y_afuera, z1], [x0, y_afuera, z0]]
    piezas["calamina"].append(trimesh.Trimesh(v, [[0, 1, 2], [0, 2, 3]], process=False))
    for z in np.arange(z0 + 0.1, z1, 0.20):                               # ondas de la calamina
        piezas["calamina"].append(tubo([x1, y_muro + 0.01, z], [x0, y_afuera + 0.01, z], 0.015, 3))
    for z in np.linspace(z0, z1, round(z1 - z0) + 1):                     # vigas en la pendiente
        piezas["negro"].append(tubo([x1, y_muro - 0.04, z], [x0, y_afuera - 0.04, z], 0.03, 4))
    for f in (0.0, 0.5, 1.0):                                             # correas a lo largo
        x, y = x1 + (x0 - x1) * f, y_muro + (y_afuera - y_muro) * f
        piezas["negro"].append(tubo([x, y - 0.08, z0], [x, y - 0.08, z1], 0.03, 4))
    for z in (z0, z1):                                                    # parantes de las esquinas
        piezas["negro"].append(tubo([x0 + 0.1, 1.0, z], [x0, y_afuera - 0.05, z], 0.035, 6))
    return piezas


SOBRE_PISO = 0.005   # la cara de arriba de la losa sube 5 mm sobre y = 0 (ver piso_con_hueco)


def piso_con_hueco(rect, huecos):
    """Losa de un ambiente; si un hueco (de escalera) cae dentro, se arma con 4 tiras a su alrededor.
    Su cara de arriba queda 5 mm SOBRE y = 0: los muros, columnas y plafones del piso de abajo
    terminan justo en y = 0 de este piso, y si las dos caras estuvieran en el mismo plano el
    z-buffer no sabría cuál dibujar (z-fighting: el piso "parpadea" al mover la cámara)."""
    x0, z0, x1, z1 = rect
    y1 = SOBRE_PISO
    for hx0, hz0, hx1, hz1 in huecos:
        if x0 <= hx0 and hx1 <= x1 and z0 <= hz0 and hz1 <= z1:
            return [caja(x0, -0.1, z0, hx0, y1, z1), caja(hx1, -0.1, z0, x1, y1, z1),
                    caja(hx0, -0.1, z0, hx1, y1, hz0), caja(hx0, -0.1, hz1, hx1, y1, z1)]
    return [caja(x0, -0.1, z0, x1, y1, z1)]


def piezas_escalera(es):
    piezas = defaultdict(list)
    x0, z0 = es["inicio"]
    dx, dz = es["direccion"]
    n, r, h, w = es["peldanos"], es["contrahuella"], es["huella"], es["ancho"]
    fondo = -n * r - 0.2   # losa bajo los peldaños
    for k in range(n):
        s0, s1 = k * h, (k + 1) * h
        top = -(k + 1) * r
        if dx != 0:
            xa, xb = sorted([x0 + dx * s0, x0 + dx * s1])
            piezas["granito"].append(caja(xa, fondo, z0 - w / 2, xb, top, z0 + w / 2))
        else:
            za, zb = sorted([z0 + dz * s0, z0 + dz * s1])
            piezas["granito"].append(caja(x0 - w / 2, fondo, za, x0 + w / 2, top, zb))
    return piezas


# ---- Modelos en coordenadas LOCALES (del objeto): origen en el piso, bajo el centro del tablero,
# ---- y quien usa el mueble mira hacia -Z local (igual que la cámara por defecto del curso).
def modelo_carpeta():
    """Carpeta unipersonal (26 fotos de la carpeta CARPETA). Tablero 55 x 40 x 1 cm y asiento de
    39.5 cm de ancho (wincha); lo demás se estimó en las fotos tomando el tablero como escala.
    Estructura: el poste del tablero baja al piso, corre por el piso como un tubo en U y sube a
    sostener el asiento. El tablero tiene 2 patas abiertas hacia adelante y la silla 2 hacia atrás.
    La canasta de alambre cuelga del poste, bajo el tablero, del lado de adelante."""
    p = defaultdict(list)
    Y_TAB, Y_ASI = 0.75, 0.45                       # alturas del tablero y del asiento
    Z_POSTE, Z_ASI = 0.05, 0.47                     # poste del tablero y centro del asiento
    # Tablero: canto negro de 1 cm y cara de melamina crema; ranura del lápiz al borde de adelante
    tab = rect_redondeado(0.55, 0.40, 0.04)
    p["negro"].append(prisma(tab, Y_TAB - 0.01, Y_TAB))
    p["crema"].append(prisma(rect_redondeado(0.54, 0.39, 0.035), Y_TAB, Y_TAB + 0.002))
    p["negro"].append(caja(-0.15, Y_TAB + 0.002, -0.16, 0.15, Y_TAB + 0.003, -0.15))
    # Bajo el tablero: cruceta de platinas que lo une al poste
    p["metal"] += [tubo([-0.20, Y_TAB - 0.02, -0.14], [0.20, Y_TAB - 0.02, 0.14], 0.008),
                   tubo([-0.20, Y_TAB - 0.02, 0.14], [0.20, Y_TAB - 0.02, -0.14], 0.008)]
    # Poste + tubo en U por el piso + subida al asiento
    p["metal"] += [tubo([0, 0.04, Z_POSTE], [0, Y_TAB - 0.01, Z_POSTE], 0.016),
                   tubo([0, 0.025, Z_POSTE + 0.03], [0, 0.025, Z_ASI - 0.06], 0.014),
                   tubo([0, 0.04, Z_POSTE], [0, 0.025, Z_POSTE + 0.03], 0.014),
                   tubo([0, 0.025, Z_ASI - 0.06], [0, 0.10, Z_ASI - 0.02], 0.014),
                   tubo([0, 0.10, Z_ASI - 0.02], [0, Y_ASI - 0.01, Z_ASI], 0.014)]
    # Patas abiertas: 2 del tablero hacia adelante y 2 de la silla hacia atrás (con regatones)
    for sx in (-1, 1):
        for a, b in (([0, 0.42, Z_POSTE], [sx * 0.22, 0.0, -0.22]),
                     ([0, Y_ASI - 0.04, Z_ASI + 0.03], [sx * 0.21, 0.0, Z_ASI + 0.30])):
            p["metal"].append(tubo(a, b, 0.011))
            p["negro"].append(caja(b[0] - 0.02, 0.0, b[2] - 0.02, b[0] + 0.02, 0.01, b[2] + 0.02))
    # Canasta de alambre colgada del poste, abierta arriba: marco de arriba y de abajo y alambres
    # verticales cada ~4 cm en el frente y en los costados
    x0, x1, z0, z1, y0, y1 = -0.13, 0.13, -0.14, Z_POSTE - 0.02, 0.36, 0.56
    for y in (y0, y1):
        p["metal"] += [tubo([x0, y, z0], [x1, y, z0], 0.003), tubo([x0, y, z1], [x1, y, z1], 0.003),
                       tubo([x0, y, z0], [x0, y, z1], 0.003), tubo([x1, y, z0], [x1, y, z1], 0.003)]
    for x in np.linspace(x0, x1, 7):
        p["metal"].append(tubo([x, y0, z0], [x, y1, z0], 0.003))
    for z in np.linspace(z0, z1, 4):
        p["metal"] += [tubo([x0, y0, z], [x0, y1, z], 0.003), tubo([x1, y0, z], [x1, y1, z], 0.003)]
    p["metal"] += [tubo([x, y0, z0], [x, y0, z1], 0.003) for x in np.linspace(x0, x1, 5)[1:-1]]  # fondo
    # Asiento: melamina crema con canto negro
    asi = rect_redondeado(0.395, 0.38, 0.05, cz=Z_ASI)
    p["negro"].append(prisma(asi, Y_ASI - 0.012, Y_ASI))
    p["crema"].append(prisma(rect_redondeado(0.385, 0.37, 0.045, cz=Z_ASI), Y_ASI, Y_ASI + 0.002))
    # Respaldar: tablilla curva (aprox. plana) sobre un tubo en U invertida que sale del asiento
    Z_RES = Z_ASI + 0.21
    p["crema"].append(caja(-0.1975, 0.66, Z_RES - 0.006, 0.1975, 0.86, Z_RES + 0.006))
    for sx in (-1, 1):
        p["metal"].append(tubo([sx * 0.16, Y_ASI - 0.01, Z_ASI + 0.15], [sx * 0.16, 0.86, Z_RES + 0.02]))
    p["metal"].append(tubo([-0.16, 0.86, Z_RES + 0.02], [0.16, 0.86, Z_RES + 0.02]))
    return p


def modelo_escritorio_profesor():
    """Escritorio del profesor (videos de Info 2, IMG_2256 a los 56-60 s): madera rojiza de 1.00 x
    0.60 m, cajonera de 2 cajones (tiradores negros) a la derecha y faldón al frente; monitor plano,
    teclado y mouse encima; el CPU en el piso; silla negra. Quien lo usa mira a -Z local; la silla
    queda en +Z (la huella de la navegación, 1.00 x 1.18 m, no cambia)."""
    p = defaultdict(list)
    W, D, yt = 1.00, 0.60, 0.75
    p["madera"] += [caja(-W / 2, yt - 0.03, -D / 2, W / 2, yt, D / 2),                    # tablero
                    caja(-W / 2, 0.0, -D / 2, -W / 2 + 0.025, yt - 0.03, D / 2 - 0.03),   # costado izq.
                    caja(-W / 2 + 0.025, 0.20, -D / 2, 0.10, yt - 0.03, -D / 2 + 0.02),   # faldón
                    caja(0.10, 0.0, -D / 2, W / 2, yt - 0.03, D / 2 - 0.03)]               # cajonera
    p["negro"] += [caja(0.14, y, D / 2 - 0.03, 0.46, y + 0.006, D / 2 - 0.028) for y in (0.06, 0.36)]   # juntas
    p["negro"] += [caja(0.24, y, D / 2 - 0.028, 0.36, y + 0.018, D / 2 - 0.01) for y in (0.26, 0.56)]  # tiradores
    detalles._monitor(p, -0.15, yt + 0.11, -0.12, 0.50, 0.30, mira=1.0)
    p["negro"] += [caja(-0.38, yt, 0.04, 0.06, yt + 0.02, 0.18),                          # teclado
                   caja(0.14, yt, 0.08, 0.20, yt + 0.025, 0.16),                           # mouse
                   caja(-0.46, 0.0, -0.22, -0.28, 0.40, 0.20)]                             # CPU en el piso
    detalles._silla_negra(p, -0.15, 0.62)
    return p


# "carpeta_suelta": la misma carpeta, pero fuera de un aula (Lab A); la navegación la trata como un
# mueble más (con su huella) y no como fila de aula.
MODELOS = {"carpeta": modelo_carpeta, "carpeta_suelta": modelo_carpeta,
           "escritorio_profesor": modelo_escritorio_profesor, **detalles.MODELOS}


def matriz_mueble(x, y, z, rumbo_grados):
    """M = T(x, y, z) · R_y(rumbo): de coordenadas LOCALES del mueble a coordenadas del PISO.
    Con R_y, el frente local (0, 0, -1) pasa a (-sen θ, 0, -cos θ): rumbo 90 => mira a -X."""
    t = np.radians(rumbo_grados)
    c, s = np.cos(t), np.sin(t)
    M = np.array([[c, 0, s, x], [0, 1, 0, y], [-s, 0, c, z], [0, 0, 0, 1]], float)
    return M


def armar_piso(escena, raiz, piso, elevacion, datos, pre, hechas):
    """Arma UN piso como nodo hijo del edificio. 'pre' es el prefijo de los nombres de nodo
    ("" en el 3er piso, "Piso2_" en los otros) porque en el grafo cada nombre es único."""
    # M del piso = traslación vertical: todo lo que cuelga de él hereda la elevación
    # (M_mundo = M_piso · M_local, igual que el grafo de escena del programa).
    T_piso = np.eye(4)
    T_piso[1, 3] = elevacion
    escena.graph.update(frame_from=raiz, frame_to=piso, matrix=T_piso)
    for g in ("Ambientes", "Muros", "Barandas", "Escaleras", "Techos", "Columnas", "Vigas", "Obstaculos", "Tarimas",
              "Mobiliario", "Detalles"):
        escena.graph.update(frame_from=piso, frame_to=pre + g)

    usados = set()

    def agregar(grupo, nombre, piezas, matriz=None):
        nombre = pre + nombre
        # En el grafo de escena cada nodo tiene un nombre ÚNICO: si dos piezas se llamaran igual, la
        # segunda pisaría a la primera y esa geometría desaparecería sin aviso (así salió un hueco
        # en la Escalera 02). Por eso se detiene aquí.
        if nombre in usados:
            raise ValueError(f"Nombre repetido en el piso '{piso}': {nombre}")
        usados.add(nombre)
        escena.graph.update(frame_from=pre + grupo, frame_to=nombre, matrix=matriz)
        for mat, lista in piezas.items():
            malla = malla_de(lista, mat)
            if malla is not None:
                n = f"{nombre}_{mat}".replace(":", "_")
                escena.add_geometry(malla, geom_name=n, node_name=n, parent_node_name=nombre)

    zoc, H = datos["alto_zocalo"], datos["alto_piso"]
    huecos = [es["hueco"] for es in datos["escaleras"] if "hueco" in es]
    for amb in datos["ambientes"]:
        agregar("Ambientes", amb["nombre"], {amb.get("piso", "granito"): piso_con_hueco(amb["rect"], huecos)})
    for m in datos["muros"]:
        hojas = []
        agregar("Muros", m["nombre"], piezas_muro(m, zoc, hojas))
        for nombre, geometria, pivote in hojas:
            matriz = np.eye(4)  # hoja local -> muro
            matriz[:3, 3] = pivote
            agregar(m["nombre"], nombre, geometria, matriz)
    for br in datos["barandas"]:
        agregar("Barandas", br["nombre"], piezas_baranda(br))
    for es in datos["escaleras"]:
        agregar("Escaleras", es["nombre"],
                escalera_u(es, H, datos["hay_piso_abajo"], es.get("hay_piso_arriba", datos.get("hay_piso_arriba", False))) if es.get("forma") == "U" else piezas_escalera(es))
    for t in datos.get("techos", []):
        agregar("Techos", t["nombre"], techo_metalico(t))
    for c in datos["columnas"]:                      # pilastras: con zócalo y contrazócalo como el muro
        (cx, cz), l = c["centro"], c["lado"] / 2
        agregar("Columnas", c["nombre"], {
            "granito": [caja(cx - l - 0.012, 0, cz - l - 0.012, cx + l + 0.012, ZOCALO_GRANITO, cz + l + 0.012)],
            "zocalo": [caja(cx - l, 0, cz - l, cx + l, zoc, cz + l)],
            "pared": [caja(cx - l, zoc, cz - l, cx + l, c["alto"], cz + l)]})
    for v in datos.get("vigas", []):
        agregar("Vigas", v["nombre"], {v.get("material", "pared"): [caja(*v["caja"])]})
    for o in datos.get("obstaculos", []):
        (cx, cz), (sx, sy, sz) = o["centro"], o["tam"]
        agregar("Obstaculos", o["nombre"],
                {o["material"]: [caja(cx - sx / 2, 0, cz - sz / 2, cx + sx / 2, sy, cz + sz / 2)]})
    for t in datos.get("tarimas", []):
        agregar("Tarimas", t["nombre"], {"granito": [prisma(t["poligono"], 0.0, t["alto"])]})

    # Mobiliario y detalles: cada tipo se modela UNA vez (malla en coordenadas locales) y cada objeto
    # es un nodo con su propia M = T·R que reutiliza esa malla (instancias, como en el grafo de escena).
    # 'hechas' se comparte entre pisos: un mismo tipo reutiliza su malla en todo el edificio.
    def colocar(grupo, lista):
        for m in lista:
            x, z = m["pos"]
            obj = pre + m["nombre"]
            escena.graph.update(frame_from=pre + grupo, frame_to=obj,
                                matrix=matriz_mueble(x, m.get("y", 0.0), z, m.get("rumbo", 0)))
            for mat, piezas in MODELOS[m["tipo"]]().items():
                gname = f"{m['tipo']}_{mat}".replace(":", "_")
                nodo = f"{obj}_{mat}".replace(":", "_")
                if gname not in hechas:             # primera vez: se guarda la malla
                    malla = malla_de(piezas, mat)
                    if malla is None:
                        continue
                    escena.add_geometry(malla, geom_name=gname, node_name=nodo, parent_node_name=obj)
                    hechas.add(gname)
                else:                               # luego: solo un nodo que apunta a la misma malla
                    escena.graph.update(frame_from=obj, frame_to=nodo, geometry=gname)
    colocar("Mobiliario", datos.get("mobiliario", []))
    colocar("Detalles", datos.get("detalles", []))


def datos_otro_piso(datos, p):
    """Piso 1 o 2: su propia distribución (planos de los pisos 1 y 2, ver pisos12.py) más lo que
    comparte con el 3ro. p["conservar"] = nombres de muros y ambientes del 3ro que se repiten (la
    caja de la Escalera 01); el resto es propio del piso."""
    dentro = set(p.get("conservar", []))
    base = lambda clave: [o for o in datos.get(clave, []) if o["nombre"] in dentro]
    return {
        # Fotos del pasillo: pared crema hasta el contrazócalo de granito.
        "alto_zocalo": 0.0, "alto_piso": datos["alto_piso"],
        "hay_piso_abajo": p["hay_piso_abajo"], "hay_piso_arriba": p.get("hay_piso_arriba", True),
        "ambientes": base("ambientes") + p.get("ambientes", []),
        "muros": base("muros") + p.get("muros", []),
        "barandas": p.get("barandas", []),
        "escaleras": [e for e in datos["escaleras"] if p["escalera"] and e.get("forma") == "U"]
                     + p.get("escaleras", []),
        "columnas": p.get("columnas", []), "vigas": p.get("vigas", []),
        "mobiliario": p.get("mobiliario", []), "detalles": p.get("detalles", []),
    }


def construir(datos):
    escena = trimesh.Scene()
    raiz = "Edificio_Informatica_UNT"
    escena.graph.update(frame_from=escena.graph.base_frame, frame_to=raiz)
    hechas = set()
    datos["hay_piso_abajo"] = bool(datos.get("pisos_inferiores"))
    datos["hay_piso_arriba"] = False                  # el 3ro es el último piso
    armar_piso(escena, raiz, datos["piso"]["nombre"], datos["piso"]["elevacion"], datos, "", hechas)
    # Terreno alrededor del edificio, en el sistema del EDIFICIO (y = 0 = suelo del 1er piso):
    # una losa grande un poco por debajo para que el edificio no "flote" en el cielo.
    for t in datos.get("terreno", []):
        escena.graph.update(frame_from=raiz, frame_to=t["nombre"])
        x0, z0, x1, z1 = t["rect"]
        y1 = t.get("y", -0.12)                         # la vereda queda 1 cm sobre el pasto
        piezas = paños_vereda(t["rect"], y1, t["paño"]) if "paño" in t else [caja(x0, -0.25, z0, x1, y1, z1)]
        malla = malla_de(piezas, t["material"])
        escena.add_geometry(malla, geom_name=t["nombre"], node_name=t["nombre"] + "_" + t["material"],
                            parent_node_name=t["nombre"])
    for p in datos.get("pisos_inferiores", []):
        armar_piso(escena, raiz, p["nombre"], p["elevacion"], datos_otro_piso(datos, p),
                   p["nombre"] + "_", hechas)
    if "tramo_pabellon_ii" in datos:
        agregar_tramo(escena, raiz, datos["tramo_pabellon_ii"], malla_de)
    return escena


if __name__ == "__main__":
    entrada = sys.argv[1] if len(sys.argv) > 1 else "edificio_borrador.json"
    salida = sys.argv[2] if len(sys.argv) > 2 else "edificio_borrador.glb"
    datos = json.load(open(entrada, encoding="utf-8"))
    escena = construir(datos)
    escena.export(salida)
    tri = sum(len(g.faces) for g in escena.geometry.values())
    print(f"{salida}: {len(escena.geometry)} mallas, {tri} triángulos, "
          f"límites {np.round(escena.bounds, 2).tolist()}")
