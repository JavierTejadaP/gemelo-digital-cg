#version 410 core

layout(location = 0) in vec3 aPos;    // p_local: posición en coordenadas LOCALES (objeto)
layout(location = 1) in vec3 aColor;  // color de la cara

uniform mat4 uM;  // local -> mundo
uniform mat4 uV;  // mundo -> vista
uniform mat4 uP;  // vista -> recorte (clip)

out vec3 vColor;

void main()
{
    vec4 p_local = vec4(aPos, 1.0);  // w = 1: es un punto, no una dirección
    vec4 p_mundo = uM * p_local;
    vec4 p_vista = uV * p_mundo;
    vec4 p_clip  = uP * p_vista;

    // La GPU hace después: p_ndc = p_clip / w_clip, y luego el viewport.
    gl_Position = p_clip;
    vColor = aColor;
}
