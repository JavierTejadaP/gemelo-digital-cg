# Informe técnico — Gemelo digital de la Escuela de Informática (UNT)

Computación Gráfica, 2026-II. Prof. Ing. José Luis Peralta Luján.
Grupo: Tejada Paredes Javier Alexander Junior, Pesantes Huaylla Jhunior Alexander, Morales Castellanos Kytzia Kysabel.

> Cada número del informe tiene detrás un archivo del repositorio, citado entre paréntesis, y se
> reproduce con los comandos indicados.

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

![Figura 1. Módulos e hilos de la aplicación: la voz corre en otro hilo y solo entrega órdenes ya validadas a la cola de comandos.](../figuras/fig_arquitectura.png)

![Figura 2. El edificio descrito en datos: de las fuentes de campo al modelo 3D y al grafo de navegación.](../figuras/fig_edificio.png)

![Figura 3. Recorrido de una orden por voz. La IA solo interpreta; el motor calcula y el validador decide si se ejecuta.](../figuras/fig_orden_voz.png)

## 3. Matemáticas (convenciones del curso)

![Figura 4. Pipeline de transformaciones, con el nombre de cada sistema de coordenadas y la matriz que lleva de uno al siguiente.](../figuras/fig_pipeline.png)

**Pipeline.** Mano derecha, vectores columna, se multiplica por la izquierda. Un punto pasa de local a
recorte con las tres matrices, luego a NDC al dividir entre w y al final a la ventana:

$$p_{\mathrm{clip}} = P\,V\,M\,p_{\mathrm{local}} \qquad p_{\mathrm{ndc}} = \dfrac{p_{\mathrm{clip}}}{w_{\mathrm{clip}}} \qquad x_{\mathrm{v}} = \dfrac{x_{\mathrm{ndc}}+1}{2}\,W,\quad y_{\mathrm{v}} = \dfrac{y_{\mathrm{ndc}}+1}{2}\,H$$

**Grafo de escena** (`src/escena/grafo.cpp`). Cada nodo hereda la matriz de su padre; cada piso solo se
traslada en altura:

$$M_{\mathrm{mundo}} = M_{\mathrm{padre}}\,M_{\mathrm{local}} \qquad M_{\mathrm{piso}} = T(0,\ h_{\mathrm{piso}},\ 0)$$

**Cámara.** La matriz de vista es la inversa de la matriz de la cámara. Con lookAt, la base de la cámara
sale de la posición del ojo e, el centro c y el vector up; sus filas son r, u y −f:

$$f = \dfrac{c-e}{\Vert c-e \Vert} \qquad r = \dfrac{f \times up}{\Vert f \times up \Vert} \qquad u = r \times f \qquad V = C^{-1}$$

$$T^{-1} = T(-d) \qquad R^{-1} = R^{T} \qquad (A\,B\,C)^{-1} = C^{-1}\,B^{-1}\,A^{-1}$$

**Normales y normal mapping** (`docs/normal_mapping.md`). Las normales se transforman con la inversa
transpuesta; con normal mapping, la normal leída de la textura se lleva al mundo con la base TBN de cada
triángulo (regla de Cramer sobre las diferencias de (u, v) y Gram-Schmidt):

$$N_{\mathrm{mundo}} = (M^{-1})^{T}\,N \qquad N' = T\,n_x + B\,n_y + N\,n_z$$

**Iluminación** (`shaders/iluminacion.frag`). Blinn-Phong por fragmento con luz direccional, 16 puntuales
y una focal; sombras del sol con mapa de profundidad de 4096² y PCF 3×3:

$$I = K_a L_a + \sum_{l} \left[ K_d L_d \max(N \cdot L,\ 0) + K_s L_s \max(N \cdot H,\ 0)^{s} \right] a_l\, f_l \qquad H = \dfrac{L+V}{\Vert L+V \Vert} \qquad a = \dfrac{1}{k_c + k_l\, d + k_q\, d^{2}}$$

**Skinning.** Cada vértice se mueve con hasta 4 huesos; P_i lleva del sistema de la malla al del hueso
animado. Entre keyframes se interpola con lerp y con slerp, escrito a mano:

$$P_i = M^{\mathrm{global}}_i\, B_i^{-1} \qquad p' = \sum_{i=1}^{4} w_i\, P_i\, p \qquad \sum_{i} w_i = 1$$

$$\mathrm{slerp}(q_0, q_1, t) = \dfrac{\sin((1-t)\,\theta)}{\sin\theta}\, q_0 + \dfrac{\sin(t\,\theta)}{\sin\theta}\, q_1 \qquad \cos\theta = q_0 \cdot q_1$$

**Visemas** (`docs/visemas.md`). Alineación por pesos con pausas ancladas a silencios reales, smoothstep
entre marcas y apertura de la boca multiplicada por la energía RMS del audio.

**Movimiento de agentes.** Cada agente va hacia su siguiente nodo y se separa de los vecinos cercanos
(D = distancia de separación); la velocidad se limita a la rapidez deseada y se integra con paso fijo:

$$v_i = v_d\,\hat{d}_i + K \sum_{j} \max\left(0,\ \dfrac{D - d_{ij}}{D}\right) \dfrac{p_i - p_j}{d_{ij}} \qquad p_i \leftarrow p_i + v_i\,\Delta t, \quad \Delta t = \dfrac{1}{60}\ \mathrm{s}$$

**Búsqueda de rutas.** A* ordena por f(n); Dijkstra es el mismo algoritmo con h = 0:

$$f(n) = g(n) + h(n) \qquad h(n) = \Vert p_n - p_{\mathrm{salida}} \Vert$$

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

- Experimentos con 10 semillas (`docs/experimentos.md`): evacuación 82.7 ± 1.8 s (50/50); incendio
  82.9 ± 1.6 s (50/50); sismo: en 4 de 10 corridas no sale nadie (el 3er piso tiene una sola vía de escape).
- Rendimiento: Release 145 FPS con 50 avatares (RTX 5050 Laptop, 1280×720); la simulación usa menos del
  2 % del presupuesto de un paso.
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
