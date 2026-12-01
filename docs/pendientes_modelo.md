# Pendientes del modelo (revisión de Javier, 01/12/2026)

Arreglos que Javier marcó en capturas de la app. Se harán después de revisar la rúbrica.

## Ingreso y pasillo
- [ ] Las **plantas de la terraza** tapan la mampara: no van ahí.
- [ ] Hay un **palo** (poste negro) en la entrada que no existe.
- [ ] La mampara: se puso **vidrio en las hojas como si fuera puerta** y la puerta abierta; revisar con el video IMG_1890 cómo es de verdad.
- [ ] Hay una **puerta donde no va puerta** (revisar cuál con Javier).
- [ ] La **altura** de los pisos de la Escuela es **4 m** (hoy 3.60 m).
- [ ] El **reloj flota** en el medio del pasillo: debe ir pegado a la viga/pared.
- [ ] El **gabinete rojo** (contra incendio) **no existe**: quitarlo.
- [ ] Faltan los **pilares**.

## Secretaría
- [ ] Desde la puerta ya no se ve la Secretaría (el armario de canto quedó bien, pero revisar la vista).

## EFIN (fondo)
- [ ] Falta la **cabina del otro técnico**.
- [ ] Los carteles se pusieron como **una sola imagen con las 4 cosas**: hacer cada cartel aparte, sobre la madera.
- [ ] Adentro es **solo una silla con una mesa mirando hacia la puerta** (la del primer técnico), no dos escritorios.

## Laboratorios
- [ ] Las computadoras de los laboratorios están **en forma de U**: faltan mesas.

## Aulas (Info 2 y demás)
- [ ] **Ventiladores** mal posicionados en Info 2.
- [ ] Faltan las **canaletas** y las **conexiones para cargar** (tomacorrientes).
- [ ] Hay **cortinas de otra aula**: revisar qué cortina va en cada aula.
- [ ] **Ventanas mal posicionadas**, y **debajo de las ventanas hay un hueco**.

## Carpeta (silla de alumno)
- [ ] Portalibros más ancho y espaldar como en las fotos; Javier tiene un modelo hecho con fotos para reemplazarla.

## Texturas
- [ ] Mandar `para_gpt/texturas_para_gpt.zip` a GPT y copiar el resultado en `assets/texturas/fotos/`.

## Revisión de Javier (01/12/2026, tarde) — para seguir con otra IA
- [ ] **Puertas sin animación**: al bloquear/cerrar una puerta (tecla B, orden de voz) la hoja no se mueve.
      Falta animar el giro de la hoja (interpolar el ángulo en unos 0.5 s) en el render.
- [ ] **Reja en las escaleras**: visualmente parece que encierra a la gente. Revisar las rejas de las
      cajas de escalera (`reja_con_diseno` en `generar_edificio.py`): o abrirlas o quitarlas donde se pasa.
- [ ] **Colisiones en todo**: muchos objetos son solo "detalles" sin huella (bancas, tachos, macetas,
      vitrinas). Los muebles con colisión van en `mobiliario` con `huella` (ver `armar_json.py`).
- [ ] **Acciones de voz**: faltan intenciones como "abre la puerta" (hoy solo bloquear/desbloquear) y el
      intérprete local no entiende algunas formulaciones.
- [ ] **Evacuación hasta la calle**: hoy el agente del 3er piso "desaparece" al llegar a la escalera y su
      ruta sigue solo como dato. Debe verse bajar las escaleras y salir por la puerta principal del 1er piso.

## Estado al dejarlo (01/12, noche)
- Hechos SIN verificar todavía (la app estaba abierta y no se pudo enlazar el .exe):
  nodos de acercamiento en las puertas (`grafo_nav.cpp`, paso 2) para que las rutas no vayan pegadas
  al muro, y la rejilla de nodos de 0.5 m (paso 1e). Compilar y correr
  `gemelo.exe --experimentos 10`: deben salir 500/500 en evacuación e incendio.
- Los números de `docs/experimentos.md` y del informe experimental son de antes de estos cambios.
