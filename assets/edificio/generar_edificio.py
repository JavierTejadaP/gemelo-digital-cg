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
    for g in ("Ambientes", "Muros", "Barandas", "Escaleras", "Columnas", "Obstaculos"):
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
