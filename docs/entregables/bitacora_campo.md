# Bitácora de campo

> Armada con lo que quedó registrado en el repositorio (`armar_json.py`, `docs/registro_ia.md`) y con los
> metadatos (EXIF y QuickTime) de las fotos, los videos y los archivos exportados de los escaneos.

## 1. Mediciones del edificio

Las medidas se tomaron con wincha el 18/11/2026 en el 3er piso (pasillo, Info2 e Info3) y se completaron
con fotos, usando como escala objetos ya medidos (la hoja de puerta de 2.13 m y el zócalo de 1.20 m), con
los planos de evacuación y con la vista aérea. Los valores marcados con "≈" son aproximados: el error
esperado es de unos ±5 cm con wincha, ±10–15 cm con foto y escala, y ±20–30 cm con plano o vista aérea.

### 1.1 Estructura y circulaciones

| Fecha | Qué | Cómo | Valor | Dónde se usa |
|---|---|---|---|---|
| 18/11/2026 | Ancho libre del pasillo del 3er piso | Wincha | 3.75 m (80 px en el plano → escala 21.3 px/m) | `armar_json.py` (S_PX_M) |
| 18/11/2026 | Espesor de muro (Info2) | Wincha | 0.18 m | `armar_json.py` (T) |
| 11/2026 | Altura de piso a techo | Fotos de puertas y marcos (marco hasta 3.40 m) | ≈ 3.60 m | H, los 3 pisos |
| 11/2026 | Franja de ventanas altas sobre el pasillo | Foto con la puerta como escala | ≈ 3.20 m hasta el techo, 0.25 m de viga | `armar_json.py` |
| 11/2026 | Zócalo de las paredes | Foto con la hoja de puerta como escala | ≈ 1.20 m | `alto_zocalo` |
| — | Distancia entre columnas (pisos 1 y 2) | Plano de evacuación | ≈ 3.52 m | `pisos12.py` (VANO) |
| — | Largo del edificio / del 3er piso | Plano y vista aérea | ≈ 77.5 m / 49.36 m (resto: azotea) | `pisos12.py` |
| — | Fondo de fachada a fachada | Plano de los pisos 1 y 2 | ≈ 19.2 m (pasillo central de 3.75 m) | `pisos12.py` |
| 27/11/2026 | Saliente del ingreso (terraza y caja de escalera) | Plano, vista aérea (≈ 3.6 m) y video | ≈ 3.5 m de fondo × 10 m de ancho; terraza ≈ 4.9 m | `armar_json.py` |
| 01/12/2026 | Pasaje 322 (junto a Dirección) | Medición en el lugar (Javier) | ≈ 1.20 m libres (el plano daba 0.76 m) | `armar_json.py` |
| 27/11/2026 | Paso junto a la caseta del EFIN | Foto con zócalo como escala | ≈ 0.90 m; caseta ≈ 2.6 m de alto | `armar_json.py` |
| 27/11/2026 | Pasarela trasera | Videos y vista aérea | ≈ 20 m de largo × 3.5 m de ancho | `armar_json.py` |

### 1.2 Aulas (Info2 e Info3)

| Fecha | Qué | Cómo | Valor | Dónde se usa |
|---|---|---|---|---|
| 18/11/2026 | Largo interior de Info2 (pizarra → fondo) | Wincha | 8.382 m | `armar_json.py` (L_INFO2) |
| 18/11/2026 | Largo interior de Info3 | Wincha | 7.85 m | `armar_json.py` (L_INFO3) |
| 18/11/2026 | Fondo de Info2 (muro del pasillo → fachada) | Wincha | 7.747 m | `armar_json.py` (FONDO_REAL) |
| 18/11/2026 | Marco de la puerta del aula | Wincha | 1.685 m | `armar_json.py` (MARCO) |
| 18/11/2026 | Puerta → pilar intermedio | Wincha | 2.10 m | `armar_json.py` |
| 18/11/2026 | Ancho del pilar | Wincha | 0.27 m | `armar_json.py` (PILAR) |
| 18/11/2026 | Pilar → pared del fondo | Wincha | 3.64 m | `armar_json.py` |
| 18/11/2026 | Pizarra → marco de la puerta | Calculado (largo − tramos) | ≈ 0.69 m | `armar_json.py` (ESQ) |
| 18/11/2026 | Tarima del aula | Wincha | 0.175 m de alto, 7.21 × 1.105 m; chaflán ≈ 0.43 m | mobiliario |
| 18/11/2026 | Primera fila de carpetas | Wincha y foto | 1.2 m libres desde la tarima; filas cada ≈ 0.95–1.0 m | `armar_json.py` |

### 1.3 Puertas, escaleras y mobiliario

| Fecha | Qué | Cómo | Valor | Dónde se usa |
|---|---|---|---|---|
| 18/11/2026 | Hoja de las puertas | Wincha y fotos | 2.13 m de alto | `PUERTAS_PASILLO` |
| 11/2026 | Vano completo de puerta con vidrio superior | Foto con la hoja como escala | ≈ 3.40 m | `armar_json.py` |
| 27/11/2026 | Puerta doble del Lab C | Foto | 2 hojas de ≈ 0.65 m | `armar_json.py` |
| 11/2026 | Escalera de salida | Fotos y videos, contando peldaños | 22 contrahuellas de ≈ 16.4 cm (2 tramos de 11), huella ≈ 0.28 m, tramo ≈ 1.50 m de ancho, descanso ≈ 1.50 m | `armar_json.py` (ESC_*) |
| 11/2026 | Pilar de ladrillo de la terraza | Video del ingreso | ≈ 0.50 m | `armar_json.py` |
| 11/2026 | Carpeta unipersonal | Foto y medida de una carpeta | tablero ≈ 0.56 × 0.44 m a ≈ 0.75 m | `detalles.py` |
| 11/2026 | Escritorios de laboratorio y secretaría | Fotos con zócalo como escala | ≈ 1.20 × 0.60 m y 0.70 × 0.45 m, tablero a ≈ 0.75 m | `detalles.py` |
| 11/2026 | Armarios de la Secretaría | Fotos (60 fotos del ambiente) | ≈ 0.90 × 0.45 m | `armar_json.py` |
| 11/2026 | Vitrina del pasillo | Foto con la pilastra como referencia | ≈ 1.20 m de ancho | `armar_json.py` |
| 11/2026 | Reloj del pasillo | Video IMG_1933 | panel entre ≈ 2.00 y 2.13 m de altura | `detalles.py` |

Fuentes de la distribución: plano oficial de evacuación del 3er piso (UNT SE-FM-1.2.11-c, 2018), videos
del recorrido por los 3 pisos y la parte trasera, y fotos de la Secretaría, las puertas y las chapas
(carpeta `InformaticaPabellon`, 990 archivos). Según sus metadatos se tomaron con dos celulares:

| Celular (de quién) | Fotos | Videos | Fechas |
|---|---|---|---|
| iPhone 13 (Pesantes Huaylla Jhunior Alexander) | 455 | 221 (36.6 min en total) | 27/11/2026 y 30/11/2026 |
| Xiaomi Redmi Note 12, 2303ERA42L (Tejada Paredes Javier Alexander Junior) | 248 | — | 24, 25, 26, 27 y 30/11/2026 |
| Fotos enviadas por WhatsApp (sin metadatos) | 56 | 5 | 18/11/2026 (día de las mediciones con wincha) |

Los videos recorren los 3 pisos, la parte trasera y el exterior; de ellos se sacó 1 cuadro por segundo para
comparar el modelo ambiente por ambiente.

## 2. Escaneo de los integrantes

| Integrante | Estatura real | App / dispositivo | Fecha de exportación | Resultado del escaneo | Problemas |
|---|---|---|---|---|---|
| Tejada Paredes Javier Alexander Junior | 1.72 m | KIRI Engine (celular), exportado en OBJ + JPG | 27/11/2026 | 177 320 triángulos con textura | El OBJ traía el disco del piso; se quitó |
| Pesantes Huaylla Jhunior Alexander | 1.62 m | KIRI Engine (celular), exportado en GLB | 28/11/2026 | 46 190 triángulos con textura | Escala y giro arbitrarios |
| Morales Castellanos Kytzia Kysabel | 1.63 m | KIRI Engine (celular), exportado en GLB | 28/11/2026 | 129 640 triángulos con textura | Escala arbitraria (medía 2.73 "m") |
| Jackeline (secretaria, con autorización) | 1.58 m (estimada) | KIRI Engine (celular), exportado en GLB | 19/11/2026, Secretaría de la Escuela | 73 383 triángulos con textura | Decimate rompía las texturas; se dejó sin reducir |

## 3. Proceso de rigging (scripts propios, Blender en modo background)

1. `preparar_avatar.py`: una sola malla, estatura real, pies en y = 0, mirando a +Z, textura de 2048 px.
2. `esqueleto_avatar.py`: esqueleto propio de 25 huesos (con la mandíbula y los dedos); articulaciones
   calculadas desde la malla; pesos automáticos recortados a 4 por vértice y normalizados; pesos de la
   mandíbula por geometría.
3. `animaciones_avatar.py`: 7 animaciones propias (Idle, Caminar, GirarIzq/Der, Reaccionar, Agacharse,
   Sentada) con IK para que las manos no atraviesen el cuerpo.

Las mallas y los rigs NO están en el repositorio (`avatares_PRIVADO/`, fuera de él). Las capturas con
rostros quedan en `datos_privados/` (ignorada por git).
