#version 330 core

layout(location = 0) in vec3 aPos;     // posición LOCAL
layout(location = 1) in vec3 aColor;   // color del material (difuso)
layout(location = 2) in vec3 aNormal;  // normal LOCAL (unitaria, hacia afuera)

uniform mat4 uM;  // local -> mundo
uniform mat4 uV;  // mundo -> vista
uniform mat4 uP;  // vista -> recorte
uniform mat3 uN;  // matriz normal = (M^-1)^T, calculada en la CPU: normal local -> mundo

out vec3 vPosMundo;     // para calcular L, V y la distancia a cada luz
out vec3 vNormalMundo;
out vec3 vColor;

void main()
{
    vec4 p_mundo = uM * vec4(aPos, 1.0);
    vPosMundo = p_mundo.xyz;
    vNormalMundo = uN * aNormal;  // se normaliza en el fragment (la interpolación la acorta)
    vColor = aColor;
    gl_Position = uP * uV * p_mundo;
}
