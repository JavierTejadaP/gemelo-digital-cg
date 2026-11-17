"""
Funciones compartidas por los scripts de avatares (se ejecutan DENTRO de Blender, modo background).

Sistemas de coordenadas:
  - Blender: Z arriba; el avatar mira a -Y (su vista "Frente"); su izquierda es +X.
  - Curso / glTF / motor: Y arriba; el avatar mira a +Z; su izquierda es +X.
  Paso de Blender al curso: (x, y, z) -> (x, z, -y). Del curso a Blender: (x, y, z) -> (x, -z, y).
  Es la misma conversión que hace el exportador glTF de Blender.
"""
import argparse
import json
import os
import sys

import bpy
from mathutils import Vector

RAIZ_REPO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))


def argumentos(descripcion, agregar=None):
    """Parámetros comunes (--avatar, --config) más los que agregue cada script."""
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    p = argparse.ArgumentParser(description=descripcion)
    p.add_argument("--avatar", required=True, help="nombre del avatar en config_local.json (ej. charlie)")
    p.add_argument("--config", default=os.path.join(RAIZ_REPO, "config_local.json"))
    if agregar:
        agregar(p)
    return p.parse_args(argv)


def rutas(a):
    """Rutas del avatar. Todo lo generado queda en la carpeta PRIVADA del .glb de entrada."""
    with open(a.config, encoding="utf-8") as f:
        entrada = json.load(f)["avatares"][a.avatar]["entrada"]
    carpeta = os.path.dirname(entrada)
    base = os.path.join(carpeta, a.avatar)
    return {
        "entrada": entrada,
        "carpeta": carpeta,
        "preparado": base + "_preparado.blend",
        "esqueleto": base + "_esqueleto.blend",
        "rig_blend": base + "_rig.blend",
        "rig_glb": base + "_rig.glb",
        "articulaciones": os.path.join(carpeta, f"articulaciones_{a.avatar}.json"),
        "vista_preparado": base + "_vista_previa.png",
        "vista_esqueleto": base + "_vista_esqueleto.png",
        "vista_animaciones": base + "_vista_animaciones.png",
    }


def blender_a_curso(v):
    return [round(v[0], 4), round(v[2], 4), round(-v[1], 4)]


def curso_a_blender(v):
    return Vector((v[0], -v[2], v[1]))


def caja(obj):
    """Mínimo y máximo de la caja del objeto en MUNDO (Blender)."""
    esquinas = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    mn = Vector((min(p.x for p in esquinas), min(p.y for p in esquinas), min(p.z for p in esquinas)))
    mx = Vector((max(p.x for p in esquinas), max(p.y for p in esquinas), max(p.z for p in esquinas)))
    return mn, mx


def malla_avatar():
    return next(o for o in bpy.data.objects if o.type == "MESH" and o.name == "avatar")


def preparar_render(color_tipo="TEXTURE", xray=0.0):
    """Workbench (rápido, sin luces que configurar) con fondo gris claro."""
    import math  # noqa: F401
    e = bpy.context.scene
    e.render.engine = "BLENDER_WORKBENCH"
    e.display.shading.light = "STUDIO"
    e.display.shading.color_type = color_tipo
    e.display.shading.show_xray = xray > 0.0
    if xray > 0.0:
        e.display.shading.xray_alpha = xray
    e.render.resolution_x, e.render.resolution_y = 600, 1000
    e.render.image_settings.file_format = "PNG"
    if e.world is None:
        e.world = bpy.data.worlds.new("fondo")
    e.world.color = (0.85, 0.85, 0.85)


def camara_ortografica(altura):
    e = bpy.context.scene
    datos = bpy.data.cameras.new("camara_vista")
    datos.type = "ORTHO"
    datos.ortho_scale = altura * 1.15
    cam = bpy.data.objects.new("camara_vista", datos)
    e.collection.objects.link(cam)
    e.camera = cam
    return cam


def render_paneles(cam, tomas, ruta_png, antes_de_cada=None):
    """Renderiza cada toma (pos, rot de la cámara) y las une de izquierda a derecha en un PNG.
    antes_de_cada(i): opcional, para cambiar la pose antes de cada toma."""
    import numpy as np  # viene con Blender

    e = bpy.context.scene
    paneles = []
    for i, (pos, rot) in enumerate(tomas):
        if antes_de_cada:
            antes_de_cada(i)
        cam.location, cam.rotation_euler = pos, rot
        temporal = ruta_png.replace(".png", f"_{i}.png")
        e.render.filepath = temporal
        bpy.ops.render.render(write_still=True)
        img = bpy.data.images.load(temporal)
        arr = np.empty(img.size[0] * img.size[1] * 4, dtype=np.float32)
        img.pixels.foreach_get(arr)
        paneles.append(arr.reshape(img.size[1], img.size[0], 4))
        bpy.data.images.remove(img)
        os.remove(temporal)
    junto = np.concatenate(paneles, axis=1)
    final = bpy.data.images.new("vista", junto.shape[1], junto.shape[0], alpha=True)
    final.pixels.foreach_set(junto.ravel())
    final.filepath_raw = ruta_png
    final.file_format = "PNG"
    final.save()
    bpy.data.images.remove(final)
