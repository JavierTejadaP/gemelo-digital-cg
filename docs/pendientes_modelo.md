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

## Simulación de emergencias (sección 8)

- [ ] **Pérdida de visibilidad en incendio**. Atenuar lo que ve la cámara según la concentración de humo de cada celda, también a la altura de los ojos.
- [ ] **Recálculo durante la bajada**. Replanificar cuando se bloquee una salida en los pisos inferiores con agentes que ya entraron a la escalera. Comprobar que usen otra salida o esperen si no queda paso.
- [ ] **Congestión y colisiones en los pisos inferiores**. Modelar la separación y las colas de los agentes durante la bajada y al llegar a las salidas.
- [ ] **Aceleración y frenado**. Limitar el cambio de velocidad entre pasos y comprobar el resultado a distintas frecuencias de renderizado.
- [ ] **Distancia e historial por agente**. Exportar al CSV los metros realmente recorridos y las rutas seguidas, incluidos los cambios de plan.
- [ ] **Comportamientos de explorar y auxiliar**. Confirmar si el docente los exige como estados separados y añadirlos si forman parte de la evaluación.
- [ ] **Simplificaciones del modelo**. Actualizar el README para que describa las huellas del mobiliario, la bajada hasta las salidas y los bloqueos del sismo tal como se implementan ahora.

## Reconocimiento de voz (sección 9.2)

- [ ] **Prueba de STT con tres voluntarios**. Registrar por micrófono las doce frases del protocolo con cada persona, una vez en silencio y otra con ruido (72 intentos). Extender la prueba con formulaciones alternativas de las diez intenciones para verificar que funcionen por voz.
- [ ] **Resultados de STT en el informe experimental**. Generar la matriz de confusión a partir de los registros de los voluntarios e incorporar la tasa de éxito de intención, los rechazos correctos y la latencia desde el fin del habla hasta la acción, por condición de ruido.

## Síntesis de voz y visemas (sección 9.3)

- [ ] **Demostrar la voz con cada avatar del grupo**. Configurar cada modelo como avatar principal y verificar en la escena que hable y muestre los visemas sincronizados.
- [ ] **Repetición robusta del último mensaje**. Permitir repetir también un rechazo leído en voz alta y comprobar el botón mientras Piper está generando otro WAV, para conservar la coherencia entre texto y audio.

## Comandos de prueba (sección 9.4)

- [ ] **Demostrar las cinco órdenes compuestas por micrófono**. Verificar la transcripción, la ejecución completa y la respuesta hablada. Completar la confirmación en «Acompaña al avatar más alejado» y «Apaga las luces principales» cuando se pida una aclaración.
- [ ] **Informar el estado de la salida final**. Al consultar si la salida está bloqueada, comprobar la abertura de salida de la ruta y distinguirla del acceso a la escalera.

## Seguridad y continuidad (sección 9.5)

- [ ] **Evidencia de consentimiento**. Completar la autorización de cada persona escaneada y obtener el consentimiento de los voluntarios para transcribir y conservar sus órdenes de prueba. Guardar las evidencias en privado.
- [ ] **Minimizar y separar los registros privados**. Guardar las transcripciones en una ruta ignorada por Git y publicar solo métricas o ejemplos anonimizados. Revisar los CSV con transcripciones que ya están versionados.
- [ ] **Eliminación y retención de datos**. Ampliar «Borrar datos de voz» para limpiar las transcripciones en memoria y en disco. Documentar el plazo de conservación y cómo eliminar grabaciones, capturas y escaneos, e indicar con precisión qué borra el botón.
- [ ] **Demostrar continuidad ante fallos de STT y TTS**. Provocar cada fallo con la escena abierta y verificar que render, simulación y controles locales sigan funcionando. Guardar evidencia junto al ensayo de Ollama desconectado.

## Efectos gráficos opcionales

- [ ] **Efecto avanzado en GLSL**. Implementar partículas de humo o fuego con shaders propios, usando la intensidad de las celdas del incendio para controlar el efecto. Mostrarlo en la sustentación.

## Verificación de la revisión

- Evacuación e incendio dieron 50/50 agentes evacuados en cada una de las 10 semillas después de cada cambio.
- docs/experimentos.md y el informe experimental recogen las mediciones de la revisión anterior.
