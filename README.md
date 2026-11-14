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

![Planta (borrador)](docs/vista_planta.png)
![Vista 3D (borrador)](docs/vista_3d.png)
