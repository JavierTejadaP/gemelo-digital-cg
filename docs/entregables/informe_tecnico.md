# Informe técnico (borrador) — Gemelo digital de la Escuela de Informática (UNT)

Computación Gráfica, 2026-II. Prof. Ing. José Luis Peralta Luján.
Grupo: Javier Tejada, [COMPLETAR: nombre completo de Pesantes], [COMPLETAR: nombre completo de Kytzia].

> Borrador armado desde el código y los documentos del repositorio (29/11/2026). Cada número tiene
> detrás un archivo: se cita entre paréntesis. Revisar redacción y agregar figuras (capturas de la app).

## 1. Problema

Construir un gemelo digital del pabellón de la Escuela de Informática (3 pisos) que permita simular
emergencias (evacuación general, incendio y sismo) con agentes, dar órdenes por voz a un avatar con la
apariencia de un integrante y obtener métricas reales. Todo el pipeline gráfico, la simulación y la
navegación tienen que ser propios: no se permite usar un motor como Unity, Unreal o Godot.

## 2. Arquitectura

- **Bucle principal** (`src/main.cpp`): la simulación avanza a paso fijo de 1/60 s con un acumulador; el
  render dibuja el estado resultante a los FPS que dé la GPU. La cámara y el render no cambian la simulación.
- **Cola de comandos** (`src/simulacion/comandos.h`): teclado, paneles y voz generan los MISMOS comandos,
  con mutex porque la voz corre en otro hilo.
- **Módulos** (`src/`): `render` (cámara, luces, sombras, texturas, captura), `escena` (grafo de escena,
  BVH), `animacion` (esqueleto y skinning), `navegacion` (grafo, A*, Dijkstra), `simulacion` (agentes,
  incendio, sismo), `metricas`, `interfaz` (ImGui), `audio`, `stt`, `ia`, `tts`, `voz`, `visemas`.
- **Interfaces con versión real y versión de prueba**: `ISTT` (whisper.cpp / prueba), `IIA` (Ollama /
  intérprete local de palabras clave), `ITTS` (Piper / solo texto). La app funciona sin internet y sin IA.
- **La IA solo devuelve JSON** (`docs/esquema_comandos.json`). El validador (`src/voz/validador.cpp`)
  revisa el esquema, que los nombres existan, que haya ruta, la confianza y que el verbo se haya dicho.
  Nunca se ejecuta código de la IA. Posiciones, rutas y tiempos los calcula el motor.
- **Edificio descrito en datos**: `assets/edificio/armar_json.py` (3er piso, del plano y las fotos) y
  `pisos12.py` (pisos 1 y 2, de sus planos) → `edificio_borrador.json` → `generar_edificio.py` →
  `edificio_borrador.glb` (3 pisos y azotea, 1733 mallas, 104 366 triángulos). Los muebles se modelan una
  vez y se instancian con su M = T·R_y (`detalles.py`).

Diagrama de módulos e hilos:

```
 HILO DE VOZ (no bloquea el render)                 HILO PRINCIPAL (bucle de la app)
 ┌──────────────┐  audio   ┌──────────────┐         ┌───────────────────────────────────────────┐
 │ audio        │────────▶ │ stt (ISTT)   │ texto   │ entrada: teclado, mouse, paneles (ImGui)  │
 │ (miniaudio,  │          │ whisper.cpp /│──┐      └──────────────┬────────────────────────────┘
 │  turno por   │          │ prueba       │  │                     │ comandos
 │  energía)    │          └──────────────┘  ▼                     ▼
 └──────────────┘                  ┌─────────────────┐   ┌────────────────────┐
                                   │ ia (IIA)        │   │ COLA DE COMANDOS   │◀── voz validada
                                   │ local primero / │   │ (mutex)            │
                                   │ Ollama → JSON   │   └─────────┬──────────┘
                                   └────────┬────────┘             │ cada paso fijo de 1/60 s
                                            ▼                      ▼
                                   ┌─────────────────┐   ┌────────────────────┐   ┌──────────────┐
                                   │ VALIDADOR       │   │ simulación         │──▶│ navegación   │
                                   │ esquema, nombres│   │ agentes, incendio, │   │ grafo, A*,   │
                                   │ rutas, confianza│   │ sismo, colisiones  │◀──│ Dijkstra     │
                                   └─────────────────┘   └─────────┬──────────┘   └──────────────┘
                                                                   │ estado          ┌───────────┐
   ┌──────────────┐  respuesta  ┌──────────────┐                  ├────────────────▶│ métricas  │
   │ tts (ITTS)   │◀────────────│ respuesta    │◀─────────────────┘                 │ (CSV)     │
   │ Piper /      │  audio +    │ (datos del   │                                    └───────────┘
   │ solo texto   │──visemas──▶ │  motor)      │       ┌──────────────────────────────────────────┐
   └──────────────┘             └──────────────┘       │ render (a los FPS de la GPU): escena     │
                                        │              │ (grafo, BVH), animación (skinning,        │
                                        └─────────────▶│ visemas), luces, sombras, shaders GLSL    │
                                                       └──────────────────────────────────────────┘
```

## 3. Matemáticas (convenciones del curso)

- Mano derecha, vectores columna, se multiplica por la izquierda: p_clip = P·V·M·p_local;
  p_ndc = p_clip / w_clip; luego viewport.
- **Grafo de escena**: M_mundo = M_padre · M_local (`src/escena/grafo.cpp`); en cada piso M_piso = T(0, elev, 0).
- **Cámara**: V = (matriz de la cámara)⁻¹. lookAt con f = norm(centro − ojo), r = norm(f × up), u = r × f;
  filas r, u, −f. Inversas: T⁻¹ = T(−d), R⁻¹ = Rᵀ.
- **Normales**: N = (M⁻¹)ᵀ. **Normal mapping**: base TBN por triángulo (regla de Cramer sobre las
  diferencias de (u, v), Gram-Schmidt y signo w); N' = T·n.x + B·n.y + N·n.z (`docs/normal_mapping.md`).
- **Iluminación**: Blinn-Phong con luz direccional, 16 puntuales y focal; ambiental hemisférica
  Ka·(La + La_piso·max(−N.y, 0)); sombras del sol con mapa de profundidad de 4096² y PCF 3×3.
- **Skinning**: P_i = M_global_i · B_i⁻¹; p' = Σ w_i P_i p (hasta 4 huesos por vértice).
  Interpolación de keyframes con lerp y slerp escrito a mano.
- **Visemas**: alineación por pesos con pausas ancladas a silencios reales, smoothstep entre marcas,
  apertura × energía RMS (`docs/visemas.md`).
- **Movimiento de agentes**: v = v_deseada·dir + K·Σ max(0, (D − d)/D)·(p_i − p_j)/d, limitada a la
  rapidez deseada; p ← p + v·dt.

## 4. Algoritmos

- **Navegación**: grafo de nodos (ambientes, puertas, pasos, escaleras, bajada de 3 pisos, rejilla en las
  salas con muebles). A* con h = distancia en línea recta a la salida más cercana, comparado con Dijkstra
  (nodos expandidos). Visibilidad contra las huellas de los muebles.
- **Incendio**: celdas (habitaciones y tramos del pasillo de ~5 m); propagación con T_prop = 45 s; las
  aberturas de una celda se bloquean al pasar el umbral de intensidad 0.5; el humo se acumula por celda.
- **Sismo**: fase de protección, después puertas bloqueadas y escombros al azar (con semilla).
- **Picking**: rayo desde el mouse, BVH de cajas y prueba rayo-triángulo (comparado contra fuerza bruta).
- **Voz**: turno por energía (calibración del ruido, 0.8 s de silencio), whisper (modelo base) con el
  vocabulario del edificio, umbral de confianza 0.80, intérprete local primero y la IA solo si hace falta.

## 5. Validación

- Experimentos con 10 semillas (`docs/experimentos.md`): evacuación 78.3 ± 1.9 s (50/50); incendio
  78.6 ± 2.0 s (50/50); sismo: en 4 de 10 corridas no sale nadie (el 3er piso tiene una sola vía de escape).
- Rendimiento: Release 145 FPS con 50 avatares (RTX 5050 Laptop, 1280×720); la simulación usa menos del
  0.5 % del presupuesto de un paso.
- Visemas: correlación boca-energía de 0.56–0.65 con desfase de 0–10 ms; con boca fija a 4 Hz, ≈ 0.
- Ensayo de la prueba final (`docs/ensayo_prueba_final.md`): la orden de ejemplo del enunciado se
  ejecuta en 1.3 s desde el fin del habla, con la IA conectada o desconectada.
- Comparaciones visuales foto contra app: `docs/comparaciones/`.

## 6. Limitaciones

- La alineación de los visemas es estimada (Piper no da tiempos de fonemas). Los escaneos no tienen
  interior de boca.
- Whisper base con la voz sintética de Piper da confianza baja en algunas frases. Faltan las pruebas con
  los 3 integrantes.
- Ollama con salida estructurada tarda 3–8 s o más; por eso se usa primero el intérprete local.
- Los pisos 1 y 2 salen de sus planos de evacuación (fotos de los planos, escala calibrada con el pasillo
  medido); sus ambientes no están amueblados. Algunas medidas salen de las fotos (puertas, zócalo) y la
  altura de piso usada (3.60 m) es estimada: está pendiente medirla (Javier recuerda ~4 m).
- Lista de diferencias del modelo con el lugar aún por corregir: `docs/pendientes_modelo.md`.
- Navegación en 2D por piso; las escaleras son aristas del grafo.

## 7. Referencias

1. Peralta Luján, J. L. (2026). *Computación Gráfica* [diapositivas del curso]. Universidad Nacional de Trujillo.
2. Segal, M. y Akeley, K. (2017). *The OpenGL Graphics System: A Specification (Version 4.6, Core Profile)*. The Khronos Group.
3. Kessenich, J., Baldwin, D. y Rost, R. (2010). *The OpenGL Shading Language, Version 4.10*. The Khronos Group.
4. de Vries, J. (2020). *Learn OpenGL: Learn modern OpenGL graphics programming in a step-by-step fashion*. Kendall & Welling. (Shadow mapping y normal mapping.)
5. Hart, P. E., Nilsson, N. J. y Raphael, B. (1968). A formal basis for the heuristic determination of minimum cost paths. *IEEE Transactions on Systems Science and Cybernetics, 4*(2), 100–107.
6. Dijkstra, E. W. (1959). A note on two problems in connexion with graphs. *Numerische Mathematik, 1*, 269–271.
7. Helbing, D. y Molnár, P. (1995). Social force model for pedestrian dynamics. *Physical Review E, 51*(5), 4282–4286.
8. Radford, A. et al. (2023). Robust speech recognition via large-scale weak supervision. *Proceedings of ICML 2023*. (Whisper; implementación whisper.cpp de G. Gerganov.)
9. Piper TTS (2023). Rhasspy. https://github.com/rhasspy/piper (voz es_MX-ald).
10. Universidad Nacional de Trujillo (2018). *Planos de evacuación SE-FM-1.2.11-a, -b y -c, Facultad de CC. Físicas y Matemáticas*, esc. 1/100.

Dependencias y licencias: `docs/dependencias.md`.
