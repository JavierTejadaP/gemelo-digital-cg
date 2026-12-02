# Bitácora de campo

> Armada con lo que quedó registrado en el repositorio (`armar_json.py`, `docs/registro_ia.md`). Lo que
> solo saben los integrantes está marcado [COMPLETAR].

## 1. Mediciones del edificio

| Fecha | Qué | Cómo | Valor | Dónde se usa |
|---|---|---|---|---|
| 2026-11-18 | Ancho del pasillo del 3er piso | Wincha | 3.75 m (80 px en el plano → S_PX_M = 80/3.75) | `armar_json.py` |
| 2026-11-18 | Espesor de muro (Info2) | Wincha | 0.18 m | `armar_json.py` (T) |
| 2026-11-18 | Info2 e Info3 (ancho, fondo, pilares) | Wincha | ver `armar_json.py` (bloque "Medidas con wincha") | aulas y ejes |
| 2026-11 | Hoja de las puertas | Wincha y fotos | 2.13 m | `PUERTAS_PASILLO` |
| 2026-11 | Zócalo | Fotos (con la hoja de referencia) | 1.20 m | `alto_zocalo` |
| 2026-11 | Altura piso-techo | Fotos de puertas y marcos (marco hasta 3.40 m) | 3.60 m | H |
| [COMPLETAR] | Tarima del aula | Wincha | 0.175 m de alto, 7.21 × 1.105 m | mobiliario |

Fuentes de la distribución: plano oficial de evacuación del 3er piso (UNT SE-FM-1.2.11-c, 2018), videos
del recorrido por los 3 pisos y la parte trasera, y fotos de la Secretaría, las puertas y las chapas
(carpeta `InformaticaPabellon`). [COMPLETAR: quién grabó, fecha, celular usado]

## 2. Escaneo de los integrantes

| Integrante | Estatura real | App / dispositivo | Fecha y lugar | Fotos / duración | Problemas |
|---|---|---|---|---|---|
| Tejada Paredes Javier Alexander Junior | 1.72 m | [COMPLETAR] | [COMPLETAR] | [COMPLETAR] | El OBJ traía el disco del piso; se quitó |
| Pesantes Huaylla Jhunior Alexander | 1.62 m | [COMPLETAR] | [COMPLETAR] | [COMPLETAR] | Escala y giro arbitrarios |
| Morales Castellanos Kytzia Kysabel | 1.63 m | [COMPLETAR] | [COMPLETAR] | [COMPLETAR] | Escala arbitraria (medía 2.73 "m") |
| Jackeline (secretaria, con autorización) | 1.58 m (estimada) | [COMPLETAR] | [COMPLETAR] | [COMPLETAR] | Decimate rompía las texturas; se dejó sin reducir |

## 3. Proceso de rigging (scripts propios, Blender en modo background)

1. `preparar_avatar.py`: una sola malla, estatura real, pies en y = 0, mirando a +Z, textura de 2048 px.
2. `esqueleto_avatar.py`: esqueleto propio de 25 huesos (con la mandíbula y los dedos); articulaciones
   calculadas desde la malla; pesos automáticos recortados a 4 por vértice y normalizados; pesos de la
   mandíbula por geometría.
3. `animaciones_avatar.py`: 7 animaciones propias (Idle, Caminar, GirarIzq/Der, Reaccionar, Agacharse,
   Sentada) con IK para que las manos no atraviesen el cuerpo.

Las mallas y los rigs NO están en el repositorio (`avatares_PRIVADO/`, fuera de él). Las capturas con
rostros quedan en `datos_privados/` (ignorada por git).
