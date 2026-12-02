# Procedencia, licencias y autorizaciones de los recursos

## Recursos 3D y texturas

| Recurso | Origen | Licencia / permiso | Dónde está |
|---|---|---|---|
| Edificio (`edificio_borrador.glb`) | Generado por nuestros scripts desde el plano de evacuación, medidas con wincha, fotos y videos propios | Propio del grupo | `assets/edificio/` |
| Plano de evacuación del 3er piso | UNT, Dirección de Calidad Universitaria, SE-FM-1.2.11-c (2018), foto propia del plano en la pared | Documento institucional, usado como referencia | `docs/plano_evacuacion_piso3_2018.jpg` |
| Texturas de materiales, puertas, chapas y carteles | Fotos propias tomadas en la Escuela (`texturas_de_fotos.py`) | Propias; las placas con nombres de personas se generan sin nombres reales | `assets/texturas/fotos/` |
| Mapas de normales | Calculados de esas fotos (`mapa_normales`) | Propios | dentro del `.glb` |
| `terrazo.png` | Copiado de la carpeta del modelo borrador (17/11/2026); su origen no quedó registrado | Origen no registrado: se usa solo como textura base del piso y puede reemplazarse por una foto propia | `assets/texturas/` |
| `caja.png`, `baldosa.png` | Generadas por `generar_texturas.py` | Propias | `assets/texturas/` |
| Avatares de los 3 integrantes | Escaneos de cada integrante | Consentimiento de cada integrante: cada uno se escaneó para el proyecto (KIRI Engine, 27 y 28/11/2026); las mallas y texturas no se publican | fuera del repo (`avatares_PRIVADO/`) |
| Avatar de Jackeline (secretaria) | Escaneo con su autorización | Autorización verbal de ella, confirmada por Javier Tejada al usar el escaneo (escaneo del 19/11/2026); la malla no se publica | fuera del repo |
| Vista aérea de Google Maps | Solo como referencia para modelar | © Google: **no se publica** ni se sube al repositorio | local (sin seguimiento) |
| Fachada (`fachada_ingreso_2024.webp`) | Imagen de internet de 2024 (fuente no registrada) | Se usa como referencia del ingreso y, recortada, como textura del letrero de la Escuela (`texturas_de_fotos.py`). Al no tener licencia registrada, puede reemplazarse por una foto propia del letrero | `docs/` |

## Software

Librerías del ejecutable, herramientas de preparación (Blender, trimesh, Pillow), modelos de voz y de IA:
ver `docs/dependencias.md` (qué es, por qué se usa y licencia de cada una).

## Datos personales

- El audio del micrófono solo vive en memoria. `datos_privados/` (ignorada por git) guarda la última
  respuesta y las capturas con rostros, y el botón "Borrar datos de voz" las borra.
- Las claves solo van en `config_local.json` (ignorado). Hoy no hay ninguna: todo es local.
