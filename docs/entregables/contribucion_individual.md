# Informe de contribución individual

Cada integrante describe con sus palabras lo que hizo y lo que puede defender en la sustentación.
El registro de uso de herramientas de IA está en `docs/registro_ia.md` (fecha, herramienta y modelo,
qué se pidió y qué se usó).

## Tejada Paredes Javier Alexander Junior

- Repositorio y arquitectura (bucle a paso fijo, cola de comandos, interfaces real/prueba).
- Pipeline gráfico: cámaras, grafo de escena, iluminación, sombras, texturas, normal mapping, picking.
- Modelado del edificio a partir del plano, las mediciones y los videos; navegación y simulación.
- Avatares (preparación, esqueleto, animaciones, skinning), voz (STT, IA, TTS) y visemas.
- Uso de IA: Claude Code (ver `docs/registro_ia.md`); todo lo generado se revisó y se probó.
- En la sustentación explica el pipeline y las matemáticas (cálculo a mano de M, V, P, NDC y viewport), la navegación y la simulación, la arquitectura y la cadena de voz.
- Trabajo de campo: 248 fotos del pabellón con su celular (Xiaomi Redmi Note 12), del 24 al 30/11/2026.
- Trabajo en el repositorio del 13/11 al 01/12/2026 (126 commits en 10 días distintos); las horas no se registraron.

## Pesantes Huaylla Jhunior Alexander

- Escaneo propio para el avatar (1.62 m, KIRI Engine, 28/11/2026).
- Trabajo de campo: 455 fotos y 221 videos (36.6 min) del pabellón con su celular (iPhone 13), el 27 y el 30/11/2026; de esos videos se sacaron los cuadros para comparar el modelo ambiente por ambiente.
- En la sustentación explica su avatar (escaneo, limpieza y rigging), el skinning y las animaciones, la iluminación y las texturas.

## Morales Castellanos Kytzia Kysabel

- Escaneo propio para el avatar (1.63 m, KIRI Engine, 28/11/2026).
- En la sustentación explica su avatar, el STT y el TTS con los visemas, y los experimentos y métricas.

## Historial de commits

`git shortlog -sn HEAD` muestra quién hizo cada commit: 126 commits al 01/12/2026, todos desde la cuenta de
Javier Tejada, que integró el código. El trabajo de campo quedó fuera del repositorio: 990 fotos y videos del
pabellón tomados con dos celulares (iPhone 13 de Pesantes y Xiaomi Redmi Note 12 de Javier) entre el 18 y el 30/11/2026, las mediciones
con wincha del 18/11/2026 y los escaneos de los avatares (ver la bitácora de campo).
