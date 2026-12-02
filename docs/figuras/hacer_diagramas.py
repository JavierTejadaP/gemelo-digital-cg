"""Dibuja los diagramas del informe técnico (PNG en esta carpeta).

Uso: python docs/figuras/hacer_diagramas.py
Solo usa matplotlib: cajas con texto y flechas entre ellas.
"""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

AQUI = os.path.dirname(os.path.abspath(__file__))
plt.rcParams["font.family"] = "Times New Roman"

# Colores por tipo de módulo
AZUL, VERDE, NARANJA, MORADO, GRIS, ROJO = "#dbe8f6", "#dcefdc", "#fde7cf", "#e9e0f3", "#eeeeee", "#f8d9d9"
BORDE = "#33475b"


def lienzo(ancho, alto):
    fig, ax = plt.subplots(figsize=(ancho, alto), dpi=200)
    ax.set_xlim(0, ancho * 10)
    ax.set_ylim(0, alto * 10)
    ax.axis("off")
    return fig, ax


def caja(ax, x, y, w, h, titulo, texto="", color=AZUL, negrita=True, tam=11):
    """Caja con esquina redondeada; (x, y) es la esquina inferior izquierda."""
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0.25,rounding_size=0.8",
                                fc=color, ec=BORDE, lw=1.3))
    if texto:
        ax.text(x + w / 2, y + h * 0.68, titulo, ha="center", va="center", fontsize=tam,
                weight="bold" if negrita else "normal")
        ax.text(x + w / 2, y + h * 0.30, texto, ha="center", va="center", fontsize=tam - 2.5, color="#222")
    else:
        ax.text(x + w / 2, y + h / 2, titulo, ha="center", va="center", fontsize=tam,
                weight="bold" if negrita else "normal")
    return (x, y, w, h)


def borde(c, lado):
    x, y, w, h = c
    return {"izq": (x, y + h / 2), "der": (x + w, y + h / 2),
            "arr": (x + w / 2, y + h), "aba": (x + w / 2, y)}[lado]


def flecha(ax, a, b, texto="", curva=0.0, color=BORDE, desplaza=(0, 1.2)):
    ax.annotate("", xy=b, xytext=a,
                arrowprops=dict(arrowstyle="-|>", color=color, lw=1.4, mutation_scale=13,
                                shrinkA=2, shrinkB=2, connectionstyle=f"arc3,rad={curva}"))
    if texto:
        mx, my = (a[0] + b[0]) / 2 + desplaza[0], (a[1] + b[1]) / 2 + desplaza[1]
        ax.text(mx, my, texto, ha="center", va="center", fontsize=8.5, style="italic", color="#333",
                bbox=dict(fc="white", ec="none", pad=0.6))


def zona(ax, x, y, w, h, titulo, color):
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0.3,rounding_size=1.5",
                                fc=color, ec="#999", lw=1.0, ls="--", alpha=0.45))
    ax.text(x + 1.2, y + h - 1.6, titulo, ha="left", va="center", fontsize=10.5, weight="bold", color="#444")


def guardar(fig, nombre):
    fig.savefig(os.path.join(AQUI, nombre), bbox_inches="tight", pad_inches=0.15, facecolor="white")
    plt.close(fig)


# 1) Arquitectura: módulos e hilos -------------------------------------------------------------
def arquitectura():
    fig, ax = lienzo(16, 9.4)
    zona(ax, 1, 48, 46, 44, "Hilo de voz (no bloquea el render)", "#f3f7fb")
    zona(ax, 51, 2, 108, 90, "Hilo principal (bucle de la aplicación)", "#f6faf5")

    mic = caja(ax, 4, 74, 18, 11, "audio", "miniaudio, turno por energía", AZUL)
    stt = caja(ax, 26, 74, 18, 11, "stt (ISTT)", "whisper.cpp / prueba", AZUL)
    ia = caja(ax, 4, 54, 18, 12, "ia (IIA)", "intérprete local / Ollama\n→ solo JSON", MORADO)
    val = caja(ax, 26, 54, 18, 12, "VALIDADOR", "esquema, nombres,\nrutas, confianza", ROJO)
    flecha(ax, borde(mic, "der"), borde(stt, "izq"), "audio")
    flecha(ax, borde(stt, "aba"), borde(ia, "arr"), "texto", curva=0.0)
    flecha(ax, borde(ia, "der"), borde(val, "izq"), "JSON")

    ent = caja(ax, 56, 76, 40, 9, "Entrada: teclado, mouse y paneles (ImGui)", color=GRIS, tam=10.5)
    cola = caja(ax, 62, 56, 28, 11, "COLA DE COMANDOS", "mismos comandos para todos (mutex)", NARANJA)
    flecha(ax, borde(ent, "aba"), borde(cola, "arr"), "comandos")
    flecha(ax, borde(val, "der"), borde(cola, "izq"), "orden validada", desplaza=(0, 1.6))

    sim = caja(ax, 62, 33, 28, 13, "simulación (paso fijo 1/60 s)", "agentes, incendio, sismo,\ncolisiones", VERDE)
    nav = caja(ax, 102, 33, 26, 13, "navegación", "grafo, A*, Dijkstra", VERDE)
    met = caja(ax, 132, 33, 15, 13, "métricas", "CSV", GRIS)
    flecha(ax, borde(cola, "aba"), borde(sim, "arr"), "cada paso")
    flecha(ax, (90, 41.5), (102, 41.5), "pide ruta", desplaza=(0, 1.5))
    flecha(ax, (102, 37), (90, 37), "ruta", desplaza=(0, -1.5))
    flecha(ax, borde(nav, "der"), borde(met, "izq"))

    resp = caja(ax, 104, 58, 24, 11, "respuesta", "texto con datos del motor", AZUL)
    tts = caja(ax, 134, 58, 21, 11, "tts (ITTS)", "Piper + visemas", AZUL)
    flecha(ax, (88, 46), borde(resp, "izq"), "estado", curva=-0.25, desplaza=(2, 0))
    flecha(ax, borde(resp, "der"), borde(tts, "izq"))

    ren = caja(ax, 56, 6, 99, 15, "render (a los FPS de la GPU)",
               "escena (grafo de escena, BVH) · animación (skinning, visemas) · luces y sombras · shaders GLSL propios",
               MORADO)
    flecha(ax, borde(sim, "aba"), (76, 21), "estado")
    flecha(ax, (152, 58), (152, 21), "boca", desplaza=(0, 0))
    guardar(fig, "fig_arquitectura.png")


# 2) Pipeline de transformaciones -------------------------------------------------------------
def pipeline():
    fig, ax = lienzo(16, 3.4)
    etapas = [("local / objeto", "p_local"), ("mundo / escena", "p_mundo"), ("vista / ojo", "p_vista"),
              ("recorte", "p_clip"), ("NDC", "p_ndc"), ("viewport / ventana", "(x, y) píxel")]
    mats = ["M = M_padre · M_local", "V = (cámara)⁻¹\nlookAt", "P\nperspectiva / orto", "÷ w_clip", "viewport"]
    colores = [AZUL, VERDE, NARANJA, MORADO, ROJO, GRIS]
    cajas = []
    for k, (t, p) in enumerate(etapas):
        cajas.append(caja(ax, 2 + k * 26.5, 8, 21, 13, t, p, colores[k], tam=11))
    for k, m in enumerate(mats):
        flecha(ax, borde(cajas[k], "der"), borde(cajas[k + 1], "izq"))
        ax.text(25.75 + k * 26.5, 27.5, m, ha="center", va="center", fontsize=9.5, style="italic", color="#333")
    ax.text(80, 3, "p_clip = P · V · M · p_local   (mano derecha, vectores columna, se multiplica por la izquierda)",
            ha="center", fontsize=10.5, style="italic")
    guardar(fig, "fig_pipeline.png")


# 3) Una orden por voz, de principio a fin ---------------------------------------------------
def orden_voz():
    fig, ax = lienzo(16, 6.2)
    pasos = [("micrófono", "turno por energía\n0.8 s de silencio", AZUL),
             ("whisper.cpp", "texto + confianza\n(~2 s)", AZUL),
             ("intérprete", "local primero;\nOllama si hace falta", MORADO),
             ("validador", "esquema, lugares,\nrutas, confianza", ROJO),
             ("motor", "cola → simulación\n→ A* / Dijkstra", VERDE),
             ("respuesta", "Piper + visemas\nlabios sincronizados", NARANJA)]
    cs = []
    for k, (t, s, c) in enumerate(pasos):
        cs.append(caja(ax, 2 + k * 26.5, 34, 21, 18, t, s, c, tam=11.5))
    for k in range(5):
        flecha(ax, borde(cs[k], "der"), borde(cs[k + 1], "izq"))
    rech = caja(ax, 50, 4, 60, 15, "No se ejecuta nada",
                "confianza baja → pregunta «¿Quisiste decir…?»\nlugar dudoso → pide aclaración", GRIS, tam=11)
    flecha(ax, borde(cs[1], "aba"), (66, 19), "confianza < 0.8", curva=0.15, desplaza=(-4, 0))
    flecha(ax, borde(cs[3], "aba"), (94, 19), "orden inválida", curva=-0.15, desplaza=(4, 0))
    ax.text(80, 57, "La IA solo devuelve JSON con intención y parámetros: posiciones, rutas y tiempos los calcula el motor.",
            ha="center", fontsize=10.5, style="italic")
    guardar(fig, "fig_orden_voz.png")


# 4) El edificio descrito en datos ------------------------------------------------------------
def edificio():
    fig, ax = lienzo(16, 3.4)
    fuentes = caja(ax, 2, 7, 27, 18, "Fuentes de campo", "planos de evacuación, wincha,\n990 fotos y videos", GRIS, tam=11)
    scripts = caja(ax, 36, 7, 27, 18, "armar_json.py\npisos12.py", "", AZUL, tam=11)
    js = caja(ax, 70, 7, 22, 18, "edificio_borrador.json", "ambientes, muros, puertas,\nmuebles (datos)", VERDE, tam=10.5)
    gen = caja(ax, 99, 7, 24, 18, "generar_edificio.py", "detalles.py: modelos\ninstanciados con T·R_y", AZUL, tam=10.5)
    glb = caja(ax, 130, 7, 27, 18, "edificio_borrador.glb", "3 pisos + azotea\n1733 mallas · 104 366 triángulos", NARANJA, tam=10.5)
    for a, b in [(fuentes, scripts), (scripts, js), (js, gen), (gen, glb)]:
        flecha(ax, borde(a, "der"), borde(b, "izq"))
    ax.text(81, 30, "el mismo JSON arma el grafo de navegación", ha="center", fontsize=9.5, style="italic")
    guardar(fig, "fig_edificio.png")


if __name__ == "__main__":
    arquitectura(); pipeline(); orden_voz(); edificio()
    print("listo")
