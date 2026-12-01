#include "avatar.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <map>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include "render/textura.h"

// ---------------------------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------------------------
glm::mat4 TRS::matriz() const
{
    return glm::translate(glm::mat4(1.0f), t) * glm::mat4_cast(r) * glm::scale(glm::mat4(1.0f), s);
}

// Assimp guarda las matrices por FILAS; glm por COLUMNAS.
static glm::mat4 aGlm(const aiMatrix4x4& m)
{
    glm::mat4 r;
    for (int fila = 0; fila < 4; fila++)
        for (int col = 0; col < 4; col++)
            r[col][fila] = m[fila][col];
    return r;
}

static glm::quat aGlm(const aiQuaternion& q) { return glm::quat(q.w, q.x, q.y, q.z); }
static glm::vec3 aGlm(const aiVector3D& v) { return glm::vec3(v.x, v.y, v.z); }

std::vector<std::string> rutasRigDesdeConfig(const std::string& rutaConfig, std::string& mensaje)
{
    std::vector<std::string> rutas;
    std::ifstream f(rutaConfig);
    if (!f) {
        mensaje = "No hay config_local.json: la app sigue sin avatar.";
        return rutas;
    }
    nlohmann::json d = nlohmann::json::parse(f, nullptr, false);
    if (d.is_discarded() || !d.contains("avatar_motor")) {
        mensaje = "config_local.json sin \"avatar_motor\": la app sigue sin avatar.";
        return rutas;
    }
    // "avatar_motor": un nombre, o una lista de nombres (el primero es el avatar principal).
    std::vector<std::string> nombres;
    if (d["avatar_motor"].is_array()) for (const auto& n : d["avatar_motor"]) nombres.push_back(n.get<std::string>());
    else nombres.push_back(d["avatar_motor"].get<std::string>());
    for (const std::string& nombre : nombres) {
        if (!d["avatares"].contains(nombre) || !d["avatares"][nombre].contains("rig")) {
            mensaje = "config_local.json sin avatares." + nombre + ".rig: se omite ese avatar.";
            continue;
        }
        rutas.push_back(d["avatares"][nombre]["rig"].get<std::string>());
    }
    return rutas;
}

std::string rutaRigDe(const std::string& rutaConfig, const std::string& nombre)
{
    std::ifstream f(rutaConfig);
    if (!f) return "";
    nlohmann::json d = nlohmann::json::parse(f, nullptr, false);
    if (d.is_discarded() || !d.contains("avatares") || !d["avatares"].contains(nombre)) return "";
    return d["avatares"][nombre].value("rig", "");
}

std::vector<PersonaFija> leerPersonas(const std::string& rutaJsonEdificio)
{
    std::vector<PersonaFija> v;
    std::ifstream f(rutaJsonEdificio);
    if (!f) return v;
    nlohmann::json d = nlohmann::json::parse(f, nullptr, false);
    if (d.is_discarded()) return v;
    auto agregarPersonas = [&](const nlohmann::json& piso, float elevacion) {
        if (!piso.contains("personas")) return;
        for (const auto& p : piso["personas"]) {
            PersonaFija q;
            q.avatar = p["avatar"].get<std::string>();
            q.animacion = p.value("animacion", "Idle");
            q.pos = { p["pos"][0].get<float>(), p["pos"][1].get<float>() };
            q.elevacion = elevacion;
            q.rumbo = p.value("rumbo", 0.0f);
            v.push_back(q);
        }
    };
    agregarPersonas(d, d.value("piso", nlohmann::json::object()).value("elevacion", 0.0f));
    for (const auto& piso : d.value("pisos_inferiores", nlohmann::json::array()))
        agregarPersonas(piso, piso.value("elevacion", 0.0f));
    return v;
}

// ---------------------------------------------------------------------------------------------
// Carga
// ---------------------------------------------------------------------------------------------
static int agregarNodos(ModeloAvatar& m, const aiNode* n, int padre, std::map<std::string, int>& porNombre)
{
    int id = (int)m.nodos.size();
    NodoAvatar nodo;
    nodo.nombre = n->mName.C_Str();
    nodo.padre = padre;
    // Descomponer la matriz local del archivo en T, R, S (las animaciones reemplazan cada parte).
    aiVector3D esc, pos;
    aiQuaternion rot;
    n->mTransformation.Decompose(esc, rot, pos);
    nodo.reposo.t = aGlm(pos);
    nodo.reposo.r = aGlm(rot);
    nodo.reposo.s = aGlm(esc);
    m.nodos.push_back(nodo);
    porNombre[nodo.nombre] = id;
    for (unsigned i = 0; i < n->mNumChildren; i++) {
        int hijo = agregarNodos(m, n->mChildren[i], id, porNombre);
        m.nodos[id].hijos.push_back(hijo);
    }
    return id;
}

// Vértice de la piel: posición, normal, uv, 4 huesos y 4 pesos.
struct VerticePiel {
    float p[3], n[3], uv[2];
    int huesos[4];
    float pesos[4];
};

bool cargarAvatar(const std::string& ruta, ModeloAvatar& m)
{
    m = ModeloAvatar();
    m.ruta = ruta;
    std::ifstream existe(ruta);
    if (!existe) {
        m.mensaje = "No existe " + ruta + ": la app sigue sin avatar.";
        return false;
    }
    Assimp::Importer imp;
    // LimitBoneWeights: como máximo 4 huesos por vértice (ya viene así del .glb; es una garantía).
    const aiScene* s = imp.ReadFile(ruta, aiProcess_Triangulate | aiProcess_LimitBoneWeights);
    if (!s || !s->mRootNode || s->mNumMeshes == 0) {
        m.mensaje = std::string("Assimp no pudo leer el avatar: ") + imp.GetErrorString();
        return false;
    }

    // 1) Nodos (esqueleto incluido) en el orden padre -> hijos.
    std::map<std::string, int> porNombre;
    m.raiz = agregarNodos(m, s->mRootNode, -1, porNombre);

    // 2) Mallas: vértices + huesos. La tabla de huesos es global (por nombre).
    std::vector<VerticePiel> vertices;
    std::vector<unsigned> indices;
    for (unsigned k = 0; k < s->mNumMeshes; k++) {
        const aiMesh* me = s->mMeshes[k];
        unsigned base = (unsigned)vertices.size();
        for (unsigned i = 0; i < me->mNumVertices; i++) {
            VerticePiel v{};
            v.p[0] = me->mVertices[i].x; v.p[1] = me->mVertices[i].y; v.p[2] = me->mVertices[i].z;
            if (me->HasNormals()) { v.n[0] = me->mNormals[i].x; v.n[1] = me->mNormals[i].y; v.n[2] = me->mNormals[i].z; }
            if (me->HasTextureCoords(0)) { v.uv[0] = me->mTextureCoords[0][i].x; v.uv[1] = me->mTextureCoords[0][i].y; }
            vertices.push_back(v);
        }
        for (unsigned f = 0; f < me->mNumFaces; f++)
            for (unsigned j = 0; j < me->mFaces[f].mNumIndices; j++) indices.push_back(base + me->mFaces[f].mIndices[j]);
        std::vector<int> ocupados(me->mNumVertices, 0);  // cuántos de los 4 lugares usa cada vértice
        for (unsigned b = 0; b < me->mNumBones; b++) {
            const aiBone* bo = me->mBones[b];
            std::string nombre = bo->mName.C_Str();
            int nodo = porNombre.count(nombre) ? porNombre[nombre] : -1;
            if (nodo < 0) continue;
            if (m.nodos[nodo].hueso < 0) {
                m.nodos[nodo].hueso = (int)m.huesoNodo.size();
                m.huesoNodo.push_back(nodo);
                m.invBind.push_back(aGlm(bo->mOffsetMatrix));  // B^-1: malla en reposo -> hueso en reposo
            }
            int h = m.nodos[nodo].hueso;
            for (unsigned w = 0; w < bo->mNumWeights; w++) {
                unsigned vi = bo->mWeights[w].mVertexId;
                if (ocupados[vi] >= 4) continue;
                VerticePiel& v = vertices[base + vi];
                v.huesos[ocupados[vi]] = h;
                v.pesos[ocupados[vi]] = bo->mWeights[w].mWeight;
                ocupados[vi]++;
            }
        }
        // Material: textura del color base embebida en el .glb ("*0", "*1", ...).
        if (m.textura == 0 && me->mMaterialIndex < s->mNumMaterials) {
            aiString tex;
            const aiMaterial* mat = s->mMaterials[me->mMaterialIndex];
            if (mat->GetTexture(aiTextureType_BASE_COLOR, 0, &tex) == AI_SUCCESS ||
                mat->GetTexture(aiTextureType_DIFFUSE, 0, &tex) == AI_SUCCESS) {
                const aiTexture* emb = s->GetEmbeddedTexture(tex.C_Str());
                if (emb && emb->mHeight == 0)  // comprimida (PNG/JPG): mWidth = cantidad de bytes
                    m.textura = cargarTexturaMemoria((const unsigned char*)emb->pcData, (int)emb->mWidth, ruta);
            }
        }
    }
    if ((int)m.huesoNodo.size() > MAX_HUESOS_PIEL) {
        m.mensaje = "El avatar tiene " + std::to_string(m.huesoNodo.size()) + " huesos; el shader admite " +
                    std::to_string(MAX_HUESOS_PIEL) + ".";
        return false;
    }
    // Pesos normalizados (suman 1) por si el archivo trae redondeos.
    for (VerticePiel& v : vertices) {
        float suma = v.pesos[0] + v.pesos[1] + v.pesos[2] + v.pesos[3];
        if (suma <= 0.0f) { v.pesos[0] = 1.0f; suma = 1.0f; }
        for (float& w : v.pesos) w /= suma;
    }
    m.vertices = (int)vertices.size();
    m.triangulos = (int)indices.size() / 3;

    // 3) Animaciones: tiempos de ticks a segundos.
    for (unsigned a = 0; a < s->mNumAnimations; a++) {
        const aiAnimation* an = s->mAnimations[a];
        double tps = an->mTicksPerSecond > 0.0 ? an->mTicksPerSecond : 25.0;
        Clip c;
        c.nombre = an->mName.C_Str();
        c.duracion = (float)(an->mDuration / tps);
        for (unsigned k = 0; k < an->mNumChannels; k++) {
            const aiNodeAnim* ch = an->mChannels[k];
            auto it = porNombre.find(ch->mNodeName.C_Str());
            if (it == porNombre.end()) continue;
            Canal ca;
            ca.nodo = it->second;
            for (unsigned i = 0; i < ch->mNumPositionKeys; i++) {
                ca.tPos.push_back((float)(ch->mPositionKeys[i].mTime / tps));
                ca.pos.push_back(aGlm(ch->mPositionKeys[i].mValue));
            }
            for (unsigned i = 0; i < ch->mNumRotationKeys; i++) {
                ca.tRot.push_back((float)(ch->mRotationKeys[i].mTime / tps));
                ca.rot.push_back(aGlm(ch->mRotationKeys[i].mValue));
            }
            for (unsigned i = 0; i < ch->mNumScalingKeys; i++) {
                ca.tEsc.push_back((float)(ch->mScalingKeys[i].mTime / tps));
                ca.esc.push_back(aGlm(ch->mScalingKeys[i].mValue));
            }
            c.canales.push_back(ca);
        }
        m.clips.push_back(c);
    }

    // 4) GPU: VAO con posición (0), normal (2), uv (3), índices de hueso (4, enteros) y pesos (5).
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glGenBuffers(1, &m.ebo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(VerticePiel), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned), indices.data(), GL_STATIC_DRAW);
    const GLsizei paso = sizeof(VerticePiel);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso, (void*)offsetof(VerticePiel, p));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, paso, (void*)offsetof(VerticePiel, n));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, paso, (void*)offsetof(VerticePiel, uv));
    glEnableVertexAttribArray(3);
    // Los índices de hueso son ENTEROS (ivec4 en el shader): glVertexAttribIPointer, sin convertir a float.
    glVertexAttribIPointer(4, 4, GL_INT, paso, (void*)offsetof(VerticePiel, huesos));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, paso, (void*)offsetof(VerticePiel, pesos));
    glEnableVertexAttribArray(5);
    glBindVertexArray(0);
    m.nIndices = (GLsizei)indices.size();

    m.cargado = true;
    m.mensaje = "Avatar: " + std::to_string(m.huesoNodo.size()) + " huesos, " + std::to_string(m.triangulos) +
                " triangulos, " + std::to_string(m.clips.size()) + " animaciones";
    return true;
}

void liberarAvatar(ModeloAvatar& m)
{
    if (m.vao) glDeleteVertexArrays(1, &m.vao);
    if (m.vbo) glDeleteBuffers(1, &m.vbo);
    if (m.ebo) glDeleteBuffers(1, &m.ebo);
    if (m.textura) glDeleteTextures(1, &m.textura);
    m = ModeloAvatar();
}

int buscarClip(const ModeloAvatar& m, const std::string& nombre)
{
    for (int i = 0; i < (int)m.clips.size(); i++)
        if (m.clips[i].nombre == nombre || m.clips[i].nombre.find(nombre) != std::string::npos) return i;
    return -1;
}

// ---------------------------------------------------------------------------------------------
// Interpolación
// ---------------------------------------------------------------------------------------------
glm::quat miSlerp(glm::quat a, glm::quat b, float u)
{
    float c = glm::dot(a, b);              // coseno del ángulo entre los dos cuaterniones (en 4D)
    if (c < 0.0f) { b = -b; c = -c; }      // q y -q son la misma rotación: tomar el camino corto
    if (c > 0.9995f)                       // casi iguales: lerp normalizado (evita dividir por sen ≈ 0)
        return glm::normalize(a * (1.0f - u) + b * u);
    float theta = std::acos(c);
    float s = std::sin(theta);
    return a * (std::sin((1.0f - u) * theta) / s) + b * (std::sin(u * theta) / s);
}

// Busca k con tiempos[k] <= t < tiempos[k + 1] y devuelve u = (t − t_k) / (t_{k+1} − t_k).
static int buscarKey(const std::vector<float>& tiempos, float t, float& u)
{
    if (tiempos.size() == 1 || t <= tiempos.front()) { u = 0.0f; return 0; }
    if (t >= tiempos.back()) { u = 0.0f; return (int)tiempos.size() - 1; }
    int k = (int)(std::upper_bound(tiempos.begin(), tiempos.end(), t) - tiempos.begin()) - 1;
    u = (t - tiempos[k]) / (tiempos[k + 1] - tiempos[k]);
    return k;
}

static float tiempoEnClip(const Clip& c, float t, bool bucle)
{
    if (c.duracion <= 0.0f) return 0.0f;
    return bucle ? std::fmod(t, c.duracion) : std::min(t, c.duracion);
}

std::vector<TRS> muestrearClip(const ModeloAvatar& m, int clip, float t, bool bucle)
{
    std::vector<TRS> pose(m.nodos.size());
    for (size_t i = 0; i < m.nodos.size(); i++) pose[i] = m.nodos[i].reposo;  // sin canal: reposo
    if (clip < 0 || clip >= (int)m.clips.size()) return pose;
    const Clip& c = m.clips[clip];
    t = tiempoEnClip(c, t, bucle);
    for (const Canal& ca : c.canales) {
        TRS& p = pose[ca.nodo];
        float u;
        if (!ca.pos.empty()) {
            int k = buscarKey(ca.tPos, t, u);
            p.t = (k + 1 < (int)ca.pos.size()) ? glm::mix(ca.pos[k], ca.pos[k + 1], u) : ca.pos[k];  // lerp
        }
        if (!ca.rot.empty()) {
            int k = buscarKey(ca.tRot, t, u);
            p.r = (k + 1 < (int)ca.rot.size()) ? miSlerp(ca.rot[k], ca.rot[k + 1], u) : ca.rot[k];   // slerp
        }
        if (!ca.esc.empty()) {
            int k = buscarKey(ca.tEsc, t, u);
            p.s = (k + 1 < (int)ca.esc.size()) ? glm::mix(ca.esc[k], ca.esc[k + 1], u) : ca.esc[k];  // lerp
        }
    }
    return pose;
}

InfoKeyframe infoRotacion(const ModeloAvatar& m, int clip, int nodo, float t, bool bucle)
{
    InfoKeyframe info;
    if (clip < 0 || clip >= (int)m.clips.size()) return info;
    const Clip& c = m.clips[clip];
    t = tiempoEnClip(c, t, bucle);
    for (const Canal& ca : c.canales) {
        if (ca.nodo != nodo || ca.rot.size() < 2) continue;
        info.hay = true;
        info.k = buscarKey(ca.tRot, t, info.u);
        int k1 = std::min(info.k + 1, (int)ca.rot.size() - 1);
        info.t0 = ca.tRot[info.k];
        info.t1 = ca.tRot[k1];
        info.q0 = ca.rot[info.k];
        info.q1 = ca.rot[k1];
        info.q = miSlerp(info.q0, info.q1, info.u);
    }
    return info;
}

std::vector<TRS> mezclarPoses(const std::vector<TRS>& a, const std::vector<TRS>& b, float f)
{
    std::vector<TRS> r(a.size());
    for (size_t i = 0; i < a.size(); i++) {
        r[i].t = glm::mix(a[i].t, b[i].t, f);
        r[i].r = miSlerp(a[i].r, b[i].r, f);
        r[i].s = glm::mix(a[i].s, b[i].s, f);
    }
    return r;
}

// Recorrido recursivo: el global de un nodo es el global de su padre por su local.
static void visitar(const ModeloAvatar& m, const std::vector<TRS>& local, int nodo, const glm::mat4& Mpadre,
                    std::vector<glm::mat4>& global)
{
    global[nodo] = Mpadre * local[nodo].matriz();   // M_global = M_padre · M_local
    for (int hijo : m.nodos[nodo].hijos) visitar(m, local, hijo, global[nodo], global);
}

void posesGlobales(const ModeloAvatar& m, const std::vector<TRS>& local, std::vector<glm::mat4>& global)
{
    global.assign(m.nodos.size(), glm::mat4(1.0f));
    visitar(m, local, m.raiz, glm::mat4(1.0f), global);
}

void matricesPiel(const ModeloAvatar& m, const std::vector<glm::mat4>& global, std::vector<glm::mat4>& piel)
{
    piel.assign(MAX_HUESOS_PIEL, glm::mat4(1.0f));
    for (size_t i = 0; i < m.huesoNodo.size(); i++) piel[i] = global[m.huesoNodo[i]] * m.invBind[i];  // M_pose · B^-1
}

// ---------------------------------------------------------------------------------------------
// Animador
// ---------------------------------------------------------------------------------------------
void Animador::reproducir(int nuevoClip, bool enBucle)
{
    if (nuevoClip == clip) return;
    clipPrevio = clip;      // la pose que se estaba viendo pasa a ser el "desde" de la mezcla
    tPrevio = t;
    buclePrevio = bucle;
    clip = nuevoClip;
    t = 0.0f;
    bucle = enBucle;
    tMezcla = 0.0f;
}

void Animador::avanzar(float dt)
{
    t += dt;
    tPrevio += dt;
    tMezcla += dt;
}

bool Animador::termino(const ModeloAvatar& m) const
{
    return clip >= 0 && !bucle && t >= m.clips[clip].duracion;
}

std::vector<TRS> Animador::pose(const ModeloAvatar& m) const
{
    std::vector<TRS> actual = muestrearClip(m, clip, t, bucle);
    if (tMezcla >= T_MEZCLA || clipPrevio < 0) return actual;
    // Durante los primeros 0.2 s se mezcla la pose anterior con la nueva: f va de 0 a 1.
    std::vector<TRS> previa = muestrearClip(m, clipPrevio, tPrevio, buclePrevio);
    return mezclarPoses(previa, actual, tMezcla / T_MEZCLA);
}
