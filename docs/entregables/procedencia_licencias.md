# Procedencia, licencias y autorizaciones de los recursos (borrador)

## Recursos 3D y texturas

| Recurso | Origen | Licencia / permiso | Dónde está |
|---|---|---|---|
| Edificio (`edificio_borrador.glb`) | Generado por nuestros scripts desde el plano de evacuación, medidas con wincha, fotos y videos propios | Propio del grupo | `assets/edificio/` |
| Plano de evacuación del 3er piso | UNT, Dirección de Calidad Universitaria, SE-FM-1.2.11-c (2018), foto propia del plano en la pared | Documento institucional, usado como referencia | `docs/plano_evacuacion_piso3_2018.jpg` |
| Texturas de materiales, puertas, chapas y carteles | Fotos propias tomadas en la Escuela (`texturas_de_fotos.py`) | Propias; las placas con nombres de personas se generan sin nombres reales | `assets/texturas/fotos/` |
| Mapas de normales | Calculados de esas fotos (`mapa_normales`) | Propios | dentro del `.glb` |
| `terrazo.png` | Copiado de la carpeta del borrador | **[COMPLETAR: confirmar si es foto propia]** | `assets/texturas/` |
| `caja.png`, `baldosa.png` | Generadas por `generar_texturas.py` | Propias | `assets/texturas/` |
| Avatares de los 3 integrantes | Escaneos de cada integrante | Consentimiento de cada uno [COMPLETAR: firma o mensaje] | fuera del repo (`avatares_PRIVADO/`) |
| Avatar de Jackeline (secretaria) | Escaneo con su autorización | Autorización [COMPLETAR: cómo se obtuvo y fecha] | fuera del repo |
| Vista aérea de Google Maps | Solo como referencia para modelar | © Google: **no se publica** ni se sube al repositorio | local (sin seguimiento) |
| Fachada (`fachada_ingreso_2024.webp`) | [COMPLETAR: origen] | [COMPLETAR] | `docs/` |

## Software

Librerías del ejecutable, herramientas de preparación (Blender, trimesh, Pillow), modelos de voz y de IA:
ver `docs/dependencias.md` (qué es, por qué se usa y licencia de cada una).

## Datos personales

- El audio del micrófono solo vive en memoria. `datos_privados/` (ignorada por git) guarda la última
  respuesta y las capturas con rostros, y el botón "Borrar datos de voz" las borra.
- Las claves solo van en `config_local.json` (ignorado). Hoy no hay ninguna: todo es local.
