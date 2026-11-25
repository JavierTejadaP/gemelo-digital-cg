#version 410 core

in vec3 vColor;     // color de la cara
out vec4 FragColor; // color final del píxel (RGBA)

uniform float uAlfa;  // opacidad: 1 = opaco; < 1 para superficies de depuración semitransparentes

void main()
{
    FragColor = vec4(vColor, uAlfa);
}
