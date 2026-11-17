"""
Prepara un avatar escaneado para subirlo a Mixamo (auto-rig). Corre DENTRO de Blender, sin ventana:

    blender -b --factory-startup -P assets/avatares/preparar_avatar.py -- --avatar charlie --altura 1.70

La ruta del .glb de entrada NO está en el código: se lee de config_local.json (ignorado por git):

    { "avatares": { "charlie": { "entrada": "C:/.../avatares_PRIVADO/Charlie/charlie_limpio.glb" } } }

Salidas, en la MISMA carpeta privada de la entrada (nunca en el repo):
    <avatar>_mixamo.fbx         malla única, ~40 000 triángulos, 1.70 m, textura 2048x2048 embebida
    <avatar>_textura_2048.png   la textura reducida (la que va embebida en el FBX)
    <avatar>_vista_previa.png   render de frente (izquierda) y de perfil (derecha)

Convenciones: Blender usa Z arriba y su vista "Frente" mira hacia +Y, así que un personaje que da
la cara a esa vista mira hacia -Y. Al exportar con axis_forward='-Z', axis_up='Y' (Y arriba, como
el curso), Blender +Z -> +Y y Blender +Y -> -Z; por lo tanto Blender -Y -> +Z: el avatar queda
mirando a +Z en el FBX, que es lo que espera Mixamo.
"""
import argparse
import json
import math
import os
import sys

import bpy
from mathutils import Vector


# ---------------------------------------------------------------------------------------------
# Parámetros
# ---------------------------------------------------------------------------------------------
def leer_argumentos():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    p = argparse.ArgumentParser(description="Prepara un avatar para Mixamo")
    p.add_argument("--avatar", required=True, help="nombre del avatar en config_local.json (ej. charlie)")
    p.add_argument("--altura", type=float, default=1.70, help="estatura final en metros")
    p.add_argument("--triangulos", type=int, default=40000, help="triángulos objetivo del Decimate")
    p.add_argument("--textura", type=int, default=2048, help="lado máximo de la textura en píxeles")
    p.add_argument("--girar", type=float, default=0.0,
                   help="grados alrededor del eje vertical si la vista previa muestra que no mira al frente")
    raiz = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    p.add_argument("--config", default=os.path.join(raiz, "config_local.json"))
    return p.parse_args(argv)


def ruta_entrada(config, avatar):
    with open(config, encoding="utf-8") as f:
        datos = json.load(f)
    return datos["avatares"][avatar]["entrada"]


# ---------------------------------------------------------------------------------------------
# Pasos
# ---------------------------------------------------------------------------------------------
def contar_triangulos(obj):
    obj.data.calc_loop_triangles()
    return len(obj.data.loop_triangles)


def caja(obj):
    """Mínimo y máximo de la caja del objeto en MUNDO."""
    esquinas = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    mn = Vector((min(p.x for p in esquinas), min(p.y for p in esquinas), min(p.z for p in esquinas)))
    mx = Vector((max(p.x for p in esquinas), max(p.y for p in esquinas), max(p.z for p in esquinas)))
    return mn, mx


def aplicar_transformaciones(obj):
    """Hornea ubicación, rotación y escala en los vértices: M del objeto queda en identidad."""
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)


def importar_una_malla(ruta):
    """1) Escena vacía, importa el .glb y deja UNA sola malla (Mixamo espera un solo cuerpo).
    merge_vertices=True: el glTF guarda un vértice aparte por cada UV distinta, así que la malla
    llega CORTADA en cada costura (en un escaneo, casi en cada triángulo). Unirlos la deja
    conectada (las UV se conservan, van por esquina de cara); si no, el Decimate abre grietas."""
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
    Al colapsar una arista interpola los atributos de sus esquinas (incluidas las UV), así la
    textura sigue cayendo en su lugar."""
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
    """3) Gira (si se pidió), escala a la estatura real y deja los pies en el suelo, centrado."""
    if girar_grados:
        obj.rotation_euler.z += math.radians(girar_grados)
        aplicar_transformaciones(obj)
    mn, mx = caja(obj)
    alto = mx.z - mn.z                        # en Blender la altura es el eje Z
    s = altura / alto
    obj.scale = (s, s, s)                     # escala uniforme: no deforma el cuerpo
    aplicar_transformaciones(obj)
    mn, mx = caja(obj)
    obj.location = (-(mn.x + mx.x) / 2, -(mn.y + mx.y) / 2, -mn.z)  # centro en X, Y; pies en Z = 0
    aplicar_transformaciones(obj)             # el origen del objeto queda entre los pies
    return alto, s


def reducir_textura(obj, lado, carpeta, nombre):
    """4) Textura a lado x lado. Se guarda como PNG y el material pasa a usar ESE archivo (la
    imagen original venía empaquetada en el .glb y el FBX embebería la de 4096)."""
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
        nueva = bpy.data.images.load(ruta)    # imagen NO empaquetada, leída del PNG reducido
        tex.image = nueva
        bpy.data.images.remove(original)
        # Color de la textura directo al Base Color: el exportador FBX solo reconoce la textura
        # difusa si el nodo de imagen está conectado al Base Color (el .glb traía un MIX en medio).
        mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
        informe.append((mat.name, (ancho, alto), tuple(nueva.size), ruta))
    return informe


def exportar_fbx(obj, ruta):
    """5) FBX para Mixamo: solo la malla, Y arriba y -Z adelante (el avatar mira a +Z), escala
    horneada (1.70 m llegan como 1.70 m) y la textura copiada DENTRO del archivo."""
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.ops.export_scene.fbx(
        filepath=ruta,
        use_selection=True,
        object_types={"MESH"},
        axis_forward="-Z",
        axis_up="Y",
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_ALL",
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        bake_anim=False,
        path_mode="COPY",
        embed_textures=True,
    )


def verificar_fbx(ruta):
    """6) Relee el FBX en una escena vacía y mide lo que realmente quedó en el archivo."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=ruta)
    mallas = [o for o in bpy.data.objects if o.type == "MESH"]
    obj = mallas[0]
    mn, mx = caja(obj)
    imagenes = [(im.name, tuple(im.size)) for im in bpy.data.images if im.size[0] > 0]
    return {
        "mallas": len(mallas),
        "triangulos": contar_triangulos(obj),
        "alto_m": round(mx.z - mn.z, 4),
        "pies_z": round(mn.z, 4),
        "centro_xy": (round((mn.x + mx.x) / 2, 4), round((mn.y + mx.y) / 2, 4)),
        "texturas": imagenes,
        "uv": [u.name for u in obj.data.uv_layers],
    }


def vista_previa(ruta_png, altura):
    """7) Render de frente y de perfil (Workbench con la textura) unidos en un solo PNG.
    Frente: cámara en -Y mirando a +Y (la vista Frente de Blender). Perfil: cámara en +X
    mirando a -X; en esa imagen el avatar debe mirar hacia la IZQUIERDA (hacia -Y)."""
    import numpy as np  # viene con Blender

    escena = bpy.context.scene
    escena.render.engine = "BLENDER_WORKBENCH"
    escena.display.shading.light = "STUDIO"
    escena.display.shading.color_type = "TEXTURE"
    escena.render.resolution_x, escena.render.resolution_y = 600, 1000
    escena.render.image_settings.file_format = "PNG"
    mundo = bpy.data.worlds.new("fondo")
    mundo.color = (0.85, 0.85, 0.85)
    escena.world = mundo

    cam_datos = bpy.data.cameras.new("camara")
    cam_datos.type = "ORTHO"
    cam_datos.ortho_scale = altura * 1.1
    cam = bpy.data.objects.new("camara", cam_datos)
    escena.collection.objects.link(cam)
    escena.camera = cam

    tomas = {"frente": ((0.0, -5.0, altura / 2), (math.radians(90), 0.0, 0.0)),
             "perfil": ((5.0, 0.0, altura / 2), (math.radians(90), 0.0, math.radians(90)))}
    pixeles = []
    for nombre, (pos, rot) in tomas.items():
        cam.location, cam.rotation_euler = pos, rot
        temporal = ruta_png.replace(".png", f"_{nombre}.png")
        escena.render.filepath = temporal
        bpy.ops.render.render(write_still=True)
        img = bpy.data.images.load(temporal)
        arr = np.empty(img.size[0] * img.size[1] * 4, dtype=np.float32)
        img.pixels.foreach_get(arr)
        pixeles.append(arr.reshape(img.size[1], img.size[0], 4))
        bpy.data.images.remove(img)
        os.remove(temporal)
    junto = np.concatenate(pixeles, axis=1)  # frente | perfil
    final = bpy.data.images.new("vista_previa", junto.shape[1], junto.shape[0], alpha=True)
    final.pixels.foreach_set(junto.ravel())
    final.filepath_raw = ruta_png
    final.file_format = "PNG"
    final.save()


# ---------------------------------------------------------------------------------------------
def main():
    a = leer_argumentos()
    entrada = ruta_entrada(a.config, a.avatar)
    carpeta = os.path.dirname(entrada)
    fbx = os.path.join(carpeta, f"{a.avatar}_mixamo.fbx")
    png = os.path.join(carpeta, f"{a.avatar}_vista_previa.png")

    obj = importar_una_malla(entrada)
    tris_antes, tris_despues = reducir_malla(obj, a.triangulos)
    alto_original, s = escalar_y_ubicar(obj, a.altura, a.girar)
    mn, mx = caja(obj)
    ancho = mx.x - mn.x
    texturas = reducir_textura(obj, a.textura, carpeta, a.avatar)
    vista_previa(png, a.altura)
    exportar_fbx(obj, fbx)
    v = verificar_fbx(fbx)

    print("\n===== preparar_avatar =====")
    print(f"entrada: {entrada}")
    print(f"triangulos: {tris_antes} -> {tris_despues} (objetivo {a.triangulos})")
    print(f"alto original {alto_original:.3f} m, escala x{s:.4f} -> {a.altura:.2f} m; girado {a.girar} grados")
    print(f"caja final: x [{mn.x:.3f}, {mx.x:.3f}]  y [{mn.y:.3f}, {mx.y:.3f}]  z [{mn.z:.3f}, {mx.z:.3f}]")
    # Postura A/T: con los brazos separados el ancho es ~0.6-1.0 de la altura; pegados, ~0.3.
    print(f"ancho/alto = {ancho / a.altura:.2f}" +
          ("  AVISO: brazos posiblemente pegados al cuerpo; Mixamo necesita postura A o T" if ancho / a.altura < 0.4 else ""))
    for nombre, antes, despues, ruta in texturas:
        print(f"textura {nombre}: {antes} -> {despues}  ({ruta})")
    print(f"FBX: {fbx}")
    print(f"vista previa: {png}")
    print(f"verificacion (FBX releido): {v}")


main()
