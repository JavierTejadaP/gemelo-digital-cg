# Gemelo digital - Computación Gráfica UNT 2026-II

## Modelo del edificio: BORRADOR

`assets/edificio/edificio_borrador.glb` (piso 3 de la Escuela de Informática UNT) es un
**borrador con medidas ESTIMADAS a partir de fotos** (fotos 360 de 2015, foto de la mampara,
foto del pasillo y vistas aéreas). No son medidas de campo: cada valor debe reemplazarse con
medidas propias antes de usarlo como escenario final.

- `edificio_borrador.json`: las medidas (metros; X a lo largo del pasillo, Z transversal, Y arriba).
- `armar_json.py`: arma el JSON. `generar_edificio.py`: genera el `.glb` desde el JSON
  (`pip install trimesh numpy`). `vista_previa.py`: dibuja `docs/vista_planta.png` y
  `docs/vista_3d.png` (`pip install matplotlib`). Estos scripts son herramientas de preparación:
  el programa solo lee el `.glb`.
- Jerarquía: Edificio > Piso3 (traslación +6 en Y) > Ambientes/Muros/Barandas/Escaleras/
  Columnas/Obstaculos > elemento > una malla por material.

## Navegación (Bloque 3): simplificaciones declaradas

`src/navegacion/grafo_nav.cpp` arma el grafo desde `edificio_borrador.json`:
- Nodos: centro de cada ambiente, centro de cada puerta/vano/reja que llega al suelo (`y0 = 0`),
  pasos abiertos (borde compartido de más de 0.6 m sin muro) y, por cada escalera de salida,
  su inicio y su final (bajar n peldaños: n·huella en su dirección y n·contrahuella hacia abajo).
- Aristas: todos los nodos de un mismo ambiente entre sí (vale porque cada ambiente es un
  rectángulo, que es convexo). Peso = distancia euclidiana.
- No se consideran los obstáculos (bancas, tachos, mesas), las columnas ni las hojas de las
  puertas; el ancho de las personas tampoco. Las rutas son líneas entre nodos, no trayectorias suaves.
- Objetivo: la salida más cercana (final de cualquier escalera marcada `salida`).

![Planta (borrador)](docs/vista_planta.png)
![Vista 3D (borrador)](docs/vista_3d.png)
