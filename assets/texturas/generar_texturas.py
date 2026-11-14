"""Genera las texturas del proyecto (procedurales, sin imágenes de terceros).

    python assets/texturas/generar_texturas.py

Crea baldosa.png (piso: 2x2 baldosas con junta, pensada para repetirse con GL_REPEAT)
y caja.png (cubos: madera clara con marco y diagonal). Solo usa la biblioteca estándar:
el PNG se arma a mano (firma + chunks IHDR, IDAT comprimido con zlib, IEND).
"""
import math
import os
import random
import struct
import zlib

TAM = 256  # píxeles por lado


def guardar_png(ruta, pixeles):
    """pixeles: lista de filas; cada fila, lista de (r, g, b) con valores 0..255."""
    def chunk(tipo, datos):
        c = struct.pack(">I", len(datos)) + tipo + datos
        return c + struct.pack(">I", zlib.crc32(tipo + datos) & 0xFFFFFFFF)

    crudo = b"".join(b"\x00" + bytes(v for p in fila for v in p) for fila in pixeles)  # filtro 0 por fila
    ihdr = struct.pack(">IIBBBBB", TAM, TAM, 8, 2, 0, 0, 0)  # 8 bits, RGB
    with open(ruta, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) +
                chunk(b"IDAT", zlib.compress(crudo, 9)) + chunk(b"IEND", b""))


def a_byte(c):
    return tuple(max(0, min(255, int(v * 255))) for v in c)


def baldosa():
    rnd = random.Random(1)
    junta, mitad = 6, TAM // 2
    filas = []
    for y in range(TAM):
        fila = []
        for x in range(TAM):
            # Junta en los bordes de cada baldosa (mitad a cada lado, para que empalme al repetir).
            if x % mitad < junta // 2 or x % mitad >= mitad - junta // 2 or \
               y % mitad < junta // 2 or y % mitad >= mitad - junta // 2:
                base = (0.35, 0.35, 0.36)
            elif (x // mitad + y // mitad) % 2 == 0:
                base = (0.86, 0.83, 0.76)
            else:
                base = (0.74, 0.71, 0.65)
            ruido = (rnd.random() - 0.5) * 0.06
            fila.append(a_byte(tuple(v + ruido for v in base)))
        filas.append(fila)
    return filas


def caja():
    rnd = random.Random(2)
    marco, tabla = 20, 32
    filas = []
    for y in range(TAM):
        fila = []
        for x in range(TAM):
            veta = 0.05 * math.sin(x * 0.15 + 3.0 * math.sin(y * 0.05)) + (rnd.random() - 0.5) * 0.04
            madera = (0.88 + veta, 0.74 + veta, 0.52 + veta)
            oscura = (0.58 + veta, 0.43 + veta, 0.27 + veta)
            en_marco = x < marco or x >= TAM - marco or y < marco or y >= TAM - marco
            en_diagonal = abs(x - y) < 10
            separacion = y % tabla == 0  # línea entre tablas
            if en_marco or en_diagonal:
                c = oscura
            elif separacion:
                c = tuple(v * 0.7 for v in madera)
            else:
                c = madera
            fila.append(a_byte(c))
        filas.append(fila)
    return filas


if __name__ == "__main__":
    carpeta = os.path.dirname(os.path.abspath(__file__))
    guardar_png(os.path.join(carpeta, "baldosa.png"), baldosa())
    guardar_png(os.path.join(carpeta, "caja.png"), caja())
    print("Texturas generadas en", carpeta)
