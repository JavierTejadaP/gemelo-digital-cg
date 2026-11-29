"""
Paso 1 de 3: prepara la malla del avatar escaneado. Corre DENTRO de Blender, sin ventana:

    blender -b --factory-startup -P assets/avatares/preparar_avatar.py -- --avatar charlie --altura 1.70

La ruta del .glb de entrada NO está en el código: se lee de config_local.json (ignorado por git; ver
config_local.ejemplo.json). Salidas, en la MISMA carpeta privada de la entrada (nunca en el repo):
    <avatar>_preparado.blend    malla única, ~40 000 triángulos, estatura pedida, pies en 0, centrada
    <avatar>_textura_2048.png   textura reducida (la usa el .blend y luego se embebe en el .glb)
    <avatar>_vista_previa.png   render de frente (izquierda) y de perfil (derecha)
Siguiente paso: esqueleto_avatar.py.

Orientación: Blender usa Z arriba y su vista "Frente" mira hacia +Y, así que un personaje que da la
cara a esa vista mira hacia -Y. Al exportar a glTF (Y arriba) Blender -Y pasa a +Z: el avatar queda
mirando a +Z, como pide el curso.
"""
import math
import os
import sys

import bpy
from mathutils import Matrix

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import comun_avatar as comun  # noqa: E402


def contar_triangulos(obj):
    obj.data.calc_loop_triangles()
    return len(obj.data.loop_triangles)


def aplicar_transformaciones(obj):
    """Hornea ubicación, rotación y escala en los vértices: la matriz del objeto queda en identidad."""
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)


def importar_una_malla(ruta):
    """1) Escena vacía, importa el .glb y deja UNA sola malla llamada 'avatar'.
    merge_vertices=True: el glTF guarda un vértice aparte por cada UV distinta, así que la malla
    llega CORTADA en cada costura (en un escaneo, casi en cada triángulo). Unirlos la deja
    conectada (las UV se conservan, van por esquina de cara); si no, el Decimate abre grietas y
    los pesos automáticos no pueden repartirse por una superficie continua."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=ruta, merge_vertices=True)
    mallas = [o for o in bpy.data.objects if o.type == "MESH"]
    for o in list(bpy.data.objects):  # fuera armaduras, vacíos, cámaras y luces que traiga el glb
        if o.type != "MESH":
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.object.select_all(action="DESELECT")
    for o in mallas:
        o.select_set(True)
    bpy.context.view_layer.objects.active = mallas[0]
    if len(mallas) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = "avatar"
    aplicar_transformaciones(obj)
    return obj


def reducir_malla(obj, objetivo):
    """2) Decimate COLLAPSE: une aristas cortas hasta quedar con ~objetivo triángulos.
    Al colapsar una arista interpola los atributos de sus esquinas (incluidas las UV)."""
    antes = contar_triangulos(obj)
    if antes > objetivo:
        mod = obj.modifiers.new("reducir", "DECIMATE")
        mod.decimate_type = "COLLAPSE"
        mod.ratio = objetivo / antes
        mod.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier=mod.name)
    return antes, contar_triangulos(obj)


def escalar_y_ubicar(obj, altura, girar_grados):
    """3) Gira (si se pidió), escala a la estatura y deja los pies en el suelo, centrado."""
    if girar_grados:
        # Se gira con la MATRIZ (M = R_z · M): el importador de glTF deja los objetos en modo
        # cuaternión y entonces rotation_euler no tiene efecto.
        obj.matrix_world = Matrix.Rotation(math.radians(girar_grados), 4, "Z") @ obj.matrix_world
        aplicar_transformaciones(obj)
    mn, mx = comun.caja(obj)
    alto = mx.z - mn.z                       # en Blender la altura es el eje Z
    s = altura / alto
    obj.scale = (s, s, s)                    # escala uniforme: no deforma el cuerpo
    aplicar_transformaciones(obj)
    mn, mx = comun.caja(obj)
    obj.location = (-(mn.x + mx.x) / 2, -(mn.y + mx.y) / 2, -mn.z)  # centro en X, Y; pies en Z = 0
    aplicar_transformaciones(obj)            # el origen del objeto queda entre los pies
    return alto, s


def reducir_textura(obj, lado, carpeta, nombre):
    """4) Textura a lado x lado, guardada como PNG; el material pasa a usar ese archivo. El color
    de la textura va directo al Base Color (el .glb traía un MIX en medio)."""
    informe = []
    for slot in obj.material_slots:
        mat = slot.material
        if not mat or not mat.use_nodes:
            continue
        nodos = mat.node_tree.nodes
        bsdf = next((n for n in nodos if n.type == "BSDF_PRINCIPLED"), None)
        tex = next((n for n in nodos if n.type == "TEX_IMAGE" and n.image), None)
        if not bsdf or not tex:
            continue
        original = tex.image
        ancho, alto = original.size
        if max(ancho, alto) > lado:
            original.scale(lado, lado)
        ruta = os.path.join(carpeta, f"{nombre}_textura_{lado}.png")
        original.filepath_raw = ruta
        original.file_format = "PNG"
        original.save()
        nueva = bpy.data.images.load(ruta)
        tex.image = nueva
        bpy.data.images.remove(original)
        mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
        informe.append((mat.name, (ancho, alto), tuple(nueva.size), ruta))
    return informe


def vista_previa(ruta_png, altura):
    """5) Frente (cámara en -Y mirando a +Y) y perfil (cámara en +X mirando a -X; ahí el avatar
    debe mirar hacia la IZQUIERDA de la imagen)."""
    comun.preparar_render("TEXTURE")
    cam = comun.camara_ortografica(altura)
    tomas = [((0.0, -5.0, altura / 2), (math.radians(90), 0.0, 0.0)),
             ((5.0, 0.0, altura / 2), (math.radians(90), 0.0, math.radians(90)))]
    comun.render_paneles(cam, tomas, ruta_png)
    bpy.data.objects.remove(cam, do_unlink=True)


def main():
    def extra(p):
        p.add_argument("--altura", type=float, default=1.70, help="estatura final en metros")
        p.add_argument("--triangulos", type=int, default=40000, help="triángulos objetivo del Decimate")
        p.add_argument("--textura", type=int, default=2048, help="lado máximo de la textura en píxeles")
        p.add_argument("--girar", type=float, default=0.0,
                       help="grados alrededor del eje vertical si la vista previa no mira al frente")
    a = comun.argumentos("Paso 1: prepara la malla del avatar", extra)
    r = comun.rutas(a)

    obj = importar_una_malla(r["entrada"])
    tris_antes, tris_despues = reducir_malla(obj, a.triangulos)
    alto_original, s = escalar_y_ubicar(obj, a.altura, a.girar)
    mn, mx = comun.caja(obj)
    texturas = reducir_textura(obj, a.textura, r["carpeta"], a.avatar)
    vista_previa(r["vista_preparado"], a.altura)
    bpy.ops.wm.save_as_mainfile(filepath=r["preparado"])

    print("\n===== preparar_avatar =====")
    print(f"triangulos: {tris_antes} -> {tris_despues} (objetivo {a.triangulos})")
    print(f"alto original {alto_original:.3f} m, escala x{s:.4f} -> {a.altura:.2f} m; girado {a.girar} grados")
    print(f"caja: x [{mn.x:.3f}, {mx.x:.3f}]  y [{mn.y:.3f}, {mx.y:.3f}]  z [{mn.z:.3f}, {mx.z:.3f}]")
    ancho = (mx.x - mn.x) / a.altura
    print(f"ancho/alto = {ancho:.2f}" + ("  AVISO: brazos pegados al cuerpo? (los pesos automáticos "
                                         "necesitan postura A o T)" if ancho < 0.4 else ""))
    for nombre, antes, despues, ruta in texturas:
        print(f"textura {nombre}: {antes} -> {despues}")
    print(f"guardado: {os.path.basename(r['preparado'])}, {os.path.basename(r['vista_preparado'])}")


main()
