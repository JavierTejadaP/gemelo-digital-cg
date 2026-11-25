#version 410 core
// Modelo de iluminación del curso (Blinn-Phong por fragmento), en coordenadas de MUNDO.
//
// Por cada luz:
//   Ka·La + [ Kd·Ld·max(N·L, 0) + Ks·Ls·max(N·H, 0)^brillo ] · atenuación · factor_foco
// Luz:      La = ambiental, Ld = difusa, Ls = especular (RGB cada una).
// Material: Ka = ambiental, Kd = difuso, Ks = especular (RGB), brillo = exponente.
// N = normal, L = hacia la luz, V = hacia el ojo, H = normalize(L + V) (half-vector).
// Con textura: Kd = Kd_material · color_textura(u, v).
//
// Phong vs Blinn-Phong (solo cambia la especular):
//   Phong:       Ks·Ls·max(R·V, 0)^brillo, con R = reflect(-L, N) = 2(N·L)N − L,
//                el rayo de luz reflejado; el brillo es máximo si el ojo está justo sobre R.
//   Blinn-Phong: Ks·Ls·max(N·H, 0)^brillo, con H a mitad entre L y V; es máximo si N = H,
//                que es la MISMA condición (ojo en la dirección reflejada) dicha de otra forma.
//   Diferencias: H es más barato (una suma y normalizar, sin reflect); y cuando el ángulo
//   entre R y V pasa de 90°, R·V se corta a 0 de golpe (borde duro), mientras N·H sigue > 0
//   y el brillo se apaga suave. El ángulo entre N y H es aprox. la mitad que entre R y V,
//   por eso con el mismo exponente Blinn da un brillo más ancho (se suele usar ~4 veces más).

in vec3 vPosMundo;
in vec3 vNormalMundo;
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uTextura;  // unidad de textura 0
uniform bool uUsarTextura;
// Mapeo PLANAR (pisos y escaleras de granito): (u, v) sale de la posición en MUNDO proyectada
// sobre el plano XZ (el del suelo): uv = p_mundo.xz / uTamBaldosa. Una baldosa = una copia de
// la imagen = uTamBaldosa metros de lado; con GL_REPEAT la imagen se repite en todo el piso.
// Así no hacen falta (u, v) en el modelo y el tamaño de la baldosa es el real en metros.
uniform bool uMapeoPlanar;
uniform float uTamBaldosa;   // metros por baldosa (provisional: 0.30 m)
vec3 Kd;                     // Kd efectivo = Kd del material · color de la textura (se calcula en main())

struct Material { vec3 Ka; vec3 Kd; vec3 Ks; float brillo; float alfa; };  // alfa = opacidad

struct LuzDireccional { bool encendida; vec3 direccion; vec3 La; vec3 Ld; vec3 Ls; };
struct LuzPuntual     { vec3 posicion; vec3 La; vec3 Ld; vec3 Ls; float kc, kl, kq; };
struct LuzFocal {
    bool encendida; vec3 posicion; vec3 direccion; vec3 La; vec3 Ld; vec3 Ls;
    float kc, kl, kq;
    float cosInterno, cosExterno;  // cosenos de los ángulos interno y externo del cono
};

const int MAX_PUNTUALES = 8;
uniform vec3 uOjo;          // posición de la cámara en mundo
uniform Material uMaterial; // material del objeto que se está dibujando
uniform vec3 uLaEscena;     // ambiental general de la escena (no pertenece a ninguna luz)
uniform LuzDireccional uDireccional;
uniform LuzPuntual uPuntuales[MAX_PUNTUALES];
uniform int uNumPuntuales;  // solo las encendidas (la CPU las acomoda al inicio del arreglo)
uniform LuzFocal uFocal;

// Aporte de UNA luz: Ka·La + [Kd·Ld·max(N·L,0) + Ks·Ls·max(N·H,0)^brillo] · factor,
// con factor = atenuación · factor_foco (1 en la direccional).
vec3 aporteLuz(vec3 N, vec3 V, vec3 L, vec3 La, vec3 Ld, vec3 Ls, float factor)
{
    vec3 ambiental = uMaterial.Ka * La;                 // luz rebotada: no depende de N ni de L
    float NL = max(dot(N, L), 0.0);                     // Lambert: coseno entre normal y luz
    vec3 difusa = Kd * Ld * NL;
    vec3 H = normalize(L + V);                          // half-vector
    float NH = (NL > 0.0) ? max(dot(N, H), 0.0) : 0.0;  // sin brillo si la luz llega por detrás
    vec3 especular = uMaterial.Ks * Ls * pow(NH, uMaterial.brillo);
    return ambiental + (difusa + especular) * factor;
}

// atenuación = 1 / (kc + kl·d + kq·d²)
float atenuacion(float kc, float kl, float kq, float d)
{
    return 1.0 / (kc + kl * d + kq * d * d);
}

void main()
{
    // Kd sale de la textura multiplicada por el material. texture() lee el texel en (u, v),
    // aplicando el wrap (u, v fuera de [0,1]) y el filtrado/mipmap elegidos en la CPU.
    vec2 uv = uMapeoPlanar ? vPosMundo.xz / uTamBaldosa : vUV;
    Kd = uMaterial.Kd * (uUsarTextura ? texture(uTextura, uv).rgb : vec3(1.0));

    vec3 N = normalize(vNormalMundo);
    // Materiales de dos caras (muros delgados, vidrio): si vemos la cara de atrás del
    // triángulo, su normal apunta lejos de nosotros; se invierte para iluminarla bien.
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uOjo - vPosMundo);
    vec3 color = uMaterial.Ka * uLaEscena;

    // Direccional (sol): sin posición ni atenuación; L es el opuesto de hacia donde viaja.
    if (uDireccional.encendida)
        color += aporteLuz(N, V, normalize(-uDireccional.direccion),
                           uDireccional.La, uDireccional.Ld, uDireccional.Ls, 1.0);

    // Puntuales: L hacia la luz y atenuación por distancia.
    for (int i = 0; i < uNumPuntuales; i++) {
        vec3 aLuz = uPuntuales[i].posicion - vPosMundo;
        float d = length(aLuz);
        float at = atenuacion(uPuntuales[i].kc, uPuntuales[i].kl, uPuntuales[i].kq, d);
        color += aporteLuz(N, V, aLuz / d, uPuntuales[i].La, uPuntuales[i].Ld, uPuntuales[i].Ls, at);
    }

    // Focal (spot): puntual limitada a un cono. Entre el ángulo interno y el externo el
    // factor_foco baja suavemente de 1 a 0 (borde suave).
    if (uFocal.encendida) {
        vec3 aLuz = uFocal.posicion - vPosMundo;
        float d = length(aLuz);
        vec3 L = aLuz / d;
        float cosTheta = dot(-L, normalize(uFocal.direccion));  // ángulo con el eje del foco
        float foco = clamp((cosTheta - uFocal.cosExterno) / (uFocal.cosInterno - uFocal.cosExterno), 0.0, 1.0);
        float at = atenuacion(uFocal.kc, uFocal.kl, uFocal.kq, d);
        color += aporteLuz(N, V, L, uFocal.La, uFocal.Ld, uFocal.Ls, at * foco);
    }

    FragColor = vec4(color, uMaterial.alfa);  // si un canal pasa de 1, la GPU lo recorta a 1
}
