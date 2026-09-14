// smd_format.h
//
// Layout binario EXATO dos arquivos SMD (modelo) e SMB (esqueleto/animacao)
// do Priston Tale (engine "smLib3d").
//
// Os arquivos sao um dump cru das classes/structs C++ feito por um binario
// 32-bit (VC++ debug). Por isso todos os ponteiros tem 4 bytes e o alinhamento
// e' o natural de 4 bytes. Aqui reproduzimos esse layout usando uint32_t como
// placeholder para qualquer ponteiro, de modo que o conversor funcione tanto
// compilado em x86 quanto x64.
//
// Os tamanhos foram validados byte-a-byte contra arquivos reais
// (ver static_assert no fim do arquivo).

#ifndef SMTOASE_SMD_FORMAT_H
#define SMTOASE_SMD_FORMAT_H

#include <cstdint>

#pragma pack(push, 4)

// ---------------------------------------------------------------------------
// Tipos basicos (espelham smType.h / smObj3d.h)
// ---------------------------------------------------------------------------

struct F_FRAME_POS {            // smFRAME_POS  (16 bytes)
    int32_t StartFrame;
    int32_t EndFrame;
    int32_t PosNum;
    int32_t PosCnt;
};

struct F_POINT3D {              // POINT3D  (12 bytes)
    int32_t x, y, z;
};

struct F_VERTEX {               // smVERTEX  (24 bytes)
    int32_t x, y, z;            // posicao  (fixed-point: valor real * 256)
    int32_t nx, ny, nz;         // normal   (ver nota sobre OBJ_HEAD_TYPE_NEW_NORMAL)
};

struct F_FTPOINT {              // smFTPOINT  (8 bytes)
    float u, v;
};

struct F_FACE {                 // smFACE  (36 bytes)
    uint16_t v[4];              // a, b, c, material (indice do material registrado)
    F_FTPOINT t[3];             // coords de textura (nao usadas na pratica; ver TexLink)
    uint32_t lpTexLink;         // ptr 32-bit -> entrada em TexLink[] (0 = sem textura)
};

struct F_TEXLINK {              // smTEXLINK  (32 bytes)
    float    u[3], v[3];        // UV por canto da face
    uint32_t hTexture;          // ptr 32-bit (ignorado)
    uint32_t NextTex;           // ptr 32-bit -> proximo TexLink (multitextura) ou 0
};

struct F_MATRIX {               // smMATRIX  (64 bytes) - fixed-point (* 256)
    int32_t m[16];              // _11.._44, em ordem de linha
};

struct F_FMATRIX {              // smFMATRIX  (64 bytes) - float
    float m[16];
};

struct F_TM_ROT {               // smTM_ROT  (20 bytes)
    int32_t frame;
    float   x, y, z, w;
};

struct F_TM_POS {               // smTM_POS  (16 bytes)
    int32_t frame;
    float   x, y, z;
};

struct F_TM_SCALE {             // smTM_SCALE  (16 bytes)
    int32_t frame;
    int32_t x, y, z;            // fixed-point (* 256)
};

struct F_FCOLOR {               // smFCOLOR  (12 bytes)
    float r, g, b;
};

// ---------------------------------------------------------------------------
// Cabecalho do arquivo
// ---------------------------------------------------------------------------

struct F_DFILE_HEADER {         // smDFILE_HEADER  (556 bytes)
    char    szHeader[24];       // "SMD Model data Ver 0.62"
    int32_t ObjCounter;         // numero de objetos
    int32_t MatCounter;         // numero de materiais (0 = sem grupo de material)
    int32_t MatFilePoint;       // offset do grupo de material
    int32_t First_ObjInfoPoint; // offset do primeiro objeto
    int32_t TmFrameCounter;
    F_FRAME_POS TmFrame[32];    // OBJ_FRAME_SEARCH_MAX
};

struct F_DFILE_OBJINFO {        // smDFILE_OBJINFO  (40 bytes)
    char    szNodeName[32];
    int32_t Length;
    int32_t ObjFilePoint;
};

// ---------------------------------------------------------------------------
// Grupo de materiais
// ---------------------------------------------------------------------------

struct F_MATERIAL_GROUP {       // smMATERIAL_GROUP  (88 bytes)
    uint32_t Head;
    uint32_t smMaterial;        // ptr 32-bit (ignorado)
    uint32_t MaterialCount;
    int32_t  ReformTexture;
    int32_t  MaxMaterial;
    int32_t  LastSearchMaterial;
    char     szLastSearchName[64];
};

struct F_MATERIAL {             // smMATERIAL  (320 bytes)
    uint32_t InUse;             // 0 = nao usado; != 0 = usado (na verdade contador de faces)
    uint32_t TextureCounter;
    uint32_t smTexture[8];      // ptrs 32-bit
    uint32_t TextureStageState[8];
    uint32_t TextureFormState[8];
    int32_t  ReformTexture;
    int32_t  MapOpacity;
    uint32_t TextureType;
    uint32_t BlendType;
    uint32_t Shade;
    uint32_t TwoSide;
    uint32_t SerialNum;
    F_FCOLOR Diffuse;
    float    Transparency;
    float    SelfIllum;
    int32_t  TextureSwap;
    int32_t  MatFrame;
    int32_t  TextureClip;
    int32_t  UseState;
    int32_t  MeshState;
    int32_t  WindMeshBottom;
    uint32_t smAnimTexture[32]; // ptrs 32-bit
    uint32_t AnimTexCounter;
    uint32_t FrameMask;
    uint32_t Shift_FrameSpeed;
    uint32_t AnimationFrame;
};

// ---------------------------------------------------------------------------
// Objeto 3D (espelha a classe smOBJ3D - SEM tabela de funcoes virtuais)
// ---------------------------------------------------------------------------

struct F_OBJ3D {                // smOBJ3D  (2236 bytes)
    uint32_t Head;              // 0x41424344 ; |0x80000000 (NEW_NORMAL) se normais "novas"
    uint32_t Vertex;            // ptr 32-bit (base original do array; usado p/ resolver TexLink)
    uint32_t Face;              // ptr 32-bit
    uint32_t TexLink;           // ptr 32-bit (base original de TexLink[])
    uint32_t Physique;          // ptr 32-bit (!= 0 => mesh com skinning/physique)
    F_VERTEX ZeroVertex;
    int32_t  maxZ, minZ;
    int32_t  maxY, minY;
    int32_t  maxX, minX;
    int32_t  dBound;
    int32_t  Bound;
    int32_t  MaxVertex;
    int32_t  MaxFace;
    int32_t  nVertex;
    int32_t  nFace;
    int32_t  nTexLink;
    int32_t  ColorEffect;
    uint32_t ClipStates;
    F_POINT3D Posi;
    F_POINT3D CameraPosi;
    F_POINT3D Angle;
    int32_t  Trig[8];
    char     NodeName[32];
    char     NodeParent[32];
    uint32_t pParent;           // ptr 32-bit
    F_MATRIX Tm;                // TM base (fixed-point * 256)
    F_MATRIX TmInvert;
    F_FMATRIX TmResult;
    F_MATRIX TmRotate;
    F_MATRIX mWorld;
    F_MATRIX mLocal;
    int32_t  lFrame;
    float    qx, qy, qz, qw;    // quaternion de rotacao base
    int32_t  sx, sy, sz;        // escala base (fixed-point * 256)
    int32_t  px, py, pz;        // posicao base (fixed-point * 256)
    uint32_t TmRot;             // ptr 32-bit
    uint32_t TmPos;             // ptr 32-bit
    uint32_t TmScale;           // ptr 32-bit
    uint32_t TmPrevRot;         // ptr 32-bit
    int32_t  TmRotCnt;
    int32_t  TmPosCnt;
    int32_t  TmScaleCnt;
    F_FRAME_POS TmRotFrame[32];
    F_FRAME_POS TmPosFrame[32];
    F_FRAME_POS TmScaleFrame[32];
    int32_t  TmFrameCnt;
};

// ---------------------------------------------------------------------------
// STAGE (mapa/cenario) - magic "SMD Stage data Ver 0.72"
//
// Formato totalmente diferente do modelo: e' salvo pela classe smSTAGE3D.
// Layout do arquivo (sequencial, LoadFile NAO usa MatFilePoint):
//   [F_DFILE_HEADER]
//   [F_STAGE3D]  (dump da classe; contem nVertex/nFace/nTexLink/nLight)
//   [grupo de material]  (se MatCounter > 0)  -> mesmo F_MATERIAL_GROUP
//   [F_STAGE_VERTEX  * nVertex]
//   [F_STAGE_FACE    * nFace]
//   [F_TEXLINK       * nTexLink]
//   [F_LIGHT3D       * nLight]   (se nLight > 0)
//   [dados de area]   (grid de zonas; ignorado por nos)
//
// Observacoes importantes da leitura do ASE original (smSTAGE3D_ReadASE):
//   - os vertices NAO passam por nenhuma TM (ja estao em coordenadas de mundo);
//   - Y e Z sao TROCADOS:  ASE(x,y,z) -> engine guarda (x, z_ase, y_ase);
//   - a coordenada V de textura e' negada:  v_armazenado = -v_ase.
// ---------------------------------------------------------------------------

struct F_STAGE_VERTEX {         // smSTAGE_VERTEX  (28 bytes)
    uint32_t sum;
    uint32_t lpRendVertex;      // ptr 32-bit (ignorado)
    int32_t  x, y, z;           // coordenadas de mundo (fixed-point * 256)
    int16_t  sDef_Color[4];     // RGBA base
};

struct F_STAGE_FACE {           // smSTAGE_FACE  (28 bytes)
    uint32_t sum;
    int32_t  CalcSum;
    uint16_t Vertex[4];         // a, b, c, material
    uint32_t lpTexLink;         // ptr 32-bit -> TexLink[] (0 = sem textura)
    int16_t  VectNormal[4];     // normal (cross), nao usado por nos
};

struct F_LIGHT3D {              // smLIGHT3D  (28 bytes)
    int32_t  type;
    int32_t  x, y, z;
    int32_t  Range;
    int16_t  r, g, b;
};

struct F_STAGE3D {              // smSTAGE3D  (262260 bytes) - SEM vtable
    uint32_t Head;
    uint32_t StageArea[256][256];   // grid de ponteiros (256KB) -> ignorado
    uint32_t AreaList;
    int32_t  AreaListCnt;
    int32_t  MemMode;
    uint32_t SumCount;
    int32_t  CalcSumCount;
    uint32_t Vertex;            // ptr base original (p/ resolver TexLink)
    uint32_t Face;              // ptr
    uint32_t TexLink;           // ptr base original
    uint32_t smLight;           // ptr
    uint32_t smMaterialGroup;   // ptr
    uint32_t StageObject;       // ptr
    uint32_t smMaterial;        // ptr
    int32_t  nVertex;
    int32_t  nFace;
    int32_t  nTexLink;
    int32_t  nLight;
    int32_t  nVertColor;
    int32_t  Contrast;
    int32_t  Bright;
    F_POINT3D VectLight;
    uint32_t lpwAreaBuff;       // ptr
    int32_t  wAreaSize;
    int32_t  StageMapRect[4];   // RECT (left, top, right, bottom)
};

#pragma pack(pop)

// Flag no campo Head do objeto
static const uint32_t OBJ_HEAD_MAGIC          = 0x41424344u;
static const uint32_t OBJ_HEAD_TYPE_NEW_NORMAL = 0x80000000u;

// Constantes de ponto-fixo (FLOATNS = 8 => fONE = 256)
static const double SM_FONE = 256.0;

// ---------------------------------------------------------------------------
// Validacao de layout (confere com os bytes dos arquivos reais)
// ---------------------------------------------------------------------------
static_assert(sizeof(F_FRAME_POS)      == 16,   "F_FRAME_POS");
static_assert(sizeof(F_VERTEX)         == 24,   "F_VERTEX");
static_assert(sizeof(F_FACE)           == 36,   "F_FACE");
static_assert(sizeof(F_TEXLINK)        == 32,   "F_TEXLINK");
static_assert(sizeof(F_MATRIX)         == 64,   "F_MATRIX");
static_assert(sizeof(F_FMATRIX)        == 64,   "F_FMATRIX");
static_assert(sizeof(F_TM_ROT)         == 20,   "F_TM_ROT");
static_assert(sizeof(F_TM_POS)         == 16,   "F_TM_POS");
static_assert(sizeof(F_TM_SCALE)       == 16,   "F_TM_SCALE");
static_assert(sizeof(F_DFILE_HEADER)   == 556,  "F_DFILE_HEADER");
static_assert(sizeof(F_DFILE_OBJINFO)  == 40,   "F_DFILE_OBJINFO");
static_assert(sizeof(F_MATERIAL_GROUP) == 88,   "F_MATERIAL_GROUP");
static_assert(sizeof(F_MATERIAL)       == 320,  "F_MATERIAL");
static_assert(sizeof(F_OBJ3D)          == 2236, "F_OBJ3D");
static_assert(sizeof(F_STAGE_VERTEX)   == 28,    "F_STAGE_VERTEX");
static_assert(sizeof(F_STAGE_FACE)     == 28,    "F_STAGE_FACE");
static_assert(sizeof(F_LIGHT3D)        == 28,    "F_LIGHT3D");
static_assert(sizeof(F_STAGE3D)        == 262260,"F_STAGE3D");

#endif // SMTOASE_SMD_FORMAT_H
