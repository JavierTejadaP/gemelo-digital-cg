#version 330 core

in vec3 vColor;     // color de la cara
out vec4 FragColor; // color final del píxel (RGBA)

void main()
{
    FragColor = vec4(vColor, 1.0);
}
