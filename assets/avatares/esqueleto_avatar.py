"""
Paso 2 de 3: esqueleto PROPIO de 22 huesos y piel (pesos) para el avatar preparado.

    blender -b --factory-startup -P assets/avatares/esqueleto_avatar.py -- --avatar charlie [--recalcular]

Entrada: <avatar>_preparado.blend (de preparar_avatar.py). Salidas en la carpeta privada:
    articulaciones_<avatar>.json  posiciones de las articulaciones (sistema del CURSO: Y arriba,
                                  mirando a +Z). Si ya existe, se LEE (para respetar correcciones
                                  hechas a mano); --recalcular lo vuelve a calcular desde la malla.
    <avatar>_esqueleto.blend      malla + esqueleto + pesos
    <avatar>_vista_esqueleto.png  esqueleto sobre la malla (frente y perfil)

1) Articulaciones: proporciones de la altura h (tablas antropométricas, Drillis y Contini) y
   extremos de la malla: coronilla = vértice más alto, punta de cada mano = vértice más lateral,
   punta de cada pie = vértice más adelantado de ese lado; caderas, rodillas y tobillos en el
   centro de la sección de cada pierna; columna y cuello en el centro de la sección del torso.
2) Huesos: cada hueso va de una articulación (cabeza) a otra (cola) y tiene un padre.
3) Piel: pesos automáticos ("Armature Deform with Automatic Weights", difusión de calor desde
   cada hueso); luego se quitan huesos lejanos (filtraciones), la zona del pie pasa casi entera
   al hueso 'pie', máximo 4 huesos por vértice y pesos normalizados (suman 1).
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import comun_avatar as comun  # noqa: E402

LADOS = {"izq": 1.0, "der": -1.0}  # el avatar mira a -Y en Blender: su izquierda es +X
MAX_HUESOS = 4
MARGEN = 0.06       # m: ver limpiar_limitar_y_normalizar, regla b)
PESO_PUNTA = 0.25   # la punta del pie conserva 1/4 de su peso automático
EXTREMIDADES = {"brazo", "antebrazo", "mano", "dedos", "muslo", "pierna", "pie", "punta"}

# (hueso, articulación cabeza, articulación cola, padre, conectado al padre)
HUESOS = [
    ("cadera",   "pelvis",      "lumbar",      None,      False),  # raíz
    ("columna1", "lumbar",      "dorsal",      "cadera",  True),
    ("columna2", "dorsal",      "torax",       "columna1", True),
    ("pecho",    "torax",       "base_cuello", "columna2", True),
    ("cuello",   "base_cuello", "base_craneo", "pecho",   True),
    ("cabeza",   "base_craneo", "coronilla",   "cuello",  True),
    # Mandíbula: de la articulación (delante de la oreja) al mentón. Para la boca (visemas).
    ("mandibula", "atm",        "menton",      "cabeza",  False),
]
for s in LADOS:
    HUESOS += [
        (f"clavicula_{s}", f"esternon_{s}",  f"hombro_{s}",     "pecho",            False),
        (f"brazo_{s}",     f"hombro_{s}",    f"codo_{s}",       f"clavicula_{s}",   True),
        (f"antebrazo_{s}", f"codo_{s}",      f"muneca_{s}",     f"brazo_{s}",       True),
        (f"mano_{s}",      f"muneca_{s}",    f"nudillos_{s}",   f"antebrazo_{s}",   True),
        (f"dedos_{s}",     f"nudillos_{s}",  f"punta_mano_{s}", f"mano_{s}",        True),
        (f"muslo_{s}",     f"cadera_{s}",    f"rodilla_{s}",    "cadera",           False),
        (f"pierna_{s}",    f"rodilla_{s}",   f"tobillo_{s}",    f"muslo_{s}",       True),
        (f"pie_{s}",       f"tobillo_{s}",   f"metatarso_{s}",  f"pierna_{s}",      True),
        (f"punta_{s}",     f"metatarso_{s}", f"punta_pie_{s}",  f"pie_{s}",         True),
    ]


# ---------------------------------------------------------------------------------------------
# 1) Articulaciones
# ---------------------------------------------------------------------------------------------
def vertices_mundo(obj):
    co = np.empty(len(obj.data.vertices) * 3, dtype=np.float64)
    obj.data.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    m = np.array(obj.matrix_world)
    return co @ m[:3, :3].T + m[:3, 3]


def centro_seccion(V, z, banda, filtro=None):
    """Centro (x, y) de los vértices con altura en [z - banda, z + banda] que cumplen el filtro."""
    sel = np.abs(V[:, 2] - z) < banda
    if filtro is not None:
        sel &= filtro
    if sel.sum() < 10:
        raise RuntimeError(f"pocos vértices en la sección z = {z:.3f}")
    return V[sel, 0].mean(), V[sel, 1].mean()


def calcular_articulaciones(obj):
    V = vertices_mundo(obj)
    h = V[:, 2].max()                          # coronilla: vértice más alto
    b = 0.015 * h                              # media altura de cada sección
    torso = np.abs(V[:, 0]) < 0.09 * h         # sin brazos (en postura A están más afuera)
    J = {}

    # Eje del cuerpo: centro de la sección del torso a cada altura (proporciones de h).
    for nombre, f in [("pelvis", 0.53), ("lumbar", 0.58), ("dorsal", 0.65), ("torax", 0.72),
                      ("base_cuello", 0.82), ("base_craneo", 0.88)]:
        x, y = centro_seccion(V, f * h, b, torso)
        J[nombre] = Vector((x, y, f * h))
    xc, yc = centro_seccion(V, 0.95 * h, b)
    J["coronilla"] = Vector((xc, yc, h))
    # Mandíbula: la articulación (ATM) a la altura de la oreja, en el centro de la cabeza; el mentón
    # = vértice más adelantado (menor y) en la franja de 0.865-0.885 h (debajo de la boca).
    cab = centro_seccion(V, 0.91 * h, b)
    J["atm"] = Vector((cab[0], cab[1], 0.905 * h))
    franja = (np.abs(V[:, 2] - 0.875 * h) < 0.01 * h) & (np.abs(V[:, 0] - cab[0]) < 0.03 * h)
    i = np.where(franja)[0][np.argmin(V[franja, 1])]
    J["menton"] = Vector((cab[0], V[i, 1], 0.868 * h))

    for s, signo in LADOS.items():
        lado = V[:, 0] * signo > 0
        # Brazo: hombro por proporción; punta de la mano = vértice más lateral de ese lado.
        hombro = Vector((J["torax"].x + signo * 0.11 * h, J["torax"].y, 0.815 * h))
        i = np.argmax(V[:, 0] * signo)
        punta = Vector(V[i])
        # Codo y muñeca sobre la recta hombro -> punta de la mano, según los largos de
        # brazo (0.186 h), antebrazo (0.146 h) y mano (0.108 h): 0.186/0.44 y 0.332/0.44.
        J[f"esternon_{s}"] = Vector((J["torax"].x + signo * 0.02 * h, J["torax"].y, 0.80 * h))
        J[f"hombro_{s}"] = hombro
        J[f"codo_{s}"] = hombro.lerp(punta, 0.186 / 0.44)
        J[f"muneca_{s}"] = hombro.lerp(punta, 0.332 / 0.44)
        J[f"punta_mano_{s}"] = punta
        J[f"nudillos_{s}"] = J[f"muneca_{s}"].lerp(punta, 0.55)   # palma ~55 % del largo de la mano
        # Pierna: centro de la sección de esa pierna a la altura de cada articulación.
        pierna = lado & (np.abs(V[:, 0]) < 0.11 * h)   # sin las manos (en postura A quedan más afuera)
        for nombre, f, f_seccion in [("cadera", 0.53, 0.45), ("rodilla", 0.285, 0.285), ("tobillo", 0.05, 0.09)]:
            x, y = centro_seccion(V, f_seccion * h, b, pierna)
            J[f"{nombre}_{s}"] = Vector((x, y, f * h))
        # Pie: punta = vértice más adelantado (menor y, mira a -Y) cerca del suelo de ese lado.
        suelo = pierna & (V[:, 2] < 0.05 * h)
        i = np.where(suelo)[0][np.argmin(V[suelo, 1])]
        tob = J[f"tobillo_{s}"]
        punta_pie = Vector((V[i, 0], V[i, 1], 0.015 * h))
        J[f"punta_pie_{s}"] = punta_pie
        J[f"metatarso_{s}"] = Vector((tob.x, tob.y, 0.02 * h)).lerp(punta_pie, 0.7)
    return J, h


def guardar_json(J, h, ruta):
    datos = {
        "_nota": ("Articulaciones en metros, sistema del CURSO (Y arriba, el avatar mira a +Z, su "
                  "izquierda es +X). Se pueden corregir a mano: esqueleto_avatar.py las lee si este "
                  "archivo existe (usar --recalcular para volver a calcularlas desde la malla)."),
        "altura": round(h, 4),
        "articulaciones": {k: comun.blender_a_curso(v) for k, v in J.items()},
        "huesos": [{"nombre": n, "cabeza": c, "cola": t, "padre": p} for n, c, t, p, _ in HUESOS],
    }
    with open(ruta, "w", encoding="utf-8") as f:
        json.dump(datos, f, indent=2, ensure_ascii=False)


def leer_json(ruta):
    with open(ruta, encoding="utf-8") as f:
        datos = json.load(f)
    return {k: comun.curso_a_blender(v) for k, v in datos["articulaciones"].items()}, datos["altura"]


# ---------------------------------------------------------------------------------------------
# 2) Esqueleto
# ---------------------------------------------------------------------------------------------
def crear_esqueleto(J):
    datos = bpy.data.armatures.new("esqueleto")
    arm = bpy.data.objects.new("esqueleto", datos)
    bpy.context.scene.collection.objects.link(arm)
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    for nombre, cabeza, cola, padre, conectado in HUESOS:
        hb = datos.edit_bones.new(nombre)
        hb.head, hb.tail = J[cabeza], J[cola]
        # Roll: el eje local Z del hueso apunta hacia adelante del cuerpo (-Y); así las
        # rotaciones de las animaciones se leen igual en todos los huesos.
        hb.align_roll(Vector((0.0, -1.0, 0.0)) if abs((J[cola] - J[cabeza]).normalized().y) < 0.9
                      else Vector((0.0, 0.0, 1.0)))
        if padre:
            hb.parent = datos.edit_bones[padre]
            hb.use_connect = conectado
    bpy.ops.object.mode_set(mode="OBJECT")
    return arm


# ---------------------------------------------------------------------------------------------
# 3) Piel
# ---------------------------------------------------------------------------------------------
def distancia_a_segmento(P, a, b):
    """Distancia de cada punto de P (n x 3) al segmento ab."""
    ab = b - a
    t = np.clip(((P - a) @ ab) / max(ab @ ab, 1e-12), 0.0, 1.0)
    return np.linalg.norm(P - (a + t[:, None] * ab), axis=1)


def emparentar_con_pesos(malla, arm):
    """Armature Deform with Automatic Weights: Blender calcula, para cada hueso, cuánto 'calor'
    llega a cada vértice difundiéndose por la superficie desde el hueso (bone heat)."""
    bpy.ops.object.select_all(action="DESELECT")
    malla.select_set(True)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.parent_set(type="ARMATURE_AUTO")


def limpiar_limitar_y_normalizar(malla, arm):
    """Corrige los pesos automáticos. W es la matriz de pesos: una fila por vértice, una columna
    por hueso. Se aplican, en orden:
      a) vértice sin ningún peso -> peso 1 al hueso más cercano;
      b) en los vértices de brazos y piernas, un hueso solo puede moverlos si está a menos de
         (distancia al hueso más cercano + MARGEN). Quita las "filtraciones" del calor: en postura
         A el brazo queda cerca del costado y recibía peso del torso; al subir el brazo, esos
         vértices se quedaban atrás y la piel se estiraba;
      c) zona del pie: el hueso 'pie' manda y 'punta' conserva solo PESO_PUNTA de lo que tenía
         (así el zapato no se deforma al doblar la punta);
      d) quedan los MAX_HUESOS pesos mayores y se normalizan: w_i <- w_i / Σ w."""
    huesos = [b.name for b in arm.data.bones]
    col = {n: k for k, n in enumerate(huesos)}
    grupo_a_col = {g.index: col[g.name] for g in malla.vertex_groups if g.name in col}
    n = len(malla.data.vertices)
    W = np.zeros((n, len(huesos)))
    for v in malla.data.vertices:
        for g in v.groups:
            if g.group in grupo_a_col:
                W[v.index, grupo_a_col[g.group]] = g.weight
    V = vertices_mundo(malla)
    D = np.stack([distancia_a_segmento(V, np.array(arm.matrix_world @ b.head_local),
                                       np.array(arm.matrix_world @ b.tail_local)) for b in arm.data.bones], axis=1)
    cercano = D.argmin(axis=1)
    filas = np.arange(n)

    vacios = W.sum(axis=1) < 1e-6                                    # a)
    W[filas[vacios], cercano[vacios]] = 1.0
    sin_peso = int(vacios.sum())

    # b) solo en vértices de las EXTREMIDADES (su hueso dominante automático es del brazo o de la
    #    pierna): al torso no se le quitan pesos, para que el costado del pecho no siga al brazo.
    extremidad = np.isin(W.argmax(axis=1), [col[h] for h in huesos if h.split("_")[0] in EXTREMIDADES])
    lejos = (D > D.min(axis=1, keepdims=True) + MARGEN) & extremidad[:, None]
    quitados = int(((W > 1e-6) & lejos).any(axis=1).sum())
    W[lejos] = 0.0
    vacios = W.sum(axis=1) < 1e-6
    W[filas[vacios], cercano[vacios]] = 1.0

    for s in LADOS:                                                  # c)
        pie, punta = col[f"pie_{s}"], col[f"punta_{s}"]
        W[:, pie] += (1.0 - PESO_PUNTA) * W[:, punta]
        W[:, punta] *= PESO_PUNTA

    # e) Mandíbula: el calor automático no la separa bien del cráneo. Se le da peso por GEOMETRÍA:
    #    vértices de la cara delante de la articulación (ATM) y debajo de la línea de la boca. Su peso
    #    pasa de 1 (debajo de la boca) a 0 (encima) en una franja de 1 % de la altura; el resto es de
    #    la cabeza. Todo lo demás pierde el peso de la mandíbula (se lo queda la cabeza).
    mand, cab = col["mandibula"], col["cabeza"]
    atm = np.array(arm.matrix_world @ arm.data.bones["mandibula"].head_local)
    menton = np.array(arm.matrix_world @ arm.data.bones["mandibula"].tail_local)
    h = (arm.matrix_world @ arm.data.bones["cabeza"].tail_local).z
    W[:, cab] += W[:, mand]
    W[:, mand] = 0.0
    boca = menton[2] + 0.012 * h                                    # línea de la boca (aprox.)
    t = np.clip((boca + 0.006 * h - V[:, 2]) / (0.012 * h), 0.0, 1.0)   # 1 abajo, 0 arriba
    cara = ((V[:, 1] < atm[1]) & (np.abs(V[:, 0] - atm[0]) < 0.05 * h) &
            (V[:, 2] > menton[2] - 0.025 * h) & (V[:, 2] < atm[2]) & (W[:, cab] > 0.3))
    W[cara, mand] = t[cara] * W[cara, cab]
    W[cara, cab] *= 1.0 - t[cara]

    recortados = int(((W > 1e-6).sum(axis=1) > MAX_HUESOS).sum())   # d)
    orden = np.argsort(-W, axis=1)
    W[filas[:, None], orden[:, MAX_HUESOS:]] = 0.0
    W /= W.sum(axis=1, keepdims=True)

    for g in list(malla.vertex_groups):                              # reescribir los grupos
        malla.vertex_groups.remove(g)
    grupos = [malla.vertex_groups.new(name=nombre) for nombre in huesos]
    for k, g in enumerate(grupos):
        for i in np.nonzero(W[:, k] > 1e-6)[0]:
            g.add([int(i)], float(W[i, k]), "REPLACE")
    return sin_peso, quitados, recortados


def revisar_pesos(malla, arm):
    huesos = {b.name for b in arm.data.bones}
    nombres = {g.index: g.name for g in malla.vertex_groups}
    max_inf, max_err = 0, 0.0
    por_hueso = {n: 0 for n in huesos}
    for v in malla.data.vertices:
        ps = [(nombres[g.group], g.weight) for g in v.groups if nombres[g.group] in huesos and g.weight > 0]
        max_inf = max(max_inf, len(ps))
        max_err = max(max_err, abs(sum(w for _, w in ps) - 1.0))
        if ps:
            por_hueso[max(ps, key=lambda p: p[1])[0]] += 1
    return max_inf, max_err, por_hueso


# ---------------------------------------------------------------------------------------------
# Vista previa: el esqueleto se dibuja con cilindros y esferas (Workbench no dibuja huesos)
# ---------------------------------------------------------------------------------------------
def material_color(nombre, rgba):
    m = bpy.data.materials.new(nombre)
    m.diffuse_color = rgba
    return m


def geometria_huesos(arm, J, h):
    rojo = material_color("hueso", (0.85, 0.1, 0.1, 1))
    amarillo = material_color("articulacion", (1.0, 0.85, 0.1, 1))
    objetos = []
    for b in arm.data.bones:
        a, c = b.head_local, b.tail_local
        largo = (c - a).length
        bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=0.008 * h / 1.7, depth=largo,
                                            location=(a + c) / 2)
        cil = bpy.context.active_object
        cil.rotation_euler = (c - a).to_track_quat("Z", "Y").to_euler()
        cil.data.materials.append(rojo)
        objetos.append(cil)
    for p in J.values():
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=6, radius=0.015 * h / 1.7, location=p)
        esf = bpy.context.active_object
        esf.data.materials.append(amarillo)
        objetos.append(esf)
    return objetos


def vista_esqueleto(malla, arm, J, h, ruta_png):
    gris = (0.75, 0.75, 0.75, 1)
    for slot in malla.material_slots:
        if slot.material:
            slot.material.diffuse_color = gris
    objetos = geometria_huesos(arm, J, h)
    comun.preparar_render("MATERIAL", xray=0.35)
    cam = comun.camara_ortografica(h)
    tomas = [((0.0, -5.0, h / 2), (math.radians(90), 0.0, 0.0)),
             ((5.0, 0.0, h / 2), (math.radians(90), 0.0, math.radians(90)))]
    comun.render_paneles(cam, tomas, ruta_png)
    for o in objetos + [cam]:
        bpy.data.objects.remove(o, do_unlink=True)


# ---------------------------------------------------------------------------------------------
def main():
    def extra(p):
        p.add_argument("--recalcular", action="store_true",
                       help="calcular las articulaciones desde la malla aunque exista el JSON")
    a = comun.argumentos("Paso 2: esqueleto propio y pesos", extra)
    r = comun.rutas(a)
    bpy.ops.wm.open_mainfile(filepath=r["preparado"])
    malla = comun.malla_avatar()

    if os.path.exists(r["articulaciones"]) and not a.recalcular:
        J, h = leer_json(r["articulaciones"])
        origen = "leídas de " + os.path.basename(r["articulaciones"])
    else:
        J, h = calcular_articulaciones(malla)
        guardar_json(J, h, r["articulaciones"])
        origen = "calculadas desde la malla y guardadas en " + os.path.basename(r["articulaciones"])

    arm = crear_esqueleto(J)
    emparentar_con_pesos(malla, arm)
    sin_peso, quitados, recortados = limpiar_limitar_y_normalizar(malla, arm)
    max_inf, max_err, por_hueso = revisar_pesos(malla, arm)
    vista_esqueleto(malla, arm, J, h, r["vista_esqueleto"])
    bpy.ops.wm.save_as_mainfile(filepath=r["esqueleto"])

    print("\n===== esqueleto_avatar =====")
    print(f"articulaciones: {len(J)} ({origen}); huesos: {len(arm.data.bones)}")
    print(f"vértices sin peso automático (asignados al hueso más cercano): {sin_peso}")
    print(f"vértices a los que se les quitó un hueso lejano (> más cercano + {MARGEN} m): {quitados}")
    print(f"vértices que tenían más de {MAX_HUESOS} huesos (recortados): {recortados}")
    print(f"máximo de huesos por vértice: {max_inf}; error máximo de |Σ pesos − 1|: {max_err:.2e}")
    print("vértices por hueso dominante:", dict(sorted(por_hueso.items())))
    print(f"guardado: {os.path.basename(r['esqueleto'])}, {os.path.basename(r['vista_esqueleto'])}")


main()
