# Guía de sustentación (para los 3 integrantes)

La sustentación vale **3 de 20 puntos**, y el docente puede **pedir cálculos a mano**, cambiar la cámara,
desconectar la IA y lanzar una emergencia no anunciada. Esta guía tiene un cálculo completo con los
números REALES de la app (para comprobarlo en el inspector), las preguntas probables y quién explica qué.

## 1. Cálculo a mano del pipeline (con la cámara libre inicial)

Abrir la app sin mover la cámara: está en el ojo (4.5, 8.8, 0) mirando a +X (pestaña **Cámara**).
Ventana 1280 × 720, fov = 45°, near = 0.1, far = 100.

**Vértice de ejemplo**: esquina de arriba de una puerta del pasillo, en el sistema LOCAL del 3er piso:
p_local = (10, 2.13, 1.785, 1).

**1) Local → mundo** (grafo de escena): el piso 3 cuelga del edificio con M = T(0, 7.2, 0):

```
M = | 1 0 0 0   |      p_mundo = M · p_local = (10, 9.33, 1.785, 1)
    | 0 1 0 7.2 |
    | 0 0 1 0   |
    | 0 0 0 1   |
```

**2) Mundo → vista** (lookAt): f = norm(centro − ojo) = (1, 0, 0); r = norm(f × up) = (0, 0, 1);
u = r × f = (0, 1, 0). Filas r, u, −f y traslación −(r·ojo, u·ojo, −f·ojo):

```
V = |  0  0  1   0   |      p_vista = V · p_mundo = (1.785, 0.53, −5.5, 1)
    |  0  1  0  −8.8 |      (z = −5.5: el punto está 5.5 m DELANTE de la cámara, que mira a −Z de vista)
    | −1  0  0   4.5 |
    |  0  0  0   1   |
```

**3) Vista → recorte** (perspectiva): t = 1/tan(fov/2) = 2.4142; aspecto = 1280/720 = 1.7778.

```
P = | t/asp  0   0                0               |   = | 1.358 0      0       0      |
    | 0      t   0                0               |     | 0     2.4142 0       0      |
    | 0      0   −(f+n)/(f−n)    −2fn/(f−n)       |     | 0     0     −1.002  −0.2002 |
    | 0      0   −1               0               |     | 0     0     −1       0      |
p_clip = P · p_vista = (2.424, 1.2795, 5.3108, 5.5)          (w_clip = −z_vista = 5.5)
```

**4) Recorte → NDC** (división de perspectiva): p_ndc = (2.424, 1.2795, 5.3108) / 5.5 =
**(0.4407, 0.2326, 0.9656)**. Está dentro de [−1, 1]³: el punto NO se recorta.

**5) NDC → ventana** (viewport): x = (0.4407 + 1)/2 · 1280 = **922.1 px**; y = (0.2326 + 1)/2 · 720 =
**443.8 px** (desde abajo); profundidad = (0.9656 + 1)/2 = 0.9828.

**Camino inverso (clic → rayo)**: del píxel se vuelve a NDC, se multiplica por (P·V)⁻¹ en z = −1 y z = 1
(planos cercano y lejano), se divide por w y se obtiene el rayo en mundo: origen = punto cercano,
dirección = lejano − cercano. El rayo se prueba contra la BVH (cajas) y luego contra triángulos
(Möller–Trumbore). Inversas usadas: T⁻¹ = T(−d), R⁻¹ = Rᵀ, (ABC)⁻¹ = C⁻¹B⁻¹A⁻¹.

## 2. Preguntas probables y dónde está la respuesta

| Pregunta | Respuesta corta | Archivo |
|---|---|---|
| ¿Por qué V es la inversa de la cámara? | La cámara es un objeto con M_cam = T(ojo)·R; para ver el mundo desde ella se aplica su inversa: Rᵀ·T(−ojo) | `src/render/camara.cpp` |
| ¿Qué pasa si cambio el fov? | Cambia t = 1/tan(fov/2): más fov, t menor, todo se ve más chico | inspector, pestaña Cámara |
| ¿Por qué w_clip = −z_vista? | La 4.ª fila de P es (0, 0, −1, 0) | `camara.cpp` |
| ¿Cómo se transforman las normales? | Con N = (M⁻¹)ᵀ (la parte 3×3), para que sigan perpendiculares con escalas no uniformes | `matrizNormal` en `src/main.cpp` |
| ¿Qué es el z-fighting y cómo lo evitaron? | Dos caras en el mismo plano; se separan unos mm o se mete una dentro de la otra | `docs/registro_ia.md` (30/11) |
| ¿A* o Dijkstra? | A* con h = distancia en línea recta (admisible): expande menos nodos, misma ruta | pestaña Navegación |
| ¿Cómo se recalculan las rutas? | Al bloquear una puerta, el nodo se marca y cada agente vuelve a correr A* | `src/simulacion/` |
| ¿La IA puede mover al avatar a cualquier lado? | No: solo devuelve JSON; el validador revisa nombres, rutas y confianza; el motor calcula todo | `src/voz/validador.cpp` |
| ¿Qué pasa si desconecto la IA? | Se usa el intérprete local; la simulación y el render siguen | `docs/ensayo_prueba_final.md` |
| ¿Cómo sincronizan la boca? | Visemas por texto + energía RMS del audio; se mide correlación y desfase | `docs/visemas.md` |

## 3. Modificaciones en vivo que conviene ensayar

1. Cambiar fov / near / far / perspectiva-ortográfica en la pestaña **Cámara** y explicar qué cambia en P.
2. Hacer clic en una pared y leer en el inspector el rayo, el triángulo y el punto de intersección.
3. Bloquear una puerta (tecla B o pestaña Navegación) y mostrar que A* recalcula la ruta.
4. Lanzar incendio y sismo con parámetros distintos (pestaña Simulación) y leer las métricas.
5. Decir una orden por voz con la IA desconectada (pestaña Órdenes, tecla V).
6. Apagar las luces y activar las de emergencia.

## 4. Reparto sugerido (cada uno debe dominar su parte)

- **Javier**: pipeline y matemáticas (sección 1), navegación y simulación, arquitectura y voz.
- **Pesantes**: su avatar (escaneo, limpieza, rigging), skinning y animaciones; iluminación y texturas.
- **Kytzia**: su avatar; STT/TTS y visemas; experimentos y métricas (incluida la prueba de STT de 3 hablantes).

## 5. Guion del video de demostración (5–7 min)

1. (0:00) Problema y edificio real: fotos del lugar junto a la misma vista en la app (`docs/comparaciones/`).
2. (0:40) Recorrido con las 5 cámaras; perspectiva y ortográfica; frustum y normales.
3. (1:30) Inspector de vértices: un clic, el rayo y las coordenadas en cada etapa.
4. (2:20) Iluminación: sol con sombras, luces puntuales y focal, apagón y luces de emergencia.
5. (3:00) Simulación: evacuación, incendio (humo) y sismo; A* contra Dijkstra; métricas.
6. (4:00) Orden por voz con la IA conectada y desconectada; respuesta con voz y labios sincronizados.
7. (5:00) Avatares de los integrantes con sus animaciones (reposo, caminar, giro, reacción).
8. (5:40) Resultados experimentales y limitaciones.
