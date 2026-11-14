#version 330 core

layout(location = 0) in vec3 aPos;     // posición LOCAL
layout(location = 2) in vec3 aNormal;  // normal LOCAL (unitaria, hacia afuera)
// (location 1 = color de vértice: no se usa aquí; el color lo da el material Ka, Kd, Ks)

uniform mat4 uM;  // local -> mundo
uniform mat4 uV;  // mundo -> vista
uniform mat4 uP;  // vista -> recorte
uniform mat3 uN;  // matriz normal = (M^-1)^T, calculada en la CPU: normal local -> mundo

out vec3 vPosMundo;     // para calcular L, V y la distancia a cada luz
out vec3 vNormalMundo;

void main()
{
    vec4 p_mundo = uM * vec4(aPos, 1.0);
    vPosMundo = p_mundo.xyz;
    vNormalMundo = uN * aNormal;  // se normaliza en el fragment (la interpolación la acorta)
    gl_Position = uP * uV * p_mundo;
}
