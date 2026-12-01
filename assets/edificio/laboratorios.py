"""Equipos representativos de los laboratorios de Física de los niveles 1 y 2."""
from collections import defaultdict
from math import copysign

from geometria import caja, cilindro, tubo

ANCHO, FONDO, ALTURA = 1.50, 0.64, 0.86


def instrumentos(p, clase):
    """Instrumentos en coordenadas locales del tablero, con el frente hacia +Z."""
    y = ALTURA
    if clase == "optica":
        p["gris_oscuro"].append(caja(-.61, y, -.19, .61, y + .035, .23))
        p["aluminio"] += [tubo([-.55, y + .05, z], [.55, y + .05, z], .013) for z in (-.10, .10)]
        for x, color in ((-.41, "rojo"), (-.05, "bidon"), (.29, "blanco")):
            p["negro"].append(caja(x - .06, y + .035, -.12, x + .06, y + .23, .12))
            p[color].append(tubo([x - .067, y + .24, 0], [x + .067, y + .24, 0], .080, 20))
    elif clase == "microscopia":
        for x in (-.35, .35):
            p["blanco"].append(caja(x - .15, y, -.14, x + .15, y + .035, .18))
            p["blanco"].append(tubo([x, y + .035, -.11], [x, y + .33, -.04], .055))
            p["gris_oscuro"].append(caja(x - .10, y + .15, -.07, x + .10, y + .17, .10))
            p["aluminio"].append(cilindro(x, y + .20, .018, .027, .13))
            p["negro"].append(tubo([x, y + .33, -.01], [x, y + .43, .12], .034))
    elif clase == "electronica":
        p["gris_metal"].append(caja(-.55, y, -.21, -.05, y + .29, .07))
        p["pantalla"].append(caja(-.50, y + .067, .07, -.24, y + .25, .075))
        onda = ((-.48, .12), (-.43, .12), (-.40, .21), (-.36, .21), (-.33, .12), (-.26, .12))
        p["hoja"] += [tubo([a, y + b, .082], [c, y + d, .082], .006, 5)
                       for (a, b), (c, d) in zip(onda, onda[1:])]
        for h in (.085, .16, .235):
            p["negro"].append(tubo([-.145, y + h, .07], [-.145, y + h, .105], .024))
        p["azul_oscuro"].append(caja(.06, y, -.03, .52, y + .04, .20))
        p["laton"] += [cilindro(x, y + .04, .08, .012, .025, 8) for x in (.10, .17, .30, .40, .49)]
    elif clase == "materiales":
        p["azul_oscuro"].append(caja(-.62, y, -.22, -.14, y + .16, .17))
        p["aluminio"].append(cilindro(-.38, y + .16, 0, .13, .019))
        p["gris_oscuro"].append(caja(.06, y, -.21, .64, y + .045, .20))
        for x, color in ((.18, "aluminio"), (.34, "laton"), (.50, "barro")):
            p[color].append(cilindro(x, y + .045, 0, .057, .09 + x * .10, 10))
    elif clase == "termica":
        for x, r in ((-.36, .13), (.30, .09)):
            p["aluminio"].append(cilindro(x, y, 0, r, .26))
            p["negro"].append(cilindro(x, y + .26, 0, r + .012, .032))
            p["laton"].append(cilindro(x, y + .29, 0, .01, .19, 8))
        p["rojo"].append(tubo([-.36, y + .23, .13], [.30, y + .19, .10], .009))
    else:
        # Física general: soporte universal, pesas y regla sobre el tablero.
        p["gris_oscuro"].append(caja(-.59, y, -.18, -.20, y + .03, .18))
        p["aluminio"].append(cilindro(-.40, y + .03, 0, .014, .55))
        p["aluminio"].append(tubo([-.40, y + .48, 0], [-.10, y + .48, 0], .012))
        p["laton"].append(cilindro(-.12, y + .26, 0, .056, .19))
        p["madera_clara"].append(caja(.04, y, .08, .61, y + .016, .13))
        p["laton"] += [cilindro(x, y, -.05, .05, .10, 12) for x in (.17, .34, .50)]


def modelo_banco(clase):
    def modelo():
        p = defaultdict(list)
        material = "gris_oscuro" if clase == "optica" else "crema"
        p[material].append(caja(-ANCHO / 2, ALTURA - .04, -FONDO / 2, ANCHO / 2, ALTURA, FONDO / 2))
        for x in (-.68, .68):
            for z in (-.26, .26):
                p["gris_metal"].append(caja(x - .027, 0, z - .027, x + .027, ALTURA - .04, z + .027))
        p["gris_metal"].append(caja(-.69, .25, -.28, .69, .30, -.23))
        instrumentos(p, clase)
        return p
    return modelo


MODELOS = {"banco_lab_" + c: modelo_banco(c) for c in
           ("optica", "microscopia", "electronica", "materiales", "termica", "general")}
ESPECIALIDADES = {
    "optica": ("Optica", "Laser", "Fotonica", "Espectroscopia"),
    "microscopia": ("Microscopia", "Biofisica", "Medica"),
    "electronica": ("Electronica", "Instrumentacion"),
    "materiales": ("Materiales", "Produccion"),
    "termica": ("Energia", "Molecular"),
}


def espacio_de_puertas(muros):
    """Rectángulo libre delante y detrás de cada vano a nivel del piso."""
    for muro in muros:
        x, z = muro["desde"]
        tx, tz = muro["hasta"]
        for ab in muro["aberturas"]:
            if ab["y0"] != 0 or ab["tipo"] not in ("puerta", "vano", "reja"):
                continue
            centro = ab["pos"] + ab["ancho"] / 2
            ancho = ab["ancho"] / 2 + .22
            fondo = max(1.12, ab["ancho"] / ab.get("hojas", 1))
            if x != tx:
                cx = x + copysign(centro, tx - x)
                yield cx - ancho, z - fondo, cx + ancho, z + fondo
            else:
                cz = z + copysign(centro, tz - z)
                yield x - fondo, cz - ancho, x + fondo, cz + ancho


def amoblar_laboratorios(piso, colocar):
    libres = list(espacio_de_puertas(piso["muros"]))
    bancos = piso["mobiliario"]
    for sala in piso["ambientes"]:
        nombre = sala["nombre"]
        if not nombre.startswith(("Lab", "Taller")):
            continue
        clase = next((c for c, r in ESPECIALIDADES.items() if any(p in nombre for p in r)), "general")
        computo = nombre == "LabComputo"
        tipo = "mesa_computo_doble" if computo else "banco_lab_" + clase
        ancho, fondo, centro_z = (1.50, 1.15, .275) if computo else (ANCHO, FONDO, 0)
        x0, z0, x1, z1 = sala["rect"]
        cx, cz = (x0 + x1) / 2, (z0 + z1) / 2
        hacia = 1 if cz < 0 else -1
        z_fondo = z0 if hacia == 1 else z1
        rumbo = 0 if hacia == 1 else 180
        puestos_x = [cx] if x1 - x0 < 4 else [x0 + 1.16, x1 - 1.16, cx]
        z_filas = (0.63, 2.20) if z1 - z0 > 5 else (.63,)
        # Al ampliar un rectángulo ocupado se reserva paso entre los bancos.
        zona = list(libres)
        for m in bancos:
            if m["nombre"].startswith("Carpeta_" + nombre + "_"):
                x, z = m["pos"]
                zona.append((x - .59, z - .64, x + .59, z + .64))
        i = 0
        for distancia in z_filas:
            z = z_fondo + hacia * distancia
            for x in puestos_x:
                fz = z + hacia * centro_z
                rect = (x - ancho / 2, fz - fondo / 2, x + ancho / 2, fz + fondo / 2)
                a, b, c, d = rect
                if any(a < u1 and c > u0 and b < v1 and d > v0 for u0, v0, u1, v1 in zona):
                    continue
                i += 1
                bancos.append(colocar(f"Banco_{nombre}_{i}", tipo, x, z, rumbo, [ancho, fondo, centro_z]))
                zona.append((a - .49, b - .64, c + .49, d + .64))
        if not i:
            raise ValueError("Sin sitio para un banco en " + nombre)
        piso["detalles"].append(colocar("Plafon_" + nombre, "plafon", cx, cz, 0))
