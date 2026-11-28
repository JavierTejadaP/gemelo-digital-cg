"""Dibuja el .glb del edificio con Blender desde varias cámaras, para comparar con cuadros de video.
Uso: blender -b -P render_vistas.py -- modelo.glb vistas.json carpeta_salida
vistas.json: [{"nombre", "ojo": [x,y,z], "mira": [x,y,z], "fov_v": grados, "ancho", "alto"}]
Coordenadas del MODELO (glTF, Y arriba). Blender usa Z arriba: (x, y, z) -> (x, -z, y)."""
import sys, json, math, os
import bpy
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
glb, vistas_json, salida = args
os.makedirs(salida, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)

def b(p):
    return Vector((p[0], -p[2], p[1]))

esc = bpy.context.scene
for motor in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
    try:
        esc.render.engine = motor
        break
    except TypeError:
        pass
mundo = bpy.data.worlds.new("Cielo")
mundo.use_nodes = True
fondo = mundo.node_tree.nodes["Background"]
fondo.inputs[0].default_value = (0.85, 0.87, 0.90, 1.0)
fondo.inputs[1].default_value = 0.35
esc.world = mundo
sol = bpy.data.objects.new("Sol", bpy.data.lights.new("Sol", "SUN"))
sol.data.energy = 0.8
sol.rotation_euler = (math.radians(40), math.radians(15), math.radians(30))
esc.collection.objects.link(sol)
# luces de techo en el pasillo y aulas del 3er piso (y = 6 + 2.9)
for x in range(2, 50, 4):
    for z in (-6, 0, 6):
        l = bpy.data.objects.new(f"L{x}_{z}", bpy.data.lights.new(f"L{x}_{z}", "AREA"))
        l.data.energy = 25
        l.data.size = 1.2
        l.data.use_shadow = False
        l.location = b([x, 8.8, z])
        esc.collection.objects.link(l)
try:
    esc.view_settings.view_transform = "Standard"
except Exception:
    pass

cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
esc.collection.objects.link(cam)
esc.camera = cam
for v in json.load(open(vistas_json, encoding="utf-8")):
    esc.render.resolution_x, esc.render.resolution_y = v["ancho"], v["alto"]
    cam.data.sensor_fit = "VERTICAL"
    cam.data.angle = math.radians(v["fov_v"])
    cam.data.clip_start = 0.05
    ojo, mira = b(v["ojo"]), b(v["mira"])
    cam.location = ojo
    cam.rotation_euler = (mira - ojo).to_track_quat("-Z", "Y").to_euler()
    esc.render.filepath = os.path.join(salida, v["nombre"] + ".png")
    bpy.ops.render.render(write_still=True)
    print("vista", v["nombre"])
