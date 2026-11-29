# Visemas: sincronización labial con el audio de Piper

Código: `src/visemas/visemas.{h,cpp}`, `shaders/piel.vert` (labios), `shaders/iluminacion.frag`
(interior de la boca), panel **Órdenes → Visemas**. Prueba sin ventana: `gemelo.exe --probar-visemas`.

## Categorías (11, el enunciado pide al menos 6)

| Visema | Letras | Mandíbula | Ancho de labios | Adelanto |
|---|---|---|---|---|
| reposo | pausa (`, . ; : ? !`) | 0 | 1.00 | 0 |
| A | a, á | 1.00 | 1.00 | 0 |
| E | e, é | 0.55 | 1.12 | 0 |
| I | i, í, y final | 0.30 | 1.18 | 0 |
| O | o, ó | 0.70 | 0.78 | 0.6 |
| U | u, ú, ü, w | 0.35 | 0.68 | 1.0 |
| M/B/P | m, b, p, v (en castellano b = v) | 0 | 0.95 | 0 |
| F | f | 0.12 | 1.00 | 0 |
| T/D/N/L/S/R | t, d, n, l, s, z, r, rr, c(e,i) | 0.25 | 1.05 | 0 |
| CH/LL/Y/Ñ | ch, ll, y + vocal, ñ | 0.20 | 0.85 | 0.5 |
| K/G/J | k, q(u), c(a,o,u), g(u), j, x | 0.35 | 1.00 | 0 |

Mandíbula 1.0 = 18° de giro del hueso `mandibula` (alrededor del eje X del modelo). Adelanto 1.0 = 1.2 cm.

## Cómo se alinea (estimación, Piper no entrega tiempos de fonemas)

1. Texto → visemas con las reglas de la tabla (la `h` es muda, la `u` de "que/gui" no suena).
2. WAV → energía RMS cada 10 ms. Tramo con voz: de la primera a la última ventana con más del 6 % del máximo.
3. Cada visema tiene un peso (vocal 1, consonante 0.55, pausa 1.5) y se reparte en ese tramo.
4. Cada pausa del texto se **engancha** al silencio real más cercano del audio (≥ 80 ms bajo el umbral,
   a menos de 0.6 s). Entre dos anclas el reparto es lineal.
5. En cada cuadro, con el **cursor del audio** (lo que ya sonó, `ma_sound_get_cursor_in_seconds`), se
   interpola entre las dos marcas vecinas con smoothstep (transición suave) y se multiplica por la
   energía de ese instante (si el audio calla, la boca se cierra).

Con y sin sincronía: la casilla "Sincronizar labios con el audio" cambia al modo de comparación, en el
que la boca abre y cierra a 4 Hz fijos sin mirar el texto ni el audio.

## Resultados (`pruebas/visemas_resultados.csv`, 3 frases de Piper, 29/11/2026)

Correlación de Pearson entre la apertura de la boca y la energía del audio, y el desfase (de −300 a
+300 ms) que la hace máxima. Desfase positivo: la boca va adelantada.

| Frase | Texto + energía (app) | Solo texto | Fijo 4 Hz |
|---|---|---|---|
| 1 (6.98 s, 60 marcas) | r = 0.65, desfase 0 ms | r = 0.31, −170 ms | r = 0.04 |
| 2 (6.68 s, 73 marcas) | r = 0.56, desfase 0 ms | r = 0.18, −10 ms | r = 0.14 |
| 3 (5.15 s, 59 marcas) | r = 0.59, desfase +10 ms | r = 0.36, +40 ms | r = 0.08 |

- Con sincronía la boca sigue al audio (r ≈ 0.6, desfase ≤ 10 ms). Sin sincronía (4 Hz) no tiene
  relación con lo que se dice (r ≈ 0).
- **Solo el texto** se desvía entre −170 y +300 ms según la frase (Piper no habla a velocidad
  constante). Por eso la energía del audio se usa además del texto: corrige el momento de abrir y cerrar.
- **Desfase reloj − cursor** al reproducir la frase 1: 1.8 ms de media y 46 ms como máximo (al arrancar
  el audio). En la fila `reloj-cursor` del CSV las columnas 3 y 4 son la media y el máximo en segundos.
  La boca usa el cursor, así que ese retraso no se suma.
- Las duraciones cambian un poco en cada corrida: Piper varía la duración de los fonemas.

## Limitaciones

- Los escaneos tienen la boca cerrada (sin interior): al abrir, la franja entre los labios se oscurece
  en el fragment shader para simular el hueco.
- La alineación dentro de cada frase es estimada. Para fonemas exactos se podría usar Rhubarb Lip Sync
  o un alineador forzado; no se agregó para no sumar otra dependencia.
- Solo habla el avatar principal (y el de prueba del panel, para verlo de cerca).
