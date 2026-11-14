#version 330 core
// Blinn-Phong por fragmento (por píxel), todo en coordenadas de MUNDO.
// color = ambiente + suma por luz de (difusa + especular) · atenuación · factor de foco

in vec3 vPosMundo;
in vec3 vNormalMundo;
in vec3 vColor;
out vec4 FragColor;

uniform vec3 uOjo;         // posición de la cámara en mundo
uniform vec3 uAmbiente;    // luz ambiente (color · intensidad)
uniform float uBrillo;     // exponente especular (shininess): más alto = brillo más pequeño
uniform float uEspecular;  // fuerza de la especular (k_s)

struct LuzDireccional { bool encendida; vec3 direccion; vec3 color; float intensidad; };
struct LuzPuntual     { vec3 posicion; vec3 color; float intensidad; float kc, kl, kq; };
struct LuzFocal {
    bool encendida; vec3 posicion; vec3 direccion; vec3 color; float intensidad;
    float kc, kl, kq;
    float cosInterno, cosExterno;  // cosenos de los ángulos interno y externo del cono
};

const int MAX_PUNTUALES = 8;
uniform LuzDireccional uDireccional;
uniform LuzPuntual uPuntuales[MAX_PUNTUALES];
uniform int uNumPuntuales;  // solo las encendidas (la CPU las acomoda al inicio del arreglo)
uniform LuzFocal uFocal;

// Difusa + especular de UNA luz que llega desde la dirección L (unitaria, hacia la luz).
vec3 blinnPhong(vec3 N, vec3 V, vec3 L, vec3 colorLuz)
{
    float difusa = max(dot(N, L), 0.0);           // Lambert: coseno entre normal y luz
    vec3 H = normalize(L + V);                    // half-vector: a mitad entre luz y ojo
    float especular = (difusa > 0.0) ? pow(max(dot(N, H), 0.0), uBrillo) : 0.0;
    return colorLuz * (difusa * vColor + uEspecular * especular);
}

// 1 / (kc + kl·d + kq·d²)
float atenuacion(float kc, float kl, float kq, float d)
{
    return 1.0 / (kc + kl * d + kq * d * d);
}

void main()
{
    vec3 N = normalize(vNormalMundo);
    vec3 V = normalize(uOjo - vPosMundo);  // hacia el ojo
    vec3 color = uAmbiente * vColor;       // ambiente: luz rebotada, igual en todos lados

    // Direccional (sol): sin posición ni atenuación; L es el opuesto de hacia donde viaja.
    if (uDireccional.encendida)
        color += blinnPhong(N, V, normalize(-uDireccional.direccion),
                            uDireccional.color * uDireccional.intensidad);

    // Puntuales (focos): L hacia la luz y atenuación por distancia.
    for (int i = 0; i < uNumPuntuales; i++) {
        vec3 aLuz = uPuntuales[i].posicion - vPosMundo;
        float d = length(aLuz);
        float at = atenuacion(uPuntuales[i].kc, uPuntuales[i].kl, uPuntuales[i].kq, d);
        color += at * blinnPhong(N, V, aLuz / d, uPuntuales[i].color * uPuntuales[i].intensidad);
    }

    // Focal (spot): como la puntual, pero solo dentro de un cono. Entre el ángulo interno
    // y el externo la luz baja suavemente de 1 a 0 (borde suave).
    if (uFocal.encendida) {
        vec3 aLuz = uFocal.posicion - vPosMundo;
        float d = length(aLuz);
        vec3 L = aLuz / d;
        float cosTheta = dot(-L, normalize(uFocal.direccion));  // ángulo con el eje del foco
        float foco = clamp((cosTheta - uFocal.cosExterno) / (uFocal.cosInterno - uFocal.cosExterno), 0.0, 1.0);
        float at = atenuacion(uFocal.kc, uFocal.kl, uFocal.kq, d);
        color += foco * at * blinnPhong(N, V, L, uFocal.color * uFocal.intensidad);
    }

    FragColor = vec4(color, 1.0);  // si pasa de 1, la GPU lo recorta a 1
}
