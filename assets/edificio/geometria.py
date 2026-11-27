"""
Piezas básicas para armar el edificio (todas en metros, Y hacia arriba, mano derecha).
Las usan generar_edificio.py (muros, puertas, ventanas) y detalles.py (objetos de las fotos).
"""
import numpy as np
import trimesh


def caja(xmin, ymin, zmin, xmax, ymax, zmax):
    """Prisma alineado a los ejes entre dos esquinas."""
    ext = [xmax - xmin, ymax - ymin, zmax - zmin]
    if min(ext) <= 1e-6:
        return None
    T = np.eye(4)
    T[:3, 3] = [(xmin + xmax) / 2, (ymin + ymax) / 2, (zmin + zmax) / 2]
    return trimesh.creation.box(extents=ext, transform=T)


def caja_en_muro(a, b, s0, s1, y0, y1, espesor, desfase=0.0):
    """Trozo de muro entre las distancias s0..s1 (medidas desde 'a') y alturas y0..y1.
    'desfase' corre la pieza hacia un lado del eje del muro (+ = hacia +Z o +X)."""
    a, b = np.array(a, float), np.array(b, float)
    d = b - a
    u = d / np.linalg.norm(d)
    p0, p1 = a + u * s0, a + u * s1
    e = espesor / 2
    if abs(u[0]) > abs(u[1]):   # muro a lo largo de X
        z = p0[1] + desfase
        return caja(min(p0[0], p1[0]), y0, z - e, max(p0[0], p1[0]), y1, z + e)
    x = p0[0] + desfase
    return caja(x - e, y0, min(p0[1], p1[1]), x + e, y1, max(p0[1], p1[1]))


def tubo(p0, p1, r=0.011, lados=8):
    """Tubo redondo (cilindro de 'lados' caras) entre dos puntos."""
    return trimesh.creation.cylinder(radius=r, segment=[p0, p1], sections=lados)


def cilindro(cx, y0, cz, r, alto, lados=16):
    """Cilindro vertical de base en (cx, y0, cz)."""
    return tubo([cx, y0, cz], [cx, y0 + alto, cz], r, lados)


def prisma(poligono, y0, y1):
    """Prisma recto de base poligonal CONVEXA (puntos [x, z] en orden) entre las alturas y0 e y1."""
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


def rect_redondeado(ancho, fondo, radio, cz=0.0, pasos=3):
    """Polígono [x, z] de un rectángulo con esquinas redondeadas, centrado en (0, cz)."""
    pts = []
    for sx, sz, a0 in ((1, -1, -90), (1, 1, 0), (-1, 1, 90), (-1, -1, 180)):
        cx_, cz_ = sx * (ancho / 2 - radio), cz + sz * (fondo / 2 - radio)
        for k in range(pasos + 1):
            t = np.radians(a0 + 90 * k / pasos)
            pts.append([cx_ + radio * np.cos(t), cz_ + radio * np.sin(t)])
    return pts


def girada(malla, grados_y=0.0, grados_x=0.0, mover=(0, 0, 0)):
    """Copia de la malla con M = T(mover) · R_y · R_x (primero inclina en X, luego gira en Y)."""
    if malla is None:
        return None
    M = trimesh.transformations.rotation_matrix(np.radians(grados_y), [0, 1, 0]) @ \
        trimesh.transformations.rotation_matrix(np.radians(grados_x), [1, 0, 0])
    M[:3, 3] = mover
    m = malla.copy()
    m.apply_transform(M)
    return m


def cuadro(centro, normal, ancho, alto, u0=0.0, u1=1.0):
    """Rectángulo vertical (2 triángulos) para pegar una foto (cartel, vitrina, puerta).
    'normal' = hacia donde mira la cara. Para quien lo mira de frente, la derecha es
    r = arriba × normal, así la foto no sale al revés. (u, v) = (u0, 0) abajo-izq ... (u1, 1)."""
    c = np.array(centro, float)
    n = np.array(normal, float) / np.linalg.norm(normal)
    up = np.array([0.0, 1.0, 0.0])
    r = np.cross(up, n)
    w, h = r * ancho / 2, up * alto / 2
    v = [c - w - h, c + w - h, c + w + h, c - w + h]
    m = trimesh.Trimesh(vertices=v, faces=[[0, 1, 2], [0, 2, 3]], process=False)
    m.metadata["uv"] = np.array([[u0, 0], [u1, 0], [u1, 1], [u0, 1]], float)
    return m
