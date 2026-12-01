"""
Prueba de STT con varios hablantes (enunciado 9.2): matriz de confusión de intenciones, tasa de éxito,
tasa de rechazos correctos y latencia del fin del habla a la acción.

La app ya registra cada orden de voz en pruebas/ordenes.csv. Este script solo EMPAREJA esas filas con
las frases del protocolo (que cada hablante dice en el mismo orden) y calcula las métricas.

Uso (desde la carpeta del proyecto):
  1) python pruebas/prueba_stt.py frases
       Muestra las 12 frases que cada hablante debe decir, en orden (pestaña Órdenes, tecla V).
     (Escritas, las 12 dan el resultado esperado: gemelo.exe --probar-ordenes --sin-ia frases.txt.)
  2) Cada voluntario usa un código (P1, P2 o P3). Dice las 12 frases una vez en silencio y
     otra con ruido de fondo. Anota hora de inicio y fin de cada bloque (incluidos los segundos).
     Si el avatar pide aclaración, complétala o descártala antes de pasar a la siguiente frase.
  3) python pruebas/prueba_stt.py registrar --hablante P1 --ruido silencio --desde "2026-12-02 10:00:05" --hasta "2026-12-02 10:03:50"
     Guarda un bloque de exactamente 12 filas. Si faltan o sobran filas, no las empareja.
     Usa --ronda antes o --ronda despues para comparar versiones.
  4) python pruebas/prueba_stt.py matriz --ronda despues
       Imprime la matriz de confusión y las métricas, y las guarda en pruebas/stt_matriz.csv.
"""
import argparse
import csv
from datetime import datetime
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


def ruta_ronda(ruta, ronda):
    base, extension = os.path.splitext(ruta)
    return base + "_" + ronda + extension if ronda else ruta


def registrar(a):
    desde = datetime.fromisoformat(a.desde)
    hasta = datetime.fromisoformat(a.hasta) if a.hasta else None
    if hasta and hasta < desde:
        raise SystemExit("--hasta debe ser posterior a --desde.")
    with open(ORDENES, encoding="utf-8", newline="") as f:
        filas = [fila for fila in csv.DictReader(f) if fila["origen"] == "voz" and
                 desde <= datetime.fromisoformat(fila["fecha"]) and
                 (hasta is None or datetime.fromisoformat(fila["fecha"]) <= hasta)]
    if len(filas) != len(PROTOCOLO):
        raise SystemExit(f"Hay {len(filas)} órdenes de voz en el intervalo. Se esperan {len(PROTOCOLO)}. "
                         "Revisa las horas y completa las aclaraciones antes de registrar.")
    ruta = ruta_ronda(PRUEBA, a.ronda)
    nuevo = not os.path.exists(ruta)
    if not nuevo:
        with open(ruta, encoding="utf-8", newline="") as f:
            if any(r["hablante"] == a.hablante and r["ruido"] == a.ruido for r in csv.DictReader(f)):
                raise SystemExit("Ese bloque ya está registrado en esta ronda.")
    with open(ruta, "a", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        if nuevo:
            w.writerow(["hablante", "ruido", "esperada", "frase", "transcripcion", "reconocida", "resultado",
                        "confianza_stt", "ms_fin_a_accion", "fecha"])
        for (esperada, frase), fila in zip(PROTOCOLO, filas):
            w.writerow([a.hablante, a.ruido, esperada, frase, fila["transcripcion"], intencion_reconocida(fila),
                        fila["resultado"], fila["confianza_stt"], fila["ms_fin_a_accion"], fila["fecha"]])
    print(f"Guardadas {len(filas)} filas de {a.hablante} ({a.ruido}) en {ruta}")


def acierto(f):
    if f["esperada"] == "RECHAZAR":
        return not f["resultado"].startswith("ejecutada")       # se rechazó (por el validador o el STT)
    return f["reconocida"] == f["esperada"] and f["resultado"].startswith("ejecutada")


def matriz(a):
    ruta = ruta_ronda(PRUEBA, a.ronda)
    if not os.path.isfile(ruta):
        raise SystemExit("Todavía no hay bloques registrados para esta ronda.")
    with open(ruta, encoding="utf-8", newline="") as f:
        filas = list(csv.DictReader(f))
    salida = ruta_ronda(MATRIZ, a.ronda)
    esperadas = [e for e, _ in PROTOCOLO if e != "RECHAZAR"] + ["RECHAZAR"]
    columnas = sorted({f["reconocida"] for f in filas})
    cuenta = Counter((f["esperada"], f["reconocida"]) for f in filas)
    with open(salida, "w", newline="", encoding="utf-8") as fo:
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
    hablantes = {f["hablante"] for f in filas
                 if (f["hablante"], "silencio") in grupos and (f["hablante"], "ruido") in grupos}
    print(f"\nHablantes con ambas condiciones: {len(hablantes)}/3. Matriz guardada en {salida}")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="accion", required=True)
    sub.add_parser("frases")
    r = sub.add_parser("registrar")
    r.add_argument("--hablante", required=True)
    r.add_argument("--ruido", required=True, choices=("silencio", "ruido"))
    r.add_argument("--desde", required=True, help='hora de inicio, "AAAA-MM-DD HH:MM:SS"')
    r.add_argument("--hasta", help='hora de fin, "AAAA-MM-DD HH:MM:SS"')
    r.add_argument("--ronda", choices=("antes", "despues"))
    m = sub.add_parser("matriz")
    m.add_argument("--ronda", choices=("antes", "despues"))
    a = p.parse_args()
    if a.accion == "frases":
        for k, (e, f) in enumerate(PROTOCOLO, 1):
            print(f"{k:2d}. {f}   (esperada: {e})")
    elif a.accion == "registrar":
        registrar(a)
    else:
        matriz(a)
