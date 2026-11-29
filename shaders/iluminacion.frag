#version 410 core
// Modelo de iluminación del curso (Blinn-Phong por fragmento), en coordenadas de MUNDO.
//
// Por cada luz:
//   Ka·La + [ Kd·Ld·max(N·L, 0) + Ks·Ls·max(N·H, 0)^brillo ] · atenuación · factor_foco
// Luz:      La = ambiental, Ld = difusa, Ls = especular (RGB cada una).
// Material: Ka = ambiental, Kd = difuso, Ks = especular (RGB), brillo = exponente.
// N = normal, L = hacia la luz, V = hacia el ojo, H = normalize(L + V) (half-vector).
// Con textura: Kd = Kd_material · color_textura(u, v) y también Ka = Ka_material · color_textura(u, v).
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
in vec4 vTangenteMundo;
in float vBocaOscura;   // 0..1: interior de la boca abierta (visemas, piel.vert)
out vec4 FragColor;

uniform sampler2D uTextura;  // unidad de textura 0
uniform bool uUsarTextura;
// Mapeo PLANAR (pisos y escaleras de granito): (u, v) sale de la posición en MUNDO proyectada
// sobre el plano XZ (el del suelo): uv = p_mundo.xz / uTamBaldosa. Una baldosa = una copia de
// la imagen = uTamBaldosa metros de lado; con GL_REPEAT la imagen se repite en todo el piso.
// Así no hacen falta (u, v) en el modelo y el tamaño de la baldosa es el real en metros.
uniform bool uMapeoPlanar;
// Normal mapping: el mapa guarda, por texel, una normal en el espacio TANGENTE (x = hacia +u,
// y = hacia +v, z = afuera de la superficie) como color rgb = n·0.5 + 0.5. Con la base TBN
// (tangente, bitangente, normal) en MUNDO se lleva a mundo: N' = T·n.x + B·n.y + N·n.z.
uniform sampler2D uMapaNormales;  // unidad de textura 2
uniform bool uUsarMapaNormales;
uniform float uTamBaldosa;   // metros por baldosa (provisional: 0.30 m)
vec3 Kd;                     // Kd efectivo = Kd del material · color de la textura (se calcula en main())
vec3 Ka;                     // Ka efectivo = Ka del material · color de la textura: la luz ambiental
                             // también toma el color de la foto (si no, suma un gris parejo y se ve pálido)

struct Material { vec3 Ka; vec3 Kd; vec3 Ks; float brillo; float alfa; };  // alfa = opacidad

struct LuzDireccional { bool encendida; vec3 direccion; vec3 La; vec3 Ld; vec3 Ls; };
struct LuzPuntual     { vec3 posicion; vec3 La; vec3 Ld; vec3 Ls; float kc, kl, kq; };
struct LuzFocal {
    bool encendida; vec3 posicion; vec3 direccion; vec3 La; vec3 Ld; vec3 Ls;
    float kc, kl, kq;
    float cosInterno, cosExterno;  // cosenos de los ángulos interno y externo del cono
};

const int MAX_PUNTUALES = 16;
uniform vec3 uOjo;          // posición de la cámara en mundo
uniform Material uMaterial; // material del objeto que se está dibujando
uniform vec3 uLaEscena;     // ambiental general de la escena (no pertenece a ninguna luz)
uniform vec3 uLaPiso;       // luz que REBOTA en el piso claro y sube: ilumina lo que mira hacia abajo
uniform LuzDireccional uDireccional;
uniform LuzPuntual uPuntuales[MAX_PUNTUALES];
uniform int uNumPuntuales;  // solo las encendidas (la CPU las acomoda al inicio del arreglo)
uniform LuzFocal uFocal;

// Sombras del sol (ver src/render/sombras.h): mapa de profundidad visto desde el sol.
uniform sampler2D uMapaSombras;  // unidad de textura 1
uniform mat4 uLuzEspacio;        // mundo -> recorte del sol (P_luz · V_luz)
uniform bool uSombras;

// 1 = le llega el sol, 0 = en sombra. Se lleva el punto al sistema del sol, de NDC [-1,1] a
// [0,1], y se compara su profundidad con la del mapa. "bias" evita que una superficie se
// sombree a sí misma por redondeo (acné de sombra). PCF: se promedian 3 x 3 vecinos del mapa
// para que el borde de la sombra no salga dentado.
float factorSombra(vec3 posMundo, vec3 N, vec3 L)
{
    if (!uSombras) return 1.0;
    vec4 p = uLuzEspacio * vec4(posMundo + N * 0.04, 1.0);   // pequeño corrimiento por la normal
    vec3 q = p.xyz / p.w * 0.5 + 0.5;                       // NDC -> [0, 1]
    if (q.z > 1.0) return 1.0;                              // más allá del mapa: sin sombra
    float bias = max(0.0015 * (1.0 - dot(N, L)), 0.0004);
    vec2 texel = 1.0 / vec2(textureSize(uMapaSombras, 0));
    float luz = 0.0;
    for (int i = -1; i <= 1; i++)
        for (int j = -1; j <= 1; j++)
            luz += (q.z - bias > texture(uMapaSombras, q.xy + vec2(i, j) * texel).r) ? 0.0 : 1.0;
    return luz / 9.0;
}

// Aporte de UNA luz: Ka·La + [Kd·Ld·max(N·L,0) + Ks·Ls·max(N·H,0)^brillo] · factor,
// con factor = atenuación · factor_foco (1 en la direccional).
vec3 aporteLuz(vec3 N, vec3 V, vec3 L, vec3 La, vec3 Ld, vec3 Ls, float factor)
{
    vec3 ambiental = Ka * La;                           // luz rebotada: no depende de N ni de L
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
    vec3 colorTextura = uUsarTextura ? texture(uTextura, uv).rgb : vec3(1.0);
    Kd = uMaterial.Kd * colorTextura;
    Ka = uMaterial.Ka * colorTextura;
    // Boca abierta: el escaneo no tiene hueco dentro de la boca; la franja entre los labios se oscurece.
    Kd *= 1.0 - 0.85 * vBocaOscura;
    Ka *= 1.0 - 0.85 * vBocaOscura;

    vec3 N = normalize(vNormalMundo);
    // Materiales de dos caras (muros delgados, vidrio): si vemos la cara de atrás del
    // triángulo, su normal apunta lejos de nosotros; se invierte para iluminarla bien.
    if (!gl_FrontFacing) N = -N;
    vec3 Ngeo = N;   // normal del triángulo (para el sesgo de la sombra)
    if (uUsarMapaNormales) {
        // T: con mapeo planar, u crece hacia +X de mundo y v hacia +Z; si no, la del vértice.
        // Gram-Schmidt: T sin su parte a lo largo de N (la interpolación la tuerce un poco).
        vec3 T = uMapeoPlanar ? vec3(1.0, 0.0, 0.0) : vTangenteMundo.xyz;
        T = normalize(T - dot(T, N) * N);
        vec3 B = uMapeoPlanar ? vec3(0.0, 0.0, 1.0) : vTangenteMundo.w * cross(N, T);
        vec3 n = texture(uMapaNormales, uv).rgb * 2.0 - 1.0;   // color -> vector (-1..1)
        N = normalize(mat3(T, B, N) * n);                     // columnas T, B, N: tangente -> mundo
    }
    vec3 V = normalize(uOjo - vPosMundo);
    // Ambiental hemisférica: la parte "de abajo" pesa según cuánto mira la superficie hacia abajo
    // (-N.y): un techo (N = -Y) la recibe entera; una pared (N.y = 0) y un piso (N.y = 1), nada.
    vec3 color = Ka * (uLaEscena + uLaPiso * max(-N.y, 0.0));

    // Direccional (sol): sin posición ni atenuación; L es el opuesto de hacia donde viaja.
    if (uDireccional.encendida) {
        vec3 Lsol = normalize(-uDireccional.direccion);
        color += aporteLuz(N, V, Lsol, uDireccional.La, uDireccional.Ld, uDireccional.Ls,
                           factorSombra(vPosMundo, Ngeo, Lsol));   // en sombra: solo la ambiental
    }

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
