#version 330 core

// Atributos que llegan del VBO (ver glVertexAttribPointer en main.cpp)
layout(location = 0) in vec3 aPos;    // posición; aquí ya está en NDC (-1..1)
layout(location = 1) in vec3 aColor;  // color del vértice

out vec3 vColor;  // se interpola entre los 3 vértices y llega al fragment shader

void main()
{
    // Todavía no hay matrices M, V, P: la posición se usa tal cual.
    // w = 1, así que p_ndc = p_clip / w_clip = p_clip.
    gl_Position = vec4(aPos, 1.0);
    vColor = aColor;
}
