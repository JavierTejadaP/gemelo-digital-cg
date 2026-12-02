# Experimentos de simulación y rendimiento (29/11/2026)

Edificio actual: 3 pisos a 3.60 m, 1296 nodos de navegación en el 3er piso (rejilla de 0.5 m en las salas con
muebles y nodos de acercamiento a cada puerta), 3 salidas en el 1er piso (puerta principal, hall lateral y pasarela), 104 366 triángulos.

## Cómo reproducir

```powershell
.\build\Release\gemelo.exe --experimentos 10
.\build\Release\gemelo.exe --medir-fps 90
.\build\Debug\gemelo.exe --medir-fps 90
```

- `--experimentos N`: evacuación general, incendio (foco al azar, propagación 45 s, umbral 0.5) y sismo
  (15 s, 3 puertas y 4 escombros al azar). 50 agentes, semillas 1..N, paso fijo de 1/60 s, tope de
  900 s simulados. Resultado: `pruebas/experimentos_resumen.csv` y, de la semilla 1,
  `pruebas/<escenario>_n50_s1_{resumen,agentes}.csv`.
- `--medir-fps S`: abre la ventana (1280×720), apaga el vsync, inicia la evacuación y guarda FPS,
  ms medio y peor cuadro de cada segundo en `pruebas/rendimiento_{debug,release}.csv`.

## Resultados de la simulación (10 semillas, 50 agentes; corrida del 01/12/2026)

| Escenario | Evacuados | Atrapados (media) | Tiempo total (s) | Tiempo medio por agente (s) | Contactos | CPU por paso |
|---|---|---|---|---|---|---|
| Evacuación | 50 en las 10 | 0 | 82.7 ± 1.8 | 60.2 | 114 | 289 µs |
| Incendio | 50 en las 10 | 0 | 82.9 ± 1.6 | 60.2 | 113 | 285 µs |
| Sismo | 0 en 4 corridas, 43–49 en 6 | 22.9 | 95.8 ± 3.9 (las 6 que salen) | 74.8 | 60 | 188 µs |

Tiempos medidos desde la alarma. CPU por paso en Release: el presupuesto de un paso de 1/60 s es
16 667 µs, así que la simulación usa menos del 2 % (el grafo creció a 1296 nodos con la rejilla de 0.5 m).

**Hallazgos**

1. **Una sola vía de escape desde el 3er piso.** En 4 de 10 sismos no sale nadie: cayó la
   `MamparaIngreso/vano1` (semillas 1, 5 y 6) o la `Torre_LadoTerraza/reja1` (semilla 8). Todo el piso
   llega a las 3 salidas por esos dos pasos. Si se bloquea uno, el piso queda aislado. Coincide con el
   edificio real ("solo hay una salida" desde el piso). Recomendación: una segunda escalera o una salida
   de emergencia que no dependa de la mampara del ingreso.
2. **La puerta principal se usa siempre** que está libre (es la más cercana). El hall lateral solo se
   usó cuando el sismo cerró la puerta principal (semilla 4: 124.7 s, 30 s más).
3. **El incendio casi no cambia el tiempo** (+0.3 s): el foco cae en una oficina o un aula y bloquea solo
   su puerta. Quien está adentro sale antes de que se bloquee (exposición media al humo: 0.05 s).
4. Corrección hecha al correr esto: en el Laboratorio de Cómputo y la Secretaría quedaban 2–6 agentes
   "sin ruta", porque empezaban entre escritorios sin ver ningún nodo. Se agregó una rejilla de puntos
   libres cada 1 m en las salas con muebles sin carpetas (`grafo_nav.cpp`, paso 1e). Desde entonces
   salen los 50 en todas las semillas.

## Rendimiento del render (evacuación de 50 agentes con avatar, 1280×720, sin vsync)

GPU: NVIDIA GeForce RTX 5050 Laptop, OpenGL 4.6. Cada avatar tiene unos 130 000 triángulos
(escaneo), así que con 50 en pantalla se dibujan unos 6.5 millones más el edificio.

| Build | FPS con los 50 agentes | FPS medio de toda la corrida | Peor cuadro (sin los 5 s de carga) |
|---|---|---|---|
| Release | 145 | 200–222 | 12–19 ms |
| Debug | 51 | 68–74 | 32–46 ms |

Una primera corrida en Debug dio 24 FPS con los 50 agentes. Se repitió dos veces y dio 51. La
diferencia es de la laptop (modo de energía de la GPU en ese momento), por eso se reportan las
repeticiones. Los FPS suben a medida que los agentes salen del piso. El contador en vivo está en la
ventana "Rendimiento" de la app.
