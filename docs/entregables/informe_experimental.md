# Informe experimental

Todos los datos se reproducen con los comandos indicados. Las corridas usan semilla: la misma semilla
da el mismo resultado.

## 1. Simulación (`gemelo.exe --experimentos 10`)

Detalle en `docs/experimentos.md` y `pruebas/experimentos_resumen.csv` (corrida del 01/12/2026, Release,
grafo de 1296 nodos con la rejilla de 0.5 m y los nodos de acercamiento a las puertas).

| Escenario | Evacuados | Tiempo total (s) | Tiempo medio (s) | Contactos |
|---|---|---|---|---|
| Evacuación | 50/50 en las 10 | 82.7 ± 1.8 | 60.2 | 114 |
| Incendio | 50/50 en las 10 | 82.9 ± 1.6 | 60.2 | 113 |
| Sismo | 0 en 4 corridas; 43–49 en 6 | 95.8 ± 3.9 | 74.8 | 60 |

Hallazgo: el 3er piso depende de un solo paso (mampara del ingreso / reja de la torre de la escalera).

## 2. Rendimiento (`gemelo.exe --medir-fps 90`)

| Build | FPS con 50 avatares | Peor cuadro |
|---|---|---|
| Release | 145 | 12–19 ms |
| Debug | 51 | 32–46 ms |

GPU NVIDIA RTX 5050 Laptop, 1280×720, sin vsync (`pruebas/rendimiento_*.csv`). Simulación: 190–290 µs por paso con el grafo actual (menos del 2 % del paso de 16 667 µs).

## 3. STT, intérprete y TTS

**Órdenes registradas** (`pruebas/ordenes.csv`, 25–28/11/2026): 56 órdenes (43 escritas y 13 por voz).
De las 13 por voz: 4 ejecutadas; 6 bien rechazadas por el detector de turno (4 de solo ruido y 2 de
silencio); 1 con confianza baja (0.72); 2 rechazadas por el validador. Confianza media de whisper: 0.88.
Whisper tarda ~2.2 s (mediana). Latencia del fin del habla a la acción: mediana de 2.2 s y máximo de 2.9 s.

**Ensayo de la prueba final** (`gemelo.exe --ensayo-final 3`, `pruebas/ensayo_final.csv`): la orden de
ejemplo del enunciado se ejecuta en 1.3 s, con la IA conectada y desconectada. Piper tarda 1.1–4.9 s
según el largo de la respuesta.

**Comandos de 9.4** (`gemelo.exe --probar-ordenes --sin-ia`): 6 de 6 aceptados. Las 4 órdenes que deben
rechazarse se rechazan ("Bloquea la escalera" por ambigua y "Vuela hasta la luna" sin intención).

**Protocolo de 12 frases** (`python pruebas/prueba_stt.py frases`, escritas y sin IA,
`gemelo.exe --probar-ordenes --sin-ia`): 10 de 10 intenciones reconocidas y las 2 que deben rechazarse,
rechazadas ("Bloquea la escalera" dejaría el piso sin salida y "Vuela hasta la luna" no tiene intención).

**Limitación:** la prueba por micrófono con los 3 integrantes (12 frases, en silencio y con ruido) y su
matriz de confusión no se completaron a tiempo. El protocolo y el script que calcula la matriz están
listos en `pruebas/prueba_stt.py`. En las pruebas por micrófono del 01/12 se vio que las respuestas cortas
de aclaración ("Info 2") salían con confianza 0.65–0.78, bajo el umbral de 0.8: por eso las aclaraciones
aceptan desde 0.7 y, con confianza baja, la app pide confirmar con sí o no en vez de rechazar.

## 4. Sincronización labial (`gemelo.exe --probar-visemas`)

| Modo | Correlación con la energía del audio | Desfase |
|---|---|---|
| Visemas + energía (la app) | 0.56–0.65 | 0–10 ms |
| Solo texto | 0.18–0.36 | −170 a +40 ms |
| Boca fija a 4 Hz | ≈ 0 | — |

Desfase reloj − cursor del audio al reproducir: 1.8 ms de media (`docs/visemas.md`).

## 5. Normal mapping

Diferencia media con y sin mapa de normales en la vista de la fachada: 3 niveles de gris (máximo 70 en
las juntas iluminadas) (`docs/normal_mapping.md`).
