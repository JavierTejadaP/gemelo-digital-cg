#version 330 core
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

const int MAX_HUESOS = 22;
uniform mat4 uHuesos[MAX_HUESOS];       // P_j = M_pose_j · B_j^-1 (modelo en reposo -> modelo en pose)

uniform mat4 uM;  // local -> mundo
uniform mat4 uV;  // mundo -> vista
uniform mat4 uP;  // vista -> recorte
uniform mat3 uN;  // matriz normal de M

out vec3 vPosMundo;
out vec3 vNormalMundo;
out vec2 vUV;

void main()
{
    mat4 piel = aPesos.x * uHuesos[aHuesos.x] + aPesos.y * uHuesos[aHuesos.y] +
                aPesos.z * uHuesos[aHuesos.z] + aPesos.w * uHuesos[aHuesos.w];
    vec4 p_local = piel * vec4(aPos, 1.0);           // vértice deformado, aún en LOCAL del modelo
    vec3 n_local = mat3(piel) * aNormal;              // los huesos solo rotan: sirve para la normal

    vec4 p_mundo = uM * p_local;
    vPosMundo = p_mundo.xyz;
    vNormalMundo = uN * n_local;
    vUV = aUV;
    gl_Position = uP * uV * p_mundo;
}
