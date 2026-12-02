# Registro de uso de herramientas de IA

Cada sesión importante: fecha, herramienta/modelo, qué se pidió y qué se usó.

## 2026-11-13 — Claude Code (Claude Opus 5.5)

**Qué se pidió:** Bloque 1, paso 1. Crear la estructura base del proyecto con CMake + vcpkg en
modo manifiesto (glfw3, glad, glm) y una ventana 1280x720 que dibuje un triángulo con un vertex
shader y un fragment shader propios. Compilar, ejecutar y explicar cada llamada de OpenGL.

**Qué se usó (generado por la IA y revisado por Javier):**
- `CMakeLists.txt`, `vcpkg.json`, `vcpkg-configuration.json`.
- `src/main.cpp`: ventana con GLFW, carga de OpenGL con GLAD, compilación de shaders, VBO, VAO y
  `glDrawArrays`.
- `shaders/triangulo.vert` y `shaders/triangulo.frag`.
- `docs/dependencias.md`.

**Verificación:** compiló con Visual Studio 2022 (MSVC 19.44, x64, Debug) sin errores ni
advertencias; al ejecutarlo se ve el triángulo con colores interpolados (rojo, verde, azul).

**Notas:** se usó el vcpkg que trae Visual Studio 2022 y el CMake de Visual Studio (no el de Strawberry Perl).

## 2026-11-13 — Claude Code (Claude Opus 5.5) — Bloque 1, paso 2

**Qué se pidió:** reemplazar el triángulo por un cubo 3D con un color por cara y depth test;
matrices M, V, P con glm enviadas como uniforms (gl_Position = P·V·M·p_local). M rota con el
tiempo, V con lookAt según la convención f, r, u del curso, P en perspectiva (45°, 0.1, 100).

**Qué se usó:**
- `src/main.cpp`: cubo de 36 vértices, `miLookAt` propia (filas r, u, −f), `glm::rotate`,
  `glm::perspective`, `glUniformMatrix4fv`, `glEnable(GL_DEPTH_TEST)`.
- `shaders/cubo.vert` y `shaders/cubo.frag` (reemplazan a los del triángulo).

**Verificación:** compila sin advertencias; al ejecutar, el cubo gira con las caras ocultas bien
tapadas. Al inicio el programa compara `miLookAt` con `glm::lookAt`: diferencia máxima 0.

## 2026-11-13 — Claude Code (Claude Opus 5.5) — Bloque 1, paso 3

**Qué se pidió:** sistema de cámaras (libre WASD + mouse, orbital, cenital, inspección fija) con
tecla para cambiar, otra tecla para perspectiva/ortográfica, V siempre con miLookAt, 3-4 cubos con
su propia M y mostrar cámara/proyección activas.

**Qué se usó:**
- `src/render/camara.h` y `camara.cpp`: `calcularOjoCentroUp` por tipo de cámara, `miLookAt`
  (movida desde main), `matrizProyeccion` (perspectiva u ortográfica con el mismo alto visible
  a la distancia del objetivo).
- `src/main.cpp`: teclas C (cámara) y P (proyección) con callback; WASD + mouse en la libre;
  flechas en la orbital; 4 cubos con M = T·R·S; título de ventana y consola con el estado.

**Verificación:** compila sin advertencias. Se probaron las 4 cámaras y ambas proyecciones con
capturas: la cenital usa up = (0,0,−1) para evitar f × up = 0.

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 1, paso 4

**Qué se pidió:** quinta cámara, "seguimiento", detrás de un objeto en movimiento (por ahora un
cubo que recorre la escena; después será el avatar): ojo = pos − distancia·dir + altura·(0,1,0),
centro = pos, con interpolación para que no salte. Incluirla en el ciclo de la tecla C.

**Qué se usó:**
- `src/render/camara.h` y `camara.cpp`: `TipoCamara::Seguimiento`, `actualizarSeguimiento`
  (ojo y centro ideales + `glm::mix` con alfa = 1 − e^(−suavidad·dt), independiente de los FPS).
- `src/main.cpp`: recorrido rectangular de 4 puntos a 2 u/s (`posicionEnRecorrido`), quinto
  cubo con M = T·R_y(atan2(dir.x, dir.z))·S para que su cara roja mire hacia donde avanza;
  la tecla C ahora cicla entre 5 cámaras.

**Verificación:** compila sin advertencias. En la ventana se vio la cámara detrás del cubo móvil.
Las esquinas se revisaron con una simulación a 60 Hz (programa aparte, no incluido en el repo):
el ojo se mueve como máximo 0.39 unidades por cuadro (sin suavizar saltaría 5.66) y la mirada
gira como máximo 4° por cuadro; el giro en la esquina dura unos 0.5 s.

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 1, paso 5

**Qué se pidió (cambio pedido por el profesor):** que la cámara libre, al mirar hacia abajo y
girar a los lados, desplace la vista en vez de girar la imagen. Orientación con base propia r, u, f;
mouse horizontal = rotación alrededor de u, vertical = alrededor de r; re-ortonormalizar cada
cuadro; tecla R para enderezar el horizonte; V = miLookAt(ojo, ojo + f, u); sin límite de ±89°.

**Qué se usó:**
- `src/render/camara.h` y `camara.cpp`: `fLibre` y `uLibre` reemplazan a yaw/pitch;
  `rotarAlrededor` (fórmula de Rodrigues), `ortonormalizar` (Gram-Schmidt), `rotarLibre`,
  `enderezarHorizonte` (r = norm(f × Y), u = r × f; si f es vertical se aplana la r actual).
- `src/main.cpp`: el mouse llama a `rotarLibre`; WASD usa f y r propios; tecla R.

**Verificación:** compila sin advertencias y el programa arranca. Con un programa de prueba aparte
(no incluido en el repo), cámara en y = 7 mirando hacia abajo y giro de 10° a la derecha: con la
base propia dos puntos del piso se desplazan juntos en pantalla (giro de la imagen 0.00°); con el
método anterior (yaw alrededor de Y del mundo, up = (0,1,0)) la imagen giraba 17° en NDC. Tras R,
r.y = 0 y f no cambia. Tras 100 000 giros pequeños, |f| = |u| = 1 y f·u = 0. No se probó a mano con
el mouse en la ventana (la pantalla estaba en uso).

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 1, inspector de vértices

**Qué se pidió (pedido como "paso 4"):** agregar Dear ImGui y un "Inspector de vértices": elegir
cubo y uno de sus 8 vértices; mostrar M, V, P (4x4) y el vértice en cada etapa (local, mundo,
vista, recorte, NDC, ventana), calculado en la CPU con las mismas matrices del shader; resaltar el
vértice en la escena; editar ojo, fov, near, far, cámara y proyección en vivo.

**Qué se usó:**
- `vcpkg.json` y `CMakeLists.txt`: imgui con los bindings de GLFW y OpenGL 3; `src/` como
  carpeta de includes. Justificación en `docs/dependencias.md`.
- `src/interfaz/inspector.h/.cpp`: `verticeCubo` (esquina i por bits), `calcularEtapas` (M·p,
  V·p, P·p, división por w, viewport, prueba de recorte -w ≤ x,y,z ≤ w) y el panel.
- `src/render/camara`: fov, near y far pasan a ser campos de `Camara` (editables).
- `src/main.cpp`: las 5 M se calculan una vez por cuadro y las usan el dibujo y el inspector;
  punto blanco (GL_POINTS, 12 px, sin depth test) con la M del cubo elegido; en la cámara libre
  se mira con clic derecho mantenido para que el mouse quede libre para el panel.

**Verificación:** compila sin advertencias. Programa de prueba aparte (no incluido en el repo):
cubo 2, vértice 7, cámara orbital por defecto y 1280x720 → ventana (270.25, 593.13, 0.984),
idéntico a `glm::project` (diferencia 0). El panel no se revisó en pantalla (estaba en uso).

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 1, picking con ray casting

**Qué se pidió:** al hacer clic izquierdo (fuera del panel), reconstruir el rayo en mundo con las
inversas (ventana → NDC con y invertida → recorte en z = −1 y z = +1 → vista con P^-1 → mundo con
V^-1), intersecarlo con cada triángulo de cada cubo (Möller–Trumbore a mano, usando M), mostrar
objeto, triángulo, punto y distancia en el panel, dibujar el rayo y el impacto. Debe funcionar
también en ortográfica.

**Qué se usó:**
- `src/render/picking.h/.cpp`: `rayoDesdeVentana` (con división entre w tras P^-1),
  `intersecarTriangulo` (Möller–Trumbore con regla de Cramer), `lanzarRayo` (vértices a mundo con
  M y el impacto de menor t).
- `src/interfaz/inspector`: sección "Picking" con los pasos del rayo y el resultado.
- `src/main.cpp`: clic izquierdo detectado al presionar, mouse escalado de ventana a framebuffer,
  línea amarilla (GL_LINES) y punto rojo en el impacto, en mundo (M = I).

**Verificación:** compila sin advertencias y el programa arranca. Programa de prueba aparte (no
incluido en el repo), cámara orbital por defecto, 1280x720: clic en el centro → cubo 0, cara +Z,
punto (0, 0.211, 0.5), t = 5.357, igual en perspectiva y ortográfica. Clic en la proyección del
centro de la cara +Z del cubo 2 → error 1e-7 en ambas proyecciones; en perspectiva el rayo pasa por
el ojo y en ortográfica es paralelo a f. Esa prueba encontró un fallo: el centro cae en la diagonal
compartida por los dos triángulos de la cara y, por redondeo, el rayo no tocaba ninguno y llegaba a
la cara de atrás. Se corrigió con una tolerancia de 1e-5 en u, v. El clic real en la ventana no se
probó a mano (la pantalla estaba en uso).

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 1, gizmos de transformación

**Qué se pidió:** gizmos de traslación, rotación y escala hechos a mano (sin ImGuizmo) para el cubo
seleccionado con el picking; teclas T/R/E o botones del panel; 3 ejes (X rojo, Y verde, Z azul)
en el centro del objeto; arrastrar un eje cambia solo esa componente; M = T·R·S actualizada y
visible en el inspector.

**Qué se usó:**
- `src/interfaz/gizmo.h/.cpp`: `Transformacion` (posición, ángulos de Euler con R = Ry·Rx·Rz,
  escala), `matrizModelo`, `ejesGizmo` (traslación: ejes del mundo; escala: columnas de R;
  rotación: eje de cada ángulo de Euler), `aVentana`, `ejeBajoMouse` (distancia en píxeles al eje
  proyectado) y `arrastrarGizmo` (k = (m·s)/|s|² para traslación y escala; ángulo barrido
  alrededor del centro en pantalla con atan2 para rotación).
- `src/main.cpp`: cubos 0-3 editables (el móvil lo controla el recorrido); el seleccionado pausa
  su giro; clic sobre un eje = arrastre, clic en otro lado = picking/selección; ejes dibujados
  sin depth test y el activo en amarillo. **Enderezar horizonte pasa de R a H** (R es rotar).
- `src/interfaz/inspector`: sección "Gizmo" con modo, T, R (grados) y S del seleccionado.

**Verificación:** compila sin advertencias y el programa arranca. Programa de prueba aparte (no
incluido en el repo): M nueva = M anterior (dif. 0); sumar d a cada ángulo de Euler = girar d
alrededor del eje dibujado (dif. 6e-8); arrastrar 60 px sobre el eje X mueve el centro 60 px en
pantalla y solo cambia x; mover el mouse perpendicular al eje no cambia nada; k = 0.5 en escala Y
da ×1.5; en la cámara cenital, girar el mouse 30° antihorario da +30° en Y y una esquina del cubo
gira 30° en pantalla. El arrastre real con el mouse no se probó a mano (pantalla en uso).

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 1, visualización de depuración

**Qué se pidió:** casillas en el panel para 1) frustum de una cámara congelada visto desde otra
(8 esquinas con (P·V)^-1 sobre el cubo NDC), 2) normales de cada cara, 3) planos near/far y
4) estado de clipping del vértice del inspector (cada desigualdad −w ≤ x, y, z ≤ w).

**Qué se usó:**
- `src/render/depuracion.h/.cpp`: `esquinasFrustum` ((P·V)^-1 sobre (±1, ±1, ±1, 1) y división
  entre w) y `normalesCaras` (normal local por producto cruz y paso a mundo con la matriz normal
  N = (M^-1)^T).
- `src/interfaz/inspector`: sección "Depuracion" (botón congelar, 4 casillas) y tabla de las
  6 desigualdades con su plano (izquierdo, derecho, inferior, superior, near, far).
- `shaders/cubo.frag`: uniform `uAlfa` para dibujar los planos semitransparentes.
- `src/main.cpp`: buffer de depuración que se llena cada cuadro; 12 aristas del frustum (esquinas
  que difieren en un bit), planos con blending sin escribir profundidad, normales naranjas.

**Verificación:** compila sin advertencias, arranca y los shaders compilan sin errores. Programa de
prueba aparte (no incluido en el repo): las 8 esquinas vuelven a NDC (±1, ±1, ±1) y están a
profundidad 0.1 y 100 del ojo; en ortográfica near y far miden igual (8.84 x 4.97), en perspectiva
el far es 1000 veces el near; las 6 normales apuntan hacia afuera; con S = (3, 0.5, 1) una normal
diagonal transformada con M deja de ser perpendicular (producto 2.88) y con N sí (0.000); un punto
antes del near falla solo −w ≤ z y uno muy a la izquierda falla solo −w ≤ x. No se revisó en
pantalla (estaba en uso).

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 2, paso 1: iluminación Blinn-Phong

**Qué se pidió:** piso y shader Blinn-Phong por fragmento con 1 luz direccional, 2 puntuales con
atenuación (constante, lineal, cuadrática) y 1 focal con ángulo interno/externo; normales con
N = (M^-1)^T; panel para encender/apagar, mover y cambiar color/intensidad; botones "Apagón" y
"Luces de emergencia" (puntuales rojas que parpadean).

**Qué se usó:**
- `shaders/iluminacion.vert/.frag`: Blinn-Phong en mundo (ambiente + difusa max(N·L, 0) +
  especular max(N·H, 0)^brillo con H = norm(L + V)), atenuación 1/(kc + kl·d + kq·d²) y
  borde suave del foco con los cosenos de los ángulos interno/externo. `cubo.vert/.frag` quedan
  para líneas y puntos de depuración.
- `src/render/luces.h/.cpp`: estado de las luces, `atenuacion`, `aplicarApagon`,
  `luzEmergencia` (4 rojas en las esquinas del recorrido, onda cuadrada de 1 Hz alternada) y
  `enviarLuces` (solo envía las puntuales encendidas).
- `src/interfaz/panel_luces.h/.cpp`: ventana "Iluminacion" con los controles y una calculadora
  de atenuación para una distancia de prueba.
- `src/main.cpp`: normal de cara por producto cruz en cada vértice (9 floats), piso de 30 x 30 en
  y = −0.5, N = (M^-1)^T por objeto en la CPU (uniform mat3) y puntos que marcan cada luz.

**Verificación:** compila sin advertencias y los shaders compilan y enlazan sin errores. Se vio en
pantalla: cubos sombreados y el círculo del foco en el piso; "Apagón" deja la escena casi negra;
"Luces de emergencia" muestra zonas rojas que alternan. Ejemplo numérico revisado con un cálculo
aparte (cara superior del cubo 0 y puntual cálida a d = 3).

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 2: modelo de iluminación del profesor

**Qué se pidió:** ajustar la iluminación a la notación de la clase del 21/10: cada luz con La, Ld,
Ls (RGB) y cada objeto con material Ka, Kd, Ks y brillo; por luz
Ka·La + [Kd·Ld·max(N·L,0) + Ks·Ls·max(N·H,0)^brillo]·atenuación·factor_foco. Esos nombres en
shader, código y panel (editar el material del cubo seleccionado); mantener Blinn-Phong con H y
explicar en un comentario la diferencia con Phong (R·V).

**Qué se usó:**
- `shaders/iluminacion.frag`: structs `Material {Ka, Kd, Ks, brillo}` y luces con `La, Ld, Ls`;
  función `aporteLuz` con la fórmula exacta (la ambiental queda fuera de la atenuación y del
  foco); comentario Phong vs Blinn-Phong. `uLaEscena` = ambiental general, para el apagón.
- `src/render/luces.h/.cpp`: `Material`, `materialDeColor`, `enviarMaterial`; luces con La/Ld/Ls.
- `src/interfaz/panel_luces`: La/Ld/Ls por luz y Ka/Kd/Ks/brillo del cubo seleccionado.
- `src/main.cpp`: un material por cubo y otro para el piso. Los colores por cara ya no se ven
  en la escena iluminada (el color lo da Kd); el picking nombra las caras por dirección.
- **Arreglo:** un clic rápido (presionar y soltar entre dos cuadros) se perdía porque el botón
  se leía una vez por cuadro; ahora un callback de GLFW registra cada PRESS.

**Verificación:** compila sin advertencias, los shaders compilan. En pantalla: escena iluminada
con los nuevos materiales; clic en el cubo rojo lo selecciona (ahora sí con clic rápido) y el
panel muestra su Ka, Kd, Ks y brillo. Ejemplo numérico revisado con un cálculo aparte.

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 2, paso 2: texturas

**Qué se pidió:** texturas con stb_image: coordenadas (u, v) en los vértices del cubo y del piso,
2 texturas (baldosa repetida con GL_REPEAT en el piso y otra para los cubos), mipmaps y filtrado;
Kd = textura · material; panel para activar/desactivar y elegir REPEAT/CLAMP_TO_EDGE y
NEAREST/LINEAR.

**Qué se usó:**
- `stb` (vcpkg, `find_package(Stb)`), justificado en `docs/dependencias.md`.
- `assets/texturas/generar_texturas.py`: genera `baldosa.png` y `caja.png` (256x256) sin
  imágenes de terceros, armando el PNG a mano con zlib. Los PNG se suben con Git LFS.
- `src/render/textura.h/.cpp`: `cargarTextura` (volteo vertical, `glTexImage2D`,
  `glGenerateMipmap`, textura blanca 1x1 si falla) y `aplicarOpciones` (wrap S/T, filtro de
  magnificación y de minificación con o sin mipmaps).
- Shaders: atributo `aUV` (location 3), `sampler2D uTextura`, `Kd = uMaterial.Kd · texture(...)`.
- `src/main.cpp`: 11 floats por vértice; u, v de 0 a 1 por cara del cubo y de 0 a 15 en el piso
  (una baldosa por unidad de mundo).
- Panel "Iluminacion" → "Texturas".

**Verificación:** compila sin advertencias. En pantalla: piso con baldosas repetidas y cubos con la
caja teñida por su Kd; con CLAMP_TO_EDGE el piso muestra una sola baldosa en la esquina y el
resto repite el borde; con NEAREST sin mipmaps aparece aliasing en el piso lejano.

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 2, paso 3: edificio con Assimp y grafo de escena

**Qué se pidió:** copiar el modelo BORRADOR (`.glb`, `.json`, 3 `.py` a `assets/edificio/`, 2
imágenes a `docs/`) y anotarlo como borrador; cargarlo con Assimp en un grafo de escena que respete
la jerarquía (M_mundo = M_padre · M_local, recursivo; Piso3 con +6 en Y); materiales glTF a
Ka/Kd/Ks/brillo con vidrio y reja transparentes; picking, inspector y gizmos sobre las mallas
(nombre del nodo en el panel); aceleración espacial con conteo de triángulos con y sin ella; cámara
libre en (2, 7.6, 0) mirando a +X; cubos de prueba ocultos con una casilla.

**Qué se usó:**
- `assimp` 6.0.2 (vcpkg), justificado en `docs/dependencias.md`; borrador anotado en `README.md`.
- `src/escena/aabb.h`: AABB y rayo contra AABB (losas).
- `src/escena/grafo.h/.cpp`: copia del árbol de Assimp (matrices por filas -> glm por columnas),
  mallas sin índices con normal de cara, material PBR -> Ka = Kd = color base,
  Ks = 0.5·(1 − rugosidad), brillo = 2 + 126·(1 − rugosidad), alfa = A del color base;
  `actualizarTransformaciones` recursiva; pivote = centro de la caja del subárbol para el gizmo.
- `src/escena/bvh.h/.cpp`: BVH sobre las AABB de las 110 mallas (mediana en el eje más largo,
  hojas de 2), recorrido con pila y corte por el mejor t; fuerza bruta solo para comparar.
- Shader: `uMaterial.alfa`, normal invertida en caras traseras (`gl_FrontFacing`).
- `src/main.cpp`: opacas primero, transparentes de atrás hacia adelante con blending y sin escribir
  profundidad; selección del elemento (padre de la malla tocada); luces movidas al piso 3.

**Verificación:** compila sin advertencias. Programa de prueba aparte (no incluido): 200 nodos,
110 mallas, 3396 triángulos; vértice de puerta (7, 2.1, 1.4) -> (7, 8.1, 1.4) en mundo; 144 rayos
desde la cámara inicial: 305 triángulos + 40 cajas en promedio con BVH contra 3396 sin aceleración,
0 resultados distintos; mover MuroPasilloNorte +1 en Z mueve su puerta a z = 2.4. En pantalla: vista
del pasillo desde el vestíbulo; clic en un muro muestra su ruta, la tabla del grafo y el gizmo.

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 2, paso 3 (actualización del borrador)

**Qué se pidió:** copiar la carpeta `modelo_borrador` al repo e integrar el edificio (Assimp, grafo
de escena, materiales, transparencia, picking/inspector/gizmos, aceleración espacial, cámara en el
vestíbulo, casilla de cubos).

**Qué se hizo:** la integración ya estaba en el commit 2798ecb. La carpeta de origen tenía una
versión más nueva del borrador (Vitrina movida de x = 30.0 a x = 31.5); se copiaron
`armar_json.py`, `edificio_borrador.json`, `edificio_borrador.glb` y las vistas previas de `docs/`.

**Verificación:** compila sin advertencias; el programa carga 200 nodos, 110 mallas, 3396
triángulos y arma la BVH (127 nodos). La cámara libre arranca en (2, 7.6, 0) mirando a +X.

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 3, paso 1 (navegación)

**Qué se pidió:** grafo de navegación desde el JSON del edificio (nodo por ambiente, por puerta/vano
y por escalera de salida; peso = distancia euclidiana), A* a mano con heurística en línea recta y
Dijkstra para comparar; panel con origen por clic en el piso, ruta dibujada, longitud y nodos
expandidos; bloquear/desbloquear puerta o escalera (clic + tecla B) con recálculo.

**Qué se usó:**
- `nlohmann-json` 3.12.0 (vcpkg), justificado en `docs/dependencias.md`.
- `src/navegacion/grafo_nav.h/.cpp`: lectura del JSON, nodos (ambiente, puerta, paso, escalera,
  salida), aristas dentro de cada ambiente, `buscarRuta` (A* con lista abierta en
  `std::priority_queue`; Dijkstra = mismo código con h = 0).
- `src/interfaz/panel_navegacion.h/.cpp`: tabla A* vs Dijkstra, ruta, lista de bloqueados.
- `src/main.cpp`: origen = impacto del picking si cae en el suelo de un ambiente (y ≈ 0 en el
  sistema del piso); tecla B / botón bloquean el nodo más cercano al último clic (≤ 2.5 m);
  dibujo del grafo y de la ruta en mundo (p_mundo = M_piso · p_piso).
- Simplificaciones declaradas en `README.md`.

**Verificación:** compila sin advertencias. Programa de prueba aparte (no incluido): 41 nodos,
139 aristas, 3 salidas; desde 5 orígenes A* y Dijkstra dan la misma longitud y A* expande menos
(p. ej. Pasillo (30, 0): 28.010 m, 20 vs 32 nodos); bloqueando escaleras la ruta cambia y con las
tres bloqueadas no hay ruta. La prueba detectó y se corrigió que la Escalera A quedaba asignada a
la terraza (tolerancia de borde) y la ruta cruzaba el muro sin pasar por la reja. En la ventana:
clic en el piso del pasillo -> 17.68 m (A* 12, Dijkstra 20 nodos); B junto al paso
Vestíbulo-Pasillo lo bloquea y la ruta pasa a la Escalera B (51.01 m, 26 vs 29).

## 2026-11-14 — Claude Code (Claude Opus 5.5) — Bloque 3: modo de clic

**Qué se pidió:** (1) confirmar que `assets/edificio` tiene el borrador con nombres Izq/Der y, si
no, copiarlo desde Sync; (2) selector de modo de clic (Seleccionar/Gizmo, Origen de ruta,
Bloquear) para que poner el origen no seleccione ni mueva el piso.

**Qué se hizo:** (1) no se copió nada: ni el repo ni la carpeta de Sync (ni otra carpeta del
usuario) tienen `MuroPasilloIzq`/`MuroPasilloDer`; Sync sigue con la versión del 14/11 17:59 y
copiarla desharía la corrección a `Piso3`. (2) `ModoClic` en `panel_navegacion.h`; en los modos
Origen y Bloquear el clic hace su propio picking con la BVH y no toca la selección ni el gizmo;
`fijarOrigen` y `alternarBloqueo` en `panel_navegacion.cpp`; la tecla B usa el último punto
tocado en cualquier modo.

**Verificación:** compila sin advertencias. En la ventana: modo Origen + clic en el piso del
pasillo -> origen (8.95, 0), 17.88 m, sin selección; modo Bloquear + clic junto al paso
Vestíbulo-Pasillo -> bloqueado, ruta a la Escalera B (49.03 m, A* 26 vs Dijkstra 29).

## 2026-11-17 — Claude Code (Claude Opus 5.5) — Bloque 3: edificio desde el plano de evacuación

**Qué se pidió:** copiar desde Sync el borrador nuevo (basado en el plano oficial de evacuación
del 3er piso) a `assets/edificio/` y `docs/`; verificar que el grafo de navegación se arme bien
(salidas, pasos abiertos, puertas) y que A* encuentre ruta desde varios ambientes; actualizar
README, `dependencias.md` y este registro.

**Qué se hizo:**
- Copiados `armar_json.py`, `edificio_borrador.json`, `vista_previa.py` y, a `docs/`,
  `plano_evacuacion_piso3_2018.jpg`, `vista_planta.png`, `vista_3d.png`.
- El `.glb` de Sync era el modelo anterior (todavía con Vitrina, EscaleraB y FondoPasillo; sin
  Escalera01_325 ni MuroEFIN). Se regeneró con `generar_edificio.py` desde el JSON nuevo (trimesh
  5.2.1 y numpy 2.5.5 en un entorno temporal, fuera del repo): 219 nodos, 122 mallas, 3768
  triángulos, todos los nombres del JSON presentes.
- El código no depende de nombres de elementos (la navegación lee todo del JSON); solo se
  corrigieron comentarios (`inspector.h`, `main.cpp`).

**Verificación:** compila sin advertencias; el programa carga el modelo, arma la BVH y la
navegación (52 nodos, 207 aristas, 2 salidas). Programa de prueba aparte (no incluido) con
`grafo_nav.cpp`: 23 ambientes, 23 puertas/vanos/rejas, 2 pasos (Vestíbulo-Pasillo y
TerrazaIngreso-TerrazaLateral), salidas `Escalera01_325` y `EscaleraExterior_CONFIRMAR`; toda
puerta de pasillo une el pasillo con un ambiente. Desde el centro de los 23 ambientes hay ruta y A*
y Dijkstra dan la misma longitud. Ejemplo A*: Pasillo (25, 0) -> Paso Vestíbulo-Pasillo >
CajaEscalera01_Pasillo/vano1 > Escalera01_325 > salida, 30.209 m, A* 19 vs Dijkstra 49 nodos
expandidos (Pasillo (10, 0): 15.209 m, 11 vs 30). Bloqueando `Escalera01_325` la ruta sale por la
mampara y la terraza a `EscaleraExterior_CONFIRMAR` (37.961 m); con las dos bloqueadas no hay ruta.

## 2026-11-17 — Claude Code (Claude Opus 5.5) — Textura del piso (mapeo planar)

**Qué se pidió:** copiar `terrazo.png` a `assets/texturas/` (Git LFS) y, en el shader de
iluminación, texturizar las mallas de material "granito" con mapeo planar desde la posición en
mundo: uv = p_mundo.xz / TAM_BALDOSA (0.30 m, configurable, provisional), GL_REPEAT y mipmaps;
color = Kd · textura. Explicar por qué funciona en el piso y qué pasaría en una pared.

**Qué se usó:**
- `shaders/iluminacion.frag`: `uMapeoPlanar` y `uTamBaldosa`; uv = vPosMundo.xz / uTamBaldosa en
  lugar de vUV cuando el mapeo planar está activo. El resto (Kd = Kd_material · textura) no cambia.
- `src/render/textura.h`: `tamBaldosa` en `OpcionesTextura`; slider en el panel Iluminación.
- `src/main.cpp`: carga `terrazo.png`; al dibujar el edificio, solo las mallas con
  `nombreMaterial == "granito"` activan textura y mapeo planar; wrap/filtro/mipmaps del panel
  también se aplican al terrazo.
- `terrazo.png`: origen y licencia por confirmar (anotado en `dependencias.md`).

**Verificación:** compila sin advertencias; el programa carga terrazo.png (512x512). En la
ventana: el piso del pasillo muestra el terrazo continuo entre ambientes y suavizado a lo lejos
(mipmaps); el slider cambia el tamaño (0.30 m -> 1.50 m agranda el patrón 5 veces). Ejemplo:
p_mundo = (10.45, 6.0, −0.72) -> uv = (34.833, −2.4) -> con GL_REPEAT (0.833, 0.6) -> texel
(426, 307) de 512x512. En una pared (z constante) todo un segmento vertical tiene el mismo (x, z):
(10.45, 6.0, 1.83) y (10.45, 8.5, 1.83) dan el mismo texel (426, 51) -> franjas verticales.

## 2026-11-17 — Claude Code (Claude Opus 5.5) — Bloque 3, paso 2 (agentes y evacuación)

**Qué se pidió:** simulación de paso fijo (1/60 s, acumulador) separada del render, con Pausa/Play,
x2/x4 y semilla reproducible; cola de comandos (teclado y panel encolan, la simulación aplica al
inicio de cada paso); N agentes (30–100) en aulas, laboratorios y oficinas, dibujados como
cilindros con color por estado; máquina de estados Normal → Alerta → Evacuando ⇄ Esperando →
Evacuado con recálculo si se bloquea la ruta; movimiento a ~1.3 m/s con separación (r = 0.25 m) y
sin atravesar muros; métricas en el panel y CSV en `pruebas/`.

**Qué se usó (sin dependencias nuevas, solo la biblioteca estándar):**
- `src/simulacion/comandos.h`: `Comando`, `ColaComandos` (deque + mutex).
- `src/simulacion/simulacion.h/.cpp`: agentes, estados, `actualizarSimulacion` (acumulador),
  `pasoSimulacion` (estados, velocidad deseada, separación, Euler, solapes y contactos, muros,
  llegada a nodos), `aplicarComando` (valida que solo se bloqueen aberturas). Azar con `mt19937`
  y conversión propia a [a, b) para que la semilla dé lo mismo con cualquier compilador.
- `src/navegacion/grafo_nav`: además, tramos sólidos de muro (aberturas ordenadas por `pos`, que en
  el JSON vienen desordenadas) y barandas; ancho y normal de cada puerta.
- `src/metricas/metricas.h/.cpp`: resumen y `exportarCSV`.
- `src/interfaz/panel_simulacion`, `src/render/cilindro`; `panel_navegacion` ahora encola
  `BloquearAbertura` en vez de cambiar el grafo; `main.cpp`: teclas I, Espacio, 1/2/4.

**Verificación:** compila sin advertencias. Programa de prueba aparte (no incluido), sin ventana:
- Durante el desarrollo detectó atascos y se corrigieron: agentes que daban la puerta por cruzada
  desde el lado del aula y quedaban deslizando contra el muro (ahora solo avanzan si ven el nodo
  siguiente, cruzan por un punto 0.6 m al otro lado y recalculan con A* si lo pierden de vista) y dos
  agentes que entraban a la vez por una puerta de 0.8 m (ahora quien cruza tiene prioridad).
- N = 50, semilla 1: con cuadros de 1/60 s a x1, 1/30 s a x4 y 1/144 s a x2 los resultados son
  idénticos bit a bit (posiciones, tiempos, contactos): 50 evacuados, total 46.917 s, medio
  26.815 s, 44 contactos.
- 20 semillas × {30, 100} agentes: las 40 corridas terminan (peor total 55.45 s); ningún agente
  queda fuera de un ambiente (no atraviesa muros).
- Bloqueando `Escalera01_325` en el paso 600 todos salen por `EscaleraExterior_CONFIRMAR`; con las
  dos bloqueadas los 60 quedan "sin ruta" (Esperando) y al desbloquear la exterior salen todos.
En la ventana (cámara cenital ortográfica): estados con sus colores, colas en las puertas; con la
semilla 1 el panel da los mismos 46.92 s / 26.82 s / 44 contactos aunque la alarma se dio en otro
instante y se pasó a x4 a mitad; CSV exportado a `pruebas/evacuacion_n50_s1_*.csv`; bloqueo de la
escalera con el modo Bloquear -> 50 por la escalera exterior (53.25 s).

## 2026-11-17 — Claude Code (Claude Opus 5.5) — Bloque 3, paso 3 (escenarios)

**Qué se pidió:** (1) incendio con foco por clic o al azar con semilla, propagación por
ambientes con tiempo configurable, humo que frena a los agentes y bloqueo de aberturas sobre un
umbral, con recálculo; (2) sismo con duración, bloqueos al azar de puertas y una escalera,
escombros en el pasillo y estado Protegiendose antes de evacuar; (3) evacuación general. Panel para
elegir escenario, comandos encolados y métricas por escenario al CSV (escenario y semilla).

**Qué se usó:**
- `src/simulacion/escenarios.h/.cpp`: modelo de fuego (I = min(1, (t − t_ign)/T_prop), contagio a
  vecinos en t_ign + T_prop), humo (producción + difusión entre vecinos − ventilación en terrazas,
  Euler explícito), bloqueo por umbral; sismo (Fisher–Yates parcial para las puertas, una escalera,
  escombros contra un muro del pasillo con dirección "libre").
- `simulacion.h/.cpp`: escenario, `rngEscenario`, `tInicioReaccion`, estado Protegiendose,
  `aplicarBloqueo` compartido (manual, fuego y sismo), freno por humo, exposición al humo,
  separación y esquive de escombros; Reiniciar libera los bloqueos del escenario.
- `comandos.h`: `IniciarIncendio`, `IniciarSismo` (con sus parámetros). `metricas`: CSV por
  escenario. `panel_simulacion`: selector y parámetros; `panel_navegacion`: modo "Foco de incendio";
  `main.cpp`: tecla I = escenario elegido, capa de fuego/humo y escombros.

**Verificación:** compila sin advertencias. Programa de prueba aparte (no incluido), sin ventana:
- Fuego, foco Aula3, T_prop = 45 s: I(10 s) = 0.222 = 10/45, bloqueo de su puerta a 22.5 s
  (I = 0.5), el Pasillo se enciende a los 45.0 s y desde él casi todo a los 90 s.
- Evacuación, incendio y sismo (N = 50, semilla 1): idénticos bit a bit con cuadros de 1/60 s x1,
  1/30 s x4 y 1/144 s x2.
- 15 semillas × {30, 100} agentes en incendio y en sismo: las 60 corridas terminan (evacuados +
  atrapados = N); ningún agente quedó fuera de un ambiente ni dentro de un escombro.
En la ventana (cenital ortográfica): foco elegido con clic en Aula3 → 50/50 en 47.43 s, primer
bloqueo 22.5 s; con T_prop = 21 s el pasillo bloquea sus puertas a 31.5 s y quedan 16 atrapados;
sismo semilla 1 → agentes violeta durante 15 s, 4 escombros, 43 evacuados y 7 atrapados en 62.10 s
(igual que sin ventana). CSV en `pruebas/` (evacuación e incendio regenerados con el mismo
`exportarCSV` por un programa aparte, sismo exportado desde la ventana).

## 2026-11-17 — Claude Code (Claude Opus 5.5) — Bloque 3: fuego por tramos del pasillo

**Qué se pidió:** el Pasillo como una sola celda encendía de golpe a sus 18 vecinos. Partirlo en
tramos de ~5 m (solo para fuego/humo, sin tocar la navegación), con cada habitación vecina del
tramo de su puerta y tramos contiguos vecinos; bloquear solo las puertas del tramo encendido;
mostrar intensidad y humo por celda; rehacer el ejemplo numérico; volver a correr el barrido;
revisar el botón Exportar CSV con un clic real.

**Qué se usó:** `CeldaFuego` en `simulacion.h` (nombre, ambiente, rectángulo, aberturas);
`construirCeldas` en `escenarios.cpp` (31 celdas: 22 ambientes + 9 tramos del Pasillo; cada
abertura va al tramo que contiene su x); vecinas por abertura compartida o borde de tramo; el
bloqueo usa las aberturas de la celda. `main.cpp`: bordes de celda, fuego por I y velo de humo con
opacidad 0.7·H. Métricas: "celdas en llamas" en el panel y el CSV. El mensaje de exportación
muestra el t simulado del guardado.

**Verificación:** compila sin advertencias. Programa de prueba aparte (no incluido):
- Foco Aula3 (T_prop = 45 s): Aula3 solo es vecina de Pasillo[3] (x 17.90–22.68, su puerta en
  x = 22.26). Ignición: Aula3 0 s, Pasillo[3] 45 s, Pasillo[2] y [4] 90 s, Pasillo[1], [5],
  Aula2 y SalaProfesores_315 135 s, Pasillo[0], [6], Aula5, LabA, OfLab, LabC, OfSec317 180 s,
  Pasillo[7], Vestíbulo... 225 s. El Paso Vestíbulo-Pasillo se bloquea a 202.5 s (antes: 67.5 s).
- Evacuación, incendio y sismo idénticos a 1/60 x1, 1/30 x4 y 1/144 x2.
- Barrido 15 semillas × {30, 100}: incendio (T_prop 45 s) y sismo, las 60 terminan; incendio
  T_prop = 10 s, las 30 terminan (a lo más 13 aberturas bloqueadas; hay atrapados cuando el fuego
  alcanza Pasillo[0]). Ningún agente fuera de un ambiente ni dentro de un escombro.
En la ventana: foco al azar (LaboratorioA_314) se ve avanzar tramo a tramo; 50/50 en 46.98 s,
igual que sin ventana. Exportar CSV con un clic real (mover, presionar 0.12 s, soltar): escribe
`pruebas/incendio_n50_s1_*.csv` (hora del archivo = hora del clic) y muestra "Guardado (t = …)".
Un intento anterior no exportó porque el clic cayó en la tabla de puertas, no en el botón.

## 2026-11-17 — Claude Code (Claude Opus 5.5) — Bloque 4, paso 1 (avatar para Mixamo)

**Qué se pidió:** script de Blender (bpy, background) en `assets/avatares/preparar_avatar.py` que
importe el .glb del avatar (ruta en config_local.json), lo reduzca con Decimate a ~40 000
triángulos conservando UV, lo escale a 1.70 m con pies en y = 0, centrado y mirando a +Z, aplique
transformaciones, reduzca la textura a 2048x2048 y exporte FBX con textura embebida y un render
de frente y perfil. Modelos fuera del repo; .gitignore con avatares_PRIVADO y datos_privados.

**Qué se usó:** Blender 5.3 (`bpy`): import glTF con `merge_vertices`, unión en una malla,
`transform_apply`, modificador DECIMATE (COLLAPSE), `Image.scale` + PNG, export FBX
(`axis_forward='-Z'`, `axis_up='Y'`, `FBX_SCALE_ALL`, `path_mode='COPY'`, `embed_textures`),
render Workbench ortográfico y numpy (incluido en Blender) para unir las dos vistas.
`config_local.json` (ignorado) y `config_local.ejemplo.json`; Blender y Mixamo en `dependencias.md`.

**Verificación:** el .glb trae 1 malla, 66 048 triángulos, textura 4096 empaquetada, sin armadura,
1.70 m. Primera corrida: la vista previa salió con un salpicado blanco. Se comparó contra un render
del original (limpio): el importador glTF deja la malla cortada en cada costura UV (99 254 vértices;
en el escaneo el 99.8 % de los vértices está en una costura), y el Decimate abría grietas. Proteger
las costuras no servía (no dejaría reducir); importar con `merge_vertices=True` (33 094 vértices)
lo resolvió. Resultado: 66 048 -> 40 000 triángulos, 1.70 m, caja x ±0.385, y ±0.181, z [0, 1.70],
ancho/alto = 0.45 (postura A), textura 4096 -> 2048. El FBX releído en una escena vacía: 1 malla,
40 000 triángulos, 1.70 m, pies en 0, centrado, UVMap, textura 2048x2048; los bytes del PNG están
dentro del FBX (6.3 MB). Vista previa: frente y perfil limpios, mirando a -Y en Blender (+Z en el
FBX). No se subió a Mixamo (lo hace el usuario con su cuenta).

## 2026-11-17 — Claude Code (Claude Opus 5.5) — Bloque 4, paso 1 (esqueleto y animaciones propias, sin Mixamo)

**Qué se pidió:** el profesor no permite Mixamo. Scripts de Blender (bpy, background) en
`assets/avatares/`: (1) preparar la malla; (2) esqueleto propio de 22 huesos con articulaciones
por proporciones y extremos de la malla, guardadas en `articulaciones_charlie.json` para
corregirlas a mano, pesos automáticos, máximo 4 huesos por vértice y normalización; (3) Idle,
Caminar, GirarIzq, GirarDer, Reaccionar y Agacharse con keyframes propios a 30 fps; exportar
`charlie_rig.glb` y una vista del esqueleto sobre la malla. Sin modelos en el repo.

**Qué se usó:** Blender 5.3 (`bpy`); `comun_avatar.py` (rutas desde config_local.json, Blender ↔
curso con (x, y, z) -> (x, z, -y), render Workbench); `preparar_avatar.py` sin el FBX de Mixamo
(guarda `_preparado.blend`); `esqueleto_avatar.py` (secciones del torso y de cada pierna con
numpy, proporciones de Drillis y Contini, `edit_bones`, `parent_set(ARMATURE_AUTO)`, recorte a 4 y
normalización escritos a mano, hueso más cercano para vértices sin peso); `animaciones_avatar.py`
(poses en ejes del cuerpo pasadas al sistema local de cada hueso: q = giro(R_reposo^-1 · eje, θ);
cinemática directa de la pierna para que la cadera baje sin mover los pies; export glTF con
`export_animation_mode='ACTIONS'`, 4 influencias, Y arriba). Mixamo retirado de dependencias.md.

**Verificación:** 40 000 triángulos, 1.70 m; 27 articulaciones calculadas, 22 huesos; pesos
automáticos sin vértices huérfanos; 5023 vértices tenían más de 4 huesos y se recortaron; máximo
4 huesos por vértice y |Σw − 1| ≤ 4.5e-8. El .glb (11.5 MB) releído en una escena vacía: 22 huesos,
40 000 triángulos, modificador Armature, máximo 4 influencias, |Σw − 1| ≤ 1.5e-7, 6 animaciones
con Idle 0-60, Caminar/Girar/Reaccionar 0-30 y Agacharse 0-45 frames a 30 fps. La relectura detectó
que el importador convierte los segundos del glb a los fps de la escena (24 por defecto): se fija 30
antes de importar. Revisión visual de las poses (renderizadas desde el glb releído): Reaccionar
abría los brazos hasta postura T y Agacharse levantaba los brazos en V; se corrigieron (menos
abertura; brazos cerrados hacia el centro y antebrazos sobre la nuca, comprobado de perfil).
Pendiente: leve deformación del zapato al caminar (pesos de pie/punta).

## 2026-11-17 — Claude Code (Claude Opus 5.5) — Bloque 4: correcciones del avatar y skinning en el motor

**Qué se pidió:** (1) bajar 6 cm las caderas en articulaciones_charlie.json y regenerar pesos;
(2) Agacharse sin codos sobre la cabeza y revisar pesos de hombro/codo; (3) zapato casi solo del
hueso pie; reexportar. Luego: cargar charlie_rig.glb con Assimp (ruta en config_local.json),
skinning en el vertex shader (ivec4/vec4, uHuesos[22] = M_pose · B^-1), pose en CPU por recorrido
recursivo con lerp/slerp, transición de 0.2 s, animaciones según el estado de los agentes, algunos
agentes con avatar y el resto cápsulas; panel con animación manual, esqueleto y matriz de un hueso.

**Qué se usó:**
- Avatar: cadera_izq/der y 0.901 -> 0.841 en el JSON (curso). `esqueleto_avatar.py`: matriz de
  pesos W (vértices x huesos) con numpy; en vértices de extremidades se quitan huesos a más de
  (más cercano + 6 cm); pie += 0.75·punta, punta *= 0.25; 4 mayores y normalización.
  `animaciones_avatar.py`: Agacharse con brazo 75° y antebrazo 140°.
- Motor: `src/animacion/avatar.h/.cpp` (Assimp con Triangulate y LimitBoneWeights; textura
  embebida con `stbi_load_from_memory` en `textura.cpp`; nodos con TRS de reposo; huesos con
  `mOffsetMatrix` = B^-1; tiempos de ticks a segundos; `miSlerp`; `mezclarPoses`; `posesGlobales`
  recursivo; `Animador` con mezcla de 0.2 s); `shaders/piel.vert`; `panel_avatar`; `main.cpp`
  (estado visual por agente, rumbo, Reaccionar al entrar en Alerta); `RUTA_CONFIG` en CMake.

**Verificación:** diagnóstico de pesos en Blender: antes, 235 de 396 vértices del antebrazo izq.
tenían peso del torso (hasta 0.35); después 0. Una primera versión de la limpieza también quitaba
el torso a vértices del costado del pecho (brazo_izq pasaba de 1450 a 1940 vértices dominantes); se
restringió a extremidades y volvió a 1450. Punta del pie: peso medio 0.17 -> 0.05. Vistas: Agacharse
con manos en la nuca (perfil); al caminar el zapato ya es rígido; quedan "faldas" del piso del
escaneo pegadas a la suela (limpieza de malla pendiente). Motor: compila sin advertencias; carga
"22 huesos, 40000 triangulos, 6 animaciones" y la textura embebida 2048x2048. En la ventana: avatar
de prueba en Idle y Agacharse; al evacuar, 1 de cada 3 agentes camina con el avatar mirando hacia
donde avanza, con las líneas del esqueleto; el resto, cápsulas. Sin config o sin archivo, el
mensaje lo dice y la app sigue con cápsulas (rama de código; no se probó borrando el archivo).

## 2026-11-18 — Claude (Claude Opus 5.5) — Bloque 3: edificio calibrado con wincha (Info2 e Info3)

**Qué se pidió:** usar las fotos y medidas tomadas en el pabellón (carpeta `InformaticaPabellon` de
Sync) para corregir el modelo del 3er piso.

**Qué se usó:** medidas de Javier: pasillo 3.75 m; Info2 (= Aula2 del plano) 838.2 de largo y
774.7 de fondo; Info3 (= Aula3) 785 de largo; muro 18 cm; puerta 2.13 m de alto con marco de
168.5; pared del pasillo de Info2: marco -> pilar 210, pilar -> fondo 364; ventanas a 1.30 m del
piso, 1.91 de ancho y 1.46 de alto. Cambios en `armar_json.py`: escala 80 px / 3.75 m = 21.33 px/m
(antes 21 provisional); T = 0.18; puertas 2.13; ventanas de 1.30 a 2.76; muros entre Info2, Info3 y
Aula5 calculados desde el muro de Dirección con las medidas; puertas de esas aulas pegadas a la
pared de la pizarra (a ~0.69 m de la esquina); pilares de 0.27 en los muros divisorios y uno dentro
de cada aula. `edificio_borrador.json`, `.glb` y vistas de `docs/` regenerados.

**Verificación:** el fondo de las aulas según el plano con la nueva escala es 7.73 m y la wincha da
7.747: el plano queda validado. Con las dos aulas medidas, Aula5 queda en 8.02 m (eje a eje), casi
igual a las otras (antes 10.55): la lectura anterior de los muros divisorios estaba corrida.
Pendiente medir: Aula5, alto del techo y zócalo; tarima (17.5 cm de alto, 7.21 x 1.105 m), vigas y
ventanas altas del muro del pasillo aún no modeladas.

## 2026-11-18 — Claude (Claude Opus 5.5) — Bloque 3: tarima y mobiliario de Info2, Info3 e Info5

**Qué se pidió:** modelar las carpetas (iguales en Info2, Info3 e Info5), el escritorio del profesor
y la tarima ("subida"), que está en Info2 e Info5 pero no en Info3, con las fotos de
`InformaticaPabellon`.

**Qué se usó:** `armar_json.py` agrega al JSON `tarimas` (polígono + alto) y `mobiliario` (tipo,
posición, altura y rumbo). Tarima: 17.5 cm de alto, 7.21 m de ancho y 1.105 m de fondo, pegada a la
pizarra hasta la fachada, con chaflán del lado de la puerta para que el borde frontal empiece a
0.97 m del muro del pasillo (catetos ≈ 0.43 m, coincide con la foto). 7 x 6 carpetas por aula
(paso 1.0 x 0.95 m) mirando a la pizarra (-X) y un escritorio del profesor junto a la fachada,
sobre la tarima donde existe. `Aula5` pasa a `Aula5_Info5`. `generar_edificio.py`: `prisma()`
(base poligonal convexa, sin scipy), `modelo_carpeta()` y `modelo_escritorio_profesor()` en
coordenadas locales (el usuario del mueble mira a -Z local) y `matriz_mueble()` = T(x, y, z)·R_y(θ)
de local al piso. Cada tipo de mueble es UNA malla y cada mueble un nodo que la reutiliza
(instancias en el grafo de escena). `vista_previa.py` dibuja por nodo y genera `docs/vista_aula.png`.

**Verificación:** el .glb queda con 128 mallas y 509 nodos con malla (antes 120); la carpeta
Info2_1_1 cae en x 16.26–17.10 (tablero hacia la pizarra, silla detrás) y el escritorio del
profesor sobre la tarima (y = 0.175). Medidas estimadas por foto (no wincha): alto del tablero
0.75, asiento 0.45, respaldar, escritorio 1.00 x 0.55 x 0.75. Falta: cantidad exacta de carpetas
por aula y que la navegación las trate como obstáculos.

**Corrección (misma sesión):** Javier pidió revisar las 26 fotos de la carpeta (`InformaticaPabellon/CARPETA`).
`modelo_carpeta()` se rehízo con `tubo()` (cilindros de 8 lados entre dos puntos) y
`rect_redondeado()`: tablero de esquinas redondeadas con canto negro de 1 cm, cara crema y ranura
del lápiz; cruceta de platinas bajo el tablero; un solo poste que baja, corre por el piso en U y sube
al asiento; 2 patas abiertas adelante (tablero) y 2 atrás (silla) con regatones; canasta de alambre
abierta colgada del poste; respaldar sobre un tubo en U invertida. Escritorio del profesor de
1.00 x 0.60 x 0.75, cerrado a los costados y al frente, en el extremo de la tarima junto a la ventana
con el frente hacia la puerta (como en las fotos); monitor, teclado, mouse rojo, CPU y silla negra de
4 patas. Vistas de la carpeta (3/4 adelante, costado, 3/4 atrás) comparadas con las fotos 1 y 2.

## 2026-11-18 — Claude (Claude Opus 5.5) — Bloque 3: los agentes respetan el mobiliario y la tarima

**Qué se pidió:** que la navegación y la simulación dejen de ignorar `mobiliario` y `tarimas` del
JSON: huellas con constantes con nombre, aparición en pasillos o junto al asiento (reproducible con
la semilla), que nadie atraviese muebles ni tarima, y paso libre entre la primera fila y la puerta
en Info2, Info3 e Info5.

**Decisión de Javier:** con huella de carpeta de 0.55 m de ancho, entre columnas (paso 1.0 m)
quedaban 0.45 m y un agente mide 0.50: el aula quedaba trabada. Se usa 0.45 m (ancho del asiento con
sus patas, 0.46). Cambiar la distribución de carpetas queda para el bloque de modelado.

**Qué se usó (código):**
- `grafo_nav.h`: constantes `CARPETA_*` (0.45 x 1.05, centro 0.275 m detrás del poste),
  `ESCRITORIO_*` (1.00 x 1.18 con silla), `MARGEN_LIBRE`, `MARGEN_FILA`, `HOLGURA`; structs `Huella`
  (rectángulo orientado: centro y ejes u = R_y·(1,0), v = R_y·(0,1)) y `PuestoNav`.
- `grafo_nav.cpp`: `cruz`/`seCortan` pasan aquí desde `simulacion.cpp`; `cruzaObstaculo` (muros,
  bordes de tarima y huellas) y `salirDeHuella` (piso -> local con R^T, recorte al rectángulo,
  local -> piso con R). Bordes de tarimas como tramos sólidos en `g.muros`. Por carpeta, dos puestos
  al costado del asiento. Nodos de pasillo delante de la 1.ª fila y detrás de la última. En aulas
  amobladas, las aristas internas y las del origen en A* solo se crean si los puntos se ven.
- `simulacion.cpp`: usa `cruzaObstaculo`; al aparecer en un aula amoblada el punto sorteado se lleva
  al puesto libre más cercano (sin sortear nada extra); en el paso 6 se sale de las huellas.

**Verificación:** arnés temporal fuera del repo (mismas fuentes, sin ventana), validado: con el
código anterior reproduce la referencia de `pruebas/` (46.25 s, 26.78 s, 44 contactos). Con el
cambio: 82 nodos, 328 aristas, 129 muebles, 252 puestos; los 252 puestos tienen ruta (Info2 e Info5:
la puerta ve los 8 nodos de pasillo; Info3: ve 3 y el resto se alcanza por la franja libre). Ningún
agente nace sobre un mueble ni lo pisa durante la evacuación. Evacuación general n50 s1: total
46.25 s (igual), medio 27.24 s (antes 26.78), 48 contactos (antes 44); los de Info2/3/5 tardan
+1.1 a +2.1 s en promedio. Primer intento: con el puesto justo a 0.25 m del mueble el redondeo
descartaba casi todos (36 de 252) y 12 puestos de Info3 quedaban sin ruta; se corrigió con
`HOLGURA` = 2 cm. No se probó la vista en la app (Javier detuvo el manejo de la pantalla).

## 2026-11-18 — Claude (Claude Opus 5.5) — Bloque 1: la cámara libre ya no se ladea

**Qué se pidió:** la cámara libre se inclinaba demasiado (el horizonte quedaba ladeado).

**Causa:** girar con la base propia (u para los lados, r para arriba/abajo, como pidió el
profesor) acumula inclinación lateral: mirar 60° hacia abajo, girar 90° y volver a mirar al frente
dejaba el horizonte ladeado 60°, para siempre (hasta presionar H). Además, sin límite de
inclinación la cámara podía pasar "por encima de la cabeza" y quedar de cabeza.

**Qué se usó:**
- `enderezarSuave` (camara.cpp): cada cuadro mezcla u con el u enderezado (el de
  `enderezarHorizonte`) con alfa = 1 - e^(-k·peso·dt), la misma idea del suavizado de la cámara de
  seguimiento. peso = (1 - |f.y|)^2: 1 mirando al frente, 0 mirando vertical. Así, mirando hacia
  abajo los giros siguen desplazando la vista (pedido del profesor) y al volver a mirar al frente
  el horizonte se endereza solo. La mezcla de dos vectores perpendiculares a f sigue siendo
  perpendicular a f; luego Gram-Schmidt.
- `rotarLibre`: límite de ±85° (`limiteInclinacion`): si f pasaría del límite alejándose del
  horizonte, no se inclina.
- `main.cpp`: llama a `enderezarSuave` cada cuadro en la cámara libre. La tecla H sigue igual.

**Verificación:** simulación numérica de la base (fuera del repo), 60 cuadros por paso: bajar 60°,
girar 90°, subir 60°. Antes: ladeo final 60.0°. Ahora: 0.3° al volver al frente y 0.2° medio
segundo después. Bajando sin parar, la inclinación se detiene en 84°. Falta compilar y probar con
el mouse en la ventana.

## 2026-11-25 — Claude (Claude Opus 5.5) — OpenGL 4.x y Bloque 5, paso 1: órdenes escritas (modo de prueba)

**Qué se pidió:** subir el contexto a OpenGL 4.x (lab 17/11: "OpenGL 4.0 en adelante"); ampliar
`TipoComando` con las 10 intenciones de 9.2 más Cancelar y RepetirUltimaRespuesta; respuesta
estructurada JSON {intencion, parametros, confianza} con su esquema; validador; intérprete local de
prueba; respuesta armada con datos del motor; panel "Ordenes" con registro CSV; probar los 5
comandos de 9.4.

**Qué se usó:**
- `main.cpp`: se pide OpenGL 4.6 Core y se baja hasta 4.1 si el driver no lo da. Shaders e ImGui a
  `#version 410 core` (compilan en cualquier contexto 4.1+). En esta PC abre **4.6.0 NVIDIA 610.74,
  GLSL 4.60, RTX 5050 Laptop**; los 5 shaders compilan sin errores y la app corre.
- `comandos.h`: 12 tipos nuevos (Moverse ... RepetirUltimaRespuesta) y `id` en el Comando.
- `simulacion`: `AvatarPrincipal` (el que recibe órdenes; camina el grafo a 1.3 m/s sin cruzar muros,
  sigue a un agente recalculando cada 1 s, se detiene, cancela). `rutaAPunto` = A* hasta el nodo que ve
  el destino + tramo recto. Cada orden aplicada deja una `Ejecucion` {id, ok, nota}. Las luces pedidas
  quedan en `lucesPendientes` y el render las aplica (la simulación no dibuja).
- `grafo_nav`: `buscarRutaANodo` (el mismo A*/Dijkstra, con objetivo un nodo) y `nodoRepresentativo`.
- `src/voz/`: `interprete_prueba` (cláusulas por comas e "y"; 2–4 sinónimos por intención),
  `validador` (esquema, confianza ≥ 0.6, nombres en el grafo, ambigüedad, ruta, precondiciones,
  peligro; si una orden falla no se ejecuta ninguna), `respuesta` (frases con datos leídos del motor
  después de ejecutar; si el motor no pudo, lo dice) y `ordenes` (une todo, latencia, CSV).
  Pronóstico de atrapados: copia de la simulación adelantada en otro hilo (`std::async`).
  Visibilidad: `iluminanciaPiso` (luces.cpp), parte ambiental + difusa del Phong del shader en el
  centro de cada ambiente.
- `panel_ordenes`: caja de texto, los 5 ejemplos de 9.4, texto reconocido, JSON, intención y
  parámetros, resultado del validador, latencia y respuesta.
- `gemelo.exe --probar-ordenes`: corre los comandos sin ventana por el mismo camino y escribe
  `pruebas/ordenes.csv`.

**Decisiones a defender:**
- Palabra genérica con varias opciones ("el laboratorio", "la salida"): se toma la más cercana en
  línea recta y la respuesta lo dice. Nombre parcial ambiguo ("info") se rechaza. En `bloquear_ruta`
  nunca se adivina: "bloquea la escalera" se rechaza por ambigua.
- Bloquear la última salida libre por voz se rechaza como peligroso (el panel de navegación sí puede).
- "Evacuar" inicia el escenario y además el avatar sale por la salida más cercana.

**Verificación (`--probar-ordenes`, n50 s1, Debug):** los 5 comandos de 9.4 y el ejemplo
"dirígete a Info3 y busca una ruta alternativa" se aceptan y ejecutan; "Bloquea la escalera" y
"Vuela hasta la luna" se rechazan con motivo; "repite" devuelve la última respuesta. Ejemplos: Info3 →
salida A* 31.1 m (32 expandidos) vs Dijkstra 31.1 m (76); alternativa por la escalera exterior
38.7 m (+7.6 m). Incendio en CajaEscalera01: pronóstico 0 atrapados, 50 evacuados a los 53 s
(3.8 s de cálculo en Debug, en otro hilo). Luces: visibilidad 0.828 → 0.066 (−92 %). Las latencias
del CSV en este modo no esperan al reloj real (los pasos corren seguidos); en la ventana se suma
hasta un paso de 16.7 ms. **No se revisó a ojo** el panel ni el avatar principal en la ventana.

**Revisión en la ventana (mismo día):** con computer-use se envió "Dirígete a Info3..." y el comando 1
de 9.4 desde el panel: el avatar camina con la ruta cian, llega ("Aviso: Llegué a destino") y el panel
muestra texto, validador (3 órdenes ejecutadas), latencia 17.7 ms (12.1 ms de interpretar + validar) y
la respuesta. Se corrigió: el panel "Ordenes" no tenía posición ni tamaño propios (quedaba diminuto
sobre el Inspector; ahora abajo a la izquierda, 560×320) y el avatar principal nacía en el mismo punto
que el avatar de prueba (ahora en x = 8). Se regeneró `pruebas/ordenes.csv` (Info3 queda a 17.9 m).

## 2026-11-25 — Claude (Claude Opus 5.5) — Bloque 5, paso 2: STT (whisper.cpp) y TTS (Piper)

**Qué se pidió:** STT local con whisper.cpp y captura con miniaudio (pulsar para hablar, inicio y
fin de turno por energía con 0.8 s de silencio, cancelar, confianza y pedir repetir); el texto sigue
por intérprete → validador → cola. TTS local con Piper que lee la respuesta del motor, con cancelar y
repetir. Si falta algo, la app sigue por texto. Latencia fin de habla → acción en el CSV.

**Qué se usó:**
- `src/audio/audio.cpp`: micrófono 16 kHz mono; `procesarBloque` = detector de turno: calibra el
  ruido 0.3 s, umbral = max(0.01, 3·ruido) sobre el RMS de cada bloque; Hablando termina con 0.8 s
  bajo el umbral; sin voz en 5 s = silencio; menos de 0.3 s de voz = ruido. Guarda 0.3 s previos para
  no cortar la primera sílaba. Reproducción con `ma_engine` (cancelable).
- `src/stt/stt.cpp` (ISTT: whisper y prueba): español, una frase, prompt con el vocabulario del
  edificio, `suppress_nst`, confianza = promedio de p(token) de texto; se quitan "[Música]" y similares.
- `src/tts/tts.cpp` (ITTS: Piper y prueba): `piper.exe` como proceso aparte, texto por archivo, WAV.
- `src/voz/voz.cpp`: une todo; whisper y Piper corren en OTROS hilos (`std::async`) y el bucle solo
  revisa sus resultados sin esperar. Pulsar para hablar también calla al avatar (interrupción).
  `motivoRechazoStt`: error, sin habla, o confianza < 0.8 → "repite", sin pasar al intérprete.
- `ordenes`: `OrigenOrden` (voz, fin de habla, confianza, ms de whisper); CSV con origen,
  confianza_stt, ms_stt, ms_validar, ms_fin_a_accion y ms_total; rechazos del STT también se anotan.
- Intérprete: "luces" sin verbo claro (ni apaga ni enciende/activa) ya no se toma como "encender"
  (con voz, "Apara las luces" encendía): confianza 0.4 y el validador pide repetir.
- Tecla V y botones en el panel Ordenes; `gemelo.exe --probar-voz`.

**Verificación:**
- whisper en Debug tardaba ~14 s por orden (DLL de debug sin optimizar): se copian las DLL release
  → ~2 s. Piper: 1.5–8 s según el largo de la respuesta (en su hilo; el render no se detiene).
- `--probar-voz` (Piper dice las 6 frases → mismo detector de turno → whisper): en la última corrida
  3 se ejecutan (conf 0.90–0.93), 1 queda en confianza baja (0.72), 2 se rechazan con motivo
  ("Dígete", "Apara las luces"); el silencio y el ruido de fondo los corta el detector de turno.
  Piper varía cada audio, así que el resultado cambia entre corridas. Es voz SINTÉTICA: falta la
  prueba con 3 voluntarios y ruido (9.2).
- Micrófono REAL (Piper sonando por los parlantes de la laptop hacia su micrófono): "dirigete a
  Info3 y busca una ruta alternativa", confianza 0.88, 2 órdenes ejecutadas, fin de habla → acción
  2881 ms (0.8 s de silencio + 2047 ms de whisper). V empieza y cancela el turno. Piper escribió el WAV
  de la respuesta; no se escuchó (no hay oído en la prueba).
- Sin modelos (rutas inexistentes en el config): la app abre, el botón avisa "STT no disponible" y la
  orden escrita se ejecuta (Enter → acción 5.7 ms).
- Umbral de confianza 0.8 elegido con 13 transcripciones sintéticas: a recalibrar con voluntarios.

## 2026-11-27 — Claude Code (Claude Opus 5.5): modelo del 3er piso detallado con las fotos de campo

**Pedido:** mejorar el modelo del escenario con las fotos nuevas (`InformaticaPabellon/`, que Javier
ordenó en PRIMER / SEGUNDO / TERCER PISO), "hasta el mínimo detalle, con texturas".
**Usado (solo TERCER PISO; la terraza grande de las fotos es del 2do piso y no se tocó):**
- Texturas recortadas de las fotos (`assets/texturas/texturas_de_fotos.py` -> `fotos/`): 6 materiales
  repetibles (terrazo, pared, zócalo, mayólica, madera, ladrillo; sin la luz de la foto y sin costuras)
  y 23 carteles/objetos (SALIDA, zona segura, extintor, aforo, silencio, malla, vitrinas, 8 placas,
  plano de evacuación, tablero, dispensador, pizarra, puertas). Placas en baja resolución (nombres).
- Generador: `geometria.py` (piezas básicas), `detalles.py` (un modelo por objeto) y en
  `generar_edificio.py` el mapeo de caja de (u, v), puertas con marco/hojas/foto/chapa (dos hojas si
  el vano pasa de 1.20 m), ventanas con marco de aluminio y cortinas, franja de ventanas altas del
  pasillo, contrazócalo, pilastras con zócalo y vigas. Datos nuevos en el JSON: `vigas`, `detalles`
  y `franja_vidrio`; la navegación no los lee (los extintores/tacho/macetas pasaron de obstáculos a detalles).
- Posiciones de los objetos: reconstruidas con la hora de las fotos (recorrido del fondo hacia la
  escalera). Error corregido: mirando el muro derecho, la derecha de quien mira es -X (el grupo del
  dispensador había quedado en espejo; Javier lo detectó con 2 fotos).
- C++: `grafo.cpp` lee (u, v) y la textura embebida de cada material del .glb; `main.cpp` la usa al
  dibujar (si la malla no trae textura, el granito sigue con el terrazo planar).
**Verificación:** renders de Blender (pasillo, muros, Info2, Sala de Profesores) comparados con las
fotos; script de choques contra puertas y pilastras; compila; la app abre con 286 mallas y 28
texturas embebidas sin errores. Sin probar a fondo en la app (solo arranque).

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 3: 3er piso con las fotos del 28/11

**Qué se pidió:** revisar las fotos nuevas de `InformaticaPabellon` y modelar mejor el piso.

**Qué se usó:** de las fotos nuevas se revisaron las 81 de `TERCER PISO` (IMG_1860-1952) y las 20 de
`TERCER PISO PARTE TRASERA`; las de PRIMER y SEGUNDO PISO quedan para cuando se modelen esos pisos.
- Escalera 01 de ida y vuelta (IMG_1934-1951), antes un solo tramo recto: tramo A de 9 peldaños hacia
  la fachada, descanso con ventana, tramo B de vuelta al 2do piso; peldaños con tira metálica,
  pasamanos de madera sobre parantes negros, caja de mayólica bajo el piso y hueco en la losa
  (`escalera_u`, `tramo`, `baranda_madera`, `piso_con_hueco` en `generar_edificio.py`).
  Para la navegación la escalera empieza en el borde del hueco y la salida es el descanso.
- Techo de calamina con estructura de fierro sobre la terraza del ingreso (IMG_1907-1925): `techos`
  en el JSON y `techo_metalico`.
- 7 placas de promociones y el cartel de aforo 674 en el muro izquierdo después del vestíbulo
  (IMG_1894-1903, recortes reducidos a 160 px para que no se lean los nombres) y 2 bancas largas
  de patas en V (IMG_1929-1932) en `detalles.py`.

**Verificación:** el .glb queda con 310 mallas y 16118 triángulos; la app (build del 27/11) lo carga y
arma la navegación (82 nodos, 2 salidas). Medidas de la escalera, del techo y posiciones de placas y
bancas ESTIMADAS por foto (falta wincha). No se revisó la escena en la ventana de la app ni se
volvieron a medir los tiempos de evacuación de `pruebas/` (cambia el recorrido hasta la escalera).

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 3: pisos 1 y 2 con los videos de campo

**Qué se pidió:** "modelar todo" usando también los videos grabados en el pabellón.

**Qué se usó:** cuadros cada 3-4 s de los 10 videos largos (IMG_2002 1er piso; IMG_1970, IMG_2007 y
VID_..._155912 2do piso; IMG_1888-1893 e IMG_1933 3er piso) y las fotos de PRIMER y SEGUNDO PISO.
- `generar_edificio.py`: `construir` arma varios pisos; `armar_piso` (un piso como nodo hijo del
  edificio con M = T(0, elevación, 0) y nombres con prefijo, p. ej. `Piso2_Muros`) y
  `datos_piso_inferior`. La escalera U ya no dibuja los muros de abajo si el piso de abajo existe.
- `armar_json.py`: `pisos_inferiores`. NO hay plano de los pisos 1 y 2: se repite la distribución
  del 3ro (en los videos el pasillo, los ejes y las fachadas se ven iguales) y se cambia lo visto:
  tuberías bajo el techo y plafones cuadrados (`modelo_tuberia`, `modelo_plafon` en `detalles.py`).
- **Corrección (misma sesión), con la foto de la fachada que pasó Javier (26/12/2024, guardada en
  `docs/fachada_ingreso_2024.webp`):** bajo la terraza del 3ro no hay pasarela sino un bloque de
  ingreso de ladrillo de dos pisos (x -4..0). 1er piso: puerta de madera de 2 hojas y ventana angosta
  con reja; 2do: la ventana angosta y una ancha sobre la puerta; franja crema en cada losa. En el 1ro
  el hall del bloque se une al vestíbulo; en el 2do lo separa la mampara. Letrero "Escuela
  Profesional de Informática - UNT" recortado de la foto, en el frente del parapeto de la terraza.
- La navegación y la simulación siguen solo en el 3er piso (no cambió nada de lo que lee la navegación: ambientes, muros y escaleras del piso 3).

**Verificación:** .glb con 718 mallas y 34448 triángulos; la app lo carga (1916 nodos; navegación
82 nodos, 2 salidas, igual que antes). No se revisó en la ventana de la app. Pendiente: plano o
recorrido de las aulas de los pisos 1 y 2, escalera trasera y azotea (no se sabe dónde están en
planta), por dónde sale la pasarela exterior del 2do piso (IMG_2007), que no está en el frente.

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 3: terraza y saliente del ingreso con la vista aérea

**Qué se pidió:** Javier pasó dos capturas de la vista aérea (Google Maps; la cercana se guardó en
`docs/vista_aerea_google_2026.webp`) y dijo que la terraza estaba mal hecha.

**Qué se vio:** escala 13.3 px/m (largo del edificio, 658 px = 49.4 m). En el extremo del ingreso
hay un saliente de ~10 m de ancho (pasillo + fila izquierda, igual que en el plano) y ~3.6 m de
fondo, en dos partes: la terraza con calamina (~4.9 m, del lado del pasillo) y una torre de ladrillo
más alta (~4.6 m, del lado -Z; es el ladrillo alto de la izquierda en la foto de la fachada y el
costado de ladrillo en IMG_1913). Del lado +Z (delante de Secretaría) no hay losa: solo árboles.

**Qué se cambió (`armar_json.py`):** terraza de [-3.6, -3.03] a [0, 1.875] (antes 4 x 12 m centrada),
parapetos solo al frente y en +Z, techo de calamina del mismo tamaño, torre de ladrillo
(`torre_ladrillo`, un piso más alta que la terraza, con losa), bloque de ingreso de los pisos 1 y 2
del mismo ancho que la terraza. Se quitaron `TerrazaLateral_CONFIRMAR`, sus 2 barandas y
`EscaleraExterior_CONFIRMAR` (ni el plano ni la vista aérea los muestran).

**Decisión de Javier:** el edificio tiene UNA sola salida (la Escalera 01), como dice el plano; no se
agrega otra escalera.

**Verificación:** .glb con 720 mallas; la app lo carga. La navegación queda con 1 salida (antes 2).
Efecto en las órdenes de voz: "busca una ruta alternativa" ahora responde "No hay ruta alternativa
sin pasar por Escalera01_325" (rama ya existente en `respuesta.cpp`), "bloquea la escalera" ya no
es ambiguo y, con la escalera bloqueada, nadie puede evacuar. Las filas viejas de
`pruebas/ordenes.csv` (25/11) se dejan como están: son el registro de esa fecha, con 2 salidas.
No se corrió una evacuación nueva para medir tiempos.

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 3: la escalera y la mampara en su lugar (video IMG_1890)

**Qué se pidió:** Javier mandó capturas de la app y el video IMG_1890: "no están las escaleras donde
deben ir".

**Qué se vio en el video:** el pasillo llega DIRECTO a la mampara (placas a ambos lados, sin vestíbulo);
detrás, la terraza; a la derecha saliendo, el muro de ladrillo de la caja de escalera con la reja de
entrada ("3° piso") y una ventana enrejada (21-22 s). A la escalera se entra desde la terraza.

**Causa:** en `armar_json.py` se tomó como mampara la línea del plano en x = 1845 px, que en realidad
es el FRENTE del saliente. La franja de 3.5 m entre XV y 1845 px (donde el plano dibuja la "Escalera
01") es el saliente: terraza + caja de escalera, como en la vista aérea.

**Qué se cambió:** mampara en x = XV (3.52 m); se quitaron el "Vestibulo" y los muros viejos de la caja
(`CajaEscalera01_Pasillo`, `_Reja`, `_LabC`); terraza en x 0..3.52, z -3.03..1.875; caja de escalera
de ladrillo en x 0..3.52, z -8.06..-3.03 (hasta donde termina la escalera en el plano), con la reja de
entrada y la ventana enrejada hacia la terraza y la ventana del descanso al fondo; la escalera en U
dentro (`tramo_a = "x0"`: el tramo A baja por el lado de afuera, como en el video). `escalera_u` acepta
`tramo_a`. Bloque de ingreso de los pisos 1 y 2 en el mismo lugar que la terraza, con un vano hacia
la escalera. Extintor y tacho del "vestíbulo" pasaron al inicio del pasillo; fluorescentes desde x = 5.3.

**Verificación:** .glb con 718 mallas; la app lo carga (navegación 75 nodos, 312 aristas, 1 salida).
No se corrió una evacuación ni se revisó en la ventana. Medidas de la caja y del descanso de entrada
(0.8 m) estimadas.

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 3: modelo completo con todos los videos

**Qué se pidió:** revisar todos los videos con calma y completar el modelo.

**Qué se revisó:** cuadros cada 1.5-4 s de los 10 videos largos (más tramos densos de IMG_2002 a
26-62 s, IMG_1970 a 38-72 s e IMG_1890 completo, con brillo aumentado donde estaba oscuro), las fotos de
PRIMER PISO, SEGUNDO PISO y TERCER PISO PARTE TRASERA, el plano del 3ro y la vista aérea con cuadrícula.

**Hallazgos y cambios:**
- Las fotos de la "parte trasera" son la Escalera 01 subiendo del 3er piso a la AZOTEA: nuevo piso
  `Azotea` (`pisos_superiores`): caseta de ladrillo con reja hacia el techo, parapeto bajo en todo el
  borde y grupos de fierros en las columnas (IMG_1973-1978). La losa del techo NO se dibuja, para seguir
  viendo el 3er piso desde arriba en la app. Se quitó la losa que tapaba la caja de escalera en cada piso.
- 2do piso (IMG_1970, 46-64 s; IMG_2007; VID_..._155912; vista aérea): hall lateral hacia -Z
  (x 31.5-35.0) con mampara a una PASARELA exterior de ~20 x 3.3 m con parapetos, losa y columnas.
- 1er piso (IMG_2002, 38-50 s): hall lateral hacia +Z (x 30.7-35.0) con vidriera de madera y puerta.
- Pisos 1 y 2 sin mampara de ingreso (el pasillo llega directo al hall del bloque); costado del bloque
  hacia la escalera de mayólica.
- 3er piso: el EFIN es una caseta de madera de 2.6 m que no llega al techo (IMG_1887, IMG_1933 64-72 s);
  sofá negro en la Sala de Profesores (IMG_1893).
- `generar_edificio.py`: `datos_otro_piso` (antes `datos_piso_inferior`) sirve para pisos de abajo y
  la azotea (`copiar: false`); `escalera_u` deja libre el borde del hueco por donde llega el tramo de
  la escalera que baja desde arriba (`hay_piso_arriba`). `detalles.py`: `modelo_sofa`, `modelo_fierros`.

**Verificación:** .glb con 748 mallas y 35000 triángulos; la app lo carga (2035 nodos; navegación 75
nodos, 1 salida, sin cambios). No se revisó en la ventana. Estimado y por CONFIRMAR: posición de los
halls laterales (tiempos de los videos), largo de la pasarela, distribución de aulas de los pisos 1 y 2.

**Corrección (misma sesión):** Javier: "no hay 4to piso". Se quitó el piso `Azotea` completo (escalera
que subía del 3ro, caseta con reja, parapeto del techo y fierros; también `modelo_fierros`). La caja de
la escalera termina en el 3er piso con una losa (`Torre_Techo`, solo en el 3ro). En el 3ro la baranda
vuelve a cerrar todo el borde del hueco (no llega ninguna escalera desde arriba). Las fotos de
TERCER PISO PARTE TRASERA (escalera que sube a una reja y un techo con pastelero rojo) quedan sin
ubicar: falta saber dónde se tomaron. .glb: 731 mallas; la app lo carga (1 salida).

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 3: comparación video vs. modelo, 3er piso

**Qué se pidió:** que el modelo quede "tal cual" los videos, comparando parte por parte.

**Método:** Blender 5.3 (ya instalado; solo como herramienta de revisión, NO es parte del programa)
dibuja el .glb desde la misma posición y dirección de un cuadro del video
(`docs/comparaciones/render_vistas.py`). Se puso cada cuadro al lado de su render
(`docs/comparaciones/*.jpg`). Video IMG_1933 revisado cuadro por cuadro (1 por segundo, 12-74 s).

**Diferencias encontradas y corregidas:**
- EFIN: caseta de tablas casi negras que NO cierra el pasillo: paso de ~0.9 m a su izquierda (-Z),
  puerta del lado +Z (`MuroEFIN`, `MuroEFIN_Lado`, ambiente `PasoFondo`). En los pisos 1 y 2 no hay
  caseta: el pasillo llega a una ventana en la fachada del fondo.
- Reloj digital: cuelga de la viga del eje x = 14.06, en el centro del pasillo, mirando al ingreso.
- Zócalo verde oliva (antes beige): color medio de la textura (168, 164, 124).
- Fachadas: ladrillo solo por fuera; por dentro capa de 2 cm de pared crema (`piezas_muro`).
- Banca larga y tacho al fondo del pasillo; segundo panel ("Cumpleaños") en la Sala de Profesores;
  mantel y paneles color vino.

**Pendiente de comparar:** Dirección (IMG_1892), cubículos (IMG_1888), terraza y escalera, pasillos de
los pisos 1 y 2, y los .MOV cortos que no se abrieron. Diferencia conocida sin corregir: el zócalo
oliva sale también por dentro de las salas (en la Sala de Profesores no hay zócalo).

**Verificación:** .glb 749 mallas; la app lo carga (navegación 77 nodos, 1 salida).

**Segunda vuelta de comparación (misma sesión):**
- Videos: fuera de los 9 largos, todos los .MOV duran menos de 4 s (fotos en vivo); ya se vieron todos.
- Dirección (IMG_1892 + plano ampliado): el pasaje 322 mide ~0.95 m (antes 2.5 m de "hall"); se
  agregaron Depósito 319, Baño 320 y Hall 321 con sus muros y puertas. Las puertas pueden decir hacia
  dónde abren (`"abre"` en la abertura); las del depósito y el baño abren hacia adentro.
- Escalera vista desde la terraza (IMG_1890, 21 s): pilar de ladrillo, muro de concreto crema con la
  reja y la ventana enrejada; por dentro la caja es de mayólica (`"revestimiento"` en el muro: acabado
  distinto en una cara).
- Pisos 1 y 2 (IMG_2002 a 100 s, IMG_1970 a 112 s): el hall del bloque es crema por dentro; cortinas
  solo en las ventanas de la fachada.
- Comparaciones guardadas en `docs/comparaciones/`. App: navegación 83 nodos, 1 salida.

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 3: realismo en la app (sombras, techo, cielo, luces)

**Qué se pidió:** que se vea realista ("se ve pálido") y revisar lo que pide el enunciado.

**Diagnóstico (capturas de la propia app):** cielo negro y sin techo, sin sombras, exterior gris (el sol
no daba en las fachadas), 2 luces puntuales para todo el edificio, grafo de navegación siempre visible.

**Qué se hizo:**
- Shadow mapping del sol (enunciado 7): `shaders/sombra.vert/.frag`, `src/render/sombras.h/.cpp`
  (V_luz con miLookAt, P_luz ortográfica, mapa 4096², PCF 3x3, bias por pendiente), `factorSombra`
  en `iluminacion.frag` multiplica solo la luz directa del sol.
- Losa de techo del 3er piso (`TechoAzotea`), oculta en el dibujo y en la sombra si la cámara está
  sobre y = 9.2 (para seguir viendo la simulación desde arriba).
- Cielo celeste (negro en el apagón); sol desde el frente/suroeste; 8 fluorescentes del 3er piso
  (`Iluminacion::techo`, casilla en el panel, se apagan con el apagón); MAX_PUNTUALES 16.
- Terreno (pasto y vereda), franjas y columnas crema en las fachadas largas.
- Modo `--captura vistas.json carpeta` (`src/render/captura.h/.cpp`): guarda PNG de la app desde
  cámaras dadas, sin paneles. Grafo de navegación oculto al inicio (se activa en el panel).
- Antes/después: `docs/comparaciones/app_antes_despues_sombras.jpg`.

**Verificación:** compila sin errores ni advertencias; capturas revisadas (sombras sobre el pasto y
dentro de las aulas sin sol directo). No se midió el costo en FPS de la pasada de sombras.

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 3: puertas con su foto y corrección del "pálido"

**Qué se pidió:** que las puertas no se vean repetidas y que el modelo se vea realista.

**Puertas:** 8 fotos de frente de puertas reales (Info2, Lab C, laboratorio IMG_1861, Comité de
Calidad, puerta con papel IMG_1884, aforo 21 y dos del 27/11 a las 15:53) enderezadas con una
homografía (`cv2.getPerspectiveTransform` + `warpPerspective`, en `texturas_de_fotos.py`, solo para
preparar archivos). Cada una de las 14 puertas del pasillo del 3ro tiene `"foto"` en el JSON
(`FOTOS_PUERTAS` en `armar_json.py`); las que no tienen foto propia usan la de otra del mismo tipo,
nunca al lado de la original (anotado en el código). Lab C pasa a dos hojas (1.30 m), como en su
foto. Las hojas quedan entreabiertas 70° (antes 90°: desde el pasillo no se veían) y cada hoja de
una puerta doble lleva su mitad de la foto. Los pisos 1 y 2 repiten las del 3ro (sin fotos propias).

**Causa del "pálido" encontrada y corregida:** en `iluminacion.frag` la luz ambiental era
`Ka_material · La` sin el color de la textura; con Ka = 1 en los materiales con foto sumaba un gris
parejo (~0.3) a todo. Ahora Ka efectivo = Ka · color_textura (igual que Kd). Antes/después en
`docs/comparaciones/puertas_y_ambiental_antes_despues.jpg`.

**Verificación:** capturas con `--captura`; el shader se lee al iniciar (no requiere recompilar).

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 4: rutas alternativas por los 3 pisos

**Qué se pidió:** cumplir "dos rutas alternativas" (enunciado, punto 4) con una sola escalera (decisión
de Javier: el edificio tiene una sola salida del 3er piso).

**Diseño:** la simulación de emergencia (fuego, humo, sismo, choques) sigue en el 3er piso; la ruta
continúa escaleras abajo por nodos del JSON `"bajada"` (18 nodos, sistema del 3er piso: y = -3 el 2do,
y = -6 el 1ro) hasta 3 SALIDAS reales: pasarela del 2do piso, puerta principal y vidriera del hall
lateral del 1ro. El descanso de la Escalera 01 (`"baja_a"`) se une a esa ruta. A* y Dijkstra comparan
rutas completas (peso = distancia 3D). Al entrar a la escalera el agente deja el 3er piso; se registra
la salida final y su tiempo suma la bajada = largo restante / su rapidez. Simplificación declarada:
abajo no se simulan choques, colas ni humo.

**Cambios:** `grafo_nav.cpp` (paso 4b), `simulacion.cpp` (salida final y tiempo de bajada; el avatar
camina solo hasta la escalera), `escenarios.cpp` (el sismo bloquea una salida del edificio, ya no la
única escalera), `respuesta.cpp` (la alternativa evita la ÚLTIMA abertura: la puerta del edificio).

**Verificación:** compila sin advertencias. `--probar-ordenes --sin-ia` (11 filas nuevas en
`pruebas/ordenes.csv`): 101 nodos, 3 salidas; "ruta alternativa" desde Info3: 52.2 m a la puerta
principal y 91.1 m por el hall lateral; "bloquea la escalera" se rechaza (dejaría el piso sin salida);
incendio en la escalera: 38 de 50 atrapados (realista con una sola escalera). No se regeneraron los CSV
de evacuación/incendio/sismo de `pruebas/`.

## 2026-11-28 — Claude (Claude Opus 5.5) — Bloque 5 (avatares): los 3 integrantes y una invitada

**Qué se pidió:** usar los escaneos que Javier subió (4 zip en `Proyecto Final/avatares`).

**Qué había:** 3 `.glb` y 1 `.obj` de una app de escaneo: Javier (OBJ con el disco del piso),
Pesantes ("ANDER 15"), Kytzia y una señora que NO es integrante; Javier confirmó que tiene su
autorización y que se usa. Estaturas de Javier: 1.72, Pesantes 1.62, Kytzia 1.63 (invitada 1.58,
estimada). Los modelos venían en escalas arbitrarias y girados (Kytzia medía 2.73 "m").

**Qué se hizo (todo en `avatares_PRIVADO/`, fuera del repo):**
- Javier: se quitó el disco del piso (caras bajas y lejanas + componente conexa mayor por posición).
- `preparar_avatar.py`: `--girar` ahora gira con la matriz (el importador glTF deja cuaterniones y
  `rotation_euler` no tenía efecto). Se usó `--triangulos 200000` (sin reducir): el Decimate
  destrozaba las texturas de Kytzia y de la invitada (UV en muchas islas).
- Pasos 2 y 3 sin cambios: 22 huesos, pesos ≤ 4 por vértice que suman 1, 6 animaciones.
- Motor: `"avatar_motor"` acepta una lista (`rutasRigDesdeConfig`); `main.cpp` carga todos
  (`modelosAvatar`), el primero es el avatar principal y los agentes se reparten en orden; cada
  avatar dibujado usa la malla/textura de su modelo. Por defecto todos los agentes son avatares
  (`cadaN = 1`, ajustable en el panel).

**Verificación:** compila; la app carga 4 avatares (22 huesos y 6 animaciones cada uno; 46 190 a
129 640 triángulos). Captura en `datos_privados/avatares_integrantes_en_app.jpg` (tiene rostros: no va al repo). No se midieron
FPS con 50 avatares de alta resolución. Falta: visemas y animación facial (no existen aún).

## 2026-11-28 — Claude (Claude Opus 5.5) — Secretaría, Lab de Cómputo, texturas HD y animaciones naturales

**Qué se pidió:** texturas de mayor calidad y más texturas; avatares y animaciones más naturales, más
huesos; la "invitada" es la secretaria, Srta. Jackeline: modelarla en su oficina con las fotos nuevas
(zip de 17 fotos del 19/11: Lab de Cómputo y Oficina de la Secretaría).

**Qué se hizo:**
- Oficina de la Secretaría: escritorio con ala en L, armario metálico, 2 archivadores con mantel rojo,
  bidón, estante con archivadores, mesa con TV, ventiladores de pie y de techo, cortinas azules con
  cenefa (`"cortina"` en la ventana). Laboratorio de Cómputo: 12 puestos con computadora, pizarra y
  proyector. Modelos nuevos en `detalles.py`. Los muebles pueden declarar `"huella"` (ancho, fondo,
  corrimiento) y la navegación los esquiva (`grafo_nav.cpp`).
- Jackeline: avatar renombrado (`jackeline`); `"personas"` en el JSON del edificio (avatar, posición,
  rumbo, animación): `leerPersonas` y `rutaRigDe` (avatar.cpp); la app la carga aparte de los agentes
  (los agentes usan solo los integrantes de `avatar_motor`). Está sentada escribiendo en su escritorio.
- Texturas: materiales a 1024 px (antes 512) conservando 25 % de la variación natural (manchas,
  desgaste); carteles x2; puertas 512 px por hoja x 1280; nuevas texturas de foto para el concreto del
  parapeto y la madera del EFIN; filtrado ANISOTRÓPICO 16x (`aplicarOpciones`, GL 4.6).
- Esqueleto: 22 -> 25 huesos (mandíbula con pesos por geometría bajo la línea de la boca, para los
  visemas; dedos en cada mano). `MAX_HUESOS` 32 en piel.vert y avatar.h.
- Animaciones: Idle de 4 s (cambio de peso, mirada, dedos relajados); Caminar con 8 poses (talón-punta,
  rebote y vaivén de la cadera, contrarrotación del torso, braceo con codo); nueva Sentada (tecleando);
  corrección automática de la abertura de brazos de cada escaneo (11° a 31°, se lleva a 17°).
  En la app la velocidad de Caminar se ajusta a la rapidez del agente (sin patinar) y cada agente
  tiene su propia fase.

**Verificación:** compila sin advertencias; 4 rigs con 25 huesos y 7 animaciones; capturas con
`--captura` (Secretaría, Lab de Cómputo, pasillo, aulas). Pendiente: el escaneo de Pesantes se rasga
un poco entre las piernas al caminar (malla del escaneo unida); visemas.

**Corrección (misma sesión):** Javier mostró Reaccionar, Agacharse y Sentada: brazos abiertos y
antebrazos hacia afuera (los giros escritos ángulo por ángulo no llevaban la mano a su sitio en estos
escaneos). Ahora los brazos de esas 3 animaciones usan CINEMÁTICA INVERSA (`aplicar_ik` en
animaciones_avatar.py): se da el punto de la mano relativo a un hueso ya posado (pecho o cabeza) y un
constraint IK de 2 huesos (brazo + antebrazo) calcula hombro y codo; el resultado se copia a la pose y
el constraint se quita (el .glb solo tiene rotaciones). Susto: manos al pecho; agacharse: manos en la
nuca; sentada: manos al teclado. Revisado en los 4 avatares (imagen en datos_privados/, tiene rostros).

**Corrección 2 (misma sesión):** (1) las manos atravesaban el cuerpo: `medir_cuerpo` mide en cada malla
cuánto sobresale el pecho y la nuca (Javier 0.070 h / 0.072 h, Jackeline 0.117 h / 0.111 h) y los
puntos de IK se ponen fuera de la piel con un margen; sentada, las manos van encima de los muslos.
(2) Puertas: ya NO se pega la foto de la puerta (aplanaba el vidrio, papeles y chapa). La hoja se arma
con piezas: tablero de `madera_puerta` (textura repetible de tablas barnizadas recortada de la foto de
Info2), ventanita de VIDRIO transparente con junquillo donde la puerta la tiene, chapa de latón y cartel
de aforo (`"ventanita"`, `"aforo"` en el JSON; tabla `PUERTAS_PASILLO` en armar_json.py).

**Corrección 3 (misma sesión):** chapas según las fotos de Javier (150606-150624, 150828, 151304):
cerrojo sobrepuesto dorado (caja 0.13 x 0.09 x 0.035 m a 1.05 m con la foto de su frente) y cilindro
en la otra cara; cerrojo plateado a 0.65 m en las puertas con aforo; en las dobles, pasador de latón
arriba y manija empotrada al centro (carteles `chapa_dorada`, `chapa_plateada`, `pasador`,
`manija_empotrada`). Puerta de la Secretaría (fotos 114615, 114622): estaba corrida hacia el Hall 321
y abría hacia el pasaje (lo tapaba); ahora está al FONDO del pasaje 322, centrada, de 0.85 m, abre hacia
dentro de la oficina, bisagra a la derecha vista desde el pasaje, con cartel de aforo.

**Corrección 4 (misma sesión):** el dispensador era una caja con la foto pegada y un bidón facetado
(en las fotos 151725-151811 es un Oster de mesa SIN bidón). `modelo_dispensador` ahora lo arma por
piezas: cuerpo de planta redondeada (`prisma` + `rect_redondeado`), tapa con la boca, nicho gris oscuro
con borde, caños rojo/azul con palanca y pico, focos rojo y verde, rejilla de goteo con ranuras, y el
logo y la etiqueta como placas recortadas de la foto (`oster_logo`, `oster_etiqueta`).

**Encima de las puertas (misma sesión, fotos 151307, 190117, 152133, 151327, 152239, IMG_1879):** el
marco de madera sigue hasta el fin del vidrio superior (`"hasta"`), con travesaño sobre la hoja y parante
al centro en las dobles; sobre el travesaño, la placa del ambiente (`"placa"`). Placas recortadas de las
fotos: Aula Info 2, Aula Info 5, LAB "C" SL01LA108, SALA DE PROFESORES, DIRECCIÓN DE ESCUELA, COMITÉ DE
CALIDAD. Placas GENERADAS (recreación con el mismo estilo, letras doradas sobre negro, Times Bold; no
son fotos): Aula Info 3, LAB. DE CÓMPUTO, LAB "A", OF. LABORATORIO DE CÓMPUTO, SECRETARÍA, CUBÍCULOS.
Si se fotografían esas placas, se reemplazan por el recorte real.

**Puerta de la Secretaría (corrección de Javier):** "entrando a Dirección de Escuela, a la mano derecha,
ahí nomás". Se movió al muro x = 7.03 del Hall 321, apenas pasando la entrada (z 2.12-2.97), abriendo
hacia la oficina. La puerta "Dirección de Escuela" del pasillo es de UNA hoja (foto 152239: bisagra a la
izquierda vista desde el pasillo, abre hasta la pared): `"hojas"`, `"bisagra": "fin"` y `"abierta"` en el
JSON (antes se armaba de dos hojas por medir más de 1.20 m y chocaban en el hall).

**Altura del edificio y puertas completas (corrección de Javier con fotos de las puertas):** midiendo
las fotos (hoja de 2.13 m y zócalo de 1.20 m como escala), el marco de las puertas con su vidrio
superior llega a ~3.40-3.50 m y la viga va encima: el piso-techo es ~3.60 m, no 3.0 (por eso las
puertas salían achatadas y el marco cortado). Cambios: H = 3.60; ventanas altas del pasillo a
2.75-3.40 m y solo en los tramos sin puerta; cada puerta del pasillo tiene vano hasta 3.40 m con hoja
de 2.13 m (`"alto_hoja"`), travesaño, vidrio superior de 2 paños con parante y junquillo, y la placa
sobre el travesaño; vigas desde 3.40; escalera de 2 x 11 peldaños de H/22; ruta de bajada y luces del
3er piso (y = 7.2 a 10.8) a la nueva altura; lo que cuelga del techo se sube H - 3.0. Se quitó la placa
"SECRETARÍA" generada en la Of. 317 (no se sabe su nombre; la Secretaría real está entrando por
Dirección de Escuela).

**Secretaría reacomodada (Javier + fotos 114915-114940):** Jackeline sentada APENAS ENTRANDO, de frente
a la puerta (escritorio a 1 m de la puerta, ella mira a +X); armario gris, mesa con TV y ventilador en
el rincón de la ventana grande; al fondo, bajo la ventana de cortina azul, archivadores con bidón, mesa
blanca (`modelo_mesa_blanca`) y estante. Puerta: según la foto 114622 abre HACIA EL HALL a 90°, con la
bisagra del lado del pasaje (antes abría hacia la oficina).

**Secretaría, versión 3 (Javier: "la puerta está al centro de la habitación"; fotos 114940, 114915,
114917, 114622):** la puerta está en la pared x = 7.03 FRENTE A LA VENTANA GRANDE, a media oficina,
donde el Hall 321 se junta con el pasaje (z 4.06-4.86, como en el plano); abre hacia afuera a 90° con
la bisagra del lado de la Dirección. Desde la puerta: Jackeline de frente; detrás, bajo la ventana
grande, archivadores con bidón; estante a la derecha, mesa blanca a la izquierda; al fondo, en el
rincón de las dos ventanas, armario gris, TV y ventilador.

**Secretaría, versión 4 (5 fotos más de Javier):** dos secretarias. Segundo escritorio (madera con ala
negra) en el rincón de las cortinas, mirando a la puerta, con mesa de hervidor detrás y calendario UNT
(recortado de la foto; la fuente tiene personas y no va al repo); su silla queda vacía (no hay escaneo
de la segunda secretaria). Ventanas: fachada del frente con una grande frente a la puerta, una angosta
con reja blanca geométrica (`"rejilla"`) y una alta tapada por cenefa (`"cenefa_alta"`); fachada lateral
con cortinas largas casi cerradas (`"cortina_larga"`). TV delante de la ventana con reja y armario al
lado; estante metálico con archivadores detrás de Jackeline (`modelo_estante_metalico`,
`modelo_mesa_hervidor`). Posiciones a lo largo de las fachadas estimadas por foto.

**Secretaría, versión 5 (Javier: "la ventana que da al pasillo"):** por la ventana angosta con reja de
las fotos 15 y 18 se ve la placa de la promoción "Sergey Brin & Larry Page", que está en el PASILLO:
esa ventana está en la pared del pasillo (z = 1.875, x 5.95-6.55), no en la fachada. Por dentro, sobre
esa pared, la cenefa azul tapa las ventanas altas del pasillo (`modelo_cenefa_azul`) y hay un paño de
cortina junto a la reja. La otra secretaria queda en el rincón pasillo-fachada mirando hacia adentro, con
la mesa del hervidor y el calendario detrás; armario y TV contra la pared del pasillo, frente a la reja;
la fachada del frente tiene dos ventanas grandes con cortinas largas.

## 2026-11-29 — Claude (Claude Opus 5.5) — Pasillo: techo blanco, vigas grises, luz rebotada

**Qué se pidió:** mejorar el pasillo. Comparación cuadro a cuadro con el video IMG_1933 (6 puntos).

**Diferencias y cambios:** el techo salía casi negro (las luces de techo no lo iluminan: N·L < 0). Se
agregó luz ambiental HEMISFÉRICA en `iluminacion.frag`: `Ka·(La_escena + La_piso·max(-N.y, 0))`, la luz
que rebota en el piso claro y sube (techos y caras de abajo de las vigas); `Iluminacion::LaPiso`, en el
panel de luces y en 0 durante el apagón. Losa del techo blanca (`techo`), vigas gris claro (`viga_gris`)
y vigas longitudinales sobre los dos muros del pasillo (como en el video); terrazo más pulido
(rugosidad 0.3: más brillo de los fluorescentes). Comparación en
`docs/comparaciones/pasillo_video_vs_app_techo.jpg`.

## 2026-11-29 — Claude (Claude Opus 5.5) — Visemas y sincronización labial

**Qué se pidió:** "haz lo que falta" del enunciado; primer bloque: sincronización labial (9.3).

**Qué se hizo:** módulo `src/visemas/` con 11 visemas del castellano escrito, alineación estimada
(reparto por pesos + pausas ancladas a silencios reales del WAV) y forma de la boca interpolada con
smoothstep y modulada por la energía del audio. El reloj es el cursor de miniaudio
(`segundosReproducidos`). Mandíbula: giro del hueso `mandibula` (eje X del modelo pasado al sistema
local del hueso). Labios: deformación de la malla en reposo en `piel.vert` (ancho y adelanto dentro de
una elipse alrededor de la boca) y oscurecido de la franja entre labios en `iluminacion.frag`. Panel
con/sin sincronía (4 Hz fijos), visema fijo para el avatar de prueba y desfase reloj − cursor. Prueba
`--probar-visemas` con resultados en `pruebas/visemas_*.csv` y `docs/visemas.md`. Sin dependencias
nuevas. Las capturas de la boca (cara de Javier) quedaron en `datos_privados/boca/`.

## 2026-11-29 — Claude (Claude Opus 5.5) — Normal mapping y tangentes

**Qué se pidió:** el siguiente bloque de lo que falta: normal mapping (sección de render) y ver las
tangentes (visualización de depuración).

**Qué se hizo:** `mapa_normales` en el generador calcula el mapa de cada material con relieve a partir de
su foto (altura = brillo, pendientes, n en el espacio tangente) y lo guarda como `normalTexture`. El motor
calcula la tangente de cada triángulo (Cramer + Gram-Schmidt + signo w), la manda en la location 6 y el
fragment shader arma la base TBN en mundo. Casilla para apagarlo en el panel de luces; en el inspector,
T (rojo), B (verde) y N (azul) de cada triángulo de la malla elegida con el picking. La captura acepta
`"normales": 0/1` para comparar. Sin dependencias nuevas. Ver `docs/normal_mapping.md`.

## 2026-11-29 — Claude (Claude Opus 5.5) — Experimentos y FPS con el edificio nuevo

**Qué se pidió:** volver a correr los experimentos (evacuación, incendio, sismo) con el edificio de 3
pisos y medir el rendimiento.

**Qué se hizo:** modo `--experimentos N` (3 escenarios × N semillas, sin ventana, mismo paso fijo) y
`--medir-fps S` (evacuación con la ventana, sin vsync, CSV por segundo), más la ventana "Rendimiento"
(`metricas/rendimiento.h`). Al correrlo apareció un error: agentes sin ruta en el Laboratorio de Cómputo
y la Secretaría (nacían entre escritorios sin ver un nodo). Se corrigió con una rejilla de nodos/puestos
libres en las salas con muebles sin carpetas. Resultados y hallazgos (vía única de escape del 3er piso)
en `docs/experimentos.md`.

## 2026-11-29 — Claude (Claude Opus 5.5) — Ensayo de la prueba final

**Qué se pidió:** ensayar la prueba final integradora del enunciado.

**Qué se hizo:** modo `--ensayo-final` (incendio al azar + obstáculo + órdenes dichas por Piper →
whisper → intérprete → validador → motor → Piper + visemas → métricas), con la IA conectada y
desconectada. Encontró que la orden de ejemplo del enunciado se rechazaba. Se corrigió: el escenario
que ya está en curso se informa con el dato del motor, el riesgo pasa a ser un dato calculado
(`consultar_estado {dato: "riesgo"}`), la IA caída no se reintenta por 30 s y primero se usa el
intérprete local (la IA solo si el local no entiende). Detalle y lista para el día de la prueba en
`docs/ensayo_prueba_final.md`.

## 2026-11-29 — Claude (Claude Opus 5.5) — Borradores de los entregables

**Qué se pidió:** borradores de lo que pide la sección "Entregables" del enunciado.

**Qué se hizo:** `docs/entregables/` con el informe técnico, la bitácora de campo, el informe experimental,
la procedencia/licencias y la contribución individual, armados SOLO con datos del repositorio (cada número
cita su archivo). Lo que solo saben los integrantes (app y fecha de cada escaneo, autorizaciones, aportes
de cada uno, origen de `terrazo.png`) quedó marcado [COMPLETAR]. El video no lo puede hacer la IA.

## 2026-11-30 — Claude (Claude Opus 5.5) — Z-fighting, interfaz con pestañas y objetos por piezas

**Qué se pidió:** quitar el parpadeo de muros y piso, ordenar las ventanas de la interfaz y modelar
como objetos (no bloques con foto) las vitrinas, las placas de egresados y el Laboratorio A.

**Qué se hizo:**
- Z-fighting: un script de revisión (fuera del repo) buscó caras coplanares entre mallas del `.glb`.
  Causas y arreglos en `generar_edificio.py`: el muro termina 1 cm DENTRO del marco de las puertas,
  el cabezal baja 1 cm bajo la viga, la losa sube 5 mm sobre los muros del piso de abajo; el letrero
  de la fachada y la tierra de las macetas se despegan unos mm.
- Interfaz: una sola ventana con pestañas (Cámara, Simulación, Órdenes, Navegación, Iluminación,
  Avatar) y los FPS como etiqueta fija (`main.cpp`; los paneles ya no abren ventana propia).
- Vitrinas (Informática, Escuela, Bienestar) y placas de egresados armadas por piezas en `detalles.py`;
  los fondos de las vitrinas son las fotos propias ENDEREZADAS (`texturas_de_fotos.py`), y los recortes
  de las placas se ajustaron al borde de la placa (siguen a 160 px por privacidad).
- `texturas_de_fotos.py` busca cada foto por su nombre (las fotos se reordenaron por ambiente).
- Laboratorio A amoblado según sus fotos (30/11). Al probar la evacuación salieron agentes atrapados
  en el Lab A: una mesa cerraba el paso a la puerta y la rejilla de navegación ponía nodos encima de
  la tarima. Se corrigió (5 mesas en esa pared; `grafo_nav.cpp` no pone nodos dentro de tarimas).
  Con 10 semillas: evacuación e incendio 500/500 evacuados, 0 atrapados (igual que antes).

## 2026-12-01 — Claude (Claude Opus 5.5) — Piso de baldosas y pisos 1 y 2 según sus planos

**Qué se pidió:** baldosas cuadradas y parejas con la foto del terrazo que tomó Javier, pasaje de la
Dirección de 1.20 m y rehacer los pisos 1 y 2 con los planos de evacuación que fotografió.

**Qué se hizo:**
- Textura del piso (`texturas_de_fotos.py`, `terrazo_de_baldosa`): de la foto de UNA baldosa
  (`assets/texturas/fuentes/baldosa_terrazo.jpg`) se endereza la baldosa, se dejan solo las piedritas
  sobre el gris del terrazo y se arma un bloque de 2 x 2 baldosas de 40 cm con juntas.
- Pasaje de la Dirección abierto a 1.20 m libres (en el plano sus líneas se comían el espacio).
- Pisos 1 y 2 (`assets/edificio/pisos12.py`): digitalizados de sus planos (SE-FM-1.2.11-a y -b,
  copias en `docs/`). El edificio mide ~77.5 m: hall central con salida a ambos lados en el 1ro y a
  la pasarela en el 2do, Escalera 02 al oeste y azotea sobre el 2do donde no hay 3er piso. Los px de
  cada plano se pasan a metros por tramos, anclados en columnas que se ven en los tres planos.
  Antes, los pisos 1 y 2 eran copias del 3ro con cambios estimados de videos.
- Evacuación con 10 semillas: 500/500 evacuados en evacuación e incendio (igual que antes).

## 2026-12-01 — Claude (Claude Opus 5.5) — Ambientes del 3er piso y azotea oeste

**Qué se pidió:** seguir ambiente por ambiente con las fotos, la Escalera 02 hasta el 3er piso y
corregir un hueco en esa escalera.

**Qué se hizo:**
- Lab C, cubículos 308-310, Fondo (EFIN), Comité de Calidad y Departamento Académico según el plano y
  las fotos/videos: computadoras en islas, escritorios de cubículo, estantes, armarios, cuartitos
  cerrados del plano, carteles de las puertas. Los carteles con nombres de docentes se difuminan o se
  generan solo con el encabezado (privacidad).
- Azotea oeste (fotos "parte trasera"): Escalera 02 en espejo de la 01 hasta el 3ro, pastelero
  (textura generada), jardinera, varillas, caseta del ascensor y cobertizo.
- Hueco en la Escalera 02: el ambiente y la escalera se llamaban igual y un nodo del grafo de escena
  pisaba al otro. El generador ahora se detiene si hay nombres repetidos en un piso.
- La navegación ya no crea nodos para aberturas que no dan a ningún ambiente (la reja de la azotea
  cambiaba los resultados del sismo). Los experimentos exportan el detalle de las semillas con
  agentes que no salen: así se encontró un armario que cerraba el único paso del cubículo 308.
- Con 10 semillas: evacuación e incendio 500/500 evacuados, 0 atrapados.

## 2026-12-01 — Claude (Claude Opus 5.5) — Correcciones con los videos del pabellón de Informática

**Qué se pidió:** revertir el pabellón II (no se parecía al real) y revisar los videos del pabellón de
Informática a 1 cuadro por segundo antes de seguir modelando.

**Qué se hizo:** se revirtió el pabellón II. Se extrajeron 985 cuadros de los 96 videos del 3er piso y se
compararon con capturas del modelo desde los mismos puntos de vista. Con eso se corrigieron: la mampara
del ingreso (dos hojas de vidrio con marco de aluminio), las rejas de las cajas de escalera (fierro
negro con barras), el Lab A (parlante grande colgado, ventilador sobre la tarima, carpetas al centro),
las aulas (écran desplegado, cortinas largas, ventiladores junto a las ventanas, piso más oscuro), la
Escalera 01 (mayólica en todas sus caras interiores, peldaños beige) y el pasillo (más macetas y bancas).
Lección: el pabellón II se había armado solo con planos de pared y una ubicación supuesta, sin comparar
con imágenes del lugar; por eso no se parecía. Con 10 semillas: evacuación e incendio 500/500.

## 2026-12-01 — Codex — Revisión del modelo y de la evacuación

Javier pidió animar las hojas de las puertas, despejar las rejas de las escaleras, añadir huellas de
colisión, reconocer la orden de abrir y mostrar a los agentes desde el tercer piso hasta la vereda.
Se corrigieron primero los puestos aislados y las rutas que pasaban por huecos demasiado angostos.
Luego se hizo un commit por cada pendiente. Se usaron el generador de Python, el grafo de navegación,
la cola de comandos y las animaciones del proyecto.

Se ejecutó gemelo.exe --experimentos 10 después de cada avance. Evacuación e incendio dieron 50/50
en cada semilla. El modo sin IA aceptó las órdenes de abrir con una puerta identificada y rechazó las
ambiguas. En la semilla 1 se comprobó el movimiento continuo en 3D hasta alcanzar la vereda.
Las capturas de OpenGL confirmaron el cierre y la reapertura de Info 2, las rejas abiertas
y los agentes en la escalera y en el exterior.

## 2026-12-01 — Codex — Exterior y alternativas de evacuación

Javier pidió revisar el enunciado, las fotos del exterior y la conexión con el pabellón
de Ciencias Físicas y Matemáticas II. El punto 4 exige dos rutas alternativas. El panel de
navegación calcula una ruta de menor costo y la pasarela actual termina junto al borde de la losa.

Con IMG_20261130_162916 e IMG_2548 se modelaron las mesas con bancas, los cobertizos, la
plataforma de concreto y el cartel con letras extruidas. Se regeneró el edificio y se inspeccionó
en OpenGL. Evacuación e incendio dieron 50/50 en las diez semillas.

IMG_2007 y IMG_2537 muestran la pasarela y la bajada a la galería. Los planos fotografiados del
primer y segundo piso ayudaron a revisar la distribución. Se exportó un GLB separado con la
pasarela, la escalera de dos tramos y la llegada a la galería. Las dimensiones son estimadas.
Para conectar este modelo al grafo falta ubicar el paso del primer piso y registrar los umbrales
de los dos pabellones en el mismo sistema de coordenadas.

## 2026-12-01 — Codex — Paso libre al segundo piso de la Escalera 01

Javier señaló una pared en la bajada desde Informática. Las fotos IMG_1942, IMG_1949 e IMG_1963
muestran abierto el paso bajo la viga. Se amplió el vano a ambos tramos en el segundo piso y se
llevó el giro de la ruta al rellano, separado de la baranda. Las capturas de OpenGL y la geometría
del GLB confirmaron el paso para un agente de 0,50 m de diámetro y 1,70 m de alto.
Evacuación e incendio dieron 50/50 en cada una de las diez semillas.

## 2026-12-01 — Codex — Escalera a la derecha de la pasarela

Se usaron IMG_2007, IMG_2537 y los planos de ambos pisos para continuar el tramo del
pabellón II. La pasarela conserva su longitud estimada de 20 m. El tramo parte de la mampara
del segundo piso, gira a la derecha en el muro de ladrillo y baja por dos tramos hasta la
galería y la vereda del patio. Se exporta como GLB independiente y se inserta también en el
edificio. Las medidas y el empalme se estimaron a partir del material de referencia.

Se comprobó el paso en OpenGL y se muestreó el recorrido sobre el GLB. Con las otras dos salidas
bloqueadas, los 50 agentes recorrieron ambos tramos y llegaron al patio en cada una de las diez
semillas. La corrida normal de diez semillas dio 50/50 por semilla en evacuación e incendio.

## 2026-12-01 — Codex — Control manual del personaje

Javier pidió mover un personaje para demostrar el control manual. M activa la cámara que
acompaña al avatar principal. WASD envía la dirección a la cola de comandos y la simulación
avanza a 60 Hz con las colisiones del tercer piso. El avatar mezcla las animaciones de caminar
y reposo según su desplazamiento. Las órdenes por voz o texto siguen usando el grafo.

Se comprobó la cámara de personaje en OpenGL y se probó el movimiento, la pausa, el paso por
puertas, los obstáculos y las órdenes de destino. Evacuación e incendio dieron 50/50 en cada una
de las diez semillas.

## 2026-12-01 — Codex — Paso de la escalera en los pisos 1 y 2

Se contrastó la llegada de la Escalera 01 con IMG_1963 e IMG_2002. El primer piso todavía
tenía un tabique con vano angosto frente al tramo que baja. Los dos pisos comparten ahora
el paso bajo la viga y los agentes hacen el giro una vez dentro del hall.
Las capturas y el GLB confirmaron el paso en ambos pisos con un agente de 0,50 m por 1,70 m.
Evacuación e incendio dieron 50/50 en cada una de las diez semillas.

## 2026-12-01 — Codex — Estudiantes de los pisos 1 y 2

Se añadieron doce estudiantes sentados por piso en tres salas de enseñanza de los planos.
Cada puesto usa la carpeta unipersonal que ya tiene el modelo. El motor coloca la persona
según la elevación de su piso y comparte la malla y el esqueleto entre instancias del mismo
avatar. Cada estudiante reproduce su propia animación. Las capturas confirmaron el mobiliario
y las poses en ambas plantas.
Evacuación e incendio volvieron a dar 50/50 por semilla en diez corridas.

## 2026-12-01 — Codex — Revisión de voz frente a la rúbrica

Javier pidió revisar la voz y qué se puede mejorar. Se leyó el enunciado y se ejecutaron las
pruebas locales. Piper fallaba cuando el gemelo lo invocaba mediante el intérprete de comandos.
El motor ahora inicia Piper directamente con CreateProcessW, le pasa el texto UTF-8 y retira el
archivo de entrada al terminar. El sintetizador sigue trabajando en el hilo de voz.

El modo sin IA ejecutó las diez intenciones por texto y rechazó las dos órdenes de control.
Con voz sintética se ejecutaron tres de seis órdenes válidas. Los tres fallos se debieron
a cambios en la transcripción o a confianza baja. Silencio y ruido blanco se rechazaron.
La prueba de visemas sintetizó las tres frases y la apertura sincronizada obtuvo su
correlación máxima con la energía a 0 ms de desfase. Queda pendiente medir voz de tres
voluntarios en silencio y con ruido, y ensayar la demostración con Ollama activo.

## 2026-12-01 — Codex — Aclaraciones de voz y protocolo de hablantes

Javier pidió implementar las mejoras de voz. Se añadieron confirmaciones para errores de
transcripción observados y una pregunta independiente cuando un movimiento tiene un destino
ambiguo. El usuario puede responder por voz o desde Órdenes. El validador vuelve a verificar
la frase aclarada y el CSV conserva la transcripción original.

Una lista general de nombres empeoró el reconocimiento de una frase. Se conservó el contexto
general de Whisper y se añadieron los nombres de ambientes para el turno donde solo se pide
el destino. Con los mismos nueve audios válidos de Piper se mantuvieron cuatro ejecuciones
directas. Tres casos que antes se rechazaban ahora piden aclaración y dos siguen pidiendo
repetir. Silencio y ruido blanco siguieron sin generar órdenes.

La prueba de diálogo verificó que no se encola nada antes del sí, que un sí de baja confianza
no confirma, que el no descarta y que se acepta el nombre del aula sin ejecutar acciones
adicionales. Se preparó la comparación de muestras y el registro de bloques de doce turnos
para tres voluntarios, probado con datos de ejemplo. Falta recolectar los turnos de los
voluntarios con micrófono.

La consulta breve por voz llegó al motor con qwen2.5:3b activo en 5,46 s. En el ensayo
con el puerto desconectado, el intérprete local resolvió el ejemplo de emergencia.
Evacuación e incendio siguieron dando 50/50 en las diez semillas de la prueba estándar.

## 2026-12-01 — Codex — Puertas y panel de feria en los pisos bajos

Javier priorizó las referencias de los pisos 1 y 2 y del exterior. Se revisaron las fotos de campo y el video IMG_2442. Se modelaron las puertas bajas con marcos, vidrios, rejas y lamas. El panel FICBA es una placa inclinada con el frente rectificado del fotograma de los 12 s. Su escala y el tramo de pasillo son estimados. Compilación Release con VS 2022, cuatro capturas OpenGL y 50/50 agentes evacuados en cada una de las diez semillas de evacuación e incendio.

## 2026-12-01 — Codex — Laboratorios de los pisos 1 y 2

Se amoblaron 17 espacios del primer piso y 13 del segundo con bancos de física general, térmica, óptica, microscopía, electrónica, materiales y puestos de cómputo. Cada banco tiene huella. La distribución reserva espacio para los vanos y para los puestos con estudiantes ya incorporados. Las formas de los instrumentos y la distribución son de referencia según el uso del plano. Se ajustó el acabado crema hasta el contrazócalo de los pisos bajos según las fotos del pasillo. Se revisaron cinco vistas OpenGL y se verificó 50/50 en las diez semillas de evacuación y de incendio.

## 2026-12-01 — Codex — Prueba final integradora

Javier pidió preparar el informe y verificar la demostración desde la voz hasta el motor. La comparación ahora conserva los mismos recorridos para la voz y la escena, usa la posición del avatar y busca una salida distinta sin modificar el grafo. Se verificaron tres focos con la salida principal bloqueada, incluido un turno por micrófono con fallo de conexión a Ollama. Se observó reproducción, visemas y avance tras cambiar de cámara. En Release, evacuación e incendio dieron 50/50 en diez semillas cada uno. El informe técnico y experimental recoge los resultados.

## 2026-12-01 — Claude Code (Claude Opus 5.5) — Aclaraciones de voz y cierre de entregables

Javier probó las órdenes por micrófono y encontró que la app se quedaba esperando una aclaración. Se aceptó confianza 0.7 en las respuestas de aclaración y una orden completa durante una aclaración pasa a ser orden nueva. Con confianza baja y una orden válida se pide confirmar con sí o no. "Laboratorio B" lleva al Laboratorio de Cómputo. Las 12 frases del protocolo, escritas y sin IA, dieron el resultado esperado. También se cambió la carátula del informe por la plantilla UNT del grupo, se pasaron los entregables a Word para el Drive y se dejó a Javier un guion con lo que solo el grupo puede hacer: datos de campo, prueba con voluntarios y video.
