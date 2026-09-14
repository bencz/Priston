// ===========================================================================
//  smtoase  -  Conversor de modelos Priston Tale (SMD + SMB) para ASCII Scene
//              Export (.ASE).
//
//  Uso:
//      smtoase <arquivo.smd> [saida.ase] [opcoes]
//
//  Opcoes:
//      --smb <arquivo.smb>   Esqueleto/ossos para meshes com skinning (physique).
//                            Se omitido, tenta <arquivo>.smb automaticamente.
//      --no-smb              Ignora o SMB (mesh com physique fica em espaco de osso).
//      --bones               Tambem exporta os ossos (Bip) do SMB como nodes.
//      --quiet               Menos mensagens.
//
//  O conversor le o dump binario das classes do engine (ver smd_format.h) e
//  reconstroi a geometria em espaco "mundo" (revertendo a transformacao por
//  inv(TM) que o engine aplica ao importar o ASE original), gerando um .ASE
//  legivel por 3ds Max / Noesis / Blender (via import ASE) e re-importavel
//  pelo proprio engine.
// ===========================================================================

#include "smd_format.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cmath>
#include <string>
#include <vector>
#include <map>
#include <type_traits>
#include <algorithm>

// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------

static bool   g_quiet = false;
static size_t g_matGroupEnd = 0;   // offset logo apos o grupo de material (preenchido por parseMaterialGroup)

static void logf(const char* fmt, ...) {
    if (g_quiet) return;
    va_list ap; va_start(ap, fmt);
    vfprintf(stdout, fmt, ap);
    va_end(ap);
}

static void errf(const char* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "[erro] ");
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

// Le um arquivo inteiro para um buffer de bytes.
static bool readWholeFile(const char* path, std::vector<unsigned char>& out) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); return false; }
    out.resize((size_t)sz);
    size_t rd = (sz > 0) ? fread(out.data(), 1, (size_t)sz, f) : 0;
    fclose(f);
    return rd == (size_t)sz;
}

// Copia uma struct POD de dentro do buffer (com checagem de limites).
template <typename T>
static bool readAt(const std::vector<unsigned char>& buf, size_t off, T& dst) {
    if (off + sizeof(T) > buf.size()) return false;
    std::memcpy(&dst, buf.data() + off, sizeof(T));
    return true;
}

// Extrai apenas o nome de arquivo (sem diretorio) de um caminho.
static std::string baseName(const std::string& path) {
    size_t p = path.find_last_of("\\/");
    return (p == std::string::npos) ? path : path.substr(p + 1);
}

// Diretorio do arquivo, INCLUINDO o separador final (ou vazio se nao houver).
static std::string dirOf(const std::string& path) {
    size_t p = path.find_last_of("\\/");
    return (p == std::string::npos) ? std::string() : path.substr(0, p + 1);
}

static std::string changeExt(const std::string& path, const char* ext) {
    size_t dot = path.find_last_of('.');
    size_t sl  = path.find_last_of("\\/");
    if (dot == std::string::npos || (sl != std::string::npos && dot < sl))
        return path + "." + ext;
    return path.substr(0, dot + 1) + ext;
}

static bool fileExists(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (f) { fclose(f); return true; }
    return false;
}

// ---------------------------------------------------------------------------
// Estruturas em memoria
// ---------------------------------------------------------------------------

struct MaterialDef {
    F_MATERIAL              raw{};
    std::vector<std::string> texNames;   // bitmaps difusos (basename)
    std::vector<std::string> texAlpha;   // mapas de opacidade (basename), em paralelo
    std::vector<std::string> animNames;  // texturas de animacao
};

struct MeshObject {
    F_OBJ3D                 hdr{};
    std::vector<F_VERTEX>   verts;
    std::vector<F_FACE>     faces;
    std::vector<F_TEXLINK>  texlinks;
    std::vector<std::string> physBones;  // nome do osso por vertice (se physique)
    std::vector<F_TM_ROT>   tmrot;        // keyframes de rotacao (quaternion)
    std::vector<F_TM_POS>   tmpos;        // keyframes de posicao
    std::vector<F_TM_SCALE> tmscale;      // keyframes de escala (*256)

    bool isPhysique() const { return hdr.Physique != 0 && !physBones.empty(); }
    bool isBone() const {
        return hdr.NodeName[0] == 'B' && hdr.NodeName[1] == 'i' && hdr.NodeName[2] == 'p';
    }
    int  texlinkIndexForFace(size_t faceIdx) const {
        const F_FACE& fc = faces[faceIdx];
        if (fc.lpTexLink == 0 || hdr.TexLink == 0) return -1;
        uint32_t diff = fc.lpTexLink - hdr.TexLink;
        if (diff % sizeof(F_TEXLINK) != 0) return -1;
        uint32_t idx = diff / sizeof(F_TEXLINK);
        if (idx >= texlinks.size()) return -1;
        return (int)idx;
    }
};

struct Model {
    std::string                header;       // string magica
    std::vector<MaterialDef>   materials;
    std::vector<MeshObject>    objects;
};

struct StageModel {
    std::string                 header;
    std::vector<MaterialDef>    materials;
    std::vector<F_STAGE_VERTEX> verts;
    std::vector<F_STAGE_FACE>   faces;
    std::vector<F_TEXLINK>      texlinks;
    std::vector<F_LIGHT3D>      lights;
    uint32_t                    texLinkBase = 0;   // ptr base original de TexLink[]

    int texlinkIndexForFace(size_t faceIdx) const {
        const F_STAGE_FACE& fc = faces[faceIdx];
        if (fc.lpTexLink == 0 || texLinkBase == 0) return -1;
        uint32_t diff = fc.lpTexLink - texLinkBase;
        if (diff % sizeof(F_TEXLINK) != 0) return -1;
        uint32_t idx = diff / sizeof(F_TEXLINK);
        if (idx >= texlinks.size()) return -1;
        return (int)idx;
    }
};

// Tipo do arquivo, detectado pela string magica.
enum class FileKind { Unknown, Model, Stage };

static FileKind detectKind(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return FileKind::Unknown;
    char magic[25] = {0};
    size_t n = fread(magic, 1, 24, f);
    fclose(f);
    if (n < 14) return FileKind::Unknown;
    if (std::strncmp(magic, "SMD Model data", 14) == 0) return FileKind::Model;
    if (std::strncmp(magic, "SMD Stage data", 14) == 0) return FileKind::Stage;
    return FileKind::Unknown;
}

// ---------------------------------------------------------------------------
// Parsing do arquivo SMD/SMB
// ---------------------------------------------------------------------------

static bool parseMaterialGroup(const std::vector<unsigned char>& buf, size_t off,
                               int matCount, std::vector<MaterialDef>& outMats) {
    F_MATERIAL_GROUP grp;
    if (!readAt(buf, off, grp)) { errf("grupo de material truncado\n"); return false; }
    size_t p = off + sizeof(F_MATERIAL_GROUP);

    uint32_t count = grp.MaterialCount;
    // 'matCount' do header costuma bater com MaterialCount; usamos o menor por seguranca.
    if ((int)count != matCount) {
        logf("  (aviso: MatCounter=%d, MaterialCount=%u; usando %u)\n",
             matCount, count, count);
    }

    for (uint32_t i = 0; i < count; ++i) {
        MaterialDef md;
        if (!readAt(buf, p, md.raw)) { errf("material %u truncado\n", i); return false; }
        p += sizeof(F_MATERIAL);

        if (md.raw.InUse) {
            int32_t strLen = 0;
            if (!readAt(buf, p, strLen)) { errf("strLen do material %u\n", i); return false; }
            p += sizeof(int32_t);
            if (p + (size_t)strLen > buf.size()) { errf("string table material %u\n", i); return false; }

            const char* s   = (const char*)buf.data() + p;
            const char* end = s + strLen;

            auto nextStr = [&](const char*& cur) -> std::string {
                if (cur >= end) return std::string();
                std::string r(cur);                 // ate o '\0'
                cur += r.size() + 1;
                return r;
            };

            const char* cur = s;
            for (uint32_t t = 0; t < md.raw.TextureCounter && cur < end; ++t) {
                std::string name  = nextStr(cur);
                std::string nameA = nextStr(cur);
                md.texNames.push_back(baseName(name));
                md.texAlpha.push_back(baseName(nameA));
            }
            for (uint32_t t = 0; t < md.raw.AnimTexCounter && cur < end; ++t) {
                std::string name  = nextStr(cur);
                std::string nameA = nextStr(cur);   // nameA da anim ignorado
                (void)nameA;
                md.animNames.push_back(baseName(name));
            }
            p += (size_t)strLen;
        }
        outMats.push_back(std::move(md));
    }
    g_matGroupEnd = p;
    return true;
}

static bool parseObject(const std::vector<unsigned char>& buf, size_t off, MeshObject& obj) {
    if (!readAt(buf, off, obj.hdr)) { errf("objeto truncado em 0x%zx\n", off); return false; }
    size_t p = off + sizeof(F_OBJ3D);

    if ((obj.hdr.Head & ~OBJ_HEAD_TYPE_NEW_NORMAL) != OBJ_HEAD_MAGIC) {
        errf("magic de objeto invalido (0x%08x) em 0x%zx\n", obj.hdr.Head, off);
        return false;
    }

    int nv = obj.hdr.nVertex,  nf = obj.hdr.nFace,  ntl = obj.hdr.nTexLink;
    int nrot = obj.hdr.TmRotCnt, npos = obj.hdr.TmPosCnt, nscl = obj.hdr.TmScaleCnt;
    if (nv < 0 || nf < 0 || ntl < 0 || nrot < 0 || npos < 0 || nscl < 0) {
        errf("contadores negativos no objeto\n"); return false;
    }

    auto readArray = [&](auto& vec, int n) -> bool {
        using E = typename std::remove_reference<decltype(vec)>::type::value_type;
        if (n == 0) return true;
        if (p + (size_t)n * sizeof(E) > buf.size()) return false;
        vec.resize(n);
        std::memcpy(vec.data(), buf.data() + p, (size_t)n * sizeof(E));
        p += (size_t)n * sizeof(E);
        return true;
    };

    if (!readArray(obj.verts, nv))    { errf("Vertex[] truncado\n");  return false; }
    if (!readArray(obj.faces, nf))    { errf("Face[] truncado\n");    return false; }
    if (!readArray(obj.texlinks, ntl)){ errf("TexLink[] truncado\n"); return false; }

    // TmRot, TmPos, TmScale, TmPrevRot (este ultimo nao precisamos manter).
    std::vector<F_FMATRIX>  tmprev;
    if (!readArray(obj.tmrot,   nrot)) { errf("TmRot[] truncado\n");     return false; }
    if (!readArray(obj.tmpos,   npos)) { errf("TmPos[] truncado\n");     return false; }
    if (!readArray(obj.tmscale, nscl)) { errf("TmScale[] truncado\n");   return false; }
    if (!readArray(tmprev,      nrot)) { errf("TmPrevRot[] truncado\n"); return false; }

    // Lista de ossos por vertice (somente se physique).
    if (obj.hdr.Physique != 0 && nv > 0) {
        if (p + (size_t)nv * 32 > buf.size()) { errf("lista physique truncada\n"); return false; }
        obj.physBones.reserve(nv);
        for (int i = 0; i < nv; ++i) {
            char name[33]; std::memcpy(name, buf.data() + p, 32); name[32] = 0;
            obj.physBones.push_back(name);
            p += 32;
        }
    }
    return true;
}

static bool parseFile(const char* path, Model& mdl) {
    std::vector<unsigned char> buf;
    if (!readWholeFile(path, buf)) { errf("nao consegui ler '%s'\n", path); return false; }

    F_DFILE_HEADER hdr;
    if (!readAt(buf, 0, hdr)) { errf("'%s' menor que o cabecalho\n", path); return false; }

    char magic[25]; std::memcpy(magic, hdr.szHeader, 24); magic[24] = 0;
    mdl.header = magic;
    if (std::strncmp(magic, "SMD Model data", 14) != 0) {
        errf("'%s' nao e' um modelo SMD/SMB (magic='%s')\n", path, magic);
        return false;
    }
    logf("  magic='%s'  objetos=%d  materiais=%d\n", magic, hdr.ObjCounter, hdr.MatCounter);

    // Tabela de objinfo (logo apos o header).
    std::vector<F_DFILE_OBJINFO> objinfo(hdr.ObjCounter);
    size_t infoOff = sizeof(F_DFILE_HEADER);
    for (int i = 0; i < hdr.ObjCounter; ++i) {
        if (!readAt(buf, infoOff + (size_t)i * sizeof(F_DFILE_OBJINFO), objinfo[i])) {
            errf("tabela de objinfo truncada\n"); return false;
        }
    }

    // Grupo de material.
    if (hdr.MatCounter > 0) {
        if (!parseMaterialGroup(buf, (size_t)hdr.MatFilePoint, hdr.MatCounter, mdl.materials))
            return false;
        logf("  materiais lidos: %zu\n", mdl.materials.size());
    }

    // Objetos.
    for (int i = 0; i < hdr.ObjCounter; ++i) {
        MeshObject obj;
        if (!parseObject(buf, (size_t)objinfo[i].ObjFilePoint, obj)) {
            errf("falha lendo objeto %d ('%s')\n", i, objinfo[i].szNodeName);
            return false;
        }
        // Garante NodeName terminado (o dump pode conter lixo apos o '\0').
        obj.hdr.NodeName[31] = 0;
        obj.hdr.NodeParent[31] = 0;
        mdl.objects.push_back(std::move(obj));
    }
    return true;
}

static bool parseStage(const char* path, StageModel& st) {
    std::vector<unsigned char> buf;
    if (!readWholeFile(path, buf)) { errf("nao consegui ler '%s'\n", path); return false; }

    F_DFILE_HEADER hdr;
    if (!readAt(buf, 0, hdr)) { errf("'%s' menor que o cabecalho\n", path); return false; }

    char magic[25]; std::memcpy(magic, hdr.szHeader, 24); magic[24] = 0;
    st.header = magic;
    if (std::strncmp(magic, "SMD Stage data", 14) != 0) {
        errf("'%s' nao e' um stage SMD (magic='%s')\n", path, magic); return false;
    }

    // Dump da classe smSTAGE3D, logo apos o header.
    size_t stageOff = sizeof(F_DFILE_HEADER);
    F_STAGE3D* sg = new F_STAGE3D();   // 256KB; em heap p/ nao estourar a pilha
    if (!readAt(buf, stageOff, *sg)) { delete sg; errf("smSTAGE3D truncado\n"); return false; }

    int nv = sg->nVertex, nf = sg->nFace, ntl = sg->nTexLink, nl = sg->nLight;
    uint32_t tlBase = sg->TexLink;
    delete sg;

    logf("  magic='%s'  materiais=%d\n", magic, hdr.MatCounter);
    logf("  nVertex=%d  nFace=%d  nTexLink=%d  nLight=%d\n", nv, nf, ntl, nl);

    if (nv < 0 || nf < 0 || ntl < 0 || nl < 0) { errf("contadores negativos no stage\n"); return false; }
    st.texLinkBase = tlBase;

    // Grupo de material (sequencial, logo apos o smSTAGE3D).
    size_t p = stageOff + sizeof(F_STAGE3D);
    if (hdr.MatCounter > 0) {
        if (!parseMaterialGroup(buf, p, hdr.MatCounter, st.materials)) return false;
        p = g_matGroupEnd;
        logf("  materiais lidos: %zu\n", st.materials.size());
    }

    // Arrays sequenciais.
    auto readArr = [&](auto& vec, int n, const char* what) -> bool {
        using E = typename std::remove_reference<decltype(vec)>::type::value_type;
        if (n == 0) return true;
        if (p + (size_t)n * sizeof(E) > buf.size()) { errf("%s truncado\n", what); return false; }
        vec.resize(n);
        std::memcpy(vec.data(), buf.data() + p, (size_t)n * sizeof(E));
        p += (size_t)n * sizeof(E);
        return true;
    };
    if (!readArr(st.verts,    nv,  "Vertex[]"))  return false;
    if (!readArr(st.faces,    nf,  "Face[]"))    return false;
    if (!readArr(st.texlinks, ntl, "TexLink[]")) return false;
    if (!readArr(st.lights,   nl,  "Light[]"))   return false;
    return true;
}

// ---------------------------------------------------------------------------
// Matematica de transformacao
// ---------------------------------------------------------------------------

struct Vec3 { double x, y, z; };

// Aplica TM (em row-vector, igual ao engine) a um vertice local -> mundo.
// 'tm' e a F_MATRIX fixed-point (* 256); 'v' e o F_VERTEX fixed-point (* 256).
static Vec3 transformVertex(const F_MATRIX& tm, const F_VERTEX& v) {
    double r11 = tm.m[0]  / SM_FONE, r12 = tm.m[1]  / SM_FONE, r13 = tm.m[2]  / SM_FONE;
    double r21 = tm.m[4]  / SM_FONE, r22 = tm.m[5]  / SM_FONE, r23 = tm.m[6]  / SM_FONE;
    double r31 = tm.m[8]  / SM_FONE, r32 = tm.m[9]  / SM_FONE, r33 = tm.m[10] / SM_FONE;
    double t1  = tm.m[12] / SM_FONE, t2  = tm.m[13] / SM_FONE, t3  = tm.m[14] / SM_FONE;

    double lx = v.x / SM_FONE, ly = v.y / SM_FONE, lz = v.z / SM_FONE;
    Vec3 w;
    w.x = lx * r11 + ly * r21 + lz * r31 + t1;
    w.y = lx * r12 + ly * r22 + lz * r32 + t2;
    w.z = lx * r13 + ly * r23 + lz * r33 + t3;
    return w;
}

// ---------------------------------------------------------------------------
// Geracao do ASE
// ---------------------------------------------------------------------------

class AseWriter {
public:
    // texDir = diretorio onde estao os bitmaps (caminho gravado no *BITMAP).
    AseWriter(FILE* f, std::string texDir) : f_(f), texDir_(std::move(texDir)) {}

    void scene(const std::string& fileName, int lastFrame) {
        fprintf(f_, "*3DSMAX_ASCIIEXPORT\t200\n");
        fprintf(f_, "*COMMENT \"smtoase - convertido de SMD/SMB do Priston Tale\"\n");
        fprintf(f_, "*SCENE {\n");
        fprintf(f_, "\t*SCENE_FILENAME \"%s\"\n", fileName.c_str());
        fprintf(f_, "\t*SCENE_FIRSTFRAME 0\n");
        fprintf(f_, "\t*SCENE_LASTFRAME %d\n", lastFrame);
        fprintf(f_, "\t*SCENE_FRAMESPEED 30\n");
        fprintf(f_, "\t*SCENE_TICKSPERFRAME 160\n");
        fprintf(f_, "\t*SCENE_BACKGROUND_STATIC 0.0000\t0.0000\t0.0000\n");
        fprintf(f_, "\t*SCENE_AMBIENT_STATIC 0.0000\t0.0000\t0.0000\n");
        fprintf(f_, "}\n");
    }

    // Caminho completo do bitmap (diretorio do modelo + nome do arquivo).
    std::string texPath(const std::string& bmp) const {
        if (bmp.empty()) return bmp;
        if (texDir_.empty()) return bmp;
        return texDir_ + bmp;
    }

    // Lista de materiais como UM material Multi/Sub-Object contendo todos.
    void materialList(const std::vector<MaterialDef>& mats) {
        fprintf(f_, "*MATERIAL_LIST {\n");
        if (mats.empty()) {
            fprintf(f_, "\t*MATERIAL_COUNT 0\n}\n");
            return;
        }
        fprintf(f_, "\t*MATERIAL_COUNT 1\n");
        fprintf(f_, "\t*MATERIAL 0 {\n");
        fprintf(f_, "\t\t*MATERIAL_NAME \"smtoase_multi\"\n");
        fprintf(f_, "\t\t*MATERIAL_CLASS \"Multi/Sub-Object\"\n");
        fprintf(f_, "\t\t*MATERIAL_AMBIENT 0.588235\t0.588235\t0.588235\n");
        fprintf(f_, "\t\t*MATERIAL_DIFFUSE 0.588235\t0.588235\t0.588235\n");
        fprintf(f_, "\t\t*MATERIAL_SPECULAR 0.900000\t0.900000\t0.900000\n");
        fprintf(f_, "\t\t*MATERIAL_SHINE 0.100000\n");
        fprintf(f_, "\t\t*MATERIAL_SHINESTRENGTH 0.000000\n");
        fprintf(f_, "\t\t*MATERIAL_TRANSPARENCY 0.000000\n");
        fprintf(f_, "\t\t*MATERIAL_WIRESIZE 1.000000\n");
        fprintf(f_, "\t\t*NUMSUBMTLS %zu\n", mats.size());
        for (size_t i = 0; i < mats.size(); ++i)
            subMaterial((int)i, mats[i]);
        fprintf(f_, "\t}\n");
        fprintf(f_, "}\n");
    }

    void geomObject(const MeshObject& obj,
                    const std::map<std::string, F_MATRIX>& bones) {
        const F_OBJ3D& h = obj.hdr;

        // Ordem dos blocos igual ao ASE original do PT:
        //   NODE_TM, MESH, PROP_*, MATERIAL_REF, PHYSIQUE, [TM_ANIMATION]
        fprintf(f_, "*GEOMOBJECT {\n");
        fprintf(f_, "\t*NODE_NAME \"%s\"\n", h.NodeName);
        if (h.NodeParent[0])
            fprintf(f_, "\t*NODE_PARENT \"%s\"\n", h.NodeParent);

        nodeTM(h);

        if (h.nVertex > 0 && h.nFace > 0)
            mesh(obj, bones);

        fprintf(f_, "\t*PROP_MOTIONBLUR 0\n");
        fprintf(f_, "\t*PROP_CASTSHADOW 1\n");
        fprintf(f_, "\t*PROP_RECVSHADOW 1\n");

        // MATERIAL_REF: sempre o multi-material 0 (faces usam MESH_MTLID).
        fprintf(f_, "\t*MATERIAL_REF 0\n");

        // Bloco *PHYSIQUE: liga cada vertice ao seu osso (skin rigido 1-osso) -
        // e' o que o ASE do PT usa p/ o personagem deformar com o esqueleto.
        physiqueBlock(obj);

        // Animacao (props animados): *TM_ANIMATION dentro do *GEOMOBJECT.
        tmAnimation(obj);

        fprintf(f_, "}\n");
    }

    // Exporta um osso (do SMB) como GEOMOBJECT com uma caixa-proxy + animacao.
    // Igual ao formato real do 3ds Max para ossos de biped (que tambem usam
    // uma pequena geometria-caixa). Assim o esqueleto aparece e anima no viewer.
    void boneObject(const MeshObject& bone) {
        const F_OBJ3D& h = bone.hdr;

        // Caixa unitaria (em coords "stored" *256), orientada pela TM do osso.
        const int d = 192;  // ~0.75 unidade
        const int BV[8][3] = {
            {-d,-d,-d},{ d,-d,-d},{ d, d,-d},{-d, d,-d},
            {-d,-d, d},{ d,-d, d},{ d, d, d},{-d, d, d}
        };
        const int BF[12][3] = {
            {0,1,2},{0,2,3}, {4,6,5},{4,7,6}, {0,5,1},{0,4,5},
            {3,2,6},{3,6,7}, {0,3,7},{0,7,4}, {1,5,6},{1,6,2}
        };

        fprintf(f_, "*GEOMOBJECT {\n");
        fprintf(f_, "\t*NODE_NAME \"%s\"\n", h.NodeName);
        if (h.NodeParent[0])
            fprintf(f_, "\t*NODE_PARENT \"%s\"\n", h.NodeParent);

        nodeTM(h);   // osso: TM real (pivô / bind / hierarquia)

        fprintf(f_, "\t*MESH {\n");
        fprintf(f_, "\t\t*TIMEVALUE 0\n");
        fprintf(f_, "\t\t*MESH_NUMVERTEX 8\n");
        fprintf(f_, "\t\t*MESH_NUMFACES 12\n");
        fprintf(f_, "\t\t*MESH_VERTEX_LIST {\n");
        for (int i = 0; i < 8; ++i) {
            F_VERTEX lv{}; lv.x = BV[i][0]; lv.y = BV[i][1]; lv.z = BV[i][2];
            Vec3 w = transformVertex(h.Tm, lv);
            fprintf(f_, "\t\t\t*MESH_VERTEX %d\t%.6f\t%.6f\t%.6f\n", i, w.x, w.y, w.z);
        }
        fprintf(f_, "\t\t}\n");
        fprintf(f_, "\t\t*MESH_FACE_LIST {\n");
        for (int i = 0; i < 12; ++i)
            fprintf(f_, "\t\t\t*MESH_FACE %d: A: %d B: %d C: %d AB: 1 BC: 1 CA: 1 "
                        "*MESH_SMOOTHING 1 *MESH_MTLID 0\n",
                    i, BF[i][0], BF[i][1], BF[i][2]);
        fprintf(f_, "\t\t}\n");
        fprintf(f_, "\t\t*MESH_NUMTVERTEX 0\n");
        fprintf(f_, "\t}\n");

        fprintf(f_, "\t*PROP_MOTIONBLUR 0\n");
        fprintf(f_, "\t*PROP_CASTSHADOW 0\n");
        fprintf(f_, "\t*PROP_RECVSHADOW 0\n");

        tmAnimation(bone);

        fprintf(f_, "}\n");
    }

    // Maior tick presente em todos os keyframes (p/ SCENE_LASTFRAME).
    static int maxFrame(const std::vector<MeshObject>& objs) {
        int mx = 0;
        for (const auto& o : objs) {
            if (!o.tmrot.empty())   mx = std::max(mx, o.tmrot.back().frame);
            if (!o.tmpos.empty())   mx = std::max(mx, o.tmpos.back().frame);
            if (!o.tmscale.empty()) mx = std::max(mx, o.tmscale.back().frame);
        }
        return mx;
    }

    // Escreve o stage inteiro como UM unico GEOMOBJECT (malha mesclada).
    void stageGeomObject(const StageModel& st) {
        int nv = (int)st.verts.size();
        int nf = (int)st.faces.size();

        fprintf(f_, "*GEOMOBJECT {\n");
        fprintf(f_, "\t*NODE_NAME \"stage\"\n");

        // NODE_TM identidade (vertices ja estao em coordenadas de mundo).
        fprintf(f_, "\t*NODE_TM {\n");
        fprintf(f_, "\t\t*NODE_NAME \"stage\"\n");
        fprintf(f_, "\t\t*TM_ROW0 1.000000 0.000000 0.000000\n");
        fprintf(f_, "\t\t*TM_ROW1 0.000000 1.000000 0.000000\n");
        fprintf(f_, "\t\t*TM_ROW2 0.000000 0.000000 1.000000\n");
        fprintf(f_, "\t\t*TM_ROW3 0.000000 0.000000 0.000000\n");
        fprintf(f_, "\t\t*TM_POS 0.000000 0.000000 0.000000\n");
        fprintf(f_, "\t}\n");

        fprintf(f_, "\t*MESH {\n");
        fprintf(f_, "\t\t*TIMEVALUE 0\n");
        fprintf(f_, "\t\t*MESH_NUMVERTEX %d\n", nv);
        fprintf(f_, "\t\t*MESH_NUMFACES %d\n", nf);

        // Vertices: desfaz a troca Y<->Z do engine; divide por 256.
        fprintf(f_, "\t\t*MESH_VERTEX_LIST {\n");
        for (int i = 0; i < nv; ++i) {
            const F_STAGE_VERTEX& v = st.verts[i];
            fprintf(f_, "\t\t\t*MESH_VERTEX %d\t%.6f\t%.6f\t%.6f\n",
                    i, v.x / SM_FONE, v.z / SM_FONE, v.y / SM_FONE);
        }
        fprintf(f_, "\t\t}\n");

        // Faces.
        fprintf(f_, "\t\t*MESH_FACE_LIST {\n");
        for (int i = 0; i < nf; ++i) {
            const F_STAGE_FACE& fc = st.faces[i];
            fprintf(f_, "\t\t\t*MESH_FACE %d: A: %d B: %d C: %d AB: 1 BC: 1 CA: 1 "
                        "*MESH_SMOOTHING 1 *MESH_MTLID %d\n",
                    i, fc.Vertex[0], fc.Vertex[1], fc.Vertex[2], fc.Vertex[3]);
        }
        fprintf(f_, "\t\t}\n");

        // UVs (3 por face). No stage, v_ase = -v_armazenado.
        int ntv = nf * 3;
        fprintf(f_, "\t\t*MESH_NUMTVERTEX %d\n", ntv);
        if (ntv > 0) {
            fprintf(f_, "\t\t*MESH_TVERTLIST {\n");
            for (int i = 0; i < nf; ++i) {
                int tl = st.texlinkIndexForFace(i);
                for (int k = 0; k < 3; ++k) {
                    float u = 0.f, v = 0.f;
                    if (tl >= 0) { u = st.texlinks[tl].u[k]; v = -st.texlinks[tl].v[k]; }
                    fprintf(f_, "\t\t\t*MESH_TVERT %d\t%.6f\t%.6f\t0.0000\n", i * 3 + k, u, v);
                }
            }
            fprintf(f_, "\t\t}\n");
            fprintf(f_, "\t\t*MESH_NUMTVFACES %d\n", nf);
            fprintf(f_, "\t\t*MESH_TFACELIST {\n");
            for (int i = 0; i < nf; ++i)
                fprintf(f_, "\t\t\t*MESH_TFACE %d %d %d %d\n", i, i * 3, i * 3 + 1, i * 3 + 2);
            fprintf(f_, "\t\t}\n");
        }

        // Normais por face (calculadas das coordenadas ja em ASE).
        fprintf(f_, "\t\t*MESH_NORMALS {\n");
        for (int i = 0; i < nf; ++i) {
            const F_STAGE_FACE& fc = st.faces[i];
            auto P = [&](int vi, double& X, double& Y, double& Z) {
                const F_STAGE_VERTEX& v = st.verts[vi];
                X = v.x / SM_FONE; Y = v.z / SM_FONE; Z = v.y / SM_FONE;
            };
            double x1,y1,z1,x2,y2,z2,x3,y3,z3;
            P(fc.Vertex[0], x1,y1,z1); P(fc.Vertex[1], x2,y2,z2); P(fc.Vertex[2], x3,y3,z3);
            double ax=x2-x1, ay=y2-y1, az=z2-z1, bx=x3-x1, by=y3-y1, bz=z3-z1;
            double nx=ay*bz-az*by, ny=az*bx-ax*bz, nz=ax*by-ay*bx;
            double len=std::sqrt(nx*nx+ny*ny+nz*nz); if (len<1e-9){nx=0;ny=0;nz=1;len=1;}
            nx/=len; ny/=len; nz/=len;
            fprintf(f_, "\t\t\t*MESH_FACENORMAL %d\t%.6f\t%.6f\t%.6f\n", i, nx, ny, nz);
            for (int k = 0; k < 3; ++k)
                fprintf(f_, "\t\t\t\t*MESH_VERTEXNORMAL %d\t%.6f\t%.6f\t%.6f\n", fc.Vertex[k], nx, ny, nz);
        }
        fprintf(f_, "\t\t}\n");

        fprintf(f_, "\t}\n");
        fprintf(f_, "\t*PROP_MOTIONBLUR 0\n");
        fprintf(f_, "\t*PROP_CASTSHADOW 1\n");
        fprintf(f_, "\t*PROP_RECVSHADOW 1\n");
        fprintf(f_, "\t*MATERIAL_REF 0\n");
        fprintf(f_, "}\n");
    }

    // Luzes do stage como *LIGHTOBJECT (omni).
    void stageLights(const StageModel& st) {
        for (size_t i = 0; i < st.lights.size(); ++i) {
            const F_LIGHT3D& L = st.lights[i];
            fprintf(f_, "*LIGHTOBJECT {\n");
            fprintf(f_, "\t*NODE_NAME \"light%zu\"\n", i);
            fprintf(f_, "\t*LIGHT_TYPE Omni\n");
            fprintf(f_, "\t*NODE_TM {\n");
            fprintf(f_, "\t\t*NODE_NAME \"light%zu\"\n", i);
            fprintf(f_, "\t\t*TM_ROW0 1.000000 0.000000 0.000000\n");
            fprintf(f_, "\t\t*TM_ROW1 0.000000 1.000000 0.000000\n");
            fprintf(f_, "\t\t*TM_ROW2 0.000000 0.000000 1.000000\n");
            fprintf(f_, "\t\t*TM_ROW3 %.6f %.6f %.6f\n",
                    L.x / SM_FONE, L.z / SM_FONE, L.y / SM_FONE);
            fprintf(f_, "\t}\n");
            fprintf(f_, "\t*LIGHT_SETTINGS {\n");
            fprintf(f_, "\t\t*LIGHT_COLOR %.6f %.6f %.6f\n",
                    L.r / 255.0, L.g / 255.0, L.b / 255.0);
            fprintf(f_, "\t\t*LIGHT_ATTNEND %.6f\n", L.Range / SM_FONE);
            fprintf(f_, "\t}\n");
            fprintf(f_, "}\n");
        }
    }

private:
    FILE* f_;
    std::string texDir_;

    // Escreve um material Standard completo (formato 3ds Max), indentado por 'pad'.
    void standardMaterial(const char* pad, const std::string& name, const MaterialDef& m) {
        fprintf(f_, "%s*MATERIAL_NAME \"%s\"\n", pad, name.c_str());
        fprintf(f_, "%s*MATERIAL_CLASS \"Standard\"\n", pad);
        fprintf(f_, "%s*MATERIAL_AMBIENT %.6f\t%.6f\t%.6f\n", pad,
                m.raw.Diffuse.r, m.raw.Diffuse.g, m.raw.Diffuse.b);
        fprintf(f_, "%s*MATERIAL_DIFFUSE %.6f\t%.6f\t%.6f\n", pad,
                m.raw.Diffuse.r, m.raw.Diffuse.g, m.raw.Diffuse.b);
        fprintf(f_, "%s*MATERIAL_SPECULAR 0.900000\t0.900000\t0.900000\n", pad);
        fprintf(f_, "%s*MATERIAL_SHINE 0.100000\n", pad);
        fprintf(f_, "%s*MATERIAL_SHINESTRENGTH 0.000000\n", pad);
        fprintf(f_, "%s*MATERIAL_TRANSPARENCY %.6f\n", pad, m.raw.Transparency);
        fprintf(f_, "%s*MATERIAL_WIRESIZE 1.000000\n", pad);
        fprintf(f_, "%s*MATERIAL_SHADING Blinn\n", pad);
        fprintf(f_, "%s*MATERIAL_XP_FALLOFF 0.000000\n", pad);
        fprintf(f_, "%s*MATERIAL_SELFILLUM %.6f\n", pad, m.raw.SelfIllum);
        fprintf(f_, "%s*MATERIAL_FALLOFF In\n", pad);
        fprintf(f_, "%s*MATERIAL_XP_TYPE Filter\n", pad);
        if (m.raw.TwoSide)
            fprintf(f_, "%s*MATERIAL_TWOSIDED\n", pad);

        if (!m.texNames.empty() && !m.texNames[0].empty())
            mapBlock(pad, "*MAP_DIFFUSE", m.texNames[0]);
        if (!m.texAlpha.empty() && !m.texAlpha[0].empty())
            mapBlock(pad, "*MAP_OPACITY", m.texAlpha[0]);
    }

    void subMaterial(int idx, const MaterialDef& m) {
        std::string name = m.texNames.empty() ? ("mat_" + std::to_string(idx))
                                              : m.texNames[0];
        fprintf(f_, "\t\t*SUBMATERIAL %d {\n", idx);
        standardMaterial("\t\t\t", name, m);
        fprintf(f_, "\t\t}\n");
    }

    void mapBlock(const char* pad, const char* mapTag, const std::string& bmp) {
        std::string full = texPath(bmp);
        fprintf(f_, "%s%s {\n", pad, mapTag);
        fprintf(f_, "%s\t*MAP_NAME \"%s\"\n", pad, bmp.c_str());
        fprintf(f_, "%s\t*MAP_CLASS \"Bitmap\"\n", pad);
        fprintf(f_, "%s\t*MAP_SUBNO 1\n", pad);
        fprintf(f_, "%s\t*MAP_AMOUNT 1.000000\n", pad);
        fprintf(f_, "%s\t*BITMAP \"%s\"\n", pad, full.c_str());
        fprintf(f_, "%s\t*MAP_TYPE Screen\n", pad);
        fprintf(f_, "%s\t*UVW_U_OFFSET 0.000000\n", pad);
        fprintf(f_, "%s\t*UVW_V_OFFSET 0.000000\n", pad);
        fprintf(f_, "%s\t*UVW_U_TILING 1.000000\n", pad);
        fprintf(f_, "%s\t*UVW_V_TILING 1.000000\n", pad);
        fprintf(f_, "%s\t*UVW_ANGLE 0.000000\n", pad);
        fprintf(f_, "%s\t*UVW_BLUR 1.000000\n", pad);
        fprintf(f_, "%s\t*UVW_BLUR_OFFSET 0.000000\n", pad);
        fprintf(f_, "%s\t*UVW_NOUSE_AMT 1.000000\n", pad);
        fprintf(f_, "%s\t*UVW_NOISE_SIZE 1.000000\n", pad);
        fprintf(f_, "%s\t*UVW_NOISE_LEVEL 1\n", pad);
        fprintf(f_, "%s\t*UVW_NOISE_PHASE 0.000000\n", pad);
        fprintf(f_, "%s\t*BITMAP_FILTER Pyramidal\n", pad);
        fprintf(f_, "%s}\n", pad);
    }

    // Escreve o *NODE_TM com a matriz REAL do no (igual ao ASE original do PT).
    // Os vertices sao gravados em espaco de mundo; o NODE_TM e' a transformacao
    // do no (pivô / bind do skin / referencia da animacao). A escala ja foi
    // removida da rotacao pelo ReformTM, entao TM_SCALE = 1,1,1.
    void nodeTM(const F_OBJ3D& h) {
        auto row = [&](const char* tag, int a, int b, int c) {
            fprintf(f_, "\t\t*%s %.6f\t%.6f\t%.6f\n", tag,
                    h.Tm.m[a] / SM_FONE, h.Tm.m[b] / SM_FONE, h.Tm.m[c] / SM_FONE);
        };
        fprintf(f_, "\t*NODE_TM {\n");
        fprintf(f_, "\t\t*NODE_NAME \"%s\"\n", h.NodeName);
        fprintf(f_, "\t\t*INHERIT_POS 0 0 0\n");
        fprintf(f_, "\t\t*INHERIT_ROT 0 0 0\n");
        fprintf(f_, "\t\t*INHERIT_SCL 0 0 0\n");
        row("TM_ROW0", 0, 1, 2);
        row("TM_ROW1", 4, 5, 6);
        row("TM_ROW2", 8, 9, 10);
        row("TM_ROW3", 12, 13, 14);
        fprintf(f_, "\t\t*TM_POS %.6f\t%.6f\t%.6f\n",
                h.Tm.m[12] / SM_FONE, h.Tm.m[13] / SM_FONE, h.Tm.m[14] / SM_FONE);
        fprintf(f_, "\t\t*TM_ROTAXIS 0.000000\t0.000000\t0.000000\n");
        fprintf(f_, "\t\t*TM_ROTANGLE 0.000000\n");
        // TM_SCALE = comprimento de cada linha de rotacao (consistente com TM_ROW).
        auto rowLen = [&](int a, int b, int c) {
            double x = h.Tm.m[a] / SM_FONE, y = h.Tm.m[b] / SM_FONE, z = h.Tm.m[c] / SM_FONE;
            return std::sqrt(x * x + y * y + z * z);
        };
        fprintf(f_, "\t\t*TM_SCALE %.6f\t%.6f\t%.6f\n",
                rowLen(0, 1, 2), rowLen(4, 5, 6), rowLen(8, 9, 10));
        fprintf(f_, "\t\t*TM_SCALEAXIS 0.000000\t0.000000\t0.000000\n");
        fprintf(f_, "\t\t*TM_SCALEAXISANG 0.000000\n");
        fprintf(f_, "\t}\n");
    }

    // Bloco *TM_ANIMATION com as tracks de pos/rot/scale.
    // No SMD a rotacao e' guardada como QUATERNION (qx,qy,qz,qw); o ASE espera
    // eixo-angulo (ax,ay,az,angle), entao convertemos de volta. Posicao e' bruta
    // (mesmas unidades do ASE); escala e' fixed-point (* 256).
    void tmAnimation(const MeshObject& obj) {
        if (obj.tmrot.empty() && obj.tmpos.empty() && obj.tmscale.empty()) return;

        fprintf(f_, "\t*TM_ANIMATION {\n");
        fprintf(f_, "\t\t*NODE_NAME \"%s\"\n", obj.hdr.NodeName);

        if (!obj.tmpos.empty()) {
            fprintf(f_, "\t\t*CONTROL_POS_TRACK {\n");
            for (const auto& k : obj.tmpos)
                fprintf(f_, "\t\t\t*CONTROL_POS_SAMPLE %d\t%.5f\t%.5f\t%.5f\n",
                        k.frame, k.x, k.y, k.z);
            fprintf(f_, "\t\t}\n");
        }

        if (!obj.tmrot.empty()) {
            fprintf(f_, "\t\t*CONTROL_ROT_TRACK {\n");
            for (const auto& k : obj.tmrot) {
                double qx = k.x, qy = k.y, qz = k.z, qw = k.w;
                if (qw > 1.0) qw = 1.0;
                if (qw < -1.0) qw = -1.0;
                double angle = 2.0 * std::acos(qw);
                double s = std::sqrt(1.0 - qw * qw);
                double ax, ay, az;
                if (s < 1e-6) { ax = 0.0; ay = 0.0; az = 1.0; angle = 0.0; }
                else          { ax = qx / s; ay = qy / s; az = qz / s; }
                fprintf(f_, "\t\t\t*CONTROL_ROT_SAMPLE %d\t%.5f\t%.5f\t%.5f\t%.5f\n",
                        k.frame, ax, ay, az, angle);
            }
            fprintf(f_, "\t\t}\n");
        }

        if (!obj.tmscale.empty()) {
            fprintf(f_, "\t\t*CONTROL_SCALE_TRACK {\n");
            for (const auto& k : obj.tmscale)
                fprintf(f_, "\t\t\t*CONTROL_SCALE_SAMPLE %d\t%.5f\t%.5f\t%.5f\n",
                        k.frame, k.x / SM_FONE, k.y / SM_FONE, k.z / SM_FONE);
            fprintf(f_, "\t\t}\n");
        }

        fprintf(f_, "\t}\n");
    }

    // Bloco *PHYSIQUE (atribuicao de osso por vertice) - formato Character Studio.
    void physiqueBlock(const MeshObject& obj) {
        if (!obj.isPhysique()) return;
        int nv = obj.hdr.nVertex;
        if ((int)obj.physBones.size() < nv) return;
        fprintf(f_, "\t*PHYSIQUE {\n");
        fprintf(f_, "\t\t*PHYSIQUE_NUMVERTEXASSIGNMENT  %d\n", nv);
        for (int i = 0; i < nv; ++i) {
            const std::string& b = obj.physBones[i];
            fprintf(f_, "\t\t*PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE\t%d\t\"%s\"\n",
                    i, b.empty() ? "Bip01" : b.c_str());
        }
        fprintf(f_, "\t}\n");
    }

    void mesh(const MeshObject& obj, const std::map<std::string, F_MATRIX>& bones) {
        const F_OBJ3D& h = obj.hdr;
        int nv = h.nVertex, nf = h.nFace;

        // Calcula vertices em espaco mundo.
        std::vector<Vec3> world(nv);
        bool physique = obj.isPhysique();
        for (int i = 0; i < nv; ++i) {
            const F_MATRIX* tm = &h.Tm;
            if (physique) {
                auto it = bones.find(obj.physBones[i]);
                if (it != bones.end()) tm = &it->second;
            }
            world[i] = transformVertex(*tm, obj.verts[i]);
        }

        fprintf(f_, "\t*MESH {\n");
        fprintf(f_, "\t\t*TIMEVALUE 0\n");
        fprintf(f_, "\t\t*MESH_NUMVERTEX %d\n", nv);
        fprintf(f_, "\t\t*MESH_NUMFACES %d\n", nf);

        // vertices
        fprintf(f_, "\t\t*MESH_VERTEX_LIST {\n");
        for (int i = 0; i < nv; ++i)
            fprintf(f_, "\t\t\t*MESH_VERTEX %d\t%.6f\t%.6f\t%.6f\n",
                    i, world[i].x, world[i].y, world[i].z);
        fprintf(f_, "\t\t}\n");

        // faces
        fprintf(f_, "\t\t*MESH_FACE_LIST {\n");
        for (int i = 0; i < nf; ++i) {
            const F_FACE& fc = obj.faces[i];
            int mtl = fc.v[3];
            fprintf(f_, "\t\t\t*MESH_FACE %d: A: %d B: %d C: %d AB: 1 BC: 1 CA: 1 "
                        "*MESH_SMOOTHING 1 *MESH_MTLID %d\n",
                    i, fc.v[0], fc.v[1], fc.v[2], mtl);
        }
        fprintf(f_, "\t\t}\n");

        // UVs: 3 tverts por face (sem dedup, simples e valido).
        int ntv = nf * 3;
        fprintf(f_, "\t\t*MESH_NUMTVERTEX %d\n", ntv);
        if (ntv > 0) {
            fprintf(f_, "\t\t*MESH_TVERTLIST {\n");
            for (int i = 0; i < nf; ++i) {
                int tl = obj.texlinkIndexForFace(i);
                for (int k = 0; k < 3; ++k) {
                    float u = 0.f, v = 0.f;
                    if (tl >= 0) {
                        u = obj.texlinks[tl].u[k];
                        v = 1.0f - obj.texlinks[tl].v[k];   // desfaz o "1-v" do engine
                    }
                    fprintf(f_, "\t\t\t*MESH_TVERT %d\t%.6f\t%.6f\t0.0000\n",
                            i * 3 + k, u, v);
                }
            }
            fprintf(f_, "\t\t}\n");

            fprintf(f_, "\t\t*MESH_NUMTVFACES %d\n", nf);
            fprintf(f_, "\t\t*MESH_TFACELIST {\n");
            for (int i = 0; i < nf; ++i)
                fprintf(f_, "\t\t\t*MESH_TFACE %d %d %d %d\n",
                        i, i * 3, i * 3 + 1, i * 3 + 2);
            fprintf(f_, "\t\t}\n");
        }

        // Normais (recalculadas a partir da geometria em mundo).
        fprintf(f_, "\t\t*MESH_NORMALS {\n");
        for (int i = 0; i < nf; ++i) {
            const F_FACE& fc = obj.faces[i];
            const Vec3& p1 = world[fc.v[0]];
            const Vec3& p2 = world[fc.v[1]];
            const Vec3& p3 = world[fc.v[2]];
            double ax = p2.x - p1.x, ay = p2.y - p1.y, az = p2.z - p1.z;
            double bx = p3.x - p1.x, by = p3.y - p1.y, bz = p3.z - p1.z;
            double nx = ay * bz - az * by;
            double ny = az * bx - ax * bz;
            double nz = ax * by - ay * bx;
            double len = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (len < 1e-9) { nx = 0; ny = 0; nz = 1; len = 1; }
            nx /= len; ny /= len; nz /= len;
            fprintf(f_, "\t\t\t*MESH_FACENORMAL %d\t%.6f\t%.6f\t%.6f\n", i, nx, ny, nz);
            for (int k = 0; k < 3; ++k)
                fprintf(f_, "\t\t\t\t*MESH_VERTEXNORMAL %d\t%.6f\t%.6f\t%.6f\n",
                        fc.v[k], nx, ny, nz);
        }
        fprintf(f_, "\t\t}\n");

        fprintf(f_, "\t}\n");
    }
};

// ---------------------------------------------------------------------------
// MAXScript companheiro: aplica um modificador Skin ligando cada vertice ao seu
// osso (peso 1.0). Necessario porque o importador ASE padrao do 3ds Max IGNORA
// o bloco *PHYSIQUE. Uso: importe o .ase (malha + ossos) e rode este .ms.
// ---------------------------------------------------------------------------
static bool writeSkinScript(const std::string& msPath, const Model& model) {
    std::vector<const MeshObject*> skins;
    for (const auto& o : model.objects)
        if (o.isPhysique() && o.hdr.nVertex > 0) skins.push_back(&o);
    if (skins.empty()) return false;

    FILE* f = fopen(msPath.c_str(), "wt");
    if (!f) return false;

    fprintf(f, "-- Gerado por smtoase.\n");
    fprintf(f, "-- Aplica o modificador Skin ligando cada vertice ao seu osso (Physique rigido).\n");
    fprintf(f, "-- USO: importe o .ase (malha + ossos) no 3ds Max e entao rode este script.\n");
    fprintf(f, "(\n");
    for (const MeshObject* sp : skins) {
        const MeshObject& o = *sp;
        int nv = o.hdr.nVertex;

        std::vector<std::string> boneNames;
        std::map<std::string, int> idx;
        std::vector<int> va(nv, 0);
        for (int v = 0; v < nv; ++v) {
            const std::string& b = o.physBones[v];
            if (b.empty()) continue;
            auto it = idx.find(b);
            if (it == idx.end()) { int bi = (int)boneNames.size() + 1; idx[b] = bi; boneNames.push_back(b); va[v] = bi; }
            else va[v] = it->second;
        }

        fprintf(f, "  -- malha: %s  (%d vertices, %zu ossos)\n", o.hdr.NodeName, nv, boneNames.size());
        fprintf(f, "  local m = getNodeByName \"%s\"\n", o.hdr.NodeName);
        fprintf(f, "  if m == undefined then ( messageBox \"smtoase: malha nao encontrada: %s\" ) else (\n", o.hdr.NodeName);
        fprintf(f, "    max modify mode\n");
        fprintf(f, "    select m\n");
        fprintf(f, "    local sk = Skin()\n");
        fprintf(f, "    addModifier m sk\n");
        fprintf(f, "    modPanel.setCurrentObject sk\n");
        fprintf(f, "    local bn = #(");
        for (size_t i = 0; i < boneNames.size(); ++i)
            fprintf(f, "%s\"%s\"", i ? "," : "", boneNames[i].c_str());
        fprintf(f, ")\n");
        fprintf(f, "    for i = 1 to bn.count do ( local b = getNodeByName bn[i]; if b != undefined do skinOps.addBone sk b (if i == bn.count then 1 else 0) )\n");
        fprintf(f, "    redrawViews()\n");
        // tabela vertice(1-based) -> indice do osso em 'bn'
        fprintf(f, "    local va = #(");
        for (int v = 0; v < nv; ++v) fprintf(f, "%s%d", v ? "," : "", va[v]);
        fprintf(f, ")\n");
        fprintf(f, "    for v = 1 to va.count do ( if va[v] > 0 do skinOps.ReplaceVertexWeights sk v #(va[v]) #(1.0) )\n");
        fprintf(f, "    redrawViews()\n");
        fprintf(f, "    format \"smtoase: Skin aplicado em %% (%% verts)\\n\" m.name va.count\n");
        fprintf(f, "  )\n");
    }
    fprintf(f, ")\n");
    fclose(f);
    return true;
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------

static void printUsage() {
    printf("smtoase - converte modelos SMD+SMB (Priston Tale) para ASE\n\n");
    printf("Uso: smtoase <arquivo.smd> [saida.ase] [opcoes]\n");
    printf("  --smb <arq.smb>   esqueleto para meshes com skinning (physique)\n");
    printf("  --no-smb          ignora o SMB\n");
    printf("  --bones           forca exportar os ossos (Bip) do SMB como nodes\n");
    printf("  --no-bones        nao exporta os ossos (so a malha)\n");
    printf("  --quiet           menos mensagens\n");
    printf("\nPor padrao, se o SMB tiver animacao, o esqueleto e' exportado\n");
    printf("(GEOMOBJECT por osso, com hierarquia e *TM_ANIMATION).\n");
}

int main(int argc, char** argv) {
    std::string inPath, outPath, smbPath;
    bool noSmb = false, forceBones = false, noBones = false;

    std::vector<std::string> positional;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--smb" && i + 1 < argc)      smbPath = argv[++i];
        else if (a == "--no-smb")              noSmb = true;
        else if (a == "--bones")               forceBones = true;
        else if (a == "--no-bones")            noBones = true;
        else if (a == "--quiet")               g_quiet = true;
        else if (a == "-h" || a == "--help")   { printUsage(); return 0; }
        else                                    positional.push_back(a);
    }
    if (positional.empty()) { printUsage(); return 1; }

    inPath = positional[0];
    outPath = (positional.size() > 1) ? positional[1] : changeExt(inPath, "ase");

    // Detecta o tipo do arquivo (modelo de personagem x stage/mapa).
    FileKind kind = detectKind(inPath.c_str());
    if (kind == FileKind::Unknown) {
        errf("'%s' nao e' um SMD/SMB valido (magic desconhecido)\n", inPath.c_str());
        return 2;
    }

    // ---------------------------------------------------------------------
    // Caminho STAGE (mapa)
    // ---------------------------------------------------------------------
    if (kind == FileKind::Stage) {
        logf("Lendo stage: %s\n", inPath.c_str());
        StageModel stage;
        if (!parseStage(inPath.c_str(), stage)) return 2;

        FILE* out = fopen(outPath.c_str(), "wt");
        if (!out) { errf("nao consegui criar '%s'\n", outPath.c_str()); return 3; }

        AseWriter w(out, dirOf(inPath));
        w.scene(baseName(inPath), 0);
        w.materialList(stage.materials);
        w.stageGeomObject(stage);
        w.stageLights(stage);
        fclose(out);

        logf("\nOK: '%s'\n", outPath.c_str());
        logf("  vertices : %zu\n", stage.verts.size());
        logf("  faces    : %zu\n", stage.faces.size());
        logf("  materiais: %zu\n", stage.materials.size());
        logf("  luzes    : %zu\n", stage.lights.size());
        return 0;
    }

    // ---------------------------------------------------------------------
    // Caminho MODELO (personagem/monstro/objeto)
    // ---------------------------------------------------------------------
    // 1) Carrega o SMD (modelo).
    logf("Lendo modelo: %s\n", inPath.c_str());
    Model model;
    if (!parseFile(inPath.c_str(), model)) return 2;

    // 2) Carrega o SMB (ossos) se necessario/disponivel.
    Model bonesModel;
    std::map<std::string, F_MATRIX> boneTm;
    bool needBones = false;
    for (const auto& o : model.objects)
        if (o.isPhysique()) { needBones = true; break; }

    if (!noSmb) {
        if (smbPath.empty()) {
            std::string guess = changeExt(inPath, "smb");
            if (fileExists(guess)) smbPath = guess;
        }
        if (!smbPath.empty() && fileExists(smbPath)) {
            logf("Lendo esqueleto: %s\n", smbPath.c_str());
            if (parseFile(smbPath.c_str(), bonesModel)) {
                for (const auto& o : bonesModel.objects)
                    boneTm[o.hdr.NodeName] = o.hdr.Tm;
                logf("  ossos carregados: %zu\n", boneTm.size());
            } else {
                errf("falha lendo SMB '%s' (continuando sem ossos)\n", smbPath.c_str());
            }
        } else if (needBones) {
            errf("modelo usa skinning (physique) mas nenhum SMB foi encontrado;\n"
                 "      a geometria sairá em espaco de osso. Use --smb <arquivo>.\n");
        }
    }

    // 3) Escreve o ASE.
    FILE* out = fopen(outPath.c_str(), "wt");
    if (!out) { errf("nao consegui criar '%s'\n", outPath.c_str()); return 3; }

    // Conta ossos animados no SMB.
    int animBones = 0;
    for (const auto& o : bonesModel.objects)
        if (!o.tmrot.empty() || !o.tmpos.empty() || !o.tmscale.empty()) ++animBones;

    // Por padrao exporta o esqueleto se houver ossos animados; --bones forca,
    // --no-bones desabilita.
    bool doBones = !noBones && !bonesModel.objects.empty() && (forceBones || animBones > 0);

    AseWriter w(out, dirOf(inPath));
    int lastTick = AseWriter::maxFrame(model.objects);
    if (doBones) lastTick = std::max(lastTick, AseWriter::maxFrame(bonesModel.objects));
    w.scene(baseName(inPath), lastTick / 160);   // SCENE_LASTFRAME em frames (engine usa *160)
    w.materialList(model.materials);

    int meshCount = 0, skipped = 0;
    for (const auto& obj : model.objects) {
        if (obj.hdr.nVertex > 0 && obj.hdr.nFace > 0) {
            w.geomObject(obj, boneTm);
            ++meshCount;
        } else {
            ++skipped;
        }
    }

    // Esqueleto do SMB: cada osso vira um GEOMOBJECT (caixa-proxy) com hierarquia
    // e *TM_ANIMATION.
    if (doBones) {
        for (const auto& obj : bonesModel.objects)
            w.boneObject(obj);
    }

    fclose(out);

    int animated = 0;
    for (const auto& o : model.objects)
        if (!o.tmrot.empty() || !o.tmpos.empty() || !o.tmscale.empty()) ++animated;

    // Gera o MAXScript de Skin quando ha malha com physique + ossos exportados
    // (garante o vinculo malha->ossos mesmo se o importador ignorar *PHYSIQUE).
    std::string msPath;
    bool wroteMs = false;
    if (doBones) {
        msPath = changeExt(outPath, "skin.ms");
        wroteMs = writeSkinScript(msPath, model);
    }

    logf("\nOK: '%s'\n", outPath.c_str());
    logf("  meshes exportadas : %d\n", meshCount);
    if (skipped)  logf("  objetos sem mesh  : %d (ignorados)\n", skipped);
    if (animated) logf("  meshes animadas   : %d (TM_ANIMATION)\n", animated);
    if (doBones)  logf("  ossos exportados  : %zu (%d animados, ultimo frame %d)\n",
                       bonesModel.objects.size(), animBones, lastTick / 160);
    else if (!bonesModel.objects.empty())
                  logf("  ossos (so skin)   : %zu (use --bones p/ exportar o esqueleto)\n",
                       bonesModel.objects.size());
    if (wroteMs)  logf("  script de Skin    : '%s'  (rode no 3ds Max apos importar o .ase)\n",
                       msPath.c_str());
    return 0;
}
