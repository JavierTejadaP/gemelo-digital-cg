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
- [x] **Puertas**: cada hoja gira alrededor de su bisagra en 0.5 s al bloquear o liberar la puerta
      (tecla B, orden de voz o bloqueo del escenario).
- [x] **Rejas en las escaleras**: las hojas de los dos accesos se dibujan abiertas hacia la terraza.
- [x] **Colisiones de objetos**: bancas, tachos, macetas, vitrinas y demás objetos rígidos dentro
      del alcance de los agentes llevan huellas. También se consideran los pilares, el ducto y las rejas abiertas.
- [x] **Acciones de voz**: el intérprete local reconoce «abre», «abra», «ábreme» y «puedes abrir».
      El validador exige identificar una puerta con hoja.
- [x] **Evacuación hasta la calle**: los agentes recorren los tramos y descansos de la escalera
      en 3D. Se registran como evacuados al alcanzar una salida. Por la puerta principal llegan a la vereda.
      El humo, las colas y los contactos se calculan en el tercer piso.

## Verificación de la revisión

- Evacuación e incendio dieron 50/50 agentes evacuados en cada una de las 10 semillas después de cada cambio.
- docs/experimentos.md y el informe experimental recogen las mediciones de la revisión anterior.
