"""
Genera un modelo glTF (.glb) del edificio a partir de un JSON de medidas.

Uso:  python generar_edificio.py edificio_borrador.json edificio_borrador.glb
Requiere: pip install trimesh numpy

Convenciones (las del curso): mano derecha, Y hacia arriba, metros.
X = a lo largo del pasillo, Z = transversal. Cada elemento es un nodo del
grafo de escena: Edificio -> Piso3 (trasladado en Y) -> {Muros, Ambientes, ...} -> elemento.
Todo se arma con cajas (prismas) para que sea fácil de explicar y de corregir:
si cambias una medida en el JSON, vuelves a ejecutar y el modelo se regenera.
"""
import json
import sys
from collections import defaultdict

import numpy as np
import trimesh
from trimesh.visual.material import PBRMaterial

MATERIALES = {  # baseColor RGBA (aprox. a las fotos), rugosidad
    "pared":   ([0.93, 0.92, 0.88, 1.0], 0.9),
    "zocalo":  ([0.78, 0.74, 0.60, 1.0], 0.8),
    "ladrillo": ([0.68, 0.22, 0.15, 1.0], 0.95),
    "granito": ([0.80, 0.80, 0.78, 1.0], 0.6),
    "madera":  ([0.55, 0.25, 0.14, 1.0], 0.7),
    "negro":   ([0.08, 0.08, 0.08, 1.0], 0.5),
    "vidrio":  ([0.60, 0.75, 0.85, 0.35], 0.1),
    "verde":   ([0.15, 0.50, 0.45, 1.0], 0.8),
    "barro":   ([0.55, 0.35, 0.20, 1.0], 0.9),
    "parapeto": ([0.82, 0.79, 0.68, 1.0], 0.9),
    "reja":    ([0.10, 0.10, 0.10, 0.55], 0.5),
    "rojo":    ([0.75, 0.08, 0.06, 1.0], 0.4),
    "crema":   ([0.90, 0.85, 0.74, 1.0], 0.6),   # tablero y asiento de las carpetas (melamina)
    "metal":   ([0.17, 0.09, 0.08, 1.0], 0.5),   # tubos de las carpetas (marrón oscuro)
}


def material(nombre):
    color, rug = MATERIALES[nombre]
    return PBRMaterial(name=nombre, baseColorFactor=color, roughnessFactor=rug,
                       metallicFactor=0.0, alphaMode="BLEND" if color[3] < 1 else "OPAQUE",
                       doubleSided=True)


def caja(xmin, ymin, zmin, xmax, ymax, zmax):
    """Prisma alineado a los ejes entre dos esquinas (en mundo)."""
    ext = [xmax - xmin, ymax - ymin, zmax - zmin]
    if min(ext) <= 1e-6:
        return None
    T = np.eye(4)
    T[:3, 3] = [(xmin + xmax) / 2, (ymin + ymax) / 2, (zmin + zmax) / 2]
    return trimesh.creation.box(extents=ext, transform=T)


def caja_en_muro(a, b, s0, s1, y0, y1, espesor):
    """Trozo de muro entre las distancias s0..s1 (medidas desde 'a') y alturas y0..y1."""
    a, b = np.array(a, float), np.array(b, float)
    d = b - a
    largo = np.linalg.norm(d)
    u = d / largo
    p0, p1 = a + u * s0, a + u * s1
    e = espesor / 2
    if abs(u[0]) > abs(u[1]):   # muro a lo largo de X
        return caja(min(p0[0], p1[0]), y0, p0[1] - e, max(p0[0], p1[0]), y1, p0[1] + e)
    return caja(p0[0] - e, y0, min(p0[1], p1[1]), p0[0] + e, y1, max(p0[1], p1[1]))


def tramo_con_zocalo(piezas, mat, a, b, s0, s1, y0, y1, esp, zoc):
    """Un trozo de muro; si es 'pared' se parte en zócalo (abajo) y pared (arriba)."""
    if mat == "pared" and y0 < zoc < y1:
        piezas["zocalo"].append(caja_en_muro(a, b, s0, s1, y0, zoc, esp))
        piezas["pared"].append(caja_en_muro(a, b, s0, s1, zoc, y1, esp))
    else:
        piezas["zocalo" if (mat == "pared" and y1 <= zoc) else mat].append(
            caja_en_muro(a, b, s0, s1, y0, y1, esp))


def piezas_muro(m, zoc):
    piezas = defaultdict(list)
    a, b = m["desde"], m["hasta"]
    largo = float(np.linalg.norm(np.subtract(b, a)))
    H, esp, mat = m["alto"], m["espesor"], m["material"]
    cursor = 0.0
    for ab in sorted(m["aberturas"], key=lambda o: o["pos"]):
        s0, s1 = ab["pos"], ab["pos"] + ab["ancho"]
        if s0 > cursor:                                    # muro lleno antes del vano
            tramo_con_zocalo(piezas, mat, a, b, cursor, s0, 0.0, H, esp, zoc)
        if ab["y0"] > 0:                                   # antepecho (debajo del vano)
            tramo_con_zocalo(piezas, mat, a, b, s0, s1, 0.0, ab["y0"], esp, zoc)
        if ab["y1"] < H:                                   # dintel (encima del vano)
            tramo_con_zocalo(piezas, mat, a, b, s0, s1, ab["y1"], H, esp, zoc)
        if ab["tipo"] == "reja":                          # reja metálica (semitransparente)
            piezas["reja"].append(caja_en_muro(a, b, s0, s1, ab["y0"], ab["y1"], 0.03))
        if ab["tipo"] in ("ventana", "ventana_alta"):      # vidrio delgado
            piezas["vidrio"].append(caja_en_muro(a, b, s0, s1, ab["y0"], ab["y1"], 0.02))
        if ab["tipo"] == "puerta":                         # hoja abierta 90° hacia la habitación
            p = np.array(a, float) + (np.subtract(b, a) / largo) * s0
            hacia = 1.0 if (p[1] if abs(b[0] - a[0]) > abs(b[1] - a[1]) else p[0]) >= 0 else -1.0
            if abs(b[0] - a[0]) > abs(b[1] - a[1]):
                piezas["madera"].append(caja(p[0], 0, p[1], p[0] + 0.04, ab["y1"],
                                             p[1] + hacia * ab["ancho"]))
            else:
                piezas["madera"].append(caja(p[0], 0, p[1], p[0] + hacia * ab["ancho"],
                                             ab["y1"], p[1] + 0.04))
        cursor = max(cursor, s1)
    if cursor < largo:
        tramo_con_zocalo(piezas, mat, a, b, cursor, largo, 0.0, H, esp, zoc)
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


def prisma(poligono, y0, y1):
    """Prisma recto de base poligonal CONVEXA (puntos [x, z] en orden) entre las alturas y0 e y1."""
    # Con el área (fórmula del cordón) en el plano XZ negativa, la tapa de arriba queda con la
    # normal hacia +Y; si es positiva se invierte el orden de los puntos.
    area = sum(x1 * z2 - x2 * z1 for (x1, z1), (x2, z2) in zip(poligono, poligono[1:] + poligono[:1]))
    if area > 0:
        poligono = poligono[::-1]
    n = len(poligono)
    v = [[x, y0, z] for x, z in poligono] + [[x, y1, z] for x, z in poligono]
    caras = []
    for i in range(1, n - 1):                       # tapas: abanico desde el vértice 0
        caras += [[0, i + 1, i], [n, n + i, n + i + 1]]
    for i in range(n):                              # costados: dos triángulos por lado
        j = (i + 1) % n
        caras += [[i, j, n + j], [i, n + j, n + i]]
    return trimesh.Trimesh(vertices=v, faces=caras)


def tubo(p0, p1, r=0.011):
    """Tubo redondo (cilindro de 8 lados) entre dos puntos LOCALES p0 y p1."""
    return trimesh.creation.cylinder(radius=r, segment=[p0, p1], sections=8)


def rect_redondeado(ancho, fondo, radio, cz=0.0, pasos=3):
    """Polígono [x, z] de un rectángulo con esquinas redondeadas, centrado en (0, cz)."""
    pts = []
    for sx, sz, a0 in ((1, -1, -90), (1, 1, 0), (-1, 1, 90), (-1, -1, 180)):
        cx_, cz_ = sx * (ancho / 2 - radio), cz + sz * (fondo / 2 - radio)
        for k in range(pasos + 1):
            t = np.radians(a0 + 90 * k / pasos)
            pts.append([cx_ + radio * np.cos(t), cz_ + radio * np.sin(t)])
    return pts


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
    """Escritorio de melamina color madera, cerrado a los costados y al frente (fotos del aula),
    con monitor, teclado, mouse y CPU encima; silla negra acolchada de 4 patas."""
    p = defaultdict(list)
    p["madera"] += [caja(-0.50, 0.72, -0.30, 0.50, 0.75, 0.30),         # tablero de 1.00 x 0.60
                    caja(-0.50, 0.0, -0.30, -0.48, 0.72, 0.30),         # costados
                    caja(0.48, 0.0, -0.30, 0.50, 0.72, 0.30),
                    caja(-0.48, 0.05, -0.30, 0.48, 0.72, -0.28)]        # frente (hacia los alumnos)
    p["negro"] += [caja(-0.25, 0.83, -0.16, 0.25, 1.13, -0.14),         # pantalla del monitor
                   caja(-0.03, 0.75, -0.17, 0.03, 0.83, -0.13),         # pie del monitor
                   caja(-0.10, 0.75, -0.21, 0.10, 0.76, -0.09),         # base del monitor
                   caja(-0.22, 0.75, 0.02, 0.22, 0.77, 0.17),           # teclado
                   caja(0.28, 0.75, -0.22, 0.46, 1.12, 0.20),           # CPU
                   caja(-0.235, 0.43, 0.38, 0.235, 0.49, 0.84),         # silla: asiento
                   caja(-0.235, 0.52, 0.84, 0.235, 0.92, 0.88)]         # silla: respaldar
    p["rojo"].append(caja(0.20, 0.75, 0.06, 0.25, 0.78, 0.15))          # mouse
    p["metal"] += [tubo([sx, 0.0, sz], [sx, 0.43, sz], 0.01)
                   for sx in (-0.21, 0.21) for sz in (0.40, 0.82)]       # silla: patas
    p["metal"] += [tubo([sx, 0.43, 0.84], [sx, 0.92, 0.86], 0.01) for sx in (-0.18, 0.18)]
    return p


MODELOS = {"carpeta": modelo_carpeta, "escritorio_profesor": modelo_escritorio_profesor}


def matriz_mueble(x, y, z, rumbo_grados):
    """M = T(x, y, z) · R_y(rumbo): de coordenadas LOCALES del mueble a coordenadas del PISO.
    Con R_y, el frente local (0, 0, -1) pasa a (-sen θ, 0, -cos θ): rumbo 90 => mira a -X."""
    t = np.radians(rumbo_grados)
    c, s = np.cos(t), np.sin(t)
    M = np.array([[c, 0, s, x], [0, 1, 0, y], [-s, 0, c, z], [0, 0, 0, 1]], float)
    return M


def construir(datos):
    escena = trimesh.Scene()
    raiz = "Edificio_Informatica_UNT"
    piso = datos["piso"]["nombre"]
    escena.graph.update(frame_from=escena.graph.base_frame, frame_to=raiz)
    # M del piso = traslación vertical: todo lo que cuelga de él hereda la elevación
    # (M_mundo = M_piso · M_local, igual que el grafo de escena del programa).
    T_piso = np.eye(4)
    T_piso[1, 3] = datos["piso"]["elevacion"]
    escena.graph.update(frame_from=raiz, frame_to=piso, matrix=T_piso)
    for g in ("Ambientes", "Muros", "Barandas", "Escaleras", "Columnas", "Obstaculos", "Tarimas", "Mobiliario"):
        escena.graph.update(frame_from=piso, frame_to=g)

    def agregar(grupo, nombre, piezas):
        escena.graph.update(frame_from=grupo, frame_to=nombre)
        for mat, lista in piezas.items():
            lista = [p for p in lista if p is not None]
            if not lista:
                continue
            malla = trimesh.util.concatenate(lista)
            malla.visual = trimesh.visual.TextureVisuals(material=material(mat))
            escena.add_geometry(malla, geom_name=f"{nombre}_{mat}",
                                node_name=f"{nombre}_{mat}", parent_node_name=nombre)

    zoc = datos["alto_zocalo"]
    for amb in datos["ambientes"]:
        x0, z0, x1, z1 = amb["rect"]
        agregar("Ambientes", amb["nombre"], {"granito": [caja(x0, -0.1, z0, x1, 0.0, z1)]})
    for m in datos["muros"]:
        agregar("Muros", m["nombre"], piezas_muro(m, zoc))
    for br in datos["barandas"]:
        agregar("Barandas", br["nombre"], piezas_baranda(br))
    for es in datos["escaleras"]:
        agregar("Escaleras", es["nombre"], piezas_escalera(es))
    for c in datos["columnas"]:
        (cx, cz), l = c["centro"], c["lado"] / 2
        agregar("Columnas", c["nombre"], {"pared": [caja(cx - l, 0, cz - l, cx + l, c["alto"], cz + l)]})
    for o in datos["obstaculos"]:
        (cx, cz), (sx, sy, sz) = o["centro"], o["tam"]
        agregar("Obstaculos", o["nombre"],
                {o["material"]: [caja(cx - sx / 2, 0, cz - sz / 2, cx + sx / 2, sy, cz + sz / 2)]})
    for t in datos.get("tarimas", []):
        agregar("Tarimas", t["nombre"], {"granito": [prisma(t["poligono"], 0.0, t["alto"])]})

    # Mobiliario: cada tipo se modela UNA vez (malla en coordenadas locales) y cada mueble es un
    # nodo con su propia M = T·R que reutiliza esa malla (instancias, como en el grafo de escena).
    hechas = set()
    for m in datos.get("mobiliario", []):
        x, z = m["pos"]
        escena.graph.update(frame_from="Mobiliario", frame_to=m["nombre"],
                            matrix=matriz_mueble(x, m["y"], z, m["rumbo"]))
        for mat, lista in MODELOS[m["tipo"]]().items():
            gname = f"{m['tipo']}_{mat}"
            if gname not in hechas:                 # primera vez: se guarda la malla
                malla = trimesh.util.concatenate([q for q in lista if q is not None])
                malla.visual = trimesh.visual.TextureVisuals(material=material(mat))
                escena.add_geometry(malla, geom_name=gname, node_name=f"{m['nombre']}_{mat}",
                                    parent_node_name=m["nombre"])
                hechas.add(gname)
            else:                                   # luego: solo un nodo que apunta a la misma malla
                escena.graph.update(frame_from=m["nombre"], frame_to=f"{m['nombre']}_{mat}", geometry=gname)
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
