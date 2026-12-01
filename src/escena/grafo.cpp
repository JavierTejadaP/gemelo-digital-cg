#include "grafo.h"

#include <cmath>
#include <iostream>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <glm/gtc/matrix_transform.hpp>

#include "render/textura.h"

// Assimp guarda las matrices por FILAS (m.a4 = traslación en x); glm por COLUMNAS (M[col][fila]).
static glm::mat4 aGlm(const aiMatrix4x4& m)
{
    glm::mat4 r;
    for (int fila = 0; fila < 4; fila++)
        for (int col = 0; col < 4; col++)
            r[col][fila] = m[fila][col];
    return r;
}

// Material glTF (PBR: color base + rugosidad) -> modelo del curso (Ka, Kd, Ks, brillo).
//   Kd = Ka = color base;   Ks = 0.5 · (1 − rugosidad);   brillo = 2 + 126 · (1 − rugosidad)
// (lisa = brillo chico e intenso; rugosa = casi sin brillo). alfa = componente A del color base.
static Material convertirMaterial(const aiMaterial* m, std::string& nombre)
{
    aiColor4D base(0.8f, 0.8f, 0.8f, 1.0f);
    if (m->Get(AI_MATKEY_BASE_COLOR, base) != AI_SUCCESS)
        m->Get(AI_MATKEY_COLOR_DIFFUSE, base);
    float rugosidad = 0.8f;
    m->Get(AI_MATKEY_ROUGHNESS_FACTOR, rugosidad);
    aiString n;
    if (m->Get(AI_MATKEY_NAME, n) == AI_SUCCESS) nombre = n.C_Str();

    glm::vec3 color(base.r, base.g, base.b);
    Material r = materialDeColor(color, 0.5f * (1.0f - rugosidad), 2.0f + 126.0f * (1.0f - rugosidad));
    r.alfa = base.a;
    return r;
}

// aiMesh (indexada) -> Malla con triángulos sueltos y normal de cara por producto cruz.
static Malla convertirMalla(const aiMesh* am, const aiScene* s)
{
    Malla m;
    m.nombre = am->mName.C_Str();
    m.material = convertirMaterial(s->mMaterials[am->mMaterialIndex], m.nombreMaterial);
    m.transparente = m.material.alfa < 0.999f;

    std::vector<float> datos;
    for (unsigned f = 0; f < am->mNumFaces; f++) {
        const aiFace& cara = am->mFaces[f];
        if (cara.mNumIndices != 3) continue;  // aiProcess_Triangulate deja solo triángulos
        glm::vec3 v[3];
        for (int k = 0; k < 3; k++) {
            const aiVector3D& p = am->mVertices[cara.mIndices[k]];
            v[k] = glm::vec3(p.x, p.y, p.z);
        }
        glm::vec3 n = glm::cross(v[1] - v[0], v[2] - v[0]);
        if (glm::length(n) < 1e-12f) continue;  // triángulo degenerado (área 0)
        n = glm::normalize(n);
        // (u, v) de los 3 vértices (del archivo si la malla los trae; si no, 0).
        glm::vec2 uv[3] = { glm::vec2(0.0f), glm::vec2(0.0f), glm::vec2(0.0f) };
        if (am->HasTextureCoords(0))
            for (int k = 0; k < 3; k++) {
                const aiVector3D& t = am->mTextureCoords[0][cara.mIndices[k]];
                uv[k] = glm::vec2(t.x, t.y);
            }
        // Tangente T y bitangente B del triángulo: las direcciones en las que crecen u y v.
        //   e1 = Δu1·T + Δv1·B,  e2 = Δu2·T + Δv2·B   (aristas escritas en la base T, B)
        // Se resuelve el sistema 2x2 (regla de Cramer):
        //   T = (Δv2·e1 − Δv1·e2) / det,  B = (Δu1·e2 − Δu2·e1) / det,  det = Δu1·Δv2 − Δu2·Δv1.
        // w = +1 si (N, T, B) es de mano derecha y −1 si la textura está espejada (B = w·(N × T)).
        glm::vec3 e1 = v[1] - v[0], e2 = v[2] - v[0];
        glm::vec2 d1 = uv[1] - uv[0], d2 = uv[2] - uv[0];
        float det = d1.x * d2.y - d2.x * d1.y;
        glm::vec4 tan(1.0f, 0.0f, 0.0f, 1.0f);   // sin (u, v) útiles: cualquiera (no se usa)
        if (std::abs(det) > 1e-12f) {
            glm::vec3 T = (d2.y * e1 - d1.y * e2) / det;
            glm::vec3 B = (d1.x * e2 - d2.x * e1) / det;
            T = T - glm::dot(T, n) * n;          // Gram-Schmidt: T queda perpendicular a N
            if (glm::length(T) > 1e-12f)
                tan = glm::vec4(glm::normalize(T), glm::dot(glm::cross(n, T), B) < 0.0f ? -1.0f : 1.0f);
        }
        m.tangentes.push_back(tan);
        for (int k = 0; k < 3; k++) {
            m.posiciones.push_back(v[k]);
            m.cajaLocal.agregar(v[k]);
            const glm::vec3& c = m.material.Kd;
            datos.insert(datos.end(), { v[k].x, v[k].y, v[k].z, c.r, c.g, c.b, n.x, n.y, n.z, uv[k].x, uv[k].y,
                                        tan.x, tan.y, tan.z, tan.w });
        }
    }
    m.nVertices = (int)m.posiciones.size();

    // Los 11 floats de los cubos (mismo shader) + la tangente (4 floats) en la location 6.
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, datos.size() * sizeof(float), datos.data(), GL_STATIC_DRAW);
    const GLsizei paso = 15 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, paso, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, paso, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, paso, (void*)(9 * sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, paso, (void*)(11 * sizeof(float)));
    glEnableVertexAttribArray(6);
    glBindVertexArray(0);
    return m;
}

// Copia el árbol de Assimp a nuestro arreglo de nodos (recursivo). Devuelve el índice del nodo.
static int copiarNodo(const aiNode* an, int padre, GrafoEscena& g)
{
    int id = (int)g.nodos.size();
    g.nodos.push_back(Nodo());
    g.nodos[id].nombre = an->mName.C_Str();
    g.nodos[id].padre = padre;
    g.nodos[id].Marchivo = aGlm(an->mTransformation);
    for (unsigned i = 0; i < an->mNumMeshes; i++) g.nodos[id].mallas.push_back((int)an->mMeshes[i]);
    for (unsigned i = 0; i < an->mNumChildren; i++) {
        int hijo = copiarNodo(an->mChildren[i], id, g);
        g.nodos[id].hijos.push_back(hijo);  // (no se guarda referencia: push_back puede mover el vector)
    }
    return id;
}

// Caja de toda la geometría del subárbol, en el sistema del nodo (para el pivote).
static AABB cajaSubarbol(const GrafoEscena& g, int id)
{
    AABB c;
    for (int m : g.nodos[id].mallas) c.agregar(g.mallas[m].cajaLocal);
    for (int h : g.nodos[id].hijos) c.agregar(cajaSubarbol(g, h).transformada(g.nodos[h].Marchivo));
    return c;
}

bool cargarModelo(const std::string& ruta, GrafoEscena& g)
{
    Assimp::Importer importador;
    const aiScene* s = importador.ReadFile(ruta, aiProcess_Triangulate);
    if (!s || !s->mRootNode || (s->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        std::cerr << "Assimp no pudo leer " << ruta << ": " << importador.GetErrorString() << "\n";
        return false;
    }
    // Texturas: la del color base de cada material, embebida en el .glb ("*0", "*1", ...).
    // Se sube UNA vez por material aunque muchas mallas la usen.
    for (unsigned i = 0; i < s->mNumMaterials; i++) {
        GLuint id = 0;
        aiString tex;
        if (s->mMaterials[i]->GetTexture(aiTextureType_BASE_COLOR, 0, &tex) == AI_SUCCESS ||
            s->mMaterials[i]->GetTexture(aiTextureType_DIFFUSE, 0, &tex) == AI_SUCCESS) {
            const aiTexture* emb = s->GetEmbeddedTexture(tex.C_Str());
            if (emb && emb->mHeight == 0)  // comprimida (PNG/JPG): mWidth = cantidad de bytes
                id = cargarTexturaMemoria((const unsigned char*)emb->pcData, (int)emb->mWidth, ruta);
        }
        g.texturas.push_back(id);
        // Mapa de normales (glTF normalTexture; Assimp lo llama NORMALS). Sin sRGB ni nada: son vectores.
        GLuint idN = 0;
        if (s->mMaterials[i]->GetTexture(aiTextureType_NORMALS, 0, &tex) == AI_SUCCESS) {
            const aiTexture* emb = s->GetEmbeddedTexture(tex.C_Str());
            if (emb && emb->mHeight == 0)
                idN = cargarTexturaMemoria((const unsigned char*)emb->pcData, (int)emb->mWidth, ruta);
        }
        g.mapasNormales.push_back(idN);
    }
    for (unsigned i = 0; i < s->mNumMeshes; i++) {
        g.mallas.push_back(convertirMalla(s->mMeshes[i], s));
        g.mallas.back().textura = g.texturas[s->mMeshes[i]->mMaterialIndex];
        g.mallas.back().mapaNormales = g.mapasNormales[s->mMeshes[i]->mMaterialIndex];
        g.totalTriangulos += g.mallas.back().nVertices / 3;
    }
    copiarNodo(s->mRootNode, -1, g);
    for (int i = 0; i < (int)g.nodos.size(); i++) {
        AABB c = cajaSubarbol(g, i);
        if (c.valida()) g.nodos[i].pivote = c.centro();
    }
    actualizarTransformaciones(g, 0, glm::mat4(1.0f));
    actualizarInstancias(g);
    std::cout << "Modelo " << ruta << ": " << g.nodos.size() << " nodos, " << g.mallas.size()
              << " mallas, " << g.totalTriangulos << " triangulos\n";
    return true;
}

glm::mat4 matrizEdicion(const Nodo& n)
{
    const Transformacion& e = n.edicion;
    return glm::translate(glm::mat4(1.0f), e.posicion + n.pivote) * matrizRotacion(e.angulos) *
           glm::scale(glm::mat4(1.0f), e.escala) * glm::translate(glm::mat4(1.0f), -n.pivote);
}

void actualizarTransformaciones(GrafoEscena& g, int id, const glm::mat4& Mpadre)
{
    Nodo& n = g.nodos[id];
    glm::mat4 Mhoja = glm::rotate(n.Marchivo, n.giroBisagra, {0.0f, 1.0f, 0.0f});
    n.Mlocal = Mhoja * matrizEdicion(n);      // sistema del padre <- sistema del nodo
    n.Mmundo = Mpadre * n.Mlocal;              // mundo <- sistema del nodo
    for (int h : n.hijos) actualizarTransformaciones(g, h, n.Mmundo);
}

void actualizarInstancia(const GrafoEscena& g, Instancia& ins)
{
    ins.cajaMundo = AABB();
    const auto& posiciones = g.mallas[ins.malla].posiciones;
    ins.triMundo.resize(posiciones.size());
    const glm::mat4& M = g.nodos[ins.nodo].Mmundo;
    for (size_t i = 0; i < posiciones.size(); i++) {
        glm::vec3 w = glm::vec3(M * glm::vec4(posiciones[i], 1.0f));  // local -> mundo
        ins.triMundo[i] = w;
        ins.cajaMundo.agregar(w);
    }
}

void actualizarInstancias(GrafoEscena& g)
{
    g.instancias.clear();
    for (int id = 0; id < (int)g.nodos.size(); id++) {
        for (int m : g.nodos[id].mallas) {
            Instancia ins;
            ins.nodo = id;
            ins.malla = m;
            actualizarInstancia(g, ins);
            g.instancias.push_back(std::move(ins));
        }
    }
}

std::string rutaNodo(const GrafoEscena& g, int id)
{
    std::string r;
    for (int n = id; n >= 0; n = g.nodos[n].padre)
        r = g.nodos[n].nombre + (r.empty() ? "" : " > " + r);
    return r;
}

void liberarModelo(GrafoEscena& g)
{
    for (Malla& m : g.mallas) {
        glDeleteVertexArrays(1, &m.vao);
        glDeleteBuffers(1, &m.vbo);
    }
    for (GLuint t : g.texturas)
        if (t) glDeleteTextures(1, &t);
    g = GrafoEscena();
}
