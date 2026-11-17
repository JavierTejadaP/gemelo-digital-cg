# Gemelo digital - Computación Gráfica UNT 2026-II

## Modelo del edificio: BORRADOR

`assets/edificio/edificio_borrador.glb` (piso 3 de la Escuela de Informática UNT) es un
**borrador**. La distribución (ambientes, puertas, escalera, columnas) sale del **plano oficial de
evacuación del 3er piso** (UNT, plano SE-FM-1.2.11-c, esc. 1/100, agosto 2018; foto en
`docs/plano_evacuacion_piso3_2018.jpg`), digitalizado en píxeles y pasado a metros con **una escala
PROVISIONAL de 21 px/m** (estimada con el mobiliario del plano). Con esa escala el pasillo mide
3.81 m: cuando se mida con wincha, `S_PX_M = 80 / ancho_medido` en `armar_json.py` y se regenera.
La terraza de ingreso y la escalera exterior no figuran en el plano (salen de fotos 360) y llevan
`_CONFIRMAR` en el nombre. Las alturas siguen estimadas desde fotos.

- `edificio_borrador.json`: las medidas (metros; X hacia adentro del pasillo desde la mampara de
  ingreso, Y arriba, Z transversal; mirando a +X: izquierda = −Z, derecha = +Z). Por eso los muros
  del pasillo son `MuroPasilloIzq` (z = −1.905) y `MuroPasilloDer` (z = +1.905); el pasillo cierra
  al fondo con `MuroEFIN` (ambiente `EFIN_ServicioTecnico`).
- `armar_json.py`: arma el JSON. `generar_edificio.py`: genera el `.glb` desde el JSON
  (`pip install trimesh numpy`). `vista_previa.py`: dibuja `docs/vista_planta.png` y
  `docs/vista_3d.png` (`pip install matplotlib`). Estos scripts son herramientas de preparación:
  el programa solo lee el `.glb`.
- Jerarquía: Edificio > Piso3 (traslación +6 en Y) > Ambientes/Muros/Barandas/Escaleras/
  Columnas/Obstaculos > elemento > una malla por material.

**Textura del piso:** las mallas de material `granito` (pisos y escaleras) usan `terrazo.png` con
mapeo planar en mundo, `uv = p_mundo.xz / TAM_BALDOSA` (0.30 m, provisional; se cambia en el panel
Iluminación > Texturas), con GL_REPEAT y mipmaps; color = Kd · textura. Limitación: en las caras
verticales (contrahuellas de la escalera) la textura sale estirada en franjas.

## Navegación (Bloque 3): simplificaciones declaradas

`src/navegacion/grafo_nav.cpp` arma el grafo desde `edificio_borrador.json`:
- Nodos: centro de cada ambiente, centro de cada puerta/vano/reja que llega al suelo (`y0 = 0`),
  pasos abiertos (borde compartido de más de 0.6 m sin muro) y, por cada escalera de salida,
  su inicio y su final (bajar n peldaños: n·huella en su dirección y n·contrahuella hacia abajo).
- Aristas: todos los nodos de un mismo ambiente entre sí (vale porque cada ambiente es un
  rectángulo, que es convexo). Peso = distancia euclidiana.
- No se consideran los obstáculos (bancas, tachos, mesas), las columnas ni las hojas de las
  puertas; el ancho de las personas tampoco. Las rutas son líneas entre nodos, no trayectorias suaves.
- Objetivo: la salida más cercana (final de cualquier escalera marcada `salida`). Con el borrador
  actual hay dos: `Escalera01_325` (la única escalera interior del plano, junto al vestíbulo) y
  `EscaleraExterior_CONFIRMAR` (desde la terraza lateral, por confirmar en campo).

![Planta (borrador)](docs/vista_planta.png)
![Vista 3D (borrador)](docs/vista_3d.png)
