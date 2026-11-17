"""
Paso 3 de 3: animaciones PROPIAS con keyframes (30 fps) y exportación del avatar completo.

    blender -b --factory-startup -P assets/avatares/animaciones_avatar.py -- --avatar charlie

Entrada: <avatar>_esqueleto.blend (de esqueleto_avatar.py). Salidas en la carpeta privada:
    <avatar>_rig.glb               malla + piel (pesos) + esqueleto + 6 animaciones
    <avatar>_rig.blend             lo mismo, para abrirlo y corregir en Blender
    <avatar>_vista_animaciones.png una pose de cada animación, renderizada desde el .glb RELEÍDO

Acciones: Idle (respiración, 2 s, en bucle), Caminar (ciclo en el sitio, 1 s, en bucle),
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


def clave(arm, frame, pose, cadera=(0.0, 0.0, 0.0)):
    """Pone la pose (dict hueso -> giros) y graba un keyframe de TODOS los huesos en 'frame'.
    'cadera' = desplazamiento de la raíz en ejes del cuerpo (m)."""
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
        pb.rotation_quaternion = giro_local(pb, pose.get(pb.name, []))
        pb.location = (0.0, 0.0, 0.0)
    raiz = arm.pose.bones["cadera"]
    raiz.location = raiz.bone.matrix_local.to_3x3().inverted() @ Vector(cadera)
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
    """Respiración: el pecho sube y baja cada 2 s (keys en 0, 30 y 60; la última = la primera)."""
    nueva_accion(arm, "Idle")
    reposo = {"brazo_izq": elevar("izq", -3), "brazo_der": elevar("der", -3)}
    inhalar = dict(reposo)
    inhalar.update({"pecho": inclinar(-2), "columna2": inclinar(-1), "cabeza": inclinar(1),
                    "clavicula_izq": elevar("izq", 2), "clavicula_der": elevar("der", 2)})
    clave(arm, 0, reposo)
    clave(arm, 30, inhalar, cadera=(0, 0, 0.004))
    clave(arm, 60, reposo)


def caminar(arm):
    """Ciclo de paso en el sitio de 1 s: contacto izq (0), paso (8), contacto der (15), paso (23)."""
    nueva_accion(arm, "Caminar")
    frames = [0, 8, 15, 23, 30]
    muslo = {"izq": [25, 0, -20, 5, 25], "der": [-20, 5, 25, 0, -20]}
    rod = {"izq": [5, 5, 10, 45, 5], "der": [10, 45, 5, 5, 10]}
    pie = {"izq": [-10, 0, 10, 0, -10], "der": [10, 0, -10, 0, 10]}
    brazo = {"izq": [-15, 0, 15, 0, -15], "der": [15, 0, -15, 0, 15]}  # opuesto a su pierna
    antebrazo = {"izq": [10, 15, 25, 15, 10], "der": [25, 15, 10, 15, 25]}
    giro_cadera = [4, 0, -4, 0, 4]                # la pelvis gira hacia la pierna adelantada
    altura = [-0.015, 0.01, -0.015, 0.01, -0.015]  # baja en el contacto, sube al pasar
    for k, f in enumerate(frames):
        pose = {"cadera": girar(giro_cadera[k]), "pecho": girar(-giro_cadera[k])}
        for s in LADOS:
            pose[f"muslo_{s}"] = flexion(muslo[s][k])
            pose[f"pierna_{s}"] = rodilla(rod[s][k])
            pose[f"pie_{s}"] = [(X, pie[s][k])]
            pose[f"brazo_{s}"] = flexion(brazo[s][k]) + elevar(s, -3)
            pose[f"antebrazo_{s}"] = flexion(antebrazo[s][k])
        clave(arm, f, pose, cadera=(0, 0, altura[k]))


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
        clave(arm, f, p, cadera=tuple(desplazar_cadera(arm, p)))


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
        clave(arm, f, p, cadera=tuple(desplazar_cadera(arm, p)))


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
    tomas_def = [("Idle", 30), ("Caminar", 0), ("Caminar", 15), ("GirarIzq", 30), ("GirarDer", 30),
                 ("Reaccionar", 4), ("Agacharse", 45), ("Agacharse", 45)]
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

    for crear in (idle, caminar, lambda m: girar_90(m, "GirarIzq", 1), lambda m: girar_90(m, "GirarDer", -1),
                  reaccionar, agacharse):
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
    print("vista: Idle | Caminar f0 | Caminar f15 | GirarIzq final | GirarDer final | Reaccionar f4 | "
          "Agacharse final (frente) | Agacharse final (perfil)")


main()
