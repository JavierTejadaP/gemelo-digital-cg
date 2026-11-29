# Normal mapping y visualización de tangentes

Código: `assets/edificio/generar_edificio.py` (`mapa_normales`), `src/escena/grafo.cpp` (tangentes),
`shaders/iluminacion.vert/.frag`, panel **Luces → Texturas** (casilla "Mapa de normales") e inspector
(**Depuración → Tangentes de la malla elegida**).

## De dónde sale el mapa

No se descargó ningún mapa: se calcula de la MISMA foto del material (ladrillo, mayólica, concreto,
pared, zócalo, terrazo y maderas).

1. Altura h = brillo de la foto (0..1), sin la sombra grande (se le resta la foto muy desenfocada).
2. Pendientes dh/du y dh/dv con diferencias centrales.
3. n = normalize(−fuerza·dh/du, −fuerza·dh/dv, 1), en el espacio TANGENTE (x = +u, y = +v, z = afuera).
4. Se guarda como color: rgb = n·0.5 + 0.5 (`normalTexture` del material glTF, en JPEG de calidad 92).

Las juntas oscuras quedan hundidas: el borde de arriba de cada ladrillo mira hacia arriba y recibe el sol.

## Tangente por triángulo (CPU, al cargar)

Las aristas e1, e2 del triángulo escritas en la base (T, B) con las diferencias de (u, v):
e1 = Δu1·T + Δv1·B, e2 = Δu2·T + Δv2·B. Por la regla de Cramer:
T = (Δv2·e1 − Δv1·e2)/det, B = (Δu1·e2 − Δu2·e1)/det, det = Δu1·Δv2 − Δu2·Δv1.
Gram-Schmidt deja T perpendicular a N. Se guarda w = ±1 (la textura puede estar espejada): B = w·(N × T).
El vértice pasa de 11 a 15 floats (location 6 = tangente).

## En el shader

T va a mundo con mat3(M) (está sobre la superficie); N con la matriz normal (M⁻¹)ᵀ. Base TBN en mundo
(columnas T, B, N): N' = T·n.x + B·n.y + N·n.z. La sombra sigue usando la normal del triángulo para el
sesgo (si no, el relieve hace manchas de sombra). En el mapeo planar del piso: T = +X, B = +Z de mundo.

## Comparación

`docs/comparaciones/normal_mapping_ladrillo.jpg`: el mismo muro sin (izquierda) y con mapa de normales
(derecha). En la vista completa de la fachada la diferencia media es de 3 niveles de gris (de 255) y
llega a 70 en las juntas iluminadas por el sol.
