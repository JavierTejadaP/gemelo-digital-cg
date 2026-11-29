"""
Paso 3 de 3: animaciones PROPIAS con keyframes (30 fps) y exportación del avatar completo.

    blender -b --factory-startup -P assets/avatares/animaciones_avatar.py -- --avatar charlie

Entrada: <avatar>_esqueleto.blend (de esqueleto_avatar.py). Salidas en la carpeta privada:
    <avatar>_rig.glb               malla + piel (pesos) + esqueleto + 6 animaciones
    <avatar>_rig.blend             lo mismo, para abrirlo y corregir en Blender
    <avatar>_vista_animaciones.png una pose de cada animación, renderizada desde el .glb RELEÍDO

Acciones: Idle (respira y cambia el peso de pie, 4 s, en bucle), Caminar (marcha talón-punta, 1 s,
en bucle), Sentada (escribiendo, 2 s, en bucle),
GirarIzq / GirarDer (90° en 1 s), Reaccionar (sobresalto, 1 s), Agacharse (protegerse en un
sismo, 1.5 s, termina agachado).

Cómo se escribe una pose: cada hueso gira 'grados' alrededor de un eje del CUERPO (en el sistema
de Blender, con el avatar mirando a -Y): X = lateral (su izquierda es +X), Y = hacia atrás,
Z = arriba. Como el esqueleto en reposo tiene cada hueso con su propia orientación, ese giro se
pasa al sistema local del hueso: q_local = giro(R_reposo^-1 · eje, ángulo), con R_reposo la
rotación del hueso en reposo (de su sistema local al del esqueleto). Signos (regla de la mano
derecha): flexionar hacia ADELANTE un muslo o un brazo (que cuelgan hacia -Z) es girar -θ en X;
doblar la rodilla es +θ en X; inclinar la columna o la cabeza hacia adelante es +θ en X; girar
a la izquierda es +θ en Z.
"""
import math
import os
import sys

import bpy
from mathutils import Quaternion, Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import comun_avatar as comun  # noqa: E402

FPS = 30
X, Y, Z = (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)
LADOS = {"izq": 1.0, "der": -1.0}


# ---------------------------------------------------------------------------------------------
# Atajos para escribir poses: cada uno devuelve una lista de (eje, grados)
# ---------------------------------------------------------------------------------------------
def flexion(g):         return [(X, -g)]   # muslo / brazo / antebrazo hacia adelante
def rodilla(g):         return [(X, g)]    # pierna hacia atrás (doblar la rodilla)
def inclinar(g):        return [(X, g)]    # columna / cabeza hacia adelante (negativo = atrás)
def girar(g):           return [(Z, g)]    # alrededor del eje vertical (+ = a la izquierda)
def elevar(lado, g):    return [(Y, -LADOS[lado] * g)]  # clavícula arriba / brazo hacia afuera
def ladear(g):          return [(Y, g)]    # inclinar de costado (+ = hacia su derecha)
def abrir_boca(g):      return [(X, g)]    # mandíbula hacia abajo (hueso de la boca)
def cerrar_dedos(g):    return [(X, -g)]   # dedos hacia la palma


def giro_local(pb, giros):
    """Cuaternión LOCAL del hueso equivalente a los giros dados en ejes del cuerpo."""
    R = pb.bone.matrix_local.to_3x3()        # reposo: sistema local del hueso -> esqueleto
    Rinv = R.inverted()
    q = Quaternion()
    for eje, grados in giros:
        q = Quaternion(Rinv @ Vector(eje), math.radians(grados)) @ q
    return q


def desplazar_cadera(arm, pose):
    """Desplazamiento de la raíz (en ejes del cuerpo) para que el tobillo izquierdo NO se mueva:
    cinemática directa de la pierna en el plano de perfil (Y, Z).
    muslo' = Rx(muslo) · muslo ; pierna' = Rx(muslo + rodilla) · pierna
    d = (muslo + pierna) − (muslo' + pierna')"""
    b = arm.data.bones
    cadera, rod, tob = b["muslo_izq"].head_local, b["pierna_izq"].head_local, b["pierna_izq"].tail_local
    giro_muslo = sum(g for eje, g in pose.get("muslo_izq", []) if eje == X)
    giro_pierna = sum(g for eje, g in pose.get("pierna_izq", []) if eje == X)
    Rm = Quaternion(Vector(X), math.radians(giro_muslo))
    Rp = Quaternion(Vector(X), math.radians(giro_muslo + giro_pierna))
    muslo, pierna = rod - cadera, tob - rod
    return (muslo + pierna) - (Rm @ muslo + Rp @ pierna)


ANG_BRAZO_REF = 17.0   # grados: abertura de los brazos (postura A) con la que se ajustaron las poses


def correccion_brazo(arm, lado):
    """Cada escaneo tiene los brazos más o menos abiertos (11° a 31° desde la vertical). Las poses se
    escribieron para ANG_BRAZO_REF: a cada brazo se le suma primero un giro que lo lleva a esa
    abertura, así la misma pose se ve igual en todos los avatares."""
    b = arm.data.bones[f"brazo_{lado}"]
    d = b.tail_local - b.head_local
    ang = math.degrees(math.atan2(abs(d.x), -d.z))
    return elevar(lado, -(ang - ANG_BRAZO_REF))


# Grosor real del cuerpo de ESTE escaneo (fracciones de la estatura), medido en main():
#   pecho_frente = del centro del pecho a la superficie de adelante; nuca = del centro de la cabeza
#   a la superficie de atrás; muslo_arriba = del centro de la cadera a la cara de arriba del muslo.
CUERPO = {"pecho_frente": 0.07, "nuca": 0.06}


def medir_cuerpo(malla, arm):
    """Mide en la malla en reposo cuánto sobresale el cuerpo delante del pecho y detrás de la cabeza.
    Así el punto de la mano se pone FUERA de la piel (si no, la mano atraviesa el cuerpo)."""
    import numpy as np
    co = np.empty(len(malla.data.vertices) * 3)
    malla.data.vertices.foreach_get("co", co)
    V = co.reshape(-1, 3) @ np.array(malla.matrix_world)[:3, :3].T + np.array(malla.matrix_world)[:3, 3]
    h = arm.data.bones["cabeza"].tail_local.z
    pecho = arm.data.bones["pecho"].head_local
    cabeza = arm.data.bones["cabeza"].head_local
    franja = (np.abs(V[:, 2] - pecho.z) < 0.03 * h) & (np.abs(V[:, 0] - pecho.x) < 0.06 * h)
    CUERPO["pecho_frente"] = float(pecho.y - V[franja, 1].min()) / h       # el frente es -Y
    franja = (np.abs(V[:, 2] - (cabeza.z + 0.03 * h)) < 0.02 * h) & (np.abs(V[:, 0] - cabeza.x) < 0.04 * h)
    CUERPO["nuca"] = float(V[franja, 1].max() - cabeza.y) / h              # atrás es +Y
    print("cuerpo:", {k: round(v, 3) for k, v in CUERPO.items()})


def aplicar_ik(arm, manos):
    """Cinemática INVERSA de los brazos: en vez de dar los ángulos del hombro y del codo, se dice
    DÓNDE va la mano y Blender calcula esos dos giros (constraint IK sobre el antebrazo con cadena de
    2 huesos: brazo + antebrazo). Luego se copia el resultado a la pose y se quita el constraint, así
    en el .glb quedan rotaciones normales (el motor no necesita saber de IK).
    manos = {lado: (hueso_ref, (x, y, z), mezcla)}: el punto es un desplazamiento desde la cabeza del
    hueso de referencia en EJES DEL CUERPO, en fracciones de la estatura (x hacia afuera de ese lado,
    y hacia atrás, z arriba), que se mueve con ese hueso ya posado. mezcla: 0 = la mano queda donde la
    deja la pose de ángulos; 1 = llega al punto."""
    capa = bpy.context.view_layer
    capa.update()
    h = arm.data.bones["cabeza"].tail_local.z
    objetivos, vacios = {}, []
    for lado, (ref, off, mezcla) in manos.items():
        pr = arm.pose.bones[ref]
        p_reposo = pr.bone.head_local + Vector((off[0] * LADOS[lado], off[1], off[2])) * h
        p_objetivo = pr.matrix @ pr.bone.matrix_local.inverted() @ p_reposo   # se mueve con el hueso
        mano_actual = arm.pose.bones[f"antebrazo_{lado}"].tail
        objetivos[lado] = mano_actual.lerp(p_objetivo, mezcla)
    for lado, punto in objetivos.items():
        vacio = bpy.data.objects.new(f"objetivo_{lado}", None)
        bpy.context.scene.collection.objects.link(vacio)
        vacio.location = arm.matrix_world @ punto
        c = arm.pose.bones[f"antebrazo_{lado}"].constraints.new("IK")
        c.target, c.chain_count = vacio, 2
        vacios.append((vacio, c, lado))
    capa.update()
    finales = {}
    for _, _, lado in vacios:
        for hueso in (f"brazo_{lado}", f"antebrazo_{lado}"):
            finales[hueso] = arm.pose.bones[hueso].matrix.copy()
    for vacio, c, lado in vacios:
        arm.pose.bones[f"antebrazo_{lado}"].constraints.remove(c)
        bpy.data.objects.remove(vacio)
    for hueso in sorted(finales, key=lambda n: n.startswith("antebrazo")):   # primero el padre
        arm.pose.bones[hueso].matrix = finales[hueso]
        capa.update()


def clave(arm, frame, pose, cadera=(0.0, 0.0, 0.0), manos=None):
    """Pone la pose (dict hueso -> giros) y graba un keyframe de TODOS los huesos en 'frame'.
    'cadera' = desplazamiento de la raíz en ejes del cuerpo (m). 'manos': ver aplicar_ik."""
    accion = arm.animation_data.action
    slot = getattr(arm.animation_data, "action_slot", None)
    arm.animation_data.action = None        # sin acción: al actualizar no pisa la pose que se arma
    pose = dict(pose)
    for lado in LADOS:
        pose[f"brazo_{lado}"] = correccion_brazo(arm, lado) + pose.get(f"brazo_{lado}", [])
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
        pb.rotation_quaternion = giro_local(pb, pose.get(pb.name, []))
        pb.location = (0.0, 0.0, 0.0)
    raiz = arm.pose.bones["cadera"]
    raiz.location = raiz.bone.matrix_local.to_3x3().inverted() @ Vector(cadera)
    if manos:
        aplicar_ik(arm, manos)
    arm.animation_data.action = accion
    if slot is not None:
        arm.animation_data.action_slot = slot
    for pb in arm.pose.bones:
        pb.keyframe_insert("rotation_quaternion", frame=frame)
        pb.keyframe_insert("location", frame=frame)


def nueva_accion(arm, nombre):
    accion = bpy.data.actions.new(nombre)
    accion.use_fake_user = True              # que no se borre al quedar sin usuario
    arm.animation_data_create()
    arm.animation_data.action = accion
    return accion


def piernas_agachado(muslo, rodilla_g):
    """Muslos y rodillas dobladas con el pie plano: el pie gira (muslo − rodilla) para compensar."""
    pose = {}
    for s in LADOS:
        pose[f"muslo_{s}"] = flexion(muslo)
        pose[f"pierna_{s}"] = rodilla(rodilla_g)
        pose[f"pie_{s}"] = [(X, muslo - rodilla_g)]
    return pose


# ---------------------------------------------------------------------------------------------
# Las 6 animaciones
# ---------------------------------------------------------------------------------------------
def idle(arm):
    """Reposo NATURAL de 4 s (en bucle): respira 2 veces, pasa el peso de un pie al otro (la cadera
    se corre y se inclina hacia la pierna de apoyo), mira un poco a los lados y los dedos quedan
    semicerrados, como una mano relajada. Keys cada 0.5 s; la última = la primera."""
    nueva_accion(arm, "Idle")
    frames = [0, 15, 30, 45, 60, 75, 90, 105, 120]
    respira = [0, 1, 0, 1, 0, 1, 0, 1, 0]                     # 1 = pecho lleno
    peso = [0.0, 0.4, 1.0, 0.6, 0.0, -0.4, -1.0, -0.6, 0.0]   # +1 = carga en el pie izquierdo
    mirar = [0, 4, 8, 4, -2, -8, -6, -2, 0]                    # giro de la cabeza (°)
    for k, f in enumerate(frames):
        r, w = respira[k], peso[k]
        pose = {"pecho": inclinar(-2 * r), "columna2": inclinar(-1 * r) + ladear(1.5 * w),
                "cadera": ladear(-2.5 * w), "cabeza": girar(mirar[k]) + inclinar(2 - r),
                "cuello": ladear(-1.0 * w)}
        for s_, sg in LADOS.items():
            apoyo = max(0.0, w * sg)          # esta pierna carga el peso
            libre = max(0.0, -w * sg)         # la otra se relaja: rodilla un poco doblada
            pose[f"muslo_{s_}"] = flexion(3 * libre) + elevar(s_, -2 * apoyo)
            pose[f"pierna_{s_}"] = rodilla(7 * libre)
            pose[f"pie_{s_}"] = [(X, -4 * libre)]
            pose[f"clavicula_{s_}"] = elevar(s_, 1.5 * r)
            pose[f"brazo_{s_}"] = elevar(s_, -4) + flexion(4 + 2 * r)
            pose[f"antebrazo_{s_}"] = flexion(12)
            pose[f"dedos_{s_}"] = cerrar_dedos(25)
        clave(arm, f, pose, cadera=(0.012 * w, 0, 0.003 * r))


def caminar(arm):
    """Ciclo de marcha de 1 s con 8 poses (contacto, carga, apoyo medio, despegue por pierna):
      - pie: entra con el TALÓN (punta arriba) y sale empujando con la PUNTA (hueso 'punta');
      - cadera: baja en el contacto y sube en el apoyo medio (2 veces por ciclo), se corre y se
        inclina hacia la pierna de apoyo, y gira hacia la pierna adelantada;
      - torso: gira al revés que la cadera (contrarrotación) y la cabeza mira al frente;
      - brazos: opuestos a su pierna, con el codo algo doblado y el antebrazo un poco atrasado.
    Largo de paso ≈ 0.6 m: a 1 ciclo/s camina ~1.2 m/s (el motor ajusta la velocidad de la animación)."""
    nueva_accion(arm, "Caminar")
    frames = [0, 4, 8, 11, 15, 19, 23, 26, 30]
    # Pierna izquierda (la derecha es la misma curva desfasada medio ciclo = 4 poses)
    muslo = [25, 20, 5, -10, -20, -10, 15, 30, 25]
    rod   = [3, 15, 8, 5, 25, 55, 35, 5, 3]
    pie   = [-15, 0, 0, 5, 10, -5, -10, -18, -15]   # - = punta arriba (talón), + = punta abajo
    punta = [0, 0, 0, 10, 25, 5, 0, 0, 0]          # empuje con los dedos al despegar
    def desf(lista):                               # la otra pierna: medio ciclo después
        n = len(lista) - 1
        return [lista[(k + n // 2) % n] for k in range(n)] + [lista[n // 2]]
    altura = [-0.020, -0.025, 0.005, 0.015, -0.020, -0.025, 0.005, 0.015, -0.020]
    lado   = [0.010, 0.020, 0.025, 0.015, -0.010, -0.020, -0.025, -0.015, 0.010]  # + = hacia la izq.
    giro_c = [5, 3, 0, -3, -5, -3, 0, 3, 5]
    brazo  = [-18, -12, 0, 12, 18, 12, 0, -12, -18]   # izquierdo (el derecho, al revés)
    for k, f in enumerate(frames):
        pose = {"cadera": girar(giro_c[k]) + ladear(-3 * lado[k] / 0.025),
                "columna2": girar(-0.6 * giro_c[k]), "pecho": girar(-0.6 * giro_c[k]),
                "cabeza": girar(0.2 * giro_c[k]) + inclinar(2)}
        for s_, cur in (("izq", None), ("der", None)):
            m = muslo if s_ == "izq" else desf(muslo)
            r = rod if s_ == "izq" else desf(rod)
            pi = pie if s_ == "izq" else desf(pie)
            pu = punta if s_ == "izq" else desf(punta)
            b = brazo[k] if s_ == "izq" else -brazo[k]
            pose[f"muslo_{s_}"] = flexion(m[k])
            pose[f"pierna_{s_}"] = rodilla(r[k])
            pose[f"pie_{s_}"] = [(X, pi[k])]
            pose[f"punta_{s_}"] = [(X, -pu[k])]
            pose[f"brazo_{s_}"] = flexion(-b) + elevar(s_, -5)
            pose[f"antebrazo_{s_}"] = flexion(15 + max(0.0, b) * 0.8)
            pose[f"dedos_{s_}"] = cerrar_dedos(30)
        clave(arm, f, pose, cadera=(lado[k], 0, altura[k]))


def sentada(arm):
    """Sentada escribiendo en la computadora (para la secretaria): muslos y rodillas a 90°, el pie
    plano, torso un poco adelante y antebrazos hacia el teclado; los dedos teclean (2 s en bucle).
    La cadera baja y va atrás lo que dicta la pierna, así los pies no se mueven."""
    nueva_accion(arm, "Sentada")
    for k, f in enumerate([0, 10, 20, 30, 40, 50, 60]):
        p = piernas_agachado(88, 92)
        p.update({"columna1": inclinar(-5), "pecho": inclinar(8), "cabeza": inclinar(10) + girar([0, 2, 0, -2, 0, 2, 0][k])})
        for s_, sg in LADOS.items():
            p[f"brazo_{s_}"] = elevar(s_, -8) + flexion(25)
            p[f"antebrazo_{s_}"] = flexion(70)
            tecla = (k + (0 if sg > 0 else 1)) % 2       # las manos se turnan
            p[f"mano_{s_}"] = flexion(-10 + 8 * tecla)
            p[f"dedos_{s_}"] = cerrar_dedos(20 + 15 * tecla)
        # Manos sobre el teclado: delante del pecho, separadas ~20 cm; la que teclea baja 1 cm.
        # Teclado a la altura del escritorio (0.75 m), bien delante del cuerpo: encima de los muslos.
        manos = {s_: ("pecho", (0.07, -(CUERPO["pecho_frente"] + 0.17),
                                -0.09 - 0.006 * ((k + (0 if sg > 0 else 1)) % 2)), 1.0)
                 for s_, sg in LADOS.items()}
        clave(arm, f, p, cadera=tuple(desplazar_cadera(arm, p)), manos=manos)


def girar_90(arm, nombre, signo):
    """Giro de 90° en el sitio en 1 s: la raíz gira y los pies dan dos pasitos."""
    nueva_accion(arm, nombre)
    frames = [0, 8, 15, 23, 30]
    giro = [0, 25, 45, 70, 90]
    primero, segundo = ("izq", "der") if signo > 0 else ("der", "izq")  # pisa primero hacia donde gira
    for k, f in enumerate(frames):
        pose = {"cadera": girar(signo * giro[k]), "cabeza": girar(signo * [0, 10, 10, 5, 0][k])}
        if k == 1:
            pose[f"muslo_{primero}"], pose[f"pierna_{primero}"] = flexion(20), rodilla(35)
        if k == 3:
            pose[f"muslo_{segundo}"], pose[f"pierna_{segundo}"] = flexion(20), rodilla(35)
        clave(arm, f, pose)


def reaccionar(arm):
    """Sobresalto: en 4 frames sube los hombros, abre los brazos, echa la cabeza atrás y flexiona
    un poco las piernas; lo sostiene y vuelve a una postura alerta."""
    nueva_accion(arm, "Reaccionar")

    def pose_susto(intensidad):
        p = piernas_agachado(12 * intensidad, 25 * intensidad)
        p.update({"columna2": inclinar(-6 * intensidad), "pecho": inclinar(-4 * intensidad),
                  "cabeza": inclinar(-10 * intensidad)})
        for s in LADOS:
            p[f"clavicula_{s}"] = elevar(s, 10 * intensidad)
            p[f"brazo_{s}"] = elevar(s, 6 * intensidad) + flexion(20 * intensidad)
            p[f"antebrazo_{s}"] = flexion(55 * intensidad)   # manos hacia el pecho
        return p

    for f, intensidad in [(0, 0.0), (4, 1.0), (10, 0.9), (30, 0.35)]:
        p = pose_susto(intensidad)
        # Las manos van al pecho (gesto de susto), delante del esternón.
        manos = {s_: ("pecho", (0.05, -(CUERPO["pecho_frente"] + 0.035), -0.02), intensidad) for s_ in LADOS}
        clave(arm, f, p, cadera=tuple(desplazar_cadera(arm, p)), manos=manos)


def agacharse(arm):
    """Protegerse en un sismo (agacharse, cubrirse): cuclillas con el torso adelante y los brazos
    cubriendo la cabeza: los brazos se cierran hacia el centro (anulan la abertura de la postura A)
    y los antebrazos se doblan sobre la nuca. La cadera baja lo que dicta la pierna para que los
    pies no se muevan."""
    nueva_accion(arm, "Agacharse")

    def pose_agachado(t):
        p = piernas_agachado(95 * t, 120 * t)
        p.update({"columna1": inclinar(15 * t), "columna2": inclinar(15 * t), "pecho": inclinar(10 * t),
                  "cuello": inclinar(10 * t), "cabeza": inclinar(15 * t)})
        for s in LADOS:
            # El torso ya se inclina 40° adelante: con 75° de brazo los codos quedan a la altura de
            # la cabeza (no encima) y el antebrazo doblado 140° lleva la mano a la nuca.
            p[f"brazo_{s}"] = elevar(s, -25 * t) + flexion(75 * t)
            p[f"antebrazo_{s}"] = flexion(140 * t)
            p[f"mano_{s}"] = flexion(20 * t)
        return p

    for f, t in [(0, 0.0), (15, 0.5), (45, 1.0)]:
        p = pose_agachado(t)
        # Las manos cubren la nuca: detrás de la cabeza, a la altura de la base del cráneo.
        manos = {s_: ("cabeza", (0.035, CUERPO["nuca"] + 0.03, 0.03), t) for s_ in LADOS}
        clave(arm, f, p, cadera=tuple(desplazar_cadera(arm, p)), manos=manos)


# ---------------------------------------------------------------------------------------------
# Exportar y verificar
# ---------------------------------------------------------------------------------------------
def exportar_glb(malla, arm, ruta):
    bpy.ops.object.select_all(action="DESELECT")
    malla.select_set(True)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.gltf(
        filepath=ruta,
        export_format="GLB",
        use_selection=True,
        export_yup=True,                     # Y arriba: el avatar queda mirando a +Z
        export_skins=True,
        export_influence_nb=4,               # máximo 4 huesos por vértice (JOINTS_0 / WEIGHTS_0)
        export_animations=True,
        export_animation_mode="ACTIONS",     # cada acción es una animación del glb
        export_force_sampling=True,          # se muestrea frame a frame (30 fps)
        export_apply=False,                  # NO aplicar el modificador Armature: la piel va aparte
    )


def asignar_accion(obj, accion):
    obj.animation_data_create()
    obj.animation_data.action = accion
    if hasattr(obj.animation_data, "action_slot") and len(accion.slots) > 0:
        obj.animation_data.action_slot = accion.slots[0]


def verificar_y_vista(ruta_glb, ruta_png, altura):
    """Relee el .glb en una escena vacía, mide lo que quedó y renderiza una pose de cada animación
    (así la vista previa prueba el ARCHIVO exportado: piel, esqueleto y animaciones)."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = FPS       # el glb guarda SEGUNDOS; el importador los pasa a frames de la escena
    bpy.ops.import_scene.gltf(filepath=ruta_glb)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    malla = next(o for o in bpy.data.objects if o.type == "MESH")
    huesos = {b.name for b in arm.data.bones}
    nombres = {g.index: g.name for g in malla.vertex_groups}
    max_inf, max_err = 0, 0.0
    for v in malla.data.vertices:
        ws = [g.weight for g in v.groups if nombres[g.group] in huesos and g.weight > 0]
        max_inf = max(max_inf, len(ws))
        max_err = max(max_err, abs(sum(ws) - 1.0))
    malla.data.calc_loop_triangles()
    acciones = {a.name: (round(a.frame_range[0]), round(a.frame_range[1])) for a in bpy.data.actions}
    info = {"huesos": len(huesos), "triangulos": len(malla.data.loop_triangles),
            "modificador_armature": any(m.type == "ARMATURE" for m in malla.modifiers),
            "max_huesos_por_vertice": max_inf, "error_suma_pesos": f"{max_err:.1e}",
            "animaciones": acciones, "fps": bpy.context.scene.render.fps}

    # Una pose representativa de cada animación, de frente.
    tomas_def = [("Idle", 30), ("Caminar", 0), ("Caminar", 8), ("Caminar", 15), ("GirarIzq", 30),
                 ("Reaccionar", 4), ("Agacharse", 45), ("Sentada", 20), ("Caminar", 8)]
    comun.preparar_render("TEXTURE")
    cam = comun.camara_ortografica(altura)
    frente = ((0.0, -5.0, altura / 2), (math.radians(90), 0.0, 0.0))
    perfil = ((5.0, 0.0, altura / 2), (math.radians(90), 0.0, math.radians(90)))

    def poner_pose(i):
        nombre, frame = tomas_def[i]
        accion = next(a for a in bpy.data.actions if a.name.startswith(nombre))
        asignar_accion(arm, accion)
        bpy.context.scene.frame_set(frame)

    comun.render_paneles(cam, [frente] * (len(tomas_def) - 1) + [perfil], ruta_png, antes_de_cada=poner_pose)
    return info


def main():
    a = comun.argumentos("Paso 3: animaciones y exportación")
    r = comun.rutas(a)
    bpy.ops.wm.open_mainfile(filepath=r["esqueleto"])
    bpy.context.scene.render.fps = FPS
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    malla = comun.malla_avatar()
    altura = comun.caja(malla)[1].z
    medir_cuerpo(malla, arm)

    for crear in (idle, caminar, lambda m: girar_90(m, "GirarIzq", 1), lambda m: girar_90(m, "GirarDer", -1),
                  reaccionar, agacharse, sentada):
        crear(arm)
    arm.animation_data.action = bpy.data.actions["Idle"]   # al abrir el .blend se ve el Idle
    bpy.ops.wm.save_as_mainfile(filepath=r["rig_blend"])
    exportar_glb(malla, arm, r["rig_glb"])
    info = verificar_y_vista(r["rig_glb"], r["vista_animaciones"], altura)

    print("\n===== animaciones_avatar =====")
    for k, v in info.items():
        print(f"{k}: {v}")
    print(f"guardado: {os.path.basename(r['rig_glb'])} ({os.path.getsize(r['rig_glb']) / 1e6:.1f} MB), "
          f"{os.path.basename(r['rig_blend'])}, {os.path.basename(r['vista_animaciones'])}")
    print("vista: Idle | Caminar f0 | Caminar f8 | Caminar f15 | GirarIzq final | Reaccionar f4 | "
          "Agacharse final | Sentada | Caminar f8 (perfil)")


main()
