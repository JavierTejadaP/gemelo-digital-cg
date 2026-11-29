#version 410 core
// Skinning (piel): cada vértice se mueve con hasta 4 huesos según sus pesos.
//
//   p' = Σ_i w_i · uHuesos[h_i] · p        con  uHuesos[j] = M_pose_j · B_j^-1
//
// B_j^-1 lleva el vértice del modelo EN REPOSO al sistema del hueso j en reposo; M_pose_j lo
// devuelve al sistema del modelo con el hueso en su pose actual. Si el hueso no se movió,
// M_pose_j = B_j y uHuesos[j] = identidad. Como los pesos suman 1, con todo en reposo p' = p.
// Por linealidad, Σ w_i (P_i p) = (Σ w_i P_i) p: se suman primero las 4 matrices y se aplica una vez.
// Sigue igual que iluminacion.vert: p_mundo = M · p' (M = local -> mundo del agente).

layout(location = 0) in vec3 aPos;      // posición LOCAL del modelo en reposo
layout(location = 2) in vec3 aNormal;   // normal LOCAL en reposo
layout(location = 3) in vec2 aUV;
layout(location = 4) in ivec4 aHuesos;  // índices de hasta 4 huesos (enteros)
layout(location = 5) in vec4 aPesos;    // sus pesos (suman 1)

const int MAX_HUESOS = 32;
uniform mat4 uHuesos[MAX_HUESOS];       // P_j = M_pose_j · B_j^-1 (modelo en reposo -> modelo en pose)

uniform mat4 uM;  // local -> mundo
uniform mat4 uV;  // mundo -> vista
uniform mat4 uP;  // vista -> recorte
uniform mat3 uN;  // matriz normal de M

// Labios (visemas): se deforma la malla EN REPOSO alrededor de la boca, antes del skinning, así la
// deformación viaja con la cabeza. Con uLabios = (1, 0) no se mueve nada (los demás avatares).
uniform vec3 uBocaCentro;   // centro de los labios (sistema de la malla en reposo)
uniform vec2 uBocaRadio;    // semiejes de la zona (x, y)
uniform float uBocaZCara;   // solo vértices de la cara (z mayor que esto: el avatar mira a +Z)
uniform vec2 uLabios;       // (ancho, adelanto en metros): ancho < 1 redondea, > 1 estira
uniform float uBocaApertura; // 0..1 (la misma que abre la mandíbula)

out vec3 vPosMundo;
out vec3 vNormalMundo;
out vec2 vUV;
out vec4 vTangenteMundo;  // los avatares no usan mapa de normales: 0
out float vBocaOscura;  // 0..1: franja entre los labios cuando la boca se abre

void main()
{
    mat4 piel = aPesos.x * uHuesos[aHuesos.x] + aPesos.y * uHuesos[aHuesos.y] +
                aPesos.z * uHuesos[aHuesos.z] + aPesos.w * uHuesos[aHuesos.w];
    // Peso de la boca: 1 en el centro, baja suave a 0 en el borde de la elipse; 0 fuera de la cara.
    vec3 p0 = aPos;
    float d = length((p0.xy - uBocaCentro.xy) / uBocaRadio);
    float w = (1.0 - smoothstep(0.5, 1.0, d)) * step(uBocaZCara, p0.z);
    p0.x = uBocaCentro.x + (p0.x - uBocaCentro.x) * mix(1.0, uLabios.x, w);   // ancho (escala en x)
    p0.z += uLabios.y * w;                                                      // adelantar los labios
    vec4 p_local = piel * vec4(p0, 1.0);             // vértice deformado, aún en LOCAL del modelo
    vec3 n_local = mat3(piel) * aNormal;              // los huesos solo rotan: sirve para la normal

    vec4 p_mundo = uM * p_local;
    vPosMundo = p_mundo.xyz;
    vNormalMundo = uN * n_local;
    vUV = aUV;
    vTangenteMundo = vec4(0.0);
    // Franja de la línea de los labios (±18 % del semieje vertical), más angosta que la boca: al
    // abrir, sus triángulos se estiran hacia abajo y se ven oscuros, como el interior.
    float banda = 1.0 - smoothstep(0.0, 0.18 * uBocaRadio.y, abs(aPos.y - uBocaCentro.y));
    float lados = 1.0 - smoothstep(0.35, 0.7, abs(aPos.x - uBocaCentro.x) / uBocaRadio.x);
    vBocaOscura = uBocaApertura * banda * lados * step(uBocaZCara, aPos.z);
    gl_Position = uP * uV * p_mundo;
}
