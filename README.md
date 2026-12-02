# Gemelo digital - Computación Gráfica UNT 2026-II

Gemelo digital del pabellón de Informática (UNT) en C++17 con OpenGL 4.1 Core y shaders GLSL propios
(`shaders/`), sin motores de juego. Docente: Ing. José Luis Peralta Luján.
Grupo: Tejada Paredes Javier Alexander Junior, Pesantes Huaylla Jhunior Alexander, Morales Castellanos Kytzia Kysabel.

## Compilar y ejecutar (Windows, PowerShell)

Requisitos: Visual Studio 2022 (con C++ y su vcpkg), Git LFS, GPU con OpenGL 4.1 o superior.

```powershell
git lfs install; git clone https://github.com/JavierTejadaP/gemelo-digital-cg.git; cd gemelo-digital-cg
$env:VCPKG_ROOT = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\vcpkg"
$cmake = "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
& $cmake --build build --config Release
.\build\Release\gemelo.exe
```

Las dependencias (glfw3, glad, glm, assimp, imgui, nlohmann-json, miniaudio, stb, whisper.cpp) las
instala vcpkg desde `vcpkg.json`. Qué es cada una, por qué se usa y su licencia: `docs/dependencias.md`.

**Voz e IA (opcionales).** La app funciona sin internet ni IA (intérprete local de prueba). Para la voz:
copiar `config_local.ejemplo.json` a `config_local.json` y poner las rutas del modelo de whisper
(`ggml-base.bin`), de `piper.exe` y de la voz `es_MX-ald-medium` (carpeta `modelos_ia/`). Para la IA:
instalar Ollama y `ollama pull qwen2.5:3b`.

**Pruebas reproducibles (sin ventana):**

| Comando | Qué hace |
|---|---|
| `gemelo.exe --experimentos 10` | evacuación, incendio y sismo con 10 semillas → `pruebas/experimentos_resumen.csv` |
| `gemelo.exe --medir-fps 90` | FPS con 50 agentes → `pruebas/rendimiento_*.csv` |
| `gemelo.exe --probar-ordenes --sin-ia frases.txt` | pasa cada frase por intérprete, validador y motor |
| `gemelo.exe --ensayo-final 3` | ensayo de la prueba final integradora → `pruebas/ensayo_final.csv` |
| `python pruebas/prueba_stt.py frases` | protocolo de 12 frases para la prueba de voz con voluntarios |

Controles: C cambia de cámara, P alterna perspectiva/ortográfica, B bloquea la puerta más cercana,
V habla al avatar. El panel (ImGui) tiene las pestañas Cámara, Simulación, Órdenes, Navegación,
Iluminación y Avatar.

Documentos del proyecto: `docs/entregables/` (informes técnico y experimental, bitácora, licencias,
contribución) y `docs/registro_ia.md` (registro de uso de IA).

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

## Evacuación con agentes (Bloque 3, paso 2)

`src/simulacion/` y `src/metricas/`. Teclas: **I** alarma, **Espacio** pausa/play, **1/2/4** velocidad.

- **Paso fijo:** la simulación avanza en pasos de 1/60 s con un acumulador de tiempo
  (`actualizarSimulacion`); el render solo dibuja el estado. x2/x4 = más pasos por segundo real,
  nunca pasos más largos. Todo lo aleatorio (sala, posición, velocidad, tiempo de reacción) sale de
  un `mt19937` con la semilla del panel: misma semilla = mismos resultados, a cualquier FPS o velocidad.
- **Cola de comandos** (`simulacion/comandos.h`): teclado y paneles encolan `IniciarEvacuacion`,
  `Reiniciar`, `Pausar`, `Reanudar`, `CambiarVelocidad`, `BloquearAbertura`; la simulación los
  aplica al inicio de cada paso (en pausa, una vez por cuadro). La cola tiene mutex para la voz.
- **Estados:** Normal → (alarma) Alerta (en el sismo, antes Protegiendose) → (tiempo de reacción ~U(1, 5) s) Evacuando ⇄ Esperando →
  Evacuado. Esperando = la próxima puerta está llena (o no hay ninguna salida libre).
- **Movimiento:** v = v_deseada · dirección al objetivo + K · Σ max(0, (D − d)/D) · (p_i − p_j)/d,
  limitada a la rapidez deseada (~U(1.1, 1.5) m/s); D = 1 m, K = 1 m/s. Luego p = p + v·dt, sin
  cruzar tramos sólidos de muro; si dos círculos (r = 0.25 m) se pisan, se separan lo que se pisan;
  si un centro queda a menos de r + 7.5 cm de un muro, se empuja afuera.
- **Simplificaciones declaradas:** capacidad de una puerta = ancho / 0.7 m (mínimo 1); quien la
  está cruzando tiene prioridad y el resto espera en orden de cercanía; para cruzar, el agente va a
  un punto 0.6 m al otro lado, perpendicular al muro; si pierde de vista su objetivo (lo empujaron
  detrás de un muro) recalcula su ruta con A*. Agentes repartidos por área en los ambientes cuyo
  nombre empieza con Aula, Laboratorio, Of, Cubiculo, Sala o Direccion. Llegar al inicio de la
  escalera = evacuado (no se simula la bajada). Sin obstáculos, columnas ni hojas de puerta.
- **Métricas** (panel y `pruebas/evacuacion_n<N>_s<semilla>_{resumen,agentes}.csv`): tiempo total,
  evacuados por salida, tiempo medio y máximo por agente, contactos (pares que empiezan a tocarse) y
  congestión por puerta (cola máxima y espera acumulada en agente·s).

## Escenarios (Bloque 3, paso 3)

Panel "Simulacion (escenarios)": se elige el escenario y sus parámetros; el botón o la tecla **I**
encolan `IniciarEvacuacion`, `IniciarIncendio` o `IniciarSismo` (uno por Reiniciar). El azar del
escenario (foco, bloqueos, escombros) sale de un segundo `mt19937` derivado de la semilla, así no
depende del momento en que se inicia. Código: `src/simulacion/escenarios.h/.cpp`.

- **Incendio** (por celdas, solo para el fuego y el humo; el grafo de navegación no cambia). Cada
  habitación es una celda y el Pasillo (43 m) se parte en 9 tramos de ~4.8 m a lo largo de X
  (`Pasillo[0]` junto al vestíbulo ... `Pasillo[8]` junto a EFIN). Vecinas = comparten puerta, vano,
  reja o paso (una habitación es vecina del TRAMO donde está su puerta) o son tramos contiguos.
  Foco con clic (modo "Foco de incendio"; si se elige el pasillo, su tramo del medio) o al azar.
  Una celda encendida en t_ign arde con I = min(1, (t − t_ign)/T_prop) y al llegar a 1 enciende a
  sus vecinas: el frente avanza un tramo cada T_prop. Humo por celda:
  H += dt·(0.05·I + 0.02·Σ(H_vecina − H) − 0.2·H solo en terrazas), en [0, 1]. Con humo H la rapidez
  es v·(1 − 0.6·H). Si I ≥ umbral (0.5 por defecto) se bloquean solo las puertas, pasos y escaleras
  de ESA celda (en un tramo, solo sus puertas) y los agentes afectados recalculan con A*. En la
  escena: borde de cada celda, color del fuego según I (amarillo → rojo) y encima un velo oscuro
  con opacidad 0.7·H.
- **Sismo:** durante la duración todos pasan a Protegiendose (quietos); al terminar, Alerta (el tiempo
  de reacción corre desde ahí). Al empezar se bloquean N puertas al azar y una escalera, y caen
  escombros (círculos de 0.35–0.6 m) contra un muro del pasillo, lejos de las puertas. Los agentes se
  separan de ellos como de otro agente y, si hay uno adelante a menos de 2.5 m en su camino, se
  corren hacia el lado libre: + 1 m/s · (1 − distancia/2.5) · libre.
- **Simplificaciones:** el fuego no distingue puertas abiertas o cerradas ni materiales; el humo es
  uniforme dentro de cada celda; A* no evita el humo (solo la distancia); los atrapados ("sin
  ruta") esperan quietos.
- **CSV:** `pruebas/<escenario>_n<N>_s<semilla>_{resumen,agentes}.csv` con los parámetros del
  escenario, bloqueos, atrapados y, en incendio, ambientes en llamas, primer bloqueo y exposición al
  humo (∫H dt por agente).

## Avatar con esqueleto y animaciones propias (Bloque 4, paso 1)

Tres scripts de Blender en modo background (`assets/avatares/`; los scripts van al repo, los
modelos NO). La ruta del .glb escaneado se lee de `config_local.json` (copiar
`config_local.ejemplo.json`); todo lo generado queda en esa carpeta privada. Sin Mixamo.

```
blender -b --factory-startup -P assets/avatares/preparar_avatar.py    -- --avatar charlie --altura 1.70
blender -b --factory-startup -P assets/avatares/esqueleto_avatar.py   -- --avatar charlie
blender -b --factory-startup -P assets/avatares/animaciones_avatar.py -- --avatar charlie
```

1. `preparar_avatar.py`: una malla, Decimate a ~40 000 triángulos (UV conservadas), estatura,
   pies en 0, centrada, mirando a +Z (en el glb), textura 2048 → `<avatar>_preparado.blend`.
2. `esqueleto_avatar.py`: 22 huesos propios (cadera raíz, columna1-2, pecho, cuello, cabeza;
   clavícula, brazo, antebrazo, mano ×2; muslo, pierna, pie, punta ×2). Articulaciones por
   proporciones de la altura y extremos de la malla, guardadas en `articulaciones_<avatar>.json`
   (sistema del curso; si el archivo existe se LEE, así se pueden corregir a mano; `--recalcular`
   lo regenera). Pesos automáticos de Blender; en brazos y piernas se quitan los huesos a más de
   6 cm del más cercano (filtraciones del torso), el pie depende casi solo del hueso `pie`
   (`punta` conserva 1/4), y luego máximo 4 huesos por vértice y normalización.
3. `animaciones_avatar.py`: Idle (2 s), Caminar (1 s en el sitio), GirarIzq/GirarDer (90°, 1 s),
   Reaccionar (1 s), Agacharse (1.5 s), keyframes a 30 fps → `<avatar>_rig.glb` (malla + piel +
   esqueleto + 6 animaciones). Lo relee y renderiza una pose de cada animación desde el archivo.

Vistas de control: `<avatar>_vista_previa.png`, `<avatar>_vista_esqueleto.png`,
`<avatar>_vista_animaciones.png`. `comun_avatar.py` tiene lo compartido (rutas, conversión
Blender ↔ curso, render).

## Skinning en el motor (Bloque 4, paso 3)

`src/animacion/avatar.h/.cpp`, `shaders/piel.vert`, `src/interfaz/panel_avatar.*`. El rig se carga con
Assimp desde la ruta `avatares.<avatar_motor>.rig` de `config_local.json`; si no existe, la app sigue
sin avatar (todos los agentes como cápsulas).

- **GPU:** atributos `ivec4` de huesos (`glVertexAttribIPointer`) y `vec4` de pesos;
  `uniform mat4 uHuesos[22]`, con P_i = M_pose_i · B_i^-1; en el shader p' = Σ w_i · P_i · p.
- **CPU:** pose local de cada nodo interpolando keyframes (lerp para posición y escala, slerp
  escrito a mano para rotaciones), recorrido recursivo M_global = M_padre · M_local y P_i.
- **Transición:** al cambiar de animación se mezclan la pose anterior y la nueva durante 0.2 s
  (lerp/slerp por nodo con f = t/0.2).
- **Estados → animación:** Normal, Alerta y Esperando → Idle; Evacuando → Caminar;
  Protegiendose → Agacharse; al entrar en Alerta, Reaccionar una vez. Las animaciones siguen el
  tiempo simulado (se congelan en pausa). El rumbo sale de hacia dónde se movió el agente.
- **Panel "Avatar":** 1 de cada N agentes usa el avatar; avatar de prueba en el pasillo con la
  animación elegida a mano; esqueleto como líneas; M_global y P de un hueso, y los dos keyframes de
  rotación que se están interpolando (u y resultado del slerp).

![Planta (borrador)](docs/vista_planta.png)
![Vista 3D (borrador)](docs/vista_3d.png)
