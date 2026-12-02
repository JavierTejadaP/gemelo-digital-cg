# Ensayo de la prueba final integradora (29/11/2026)

Lo que pide el enunciado: el docente activa una emergencia en un lugar no anunciado, cambia al menos un
obstáculo y da una orden por voz a un avatar. El sistema debe transcribir (STT), interpretar, validar,
ejecutar, responder con voz (TTS), mover los labios, mostrar rutas y métricas reales. El docente puede
desconectar la IA o mover la cámara, y la simulación tiene que seguir.

## Ensayo automático

```powershell
.\build\Debug\gemelo.exe --ensayo-final 3
```

Corre dos veces con la misma semilla (IA conectada y luego IA desconectada, apuntando a un puerto
donde no hay nadie):

1. Incendio con foco al azar (salió `OfLaboratorioComputo`) y una puerta bloqueada al azar
   (`MuroPasilloIzq/puerta6`).
2. Piper dice cada orden a un WAV. Whisper la transcribe, pasa por el intérprete y el validador, y el
   motor la ejecuta. El ensayo fuerza Ollama en la primera consulta, que pide la posición del avatar.
   Para el resto usa la preferencia normal de la app, que consulta el modelo cuando hace falta.
3. Piper dice la respuesta y se arma su pista de visemas.
4. La simulación sigue hasta el final. Resultado: `pruebas/ensayo_final.csv`.

### Resultado con la orden de ejemplo del enunciado

> "Se ha producido un incendio en el acceso principal. Identifica a las personas en mayor riesgo,
> calcula rutas alternativas y explícame tu decisión."

- Whisper: confianza 0.85–0.90. Fin de habla → acción: **1.3 s**, igual con la IA conectada y desconectada.
- Respuesta (todos los números los calcula el motor): el incendio ya está en curso y su foco real
  (aunque se haya dicho otro lugar), los 3 agentes de mayor riesgo (primero los sin ruta, luego el humo,
  luego la distancia A* a la salida), la ruta A* contra la de Dijkstra (nodos expandidos) y la ruta
  alternativa que no pasa por la salida principal (+38.9 m).
- Métricas al final: 48/50 evacuados y 2 atrapados (estaban en la oficina del foco, con la puerta
  bloqueada); tiempo total 76.5 s.

### Problemas que encontró el ensayo y cómo se corrigieron

| Problema | Corrección |
|---|---|
| La orden de ejemplo se rechazaba entera: "incendio" se leía como iniciar otro escenario y ya había uno | Si se pide el MISMO escenario que ya está corriendo, se informa el dato real (`DatoEstado::EscenarioEnCurso`) en vez de rechazar |
| "personas en mayor riesgo" no existía | Nuevo dato `consultar_estado {dato: "riesgo"}` (sin intención nueva), calculado por el motor |
| "rotas alternativas" (error de whisper) no se reconocía | El intérprete local busca "alternativ" |
| Con la IA desconectada cada orden esperaba el timeout | Si la IA no responde, por 30 s ni se intenta (`iaCaidaHasta`) |
| Con Ollama arriba, la frase larga tardaba más de 8 s y caía al respaldo | Primero el intérprete local; si su JSON pasa el validador no se espera a la IA. La IA queda para lo que el local no entiende (casilla en el panel) |

### Riesgos que siguen abiertos

- **Whisper con voz sintética**: "Dirígete a la salida más cercana…" salió con confianza 0.70–0.77
  ("más alejado", "más secana") y "Llévame hasta Info dos" con 0.68. Se pidió repetir porque el umbral es
  0.80. Falta medirlo con voces reales: las pruebas con los 3 integrantes y la matriz de confusión.
- **Ollama tiene que estar encendido** antes de la prueba (`ollama serve`, modelo `qwen2.5:3b`). Si no lo
  está, todo sigue con el intérprete local (es lo que se ensayó como "IA desconectada").

## Lista para el día de la prueba

1. Abrir Ollama (o dejar que la app funcione sin él) y abrir la app en Release: `.\build\Release\gemelo.exe`.
2. Panel Simulación: el docente elige escenario y foco (clic en el ambiente) → Iniciar.
3. Obstáculo: tecla **B** cerca de una puerta (o el panel de Navegación).
4. Orden por voz: tecla **V**, hablar y esperar el silencio. La transcripción y la confianza salen en el
   panel Órdenes; la respuesta se lee en voz alta y el avatar mueve los labios (Órdenes → Visemas).
5. Rutas: panel Navegación (A* contra Dijkstra, nodos expandidos). Métricas: panel Simulación y CSV.
6. Si desconecta la IA: desmarcar "Interpretar con IA" o cerrar Ollama. La respuesta dice "respaldo".
7. Si mueve la cámara: tecla **C** (orbital, libre, primera persona) y **P** (perspectiva u ortográfica).
   La simulación va a paso fijo de 1/60 s, separada del render: la cámara no la cambia.
8. Explicación matemática: V = (matriz de la cámara)⁻¹ y lookAt con filas r, u, −f (inspector: matrices y
   frustum congelado); A* con h = distancia en línea recta; normal mapping con la base TBN; visemas.

## Confirmación de órdenes por voz

Si el avatar propone una corrección, **Órdenes** muestra la transcripción y la frase completa
que se ejecutaría. Pulsa **V** y di «sí, confirmo» o «no». También puedes usar **Confirmar orden**
o **Descartar orden**. Si solo falta el destino, di o escribe el nombre del ambiente. El motor
valida la orden nuevamente antes de encolarla. El CSV conserva la transcripción original y mide
la latencia desde el primer turno, incluido el tiempo de aclaración.

## Pruebas con las mismas muestras y con voluntarios

```powershell
.\build\Release\gemelo.exe --probar-voz --sin-ia build/revision-voz-vocabulario/wav
python pruebas/prueba_stt.py frases
python pruebas/prueba_stt.py registrar --hablante P1 --ruido silencio --ronda despues --desde "2026-12-02 10:00:05" --hasta "2026-12-02 10:03:50"
python pruebas/prueba_stt.py matriz --ronda despues
```

La carpeta de WAV permite reutilizar exactamente la misma voz sintética en dos versiones. La
prueba comprueba también el diálogo con transcripciones inyectadas para confirmar, descartar y
precisar un destino. Las frases habladas por Piper quedan pendientes cuando hay una aclaración.

Para el protocolo de micrófono, usa los códigos P1, P2 y P3 con tres voluntarios. Cada uno dice
las doce frases en silencio y después con ruido de fondo. Anota el inicio y el fin de cada
bloque, y resuelve o descarta cada aclaración antes de pasar a la siguiente frase. El script
solo admite bloques completos y genera la matriz, los éxitos, los rechazos y la latencia por
condición. La tanda completa son 72 turnos iniciales por ronda. Sustituye las horas del ejemplo
por las que marque la PC durante la prueba.

## Verificación con ventana (01/12/2026)

La consulta de comparación conserva el mismo resultado para la respuesta y el dibujo.
Desde la posición del avatar, la ruta verde es la más corta. Para una segunda salida
se excluye el destino principal de la búsqueda. Los dos caminos pueden compartir
tramos. Si un bloqueo posterior afecta a una ruta mostrada, se retira la comparación
y se indica que se puede pedir de nuevo. La consulta no modifica los obstáculos.

Compilar Release con VS 2022. Utilizar un WAV que diga la frase de ejemplo del
enunciado, o hablar por el micrófono después de que aparezca «Micrófono listo».

~~~powershell
.\build\Release\gemelo.exe --ensayo-final-visual orden.wav build/ensayo-visual 3
.\build\Release\gemelo.exe --ensayo-final-visual orden.wav build/ensayo-caida 7 --caida-ia
.\build\Release\gemelo.exe --ensayo-final-visual --microfono build/ensayo-mic 11 --caida-ia
~~~

El ensayo abre la aplicación, activa un foco por semilla, bloquea el umbral de la puerta
principal y envía el audio por el detector que usa el micrófono. El modo de fallo fuerza
una consulta a un puerto local sin servicio. La salida incluye dos capturas, el WAV
sintetizado y, al redirigir la consola, el registro de transcripción, validación,
respuesta y métricas. El archivo de entrada se puede generar con el Piper del proyecto.

| Semilla | Entrada y servicio | Foco calculado | Confianza | Fin de habla a acción | Pasos tras cambiar de cámara |
|---|---|---|---|---|---|
| 3 | WAV, IA disponible | Oficina de Cómputo | 0,908 | 3,14 s | 95 |
| 7 | WAV, fallo de conexión | Secretaría | 0,908 | 4,14 s | 93 |
| 11 | Micrófono, fallo de conexión | Laboratorio C | 0,887 | 4,15 s | 95 |

Las tres pruebas pasaron con la frase del enunciado. En la tercera el micrófono
captó el WAV reproducido por la salida de audio de Windows. La respuesta nombró el
foco de cada corrida, enumeró los agentes en riesgo y mostró las rutas al hall lateral
(89,4 m) y al patio del pabellón II (107,7 m). Piper reprodujo audio, el cursor avanzó
y la apertura de la boca varió. Las capturas muestran las rutas y el cambio de cámara.
Las pruebas con hablantes distintos y ruido sostenido siguen documentadas aparte.
