import json, sys, numpy as np, trimesh, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
from matplotlib.patches import Rectangle
datos = json.load(open("edificio_borrador.json", encoding="utf-8"))
esc = trimesh.load("edificio_borrador.glb")

# --- Planta
fig, ax = plt.subplots(figsize=(17, 8))
for a in datos["ambientes"]:
    x0, z0, x1, z1 = a["rect"]
    ax.add_patch(Rectangle((x0, z0), x1-x0, z1-z0, fc="#eeeeee", ec="#999", lw=0.5))
    ax.text((x0+x1)/2, (z0+z1)/2, a["nombre"], ha="center", va="center", fontsize=8)
for m in datos["muros"]:
    a, b = np.array(m["desde"]), np.array(m["hasta"]); L = np.linalg.norm(b-a); u = (b-a)/L
    col = "#a33" if m["material"] == "ladrillo" else "k"
    cur = 0
    for o in sorted(m["aberturas"], key=lambda o: o["pos"]):
        if o["y0"] == 0:   # vano que llega al piso: se ve como hueco en planta
            p, q = a+u*cur, a+u*o["pos"]; ax.plot([p[0], q[0]], [p[1], q[1]], col, lw=2.5)
            cur = o["pos"]+o["ancho"]
    p, q = a+u*cur, b; ax.plot([p[0], q[0]], [p[1], q[1]], col, lw=2.5)
for e in datos["escaleras"]:
    x0, z0 = e["inicio"]; dx, dz = e["direccion"]; Lr = e["peldanos"]*e["huella"]; w = e["ancho"]
    if dx != 0:
        xs = sorted([x0, x0+dx*Lr]); r = (xs[0], z0-w/2, xs[1]-xs[0], w); h = "||"
    else:
        zs = sorted([z0, z0+dz*Lr]); r = (x0-w/2, zs[0], w, zs[1]-zs[0]); h = "--"
    ax.add_patch(Rectangle(r[:2], r[2], r[3], fc="#cde", ec="b", hatch=h))
    ax.text(r[0]+r[2]/2, r[1]+r[3]/2, e["nombre"]+"\n(SALIDA)", ha="center", va="center", fontsize=6, color="b")
for o in datos["obstaculos"]:
    (cx, cz), (sx, _, sz) = o["centro"], o["tam"]
    ax.add_patch(Rectangle((cx-sx/2, cz-sz/2), sx, sz, fc="orange", ec="k", lw=0.5))
for t in datos.get("tarimas", []):
    ax.add_patch(plt.Polygon(t["poligono"], fc="#bbb", ec="k", lw=0.5))
for m in datos.get("mobiliario", []):
    ax.plot(*m["pos"], "s" if m["tipo"] == "carpeta" else "D", ms=2 if m["tipo"] == "carpeta" else 4, color="#963")
for c in datos["columnas"]:
    (cx, cz), l = c["centro"], c["lado"]
    ax.add_patch(Rectangle((cx-l/2, cz-l/2), l, l, fc="gray"))
ax.set_aspect("equal"); ax.set_xlim(-6, 54); ax.set_ylim(-11, 11); ax.invert_yaxis()
ax.set_xlabel("X (m) - a lo largo del pasillo"); ax.set_ylabel("Z (m)")
ax.set_title("BORRADOR v8 - Planta piso 3 - escala 21.33 px/m (pasillo 3.75 m con wincha)"); ax.grid(alpha=0.2)
plt.tight_layout(); plt.savefig("vista_planta.png", dpi=110)

# --- 3D (sin techo)
fig = plt.figure(figsize=(14, 8)); ax = fig.add_subplot(111, projection="3d")
def dibujar_3d(ax, solo=None):
    """Dibuja cada NODO con malla (no cada malla): así salen todas las instancias del mobiliario."""
    todos, colores = [], []
    for nodo in esc.graph.nodes_geometry:
        T, nombre = esc.graph[nodo]
        g = esc.geometry[nombre]
        try: c = np.array(g.visual.material.baseColorFactor)/255.0 if np.max(g.visual.material.baseColorFactor) > 1 else np.array(g.visual.material.baseColorFactor)
        except Exception: c = np.array([.7, .7, .7, 1])
        v = trimesh.transform_points(g.vertices, T)
        if solo and not nodo.endswith(solo): continue
        tris = v[g.faces][:, :, [0, 2, 1]]   # (x, z, y) para que Y sea "arriba" en matplotlib
        todos.extend(tris); colores.extend([c] * len(tris))
    # Una sola colección: matplotlib ordena todos los triángulos juntos por profundidad.
    ax.add_collection3d(Poly3DCollection(todos, facecolors=colores, edgecolor=(0, 0, 0, 0.08), linewidths=0.2))
dibujar_3d(ax)
ax.set_xlim(-6, 54); ax.set_ylim(-11, 11); ax.set_zlim(0, 10)
ax.set_box_aspect((60, 22, 10)); ax.view_init(elev=38, azim=-62); ax.set_axis_off()
ax.set_title("BORRADOR v8 3D - Escuela de Informática UNT, pisos 1-3 (sin techo)")
plt.tight_layout(); plt.savefig("vista_3d.png", dpi=110)

# --- 3D de cerca: Info2 (desde el fondo del aula hacia la pizarra)
fig = plt.figure(figsize=(12, 8)); ax = fig.add_subplot(111, projection="3d")
# Solo el piso del aula, la tarima y el mobiliario de Info2 (los muros taparían la vista)
dibujar_3d(ax, solo=tuple(f"{n}_{m}" for n in ["Tarima_Info2"] for m in ["granito"]) +
           tuple(f"_Info2{r}_{m}" for r in [""] + [f"_{f}_{k}" for f in range(1, 7) for k in range(1, 8)]
                 for m in ["crema", "metal", "reja", "madera", "negro"]))
ax.set_xlim(14, 22.7); ax.set_ylim(1.9, 9.6); ax.set_zlim(5.9, 7.4)
ax.set_box_aspect((8.7, 7.7, 1.5)); ax.view_init(elev=28, azim=-125); ax.set_axis_off()
ax.set_title("Info2: tarima, escritorio del profesor y carpetas")
plt.tight_layout(); plt.savefig("vista_aula.png", dpi=110)
print("ok")
