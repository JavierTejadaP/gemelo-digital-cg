#version 410 core
// Pasada de SOMBRAS: se dibuja la escena desde el sol y solo se guarda la profundidad.
// p_luz_recorte = P_luz · V_luz · M · p_local   (uLuz = P_luz · V_luz, de mundo a recorte del sol)
layout(location = 0) in vec3 aPos;
uniform mat4 uM;    // local -> mundo
uniform mat4 uLuz;  // mundo -> recorte de la "cámara" del sol (ortográfica)
void main()
{
    gl_Position = uLuz * uM * vec4(aPos, 1.0);
}
