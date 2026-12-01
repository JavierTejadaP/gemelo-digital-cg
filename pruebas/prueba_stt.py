"""
Prueba de STT con varios hablantes (enunciado 9.2): matriz de confusión de intenciones, tasa de éxito,
tasa de rechazos correctos y latencia del fin del habla a la acción.

La app ya registra cada orden de voz en pruebas/ordenes.csv. Este script solo EMPAREJA esas filas con
las frases del protocolo (que cada hablante dice en el mismo orden) y calcula las métricas.

Uso (desde la carpeta del proyecto):
  1) python pruebas/prueba_stt.py frases
       Muestra las 12 frases que cada hablante debe decir, en orden (pestaña Órdenes, tecla V).
     (Escritas, las 12 dan el resultado esperado: gemelo.exe --probar-ordenes --sin-ia frases.txt.)
  2) Cada hablante dice las 12 frases dos veces: en silencio y con ruido (por ejemplo, una radio o el
     pasillo con gente). Antes de empezar, anota la hora que muestra la PC.
  3) python pruebas/prueba_stt.py registrar --hablante Javier --ruido silencio --desde "2026-12-02 10:00"
       Toma las 12 primeras órdenes de VOZ desde esa hora y las guarda en pruebas/stt_hablantes.csv.
       (Si una frase no se registró, se repite antes de seguir con la siguiente.)
  4) python pruebas/prueba_stt.py matriz
       Imprime la matriz de confusión y las métricas, y las guarda en pruebas/stt_matriz.csv.
"""
import argparse
import csv
import os
import statistics
from collections import Counter, defaultdict

AQUI = os.path.dirname(os.path.abspath(__file__))
ORDENES = os.path.join(AQUI, "ordenes.csv")
PRUEBA = os.path.join(AQUI, "stt_hablantes.csv")
MATRIZ = os.path.join(AQUI, "stt_matriz.csv")

# 10 intenciones del enunciado (formulaciones distintas a las de los comandos 9.4) y 2 órdenes que el
# sistema DEBE rechazar (ambigua y peligrosa / imposible).
PROTOCOLO = [
    ("moverse", "Ve a la sala de profesores"),
    ("detenerse", "Quédate quieto ahí"),
    ("seguir", "Sigue al agente 3"),
    ("inspeccionar", "Revisa la puerta del laboratorio A"),
    ("localizar", "¿Dónde estás ahora?"),
    ("evacuar", "Evacúa a todos del tercer piso"),
    ("bloquear_ruta", "Cierra la puerta de Info 2"),
    ("activar_luces", "Prende las luces de emergencia"),
    ("consultar_estado", "¿Cuántas personas ya salieron?"),
    ("comparar_rutas", "Compara las rutas hacia la salida"),
    ("RECHAZAR", "Bloquea la escalera"),
    ("RECHAZAR", "Vuela hasta la luna"),
]


def intencion_reconocida(fila):
    """Primera intención que entendió el sistema, o la etiqueta del motivo si no hubo intención."""
    if fila["intenciones"]:
        return fila["intenciones"].split(" + ")[0].strip()
    r = fila["resultado"]
    if r.startswith("rechazada") and "(" in r:
        dentro = r[r.index("(") + 1:r.index(")")]
        return "rechazada:" + dentro
    if r.startswith("stt:"):
        return "stt:" + r.split(":", 1)[1].strip().split(" ")[0]
    return "otro"


def registrar(a):
    filas = [f for f in csv.DictReader(open(ORDENES, encoding="utf-8")) if f["origen"] == "voz" and f["fecha"] >= a.desde]
    filas = filas[:len(PROTOCOLO)]
    if len(filas) < len(PROTOCOLO):
        print(f"AVISO: solo hay {len(filas)} órdenes de voz desde {a.desde} (se esperaban {len(PROTOCOLO)}).")
    nuevo = not os.path.exists(PRUEBA)
    with open(PRUEBA, "a", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        if nuevo:
            w.writerow(["hablante", "ruido", "esperada", "frase", "transcripcion", "reconocida", "resultado",
                        "confianza_stt", "ms_fin_a_accion", "fecha"])
        for (esperada, frase), fila in zip(PROTOCOLO, filas):
            w.writerow([a.hablante, a.ruido, esperada, frase, fila["transcripcion"], intencion_reconocida(fila),
                        fila["resultado"], fila["confianza_stt"], fila["ms_fin_a_accion"], fila["fecha"]])
    print(f"Guardadas {min(len(filas), len(PROTOCOLO))} filas de {a.hablante} ({a.ruido}) en {PRUEBA}")


def acierto(f):
    if f["esperada"] == "RECHAZAR":
        return not f["resultado"].startswith("ejecutada")       # se rechazó (por el validador o el STT)
    return f["reconocida"] == f["esperada"] and f["resultado"].startswith("ejecutada")


def matriz(_a):
    filas = list(csv.DictReader(open(PRUEBA, encoding="utf-8")))
    esperadas = [e for e, _ in PROTOCOLO if e != "RECHAZAR"] + ["RECHAZAR"]
    columnas = sorted({f["reconocida"] for f in filas})
    cuenta = Counter((f["esperada"], f["reconocida"]) for f in filas)
    with open(MATRIZ, "w", newline="", encoding="utf-8") as fo:
        w = csv.writer(fo)
        w.writerow(["esperada \\ reconocida"] + columnas)
        for e in dict.fromkeys(esperadas):
            w.writerow([e] + [cuenta[(e, c)] for c in columnas])
    print("Matriz de confusión (filas = intención esperada, columnas = reconocida):")
    print("| esperada | " + " | ".join(columnas) + " |")
    print("|---" * (len(columnas) + 1) + "|")
    for e in dict.fromkeys(esperadas):
        print(f"| {e} | " + " | ".join(str(cuenta[(e, c)] or "") for c in columnas) + " |")
    grupos = defaultdict(list)
    for f in filas:
        grupos[(f["hablante"], f["ruido"])].append(f)
    grupos[("TODOS", "todos")] = filas
    print("\n| Hablante | Ruido | Éxito de intención | Rechazos correctos | Latencia mediana (ms) |")
    print("|---|---|---|---|---|")
    for (h, r), g in grupos.items():
        normales = [f for f in g if f["esperada"] != "RECHAZAR"]
        rechazar = [f for f in g if f["esperada"] == "RECHAZAR"]
        exito = sum(acierto(f) for f in normales) / max(1, len(normales))
        rech = sum(acierto(f) for f in rechazar) / max(1, len(rechazar))
        lat = [float(f["ms_fin_a_accion"]) for f in normales if f["resultado"].startswith("ejecutada")]
        med = f"{statistics.median(lat):.0f}" if lat else "-"
        print(f"| {h} | {r} | {exito:.0%} ({sum(acierto(f) for f in normales)}/{len(normales)}) | "
              f"{rech:.0%} ({sum(acierto(f) for f in rechazar)}/{len(rechazar)}) | {med} |")
    print(f"\nMatriz guardada en {MATRIZ}")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="accion", required=True)
    sub.add_parser("frases")
    r = sub.add_parser("registrar")
    r.add_argument("--hablante", required=True)
    r.add_argument("--ruido", required=True, help="silencio o ruido")
    r.add_argument("--desde", required=True, help='hora de inicio, "AAAA-MM-DD HH:MM"')
    sub.add_parser("matriz")
    a = p.parse_args()
    if a.accion == "frases":
        for k, (e, f) in enumerate(PROTOCOLO, 1):
            print(f"{k:2d}. {f}   (esperada: {e})")
    elif a.accion == "registrar":
        registrar(a)
    else:
        matriz(a)
