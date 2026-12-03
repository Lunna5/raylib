/**********************************************************************************************
 *
 *   rlgx - Native GameCube / Wii GX backend for rlgl
 *
 *   DEPENDENCIES:
 *       - libogc (<gccore.h> / <ogc/gx.h>)
 *
 *   LICENSE: zlib/libpng
 *
 **********************************************************************************************/

#ifndef RLGX_H
#define RLGX_H

#ifndef RLGX_MAX_TEXTURES
#define RLGX_MAX_TEXTURES 512
#endif

#ifndef RLGX_MAX_BUFFERS
#define RLGX_MAX_BUFFERS 512
#endif

#ifndef RLGX_MAX_FBOS
#define RLGX_MAX_FBOS 32
#endif

#include "raylib.h"
#ifndef RLGL_H
#ifdef RLGL_IMPLEMENTATION
#define RLGX_RESTORE_RLGL_IMPLEMENTATION
#undef RLGL_IMPLEMENTATION
#endif
#include "../rlgl.h"
#ifdef RLGX_RESTORE_RLGL_IMPLEMENTATION
#define RLGL_IMPLEMENTATION
#undef RLGX_RESTORE_RLGL_IMPLEMENTATION
#endif
#endif

// Public GX helper declarations (if needed by rcore_ogc.c) can go here
void rlgxSetVideoMode(void* mode);

#endif  // RLGX_H

/***********************************************************************************
 *
 *   RLGX IMPLEMENTATION
 *
 ************************************************************************************/
#if defined(RLGL_IMPLEMENTATION) && !defined(RLGX_IMPLEMENTATION_INCLUDED)
#define RLGX_IMPLEMENTATION_INCLUDED

#include <gccore.h>
#include <malloc.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef PI
#define PI 3.14159265358979323846f
#endif

#ifndef DEG2RAD
#define DEG2RAD (PI / 180.0f)
#endif

typedef struct RlgxState
{
    // Matrix state
    int currentMatrixMode;
    Matrix* currentMatrix;
    Matrix modelview;
    Matrix projection;
    Matrix transform;
    bool transformRequired;
    Matrix stack[RL_MAX_MATRIX_STACK_SIZE];
    int stackCounter;
    int mvStackCounter;

    // Vertex buffer state
    rlRenderBatch* currentBatch;
    rlRenderBatch defaultBatch;
    int vertexCounter;
    float textcordx, textcordy;
    float normalx, normaly, normalz;
    unsigned char colorr, colorg, colorb, colora;
    unsigned int currentTextureId;
    unsigned int defaultTextureId;

    // Dimensions and culling planes
    int fbWidth;
    int fbHeight;
    float cullNear;
    float cullFar;

    // Rasterizer state
    bool depthTest;
    bool depthMask;
    bool cullEnabled;
    int cullMode;
    int blendMode;
    bool blendEnabled;
    bool scissorEnabled;  // yuri
    int scissorX, scissorY, scissorW, scissorH;

    // Mesh / VBO binding state
    unsigned int boundTextureId;
    unsigned int activeVboId;
    unsigned int activeEboId;
    unsigned int attribVbo[10];
    unsigned int vaoCounter;

    unsigned int activeFboId;
    bool fboRenderActive;
} RlgxState;

typedef struct RlgxTexture
{
    bool used;
    GXTexObj obj;
    void* data;
    int width;
    int height;
    u8 gxFormat;
    u8 wrapS;
    u8 wrapT;
    u8 minFilter;
    u8 magFilter;
    int paddedW;
    int paddedH;
    size_t bufSize;
} RlgxTexture;

static RlgxState RLGX = {0};
static RlgxTexture rlgxTextures[RLGX_MAX_TEXTURES] = {0};

static int rlgxDefaultShaderLocs[RL_MAX_SHADER_LOCATIONS] = {0};

typedef struct RlgxBuffer
{
    bool used;
    void* data;
    int size;
} RlgxBuffer;

static RlgxBuffer rlgxBuffers[RLGX_MAX_BUFFERS] = {0};

static RlgxBuffer* rlgxGetBuffer(unsigned int id)
{
    if (id == 0 || id > RLGX_MAX_BUFFERS) return NULL;
    RlgxBuffer* buf = &rlgxBuffers[id - 1];
    return buf->used ? buf : NULL;
}

typedef struct RlgxFramebuffer
{
    bool used;
    unsigned int colorTexId;
    unsigned int depthTexId;
} RlgxFramebuffer;

static RlgxFramebuffer rlgxFbos[RLGX_MAX_FBOS] = {0};
static RlgxFramebuffer* rlgxGetFbo(unsigned int id)
{
    if (id == 0 || id > RLGX_MAX_FBOS) return NULL;
    RlgxFramebuffer* fb = &rlgxFbos[id - 1];
    return fb->used ? fb : NULL;
}

// Now the GPU + CPU can work in parallel, so we can start drawing the next frame while the previous
// is being rendered
#define RLGX_FIFO_SIZE (256 * 1024)

static void* rlgxFifoBuffer = NULL;
static GXColor rlgxClearColor = {0, 0, 0, 255};
static GXRModeObj* rlgxVideoMode = NULL;

void rlgxSetVideoMode(void* mode) { rlgxVideoMode = (GXRModeObj*)mode; }

static GXRModeObj* rlgxGetVideoMode(void)
{
    return (rlgxVideoMode != NULL) ? rlgxVideoMode : VIDEO_GetPreferredMode(NULL);
}

static RlgxTexture* rlgxGetTexture(unsigned int id)
{
    if (id == 0 || id > RLGX_MAX_TEXTURES) return NULL;
    RlgxTexture* tex = &rlgxTextures[id - 1];
    return tex->used ? tex : NULL;
}

static Matrix rlgxMatrixIdentity(void)
{
    return (Matrix){1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                    0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
}

static Matrix rlgxMatrixMultiply(Matrix a, Matrix b)
{
    Matrix r = {0};
    r.m0 = a.m0 * b.m0 + a.m4 * b.m1 + a.m8 * b.m2 + a.m12 * b.m3;
    r.m4 = a.m0 * b.m4 + a.m4 * b.m5 + a.m8 * b.m6 + a.m12 * b.m7;
    r.m8 = a.m0 * b.m8 + a.m4 * b.m9 + a.m8 * b.m10 + a.m12 * b.m11;
    r.m12 = a.m0 * b.m12 + a.m4 * b.m13 + a.m8 * b.m14 + a.m12 * b.m15;
    r.m1 = a.m1 * b.m0 + a.m5 * b.m1 + a.m9 * b.m2 + a.m13 * b.m3;
    r.m5 = a.m1 * b.m4 + a.m5 * b.m5 + a.m9 * b.m6 + a.m13 * b.m7;
    r.m9 = a.m1 * b.m8 + a.m5 * b.m9 + a.m9 * b.m10 + a.m13 * b.m11;
    r.m13 = a.m1 * b.m12 + a.m5 * b.m13 + a.m9 * b.m14 + a.m13 * b.m15;
    r.m2 = a.m2 * b.m0 + a.m6 * b.m1 + a.m10 * b.m2 + a.m14 * b.m3;
    r.m6 = a.m2 * b.m4 + a.m6 * b.m5 + a.m10 * b.m6 + a.m14 * b.m7;
    r.m10 = a.m2 * b.m8 + a.m6 * b.m9 + a.m10 * b.m10 + a.m14 * b.m11;
    r.m14 = a.m2 * b.m12 + a.m6 * b.m13 + a.m10 * b.m14 + a.m14 * b.m15;
    r.m3 = a.m3 * b.m0 + a.m7 * b.m1 + a.m11 * b.m2 + a.m15 * b.m3;
    r.m7 = a.m3 * b.m4 + a.m7 * b.m5 + a.m11 * b.m6 + a.m15 * b.m7;
    r.m11 = a.m3 * b.m8 + a.m7 * b.m9 + a.m11 * b.m10 + a.m15 * b.m11;
    r.m15 = a.m3 * b.m12 + a.m7 * b.m13 + a.m11 * b.m14 + a.m15 * b.m15;

    return r;
}

static void rlgxApplyMatrices(void)
{
    Mtx44 gxProj;
    Matrix p = RLGX.projection;

    // Convert OpenGL z projection matrix [-1, 1] to GX format [-1, 0]
    gxProj[0][0] = p.m0;
    gxProj[0][1] = p.m4;
    gxProj[0][2] = p.m8;
    gxProj[0][3] = p.m12;
    gxProj[1][0] = p.m1;
    gxProj[1][1] = p.m5;
    gxProj[1][2] = p.m9;
    gxProj[1][3] = p.m13;
    gxProj[2][0] = 0.5f * (p.m2 - p.m3);
    gxProj[2][1] = 0.5f * (p.m6 - p.m7);
    gxProj[2][2] = 0.5f * (p.m10 - p.m11);
    gxProj[2][3] = 0.5f * (p.m14 - p.m15);
    gxProj[3][0] = p.m3;
    gxProj[3][1] = p.m7;
    gxProj[3][2] = p.m11;
    gxProj[3][3] = p.m15;
    u8 projType = (fabsf(p.m11) > 0.0001f) ? GX_PERSPECTIVE : GX_ORTHOGRAPHIC;
    GX_LoadProjectionMtx(gxProj, projType);

    Mtx gxMv;
    Matrix mv = RLGX.modelview;
    gxMv[0][0] = mv.m0;
    gxMv[0][1] = mv.m4;
    gxMv[0][2] = mv.m8;
    gxMv[0][3] = mv.m12;
    gxMv[1][0] = mv.m1;
    gxMv[1][1] = mv.m5;
    gxMv[1][2] = mv.m9;
    gxMv[1][3] = mv.m13;
    gxMv[2][0] = mv.m2;
    gxMv[2][1] = mv.m6;
    gxMv[2][2] = mv.m10;
    gxMv[2][3] = mv.m14;
    GX_LoadPosMtxImm(gxMv, GX_PNMTX0);
    GX_SetCurrentMtx(GX_PNMTX0);
}

static void rlgxSyncZMode(void)
{
    GX_SetZMode(RLGX.depthTest ? GX_TRUE : GX_FALSE, GX_LEQUAL,
                RLGX.depthMask ? GX_TRUE : GX_FALSE);
}

static void rlgxSyncCullMode(void)
{
    if (!RLGX.cullEnabled)
    {
        GX_SetCullMode(GX_CULL_NONE);
        return;
    }

    // GX_CULL_FRONT and GX_CULL_BACK are inverted because of the different coordinate system used
    // by GX
    GX_SetCullMode(RLGX.cullMode == RL_CULL_FACE_FRONT ? GX_CULL_BACK : GX_CULL_FRONT);
}

static void rlgxSyncBlendMode(void)
{
    if (!RLGX.blendEnabled)
    {
        GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
        return;
    }

    switch (RLGX.blendMode)
    {
        case RL_BLEND_ADDITIVE:
            GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case RL_BLEND_MULTIPLIED:
            GX_SetBlendMode(GX_BM_BLEND, GX_BL_DSTCLR, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        case RL_BLEND_ADD_COLORS:
            GX_SetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case RL_BLEND_SUBTRACT_COLORS:
            GX_SetBlendMode(GX_BM_SUBTRACT, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case RL_BLEND_ALPHA_PREMULTIPLY:
            GX_SetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        case RL_BLEND_ALPHA:
        default:
            GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
    }
}

static bool rlgxIsPow2(int v) { return (v > 0) && ((v & (v - 1)) == 0); }

static u8 rlgxToGxWrap(int rlWrap, bool isPow2)
{
    if (!isPow2) return GX_CLAMP;
    switch (rlWrap)
    {
        case RL_TEXTURE_WRAP_REPEAT:
            return GX_REPEAT;
        case RL_TEXTURE_WRAP_MIRROR_REPEAT:
            return GX_MIRROR;
        case RL_TEXTURE_WRAP_CLAMP:
        case RL_TEXTURE_WRAP_MIRROR_CLAMP:
        default:
            return GX_CLAMP;
    }
}

//------------------------------------------------------------------------------------
// Functions Definition - Matrix operations
//------------------------------------------------------------------------------------
void rlMatrixMode(int mode)
{
    if (mode == RL_PROJECTION)
    {
        RLGX.currentMatrix = &RLGX.projection;
    }
    else if (mode == RL_MODELVIEW)
    {
        RLGX.currentMatrix = (RLGX.mvStackCounter > 0) ? &RLGX.transform : &RLGX.modelview;
    }

    RLGX.currentMatrixMode = mode;
}

void rlPushMatrix(void)
{
    if (RLGX.stackCounter >= RL_MAX_MATRIX_STACK_SIZE)
    {
        TraceLog(LOG_ERROR, "rlPushMatrix() failed: matrix stack overflow");
        return;
    }

    if (RLGX.currentMatrixMode == RL_MODELVIEW)
    {
        if (RLGX.mvStackCounter == 0)
        {
            RLGX.transform = rlgxMatrixIdentity();
            RLGX.transformRequired = true;
            RLGX.currentMatrix = &RLGX.transform;
        }

        RLGX.mvStackCounter++;
    }

    RLGX.stack[RLGX.stackCounter] = *RLGX.currentMatrix;
    RLGX.stackCounter++;
}

void rlPopMatrix(void)
{
    if (RLGX.stackCounter > 0)
    {
        *RLGX.currentMatrix = RLGX.stack[RLGX.stackCounter - 1];
        RLGX.stackCounter--;
    }

    if (RLGX.currentMatrixMode == RL_MODELVIEW && RLGX.mvStackCounter > 0)
    {
        RLGX.mvStackCounter--;
        if (RLGX.mvStackCounter == 0)
        {
            RLGX.currentMatrix = &RLGX.modelview;
            RLGX.transformRequired = false;
            RLGX.transform = rlgxMatrixIdentity();
        }
    }
}

void rlLoadIdentity(void)
{
    if (RLGX.currentMatrix != NULL)
    {
        *RLGX.currentMatrix = rlgxMatrixIdentity();
    }
}

void rlTranslatef(float x, float y, float z)
{
    Matrix t = rlgxMatrixIdentity();
    t.m12 = x;
    t.m13 = y;
    t.m14 = z;
    *RLGX.currentMatrix = rlgxMatrixMultiply(*RLGX.currentMatrix, t);
}

void rlRotatef(float angle, float x, float y, float z)
{
    Matrix rot = rlgxMatrixIdentity();
    float lensq = x * x + y * y + z * z;

    if (lensq != 1.0f && lensq != 0.0f)
    {
        float invlen = 1.0f / sqrtf(lensq);
        x *= invlen;
        y *= invlen;
        z *= invlen;
    }

    float rad = DEG2RAD * angle;
    float s = sinf(rad);
    float c = cosf(rad);
    float t = 1.0f - c;

    rot.m0 = x * x * t + c;
    rot.m4 = x * y * t - z * s;
    rot.m8 = x * z * t + y * s;
    rot.m1 = y * x * t + z * s;
    rot.m5 = y * y * t + c;
    rot.m9 = y * z * t - x * s;
    rot.m2 = z * x * t - y * s;
    rot.m6 = z * y * t + x * s;
    rot.m10 = z * z * t + c;

    *RLGX.currentMatrix = rlgxMatrixMultiply(*RLGX.currentMatrix, rot);
}

void rlScalef(float x, float y, float z)
{
    Matrix s = rlgxMatrixIdentity();

    s.m0 = x;
    s.m5 = y;
    s.m10 = z;

    *RLGX.currentMatrix = rlgxMatrixMultiply(*RLGX.currentMatrix, s);
}

void rlMultMatrixf(const float* matf)
{
    Matrix m = {matf[0], matf[4], matf[8],  matf[12], matf[1], matf[5], matf[9],  matf[13],
                matf[2], matf[6], matf[10], matf[14], matf[3], matf[7], matf[11], matf[15]};

    *RLGX.currentMatrix = rlgxMatrixMultiply(*RLGX.currentMatrix, m);
}

void rlFrustum(float left, float right, float bottom, float top, float znear, float zfar)
{
    Matrix frustum = {0};

    float rl = right - left;
    float tb = top - bottom;
    float fn = zfar - znear;

    frustum.m0 = (znear * 2.0f) / rl;
    frustum.m5 = (znear * 2.0f) / tb;
    frustum.m8 = (right + left) / rl;
    frustum.m9 = (top + bottom) / tb;
    frustum.m10 = -(zfar + znear) / fn;
    frustum.m11 = -1.0f;
    frustum.m14 = -(zfar * znear * 2.0f) / fn;

    *RLGX.currentMatrix = rlgxMatrixMultiply(*RLGX.currentMatrix, frustum);
}

void rlOrtho(float left, float right, float bottom, float top, float znear, float zfar)
{
    Matrix o = {0};
    float rl = right - left;
    float tb = top - bottom;
    float fn = zfar - znear;

    o.m0 = 2.0f / rl;
    o.m5 = 2.0f / tb;
    o.m10 = -2.0f / fn;
    o.m12 = -(right + left) / rl;
    o.m13 = -(top + bottom) / tb;
    o.m14 = -(zfar + znear) / fn;
    o.m15 = 1.0f;

    *RLGX.currentMatrix = rlgxMatrixMultiply(*RLGX.currentMatrix, o);
}

void rlViewport(int x, int y, int width, int height)
{
    int topY = RLGX.fbHeight - (y + height);
    if (topY < 0) topY = 0;

    GX_SetViewport((f32)x, (f32)topY, (f32)width, (f32)height, 0.0f, 1.0f);
}

void rlSetClipPlanes(float nearPlane, float farPlane)
{
    RLGX.cullNear = nearPlane;
    RLGX.cullFar = farPlane;
}

float rlGetCullDistanceNear(void) { return RLGX.cullNear; }

float rlGetCullDistanceFar(void) { return RLGX.cullFar; }

//------------------------------------------------------------------------------------
// Functions Definition - Vertex level operations
//------------------------------------------------------------------------------------
void rlBegin(int mode)
{
    if (RLGX.currentBatch == NULL)
    {
        return;
    }

    rlDrawCall* draw = &RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1];

    if (draw->mode != mode)
    {
        if (draw->vertexCount > 0)
        {
            RLGX.currentBatch->drawCounter++;
            if (RLGX.currentBatch->drawCounter >= RL_DEFAULT_BATCH_DRAWCALLS)
            {
                rlDrawRenderBatch(RLGX.currentBatch);
            }
            draw = &RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1];
        }

        draw->mode = mode;
        draw->vertexCount = 0;
        draw->vertexAlignment = 0;
        draw->textureId = RLGX.currentTextureId;
        RLGX.currentTextureId = RLGX.defaultTextureId;
    }
}

void rlEnd(void)
{
    if (RLGX.currentBatch != NULL)
    {
        RLGX.currentBatch->currentDepth += (1.0f / 20000.0f);
    }
}

void rlVertex3f(float x, float y, float z)
{
    if (RLGX.currentBatch == NULL)
    {
        return;
    }

    float tx = x;
    float ty = y;
    float tz = z;

    if (RLGX.transformRequired)
    {
        Matrix m = RLGX.transform;
        tx = m.m0 * x + m.m4 * y + m.m8 * z + m.m12;
        ty = m.m1 * x + m.m5 * y + m.m9 * z + m.m13;
        tz = m.m2 * x + m.m6 * y + m.m10 * z + m.m14;
    }

    rlVertexBuffer* vb = &RLGX.currentBatch->vertexBuffer[RLGX.currentBatch->currentBuffer];
    rlDrawCall* draw = &RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1];

    if (RLGX.vertexCounter > (vb->elementCount * 4 - 4))
    {
        if (draw->mode == RL_LINES && draw->vertexCount % 2 == 0)
        {
            rlCheckRenderBatchLimit(3);
        }
        else if (draw->mode == RL_TRIANGLES && draw->vertexCount % 3 == 0)
        {
            rlCheckRenderBatchLimit(4);
        }
        else if (draw->mode == RL_QUADS && draw->vertexCount % 4 == 0)
        {
            rlCheckRenderBatchLimit(5);
        }

        vb = &RLGX.currentBatch->vertexBuffer[RLGX.currentBatch->currentBuffer];
        draw = &RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1];
    }

    int idx = RLGX.vertexCounter;

    vb->vertices[3 * idx] = tx;
    vb->vertices[3 * idx + 1] = ty;
    vb->vertices[3 * idx + 2] = tz;

    vb->texcoords[2 * idx] = RLGX.textcordx;
    vb->texcoords[2 * idx + 1] = RLGX.textcordy;

    vb->normals[3 * idx] = RLGX.normalx;
    vb->normals[3 * idx + 1] = RLGX.normaly;
    vb->normals[3 * idx + 2] = RLGX.normalz;

    vb->colors[4 * idx] = RLGX.colorr;
    vb->colors[4 * idx + 1] = RLGX.colorg;
    vb->colors[4 * idx + 2] = RLGX.colorb;
    vb->colors[4 * idx + 3] = RLGX.colora;

    RLGX.vertexCounter++;
    draw->vertexCount++;
}

void rlVertex2f(float x, float y)
{
    float depth = (RLGX.currentBatch != NULL) ? RLGX.currentBatch->currentDepth : 0.0f;
    rlVertex3f(x, y, depth);
}

void rlVertex2i(int x, int y) { rlVertex2f((float)x, (float)y); }

void rlTexCoord2f(float x, float y)
{
    RLGX.textcordx = x;
    RLGX.textcordy = y;
}

void rlNormal3f(float x, float y, float z)
{
    if (RLGX.transformRequired)
    {
        Matrix m = RLGX.transform;
        RLGX.normalx = m.m0 * x + m.m4 * y + m.m8 * z;
        RLGX.normaly = m.m1 * x + m.m5 * y + m.m9 * z;
        RLGX.normalz = m.m2 * x + m.m6 * y + m.m10 * z;
    }
    else
    {
        RLGX.normalx = x;
        RLGX.normaly = y;
        RLGX.normalz = z;
    }
}

void rlColor4ub(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    RLGX.colorr = r;
    RLGX.colorg = g;
    RLGX.colorb = b;
    RLGX.colora = a;
}

void rlColor3f(float x, float y, float z)
{
    rlColor4ub((unsigned char)(x * 255.0f), (unsigned char)(y * 255.0f),
               (unsigned char)(z * 255.0f), 255);
}

void rlColor4f(float x, float y, float z, float w)
{
    rlColor4ub((unsigned char)(x * 255.0f), (unsigned char)(y * 255.0f),
               (unsigned char)(z * 255.0f), (unsigned char)(w * 255.0f));
}

//------------------------------------------------------------------------------------
// Functions Definition - Vertex buffers state
//------------------------------------------------------------------------------------
bool rlEnableVertexArray(unsigned int vaoId)
{
    (void)vaoId;
    return false;
}

void rlDisableVertexArray(void) {}

void rlEnableVertexBuffer(unsigned int id) { RLGX.activeVboId = id; }

void rlDisableVertexBuffer(void) { RLGX.activeVboId = 0; }

void rlEnableVertexBufferElement(unsigned int id) { RLGX.activeEboId = id; }

void rlDisableVertexBufferElement(void) { RLGX.activeEboId = 0; }

void rlEnableVertexAttribute(unsigned int index) { (void)index; }

void rlDisableVertexAttribute(unsigned int index)
{
    if (index < 10)
    {
        RLGX.attribVbo[index] = 0;
    }
}

void rlEnableStatePointer(int vertexAttribType, void* buffer)
{
    (void)vertexAttribType;
    (void)buffer;
}

void rlDisableStatePointer(int vertexAttribType) { (void)vertexAttribType; }

//------------------------------------------------------------------------------------
// Functions Definition - Textures state
//------------------------------------------------------------------------------------
void rlActiveTextureSlot(int slot) { (void)slot; }

void rlEnableTexture(unsigned int id) { RLGX.boundTextureId = id; }

void rlDisableTexture(void) { RLGX.boundTextureId = 0; }

void rlEnableTextureCubemap(unsigned int id) { (void)id; }

void rlDisableTextureCubemap(void) {}

void rlTextureParameters(unsigned int id, int param, int value)
{
    RlgxTexture* tex = rlgxGetTexture(id);

    if (tex == NULL)
    {
        TRACELOG(LOG_WARNING, "Texture ID %d cannot be null!", id);
        return;
    }

    switch (param)
    {
        case RL_TEXTURE_WRAP_S:
            tex->wrapS = rlgxToGxWrap(value, rlgxIsPow2(tex->width));
            break;
        case RL_TEXTURE_WRAP_T:
            tex->wrapT = rlgxToGxWrap(value, rlgxIsPow2(tex->height));
            break;
        case RL_TEXTURE_MIN_FILTER:
            tex->minFilter = value == RL_TEXTURE_FILTER_NEAREST ? GX_NEAR : GX_LINEAR;
            break;
        case RL_TEXTURE_MAG_FILTER:
            tex->magFilter = (value == RL_TEXTURE_FILTER_NEAREST) ? GX_NEAR : GX_LINEAR;
            break;
    }

    GX_InitTexObjWrapMode(&tex->obj, tex->wrapS, tex->wrapT);
    GX_InitTexObjFilterMode(&tex->obj, tex->minFilter, tex->magFilter);
    GX_InvalidateTexAll();
}

void rlCubemapParameters(unsigned int id, int param, int value)
{
    (void)id;
    (void)param;
    (void)value;
}

//------------------------------------------------------------------------------------
// Functions Definition - Shader state
//------------------------------------------------------------------------------------
void rlEnableShader(unsigned int id) { (void)id; }

void rlDisableShader(void) {}

//------------------------------------------------------------------------------------
// Functions Definition - Framebuffer state
//------------------------------------------------------------------------------------
void rlEnableFramebuffer(unsigned int id)
{
    RLGX.activeFboId = id;
    RlgxFramebuffer* fb = rlgxGetFbo(id);
    RlgxTexture* tex = (fb != NULL) ? rlgxGetTexture(fb->colorTexId) : NULL;
    RLGX.fboRenderActive = (tex != NULL);
    if (tex != NULL)
    {
        RLGX.fbWidth = tex->width;
        RLGX.fbHeight = tex->height;
        GX_SetScissor(0, 0, (u32)tex->width, (u32)tex->height);
    }
}

void rlDisableFramebuffer(void)
{
    if (RLGX.activeFboId > 0 && RLGX.fboRenderActive)
    {
        RlgxFramebuffer* fb = rlgxGetFbo(RLGX.activeFboId);
        RlgxTexture* tex = (fb != NULL) ? rlgxGetTexture(fb->colorTexId) : NULL;
        if (tex != NULL && tex->data != NULL)
        {
            u16 copyW = (u16)(tex->width & ~3);
            u16 copyH = (u16)(tex->height & ~3);
            if (copyW > 0 && copyH > 0)
            {
                GX_SetTexCopySrc(0, 0, copyW, copyH);
                GX_SetTexCopyDst(copyW, copyH, tex->gxFormat, GX_FALSE);
                GX_CopyTex(tex->data, GX_TRUE);
                GX_PixModeSync();
                GX_InvalidateTexAll();
            }
        }
    }
    RLGX.activeFboId = 0;
    RLGX.fboRenderActive = false;

    GXRModeObj* videoMode = rlgxGetVideoMode();
    RLGX.fbWidth = (int)videoMode->fbWidth;
    RLGX.fbHeight = (int)videoMode->efbHeight;
    if (RLGX.scissorEnabled)
        GX_SetScissor((u32)RLGX.scissorX, (u32)RLGX.scissorY, (u32)RLGX.scissorW,
                      (u32)RLGX.scissorH);
    else
        GX_SetScissor(0, 0, (u32)RLGX.fbWidth, (u32)RLGX.fbHeight);
}

unsigned int rlGetActiveFramebuffer(void) { return RLGX.activeFboId; }

void rlActiveDrawBuffers(int count) { (void)count; }

void rlBlitFramebuffer(int srcX, int srcY, int srcWidth, int srcHeight, int dstX, int dstY,
                       int dstWidth, int dstHeight, int bufferMask)
{
    (void)srcX;
    (void)srcY;
    (void)srcWidth;
    (void)srcHeight;
    (void)dstX;
    (void)dstY;
    (void)dstWidth;
    (void)dstHeight;
    (void)bufferMask;
}

void rlBindFramebuffer(unsigned int target, unsigned int framebuffer)
{
    (void)target;
    (void)framebuffer;
}

//------------------------------------------------------------------------------------
// Functions Definition - General render state
//------------------------------------------------------------------------------------
void rlEnableColorBlend(void)
{
    RLGX.blendEnabled = true;
    rlgxSyncBlendMode();
}

void rlDisableColorBlend(void)
{
    RLGX.blendEnabled = false;
    rlgxSyncBlendMode();
}

void rlEnableDepthTest(void)
{
    RLGX.depthTest = true;
    rlgxSyncZMode();
}

void rlDisableDepthTest(void)
{
    RLGX.depthTest = false;
    rlgxSyncZMode();
}

void rlEnableDepthMask(void)
{
    RLGX.depthMask = true;
    rlgxSyncZMode();
}

void rlDisableDepthMask(void)
{
    RLGX.depthMask = false;
    rlgxSyncZMode();
}

void rlEnableBackfaceCulling(void)
{
    RLGX.cullEnabled = true;
    rlgxSyncCullMode();
}

void rlDisableBackfaceCulling(void)
{
    RLGX.cullEnabled = false;
    rlgxSyncCullMode();
}

void rlColorMask(bool r, bool g, bool b, bool a)
{
    GX_SetColorUpdate((r || g || b) ? GX_TRUE : GX_FALSE);
    GX_SetAlphaUpdate(a ? GX_TRUE : GX_FALSE);
}

void rlSetCullFace(int mode)
{
    RLGX.cullMode = mode;
    rlgxSyncCullMode();
}

void rlEnableScissorTest(void)
{
    RLGX.scissorEnabled = true;
    GX_SetScissor(RLGX.scissorX, RLGX.scissorY, RLGX.scissorW, RLGX.scissorH);
}

void rlDisableScissorTest(void)
{
    RLGX.scissorEnabled = false;
    GX_SetScissor(0, 0, RLGX.fbWidth, RLGX.fbHeight);
}

void rlScissor(int x, int y, int width, int height)
{
    int topY = RLGX.fbHeight - (y + height);
    if (x < 0)
    {
        width += x;
        x = 0;
    }
    if (topY < 0)
    {
        height += topY;
        topY = 0;
    }
    if (width < 0) width = 0;
    if (height < 0) height = 0;
    RLGX.scissorX = x;
    RLGX.scissorY = topY;
    RLGX.scissorW = width;
    RLGX.scissorH = height;
    if (RLGX.scissorEnabled) GX_SetScissor((u32)x, (u32)topY, (u32)width, (u32)height);
}

void rlEnablePointMode(void) {}

void rlDisablePointMode(void) {}

void rlSetPointSize(float size) { (void)size; }

float rlGetPointSize(void) { return 1.0f; }

void rlEnableWireMode(void) {}

void rlDisableWireMode(void) {}

void rlSetLineWidth(float width) { (void)width; }

float rlGetLineWidth(void) { return 1.0f; }

void rlEnableSmoothLines(void) {}

void rlDisableSmoothLines(void) {}

void rlEnableStereoRender(void) {}

void rlDisableStereoRender(void) {}

bool rlIsStereoRenderEnabled(void) { return false; }

void rlClearColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    rlgxClearColor = (GXColor){r, g, b, a};
    GX_SetCopyClear(rlgxClearColor, GX_MAX_Z24);
}

void rlClearScreenBuffers(void)
{
    if (!RLGX.fboRenderActive) return;
    Mtx44 ortho;
    guOrtho(ortho, 0.0f, (f32)RLGX.fbHeight, 0.0f, (f32)RLGX.fbWidth, 0.0f, 1.0f);
    GX_LoadProjectionMtx(ortho, GX_ORTHOGRAPHIC);
    Mtx id;
    guMtxIdentity(id);
    GX_LoadPosMtxImm(id, GX_PNMTX0);
    GX_SetCurrentMtx(GX_PNMTX0);
    GX_SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    GX_SetCullMode(GX_CULL_NONE);
    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GX_SetNumTexGens(0);
    GX_SetNumTevStages(1);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    GX_Position3f32(0.0f, 0.0f, -1.0f);
    GX_Color4u8(rlgxClearColor.r, rlgxClearColor.g, rlgxClearColor.b, rlgxClearColor.a);
    GX_Position3f32((f32)RLGX.fbWidth, 0.0f, -1.0f);
    GX_Color4u8(rlgxClearColor.r, rlgxClearColor.g, rlgxClearColor.b, rlgxClearColor.a);
    GX_Position3f32((f32)RLGX.fbWidth, (f32)RLGX.fbHeight, -1.0f);
    GX_Color4u8(rlgxClearColor.r, rlgxClearColor.g, rlgxClearColor.b, rlgxClearColor.a);
    GX_Position3f32(0.0f, (f32)RLGX.fbHeight, -1.0f);
    GX_Color4u8(rlgxClearColor.r, rlgxClearColor.g, rlgxClearColor.b, rlgxClearColor.a);
    GX_End();
    rlgxSyncZMode();
    rlgxSyncBlendMode();
    rlgxSyncCullMode();
    rlgxApplyMatrices();
}

void rlCheckErrors(void) {}

void rlSetBlendMode(int mode)
{
    if (RLGX.blendMode != mode)
    {
        rlDrawRenderBatchActive();
        RLGX.blendMode = mode;
        rlgxSyncBlendMode();
    }
}

void rlSetBlendFactors(int glSrcFactor, int glDstFactor, int glEquation)
{
    (void)glSrcFactor;
    (void)glDstFactor;
    (void)glEquation;
}

void rlSetBlendFactorsSeparate(int glSrcRGB, int glDstRGB, int glSrcAlpha, int glDstAlpha,
                               int glEqRGB, int glEqAlpha)
{
    (void)glSrcRGB;
    (void)glDstRGB;
    (void)glSrcAlpha;
    (void)glDstAlpha;
    (void)glEqRGB;
    (void)glEqAlpha;
}

//------------------------------------------------------------------------------------
// Functions Definition - rlgl initialization
//------------------------------------------------------------------------------------
void rlglInit(int width, int height)
{
    // The hardware enforces us to align the framebuffer to 32 bytes, so we need to allocate a
    // buffer for the FIFO
    rlgxFifoBuffer = memalign(32, RLGX_FIFO_SIZE);
    memset(rlgxFifoBuffer, 0, RLGX_FIFO_SIZE);
    DCFlushRange(rlgxFifoBuffer, RLGX_FIFO_SIZE);
    GX_Init(rlgxFifoBuffer, RLGX_FIFO_SIZE);

    GXRModeObj* videoMode = rlgxGetVideoMode();

    GX_SetCopyClear(rlgxClearColor, GX_MAX_Z24);
    GX_SetViewport(0.0f, 0.0f, (f32)videoMode->fbWidth, (f32)videoMode->efbHeight, 0.0f, 1.0f);

    f32 yscale = GX_GetYScaleFactor(videoMode->efbHeight, videoMode->xfbHeight);
    u32 xfbHeight = GX_SetDispCopyYScale(yscale);
    GX_SetScissor(0, 0, videoMode->fbWidth, videoMode->efbHeight);
    GX_SetDispCopySrc(0, 0, videoMode->fbWidth, videoMode->efbHeight);
    GX_SetDispCopyDst(videoMode->fbWidth, xfbHeight);
    // Use a sharp 3-tap deflicker filter on interlaced TVs (PAL 576i/528i, NTSC 480i)
    // and disable vertical filtering completely on progressive (480p) displays
    bool isInterlaced = ((videoMode->viTVMode & 3) == VI_INTERLACE);
    u8 sharpDeflicker[7] = {0, 0, 21, 22, 21, 0, 0};
    GX_SetCopyFilter(videoMode->aa, videoMode->sample_pattern,
                     isInterlaced ? GX_TRUE : GX_FALSE,
                     isInterlaced ? sharpDeflicker : videoMode->vfilter);
    GX_SetFieldMode(videoMode->field_rendering,
                    (videoMode->viHeight == 2 * videoMode->xfbHeight) ? GX_ENABLE : GX_DISABLE);

    if (videoMode->aa)
        GX_SetPixelFmt(GX_PF_RGB565_Z16, GX_ZC_LINEAR);
    else
        GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);

    GX_SetDispCopyGamma(GX_GM_1_0);

    GX_ClearVtxDesc();
    GX_InvVtxCache();
    GX_InvalidateTexAll();

    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);

    GX_SetNumChans(1);
    GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE,
                   GX_AF_NONE);

    GX_SetNumTexGens(0);
    GX_SetNumTevStages(1);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);

    GX_SetZMode(GX_FALSE, GX_LEQUAL, GX_TRUE);
    GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GX_SetColorUpdate(true);
    GX_SetAlphaUpdate(true);
    GX_SetCullMode(GX_CULL_NONE);

    memset(&RLGX, 0, sizeof(RLGX));
    RLGX.fbWidth = (width > 0) ? width : (int)videoMode->fbWidth;
    RLGX.fbHeight = (height > 0) ? height : (int)videoMode->efbHeight;
    RLGX.cullNear = RL_CULL_DISTANCE_NEAR;
    RLGX.cullFar = RL_CULL_DISTANCE_FAR;

    RLGX.modelview = rlgxMatrixIdentity();
    RLGX.projection = rlgxMatrixIdentity();
    RLGX.transform = rlgxMatrixIdentity();
    RLGX.currentMatrixMode = RL_MODELVIEW;
    RLGX.currentMatrix = &RLGX.modelview;

    RLGX.colorr = 255;
    RLGX.colorg = 255;
    RLGX.colorb = 255;
    RLGX.colora = 255;

    RLGX.depthTest = false;
    RLGX.depthMask = true;
    RLGX.cullEnabled = false;
    RLGX.cullMode = RL_CULL_FACE_BACK;
    RLGX.blendEnabled = true;
    RLGX.blendMode = RL_BLEND_ALPHA;
    RLGX.scissorW = RLGX.fbWidth;
    RLGX.scissorH = RLGX.fbHeight;

    // Create default White texture
    unsigned char whitePixel[4] = {255, 255, 255, 255};
    RLGX.defaultTextureId =
        rlLoadTexture(whitePixel, 1, 1, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    RLGX.currentTextureId = RLGX.defaultTextureId;

    RLGX.defaultBatch =
        rlLoadRenderBatch(RL_DEFAULT_BATCH_BUFFERS, RL_DEFAULT_BATCH_BUFFER_ELEMENTS);
    RLGX.currentBatch = &RLGX.defaultBatch;
}

void rlglClose(void)
{
    rlUnloadRenderBatch(RLGX.defaultBatch);
    RLGX.currentBatch = NULL;

    if (RLGX.defaultTextureId > 0)
    {
        rlUnloadTexture(RLGX.defaultTextureId);
        RLGX.defaultTextureId = 0;
    }

    if (rlgxFifoBuffer != NULL)
    {
        GX_DrawDone();
        GX_AbortFrame();
        free(rlgxFifoBuffer);
        rlgxFifoBuffer = NULL;
    }
}

void rlLoadExtensions(void* loader) { (void)loader; }

void* rlGetProcAddress(const char* procName)
{
    (void)procName;
    return NULL;
}

int rlGetVersion(void) { return 0; }

void rlSetFramebufferWidth(int width) { RLGX.fbWidth = width; }

int rlGetFramebufferWidth(void) { return RLGX.fbWidth; }

void rlSetFramebufferHeight(int height) { RLGX.fbHeight = height; }

int rlGetFramebufferHeight(void) { return RLGX.fbHeight; }

unsigned int rlGetTextureIdDefault(void) { return RLGX.defaultTextureId; }

unsigned int rlGetShaderIdDefault(void) { return 0; }

int* rlGetShaderLocsDefault(void) { return rlgxDefaultShaderLocs; }

//------------------------------------------------------------------------------------
// Functions Definition - Render batch management
//------------------------------------------------------------------------------------
rlRenderBatch rlLoadRenderBatch(int numBuffers, int bufferElements)
{
    rlRenderBatch batch = {0};
    batch.vertexBuffer = (rlVertexBuffer*)RL_CALLOC(numBuffers, sizeof(rlVertexBuffer));

    for (int i = 0; i < numBuffers; i++)
    {
        batch.vertexBuffer[i].elementCount = bufferElements;
        batch.vertexBuffer[i].vertices = (float*)RL_CALLOC(bufferElements * 3 * 4, sizeof(float));
        batch.vertexBuffer[i].texcoords = (float*)RL_CALLOC(bufferElements * 2 * 4, sizeof(float));
        batch.vertexBuffer[i].normals = (float*)RL_CALLOC(bufferElements * 3 * 4, sizeof(float));
        batch.vertexBuffer[i].colors =
            (unsigned char*)RL_CALLOC(bufferElements * 4 * 4, sizeof(unsigned char));
        batch.vertexBuffer[i].indices =
            NULL;  // GX does support GL_QUADS natively without an index buffer
    }

    batch.draws = (rlDrawCall*)RL_CALLOC(RL_DEFAULT_BATCH_DRAWCALLS, sizeof(rlDrawCall));

    for (int i = 0; i < RL_DEFAULT_BATCH_DRAWCALLS; i++)
    {
        batch.draws[i].mode = RL_QUADS;
        batch.draws[i].vertexCount = 0;
        batch.draws[i].vertexAlignment = 0;
        batch.draws[i].textureId = RLGX.defaultTextureId;
    }

    batch.bufferCount = numBuffers;
    batch.currentBuffer = 0;
    batch.drawCounter = 1;
    batch.currentDepth = -0.99f;
    RLGX.vertexCounter = 0;

    return batch;
}

void rlUnloadRenderBatch(rlRenderBatch batch)
{
    if (batch.vertexBuffer != NULL)
    {
        for (int i = 0; i < batch.bufferCount; i++)
        {
            RL_FREE(batch.vertexBuffer[i].vertices);
            RL_FREE(batch.vertexBuffer[i].texcoords);
            RL_FREE(batch.vertexBuffer[i].normals);
            RL_FREE(batch.vertexBuffer[i].colors);
        }
        RL_FREE(batch.vertexBuffer);
    }

    if (batch.draws != NULL)
    {
        RL_FREE(batch.draws);
    }
}

void rlDrawRenderBatch(rlRenderBatch* batch)
{
    if (batch == NULL || batch->draws == NULL)
    {
        return;
    }

    if (RLGX.vertexCounter > 0)
    {
        rlgxApplyMatrices();
        rlgxSyncZMode();
        rlgxSyncBlendMode();
        rlgxSyncCullMode();

        rlVertexBuffer* vb = &batch->vertexBuffer[batch->currentBuffer];
        int vertexOffset = 0;

        for (int i = 0; i < batch->drawCounter; i++)
        {
            int rawCount = batch->draws[i].vertexCount;
            int count = rawCount;
            u8 gxPrim = GX_QUADS;

            if (batch->draws[i].mode == RL_LINES)
            {
                gxPrim = GX_LINES;
                count -= (count % 2);
            }
            else if (batch->draws[i].mode == RL_TRIANGLES)
            {
                gxPrim = GX_TRIANGLES;
                count -= (count % 3);
            }
            else
            {
                gxPrim = GX_QUADS;
                count -= (count % 4);
            }

            if (count > 0)
            {
                RlgxTexture* tex = rlgxGetTexture(batch->draws[i].textureId);

                GX_ClearVtxDesc();
                GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
                GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);

                if (tex != NULL)
                {
                    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
                    GX_LoadTexObj(&tex->obj, GX_TEXMAP0);
                    GX_SetNumTexGens(1);
                    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
                    GX_SetNumTevStages(1);
                    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
                    GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
                }
                else
                {
                    GX_SetNumTexGens(0);
                    GX_SetNumTevStages(1);
                    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
                    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
                }

                GX_Begin(gxPrim, GX_VTXFMT0, (u16)count);
                for (int v = 0; v < count; v++)
                {
                    int idx = vertexOffset + v;
                    GX_Position3f32(vb->vertices[3 * idx], vb->vertices[3 * idx + 1],
                                    vb->vertices[3 * idx + 2]);
                    GX_Color4u8(vb->colors[4 * idx], vb->colors[4 * idx + 1],
                                vb->colors[4 * idx + 2], vb->colors[4 * idx + 3]);
                    if (tex != NULL)
                    {
                        GX_TexCoord2f32(vb->texcoords[2 * idx], vb->texcoords[2 * idx + 1]);
                    }
                }
                GX_End();
            }

            vertexOffset += rawCount + batch->draws[i].vertexAlignment;
        }
    }

    // Clean up batch for next usage
    RLGX.vertexCounter = 0;
    batch->currentDepth = -0.99f;
    for (int i = 0; i < RL_DEFAULT_BATCH_DRAWCALLS; i++)
    {
        batch->draws[i].mode = RL_QUADS;
        batch->draws[i].vertexCount = 0;
        batch->draws[i].vertexAlignment = 0;
        batch->draws[i].textureId = RLGX.defaultTextureId;
    }
    batch->drawCounter = 1;
    batch->currentBuffer = (batch->currentBuffer + 1) % batch->bufferCount;
}

void rlSetRenderBatchActive(rlRenderBatch* batch)
{
    rlDrawRenderBatch(RLGX.currentBatch);
    RLGX.currentBatch = (batch != NULL) ? batch : &RLGX.defaultBatch;
}

void rlDrawRenderBatchActive(void) { rlDrawRenderBatch(RLGX.currentBatch); }

bool rlCheckRenderBatchLimit(int vCount)
{
    if (RLGX.currentBatch == NULL)
    {
        return false;
    }

    int maxVerts =
        RLGX.currentBatch->vertexBuffer[RLGX.currentBatch->currentBuffer].elementCount * 4;

    if ((RLGX.vertexCounter + vCount) >= maxVerts)
    {
        int currentMode = RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1].mode;
        unsigned int currentTex =
            RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1].textureId;
        rlDrawRenderBatch(RLGX.currentBatch);
        RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1].mode = currentMode;
        RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1].textureId = currentTex;
        return true;
    }
    return false;
}

void rlSetTexture(unsigned int id)
{
    if (RLGX.currentBatch == NULL)
    {
        return;
    }

    if (id == 0)
    {
        RLGX.currentTextureId = RLGX.defaultTextureId;
        return;
    }

    RLGX.currentTextureId = id;
    rlDrawCall* draw = &RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1];

    if (draw->textureId != id)
    {
        if (draw->vertexCount > 0)
        {
            int prevMode = draw->mode;
            RLGX.currentBatch->drawCounter++;
            if (RLGX.currentBatch->drawCounter >= RL_DEFAULT_BATCH_DRAWCALLS)
            {
                rlDrawRenderBatch(RLGX.currentBatch);
            }
            draw = &RLGX.currentBatch->draws[RLGX.currentBatch->drawCounter - 1];
            draw->mode = prevMode;
        }
        draw->textureId = id;
        draw->vertexCount = 0;
        draw->vertexAlignment = 0;
    }
}

//------------------------------------------------------------------------------------
// Functions Definition - Vertex buffers management
//------------------------------------------------------------------------------------
unsigned int rlLoadVertexArray(void) { return ++RLGX.vaoCounter; }

unsigned int rlLoadVertexBuffer(const void* buffer, int size, bool dynamic)
{
    (void)dynamic;

    if (size <= 0)
    {
        return 0;
    }

    int slot = -1;
    for (int i = 0; i < RLGX_MAX_BUFFERS; i++)
    {
        if (!rlgxBuffers[i].used)
        {
            slot = i;
            break;
        }
    }

    if (slot < 0)
    {
        TRACELOG(LOG_ERROR, "RLGX: No free vertex buffer slots (RLGX_MAX_BUFFERS)");
        return 0;
    }

    size_t alignedSize = ((size_t)size + 31) & ~31;
    void* dst = memalign(32, alignedSize);

    if (dst == NULL)
    {
        TRACELOG(LOG_ERROR, "RLGX: Failed to allocate vertex buffer (%d bytes)", size);
        return 0;
    }

    if (buffer != NULL)
    {
        memcpy(dst, buffer, size);
    }
    else
    {
        memset(dst, 0, size);
    }

    DCFlushRange(dst, alignedSize);

    rlgxBuffers[slot].used = true;
    rlgxBuffers[slot].data = dst;
    rlgxBuffers[slot].size = alignedSize;

    return (unsigned int)(slot + 1);
}

unsigned int rlLoadVertexBufferElement(const void* buffer, int size, bool dynamic)
{
    return rlLoadVertexBuffer(buffer, size, dynamic);
}

void rlUpdateVertexBuffer(unsigned int bufferId, const void* data, int dataSize, int offset)
{
    RlgxBuffer* buf = rlgxGetBuffer(bufferId);
    if (buf == NULL || data == NULL || dataSize <= 0 || offset < 0 ||
        offset + dataSize > (int)buf->size)
    {
        TRACELOG(LOG_ERROR, "RLGX: Invalid parameters for rlUpdateVertexBuffer");
        return;
    }

    memcpy((char*)buf->data + offset, data, dataSize);
    DCFlushRange((char*)buf->data + offset, dataSize);
}

void rlUpdateVertexBufferElements(unsigned int id, const void* data, int dataSize, int offset)
{
    rlUpdateVertexBuffer(id, data, dataSize, offset);
}

void rlUnloadVertexArray(unsigned int vaoId) { (void)vaoId; }

void rlUnloadVertexBuffer(unsigned int vboId)
{
    if (vboId == 0) return;

    RlgxBuffer* buf = rlgxGetBuffer(vboId);
    if (buf == NULL)
    {
        TRACELOG(LOG_WARNING, "RLGX: Invalid vertex buffer ID (%u)", vboId);
        return;
    }

    if (buf->data != NULL)
    {
        free(buf->data);
    }

    memset(buf, 0, sizeof(RlgxBuffer));
}

void rlSetVertexAttribute(unsigned int index, int compSize, int type, bool normalized, int stride,
                          int offset)
{
    (void)compSize;
    (void)type;
    (void)normalized;
    (void)stride;
    (void)offset;
    if (index < 10) RLGX.attribVbo[index] = RLGX.activeVboId;
}

void rlSetVertexAttributeDivisor(unsigned int index, int divisor)
{
    (void)index;
    (void)divisor;
}

void rlSetVertexAttributeDefault(int locIndex, const void* value, int attribType, int count)
{
    (void)locIndex;
    (void)value;
    (void)attribType;
    (void)count;
}

static void rlgxApplyMatricesEx(Matrix mv)
{
    Matrix saved = RLGX.modelview;
    RLGX.modelview = mv;
    rlgxApplyMatrices();
    RLGX.modelview = saved;
}

// Thank you AI im not that smart
static void rlgxDrawMeshArrays(int offset, int count, const unsigned short* indices)
{
    if (count <= 0) return;
    RlgxBuffer* posBuf = rlgxGetBuffer(RLGX.attribVbo[RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION]);
    if (posBuf == NULL) return;
    RlgxBuffer* texBuf = rlgxGetBuffer(RLGX.attribVbo[RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD]);
    RlgxBuffer* clrBuf = rlgxGetBuffer(RLGX.attribVbo[RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR]);
    RlgxTexture* tex = (texBuf != NULL) ? rlgxGetTexture(RLGX.boundTextureId) : NULL;
    Matrix mv = RLGX.transformRequired ? rlgxMatrixMultiply(RLGX.modelview, RLGX.transform)
                                       : RLGX.modelview;
    rlgxApplyMatricesEx(mv);
    rlgxSyncZMode();
    rlgxSyncBlendMode();
    rlgxSyncCullMode();
    GX_InvVtxCache();
    GX_ClearVtxDesc();
    GX_SetArray(GX_VA_POS, posBuf->data, 3 * sizeof(float));
    GX_SetVtxDesc(GX_VA_POS, GX_INDEX16);
    if (clrBuf != NULL)
    {
        GX_SetArray(GX_VA_CLR0, clrBuf->data, 4);
        GX_SetVtxDesc(GX_VA_CLR0, GX_INDEX16);
        GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE,
                       GX_AF_NONE);
    }
    else
    {
        GXColor matColor = {RLGX.colorr, RLGX.colorg, RLGX.colorb, RLGX.colora};
        GX_SetChanMatColor(GX_COLOR0A0, matColor);
        GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHTNULL, GX_DF_NONE,
                       GX_AF_NONE);
    }
    if (tex != NULL)
    {
        GX_SetArray(GX_VA_TEX0, texBuf->data, 2 * sizeof(float));
        GX_SetVtxDesc(GX_VA_TEX0, GX_INDEX16);
        GX_LoadTexObj(&tex->obj, GX_TEXMAP0);
        GX_SetNumTexGens(1);
        GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
        GX_SetNumTevStages(1);
        GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    }
    else
    {
        GX_SetNumTexGens(0);
        GX_SetNumTevStages(1);
        GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
        GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    }

    int remaining = count - (count % 3);
    int base = offset;
    while (remaining > 0)
    {
        int chunk = (remaining > 65532) ? 65532 : remaining;
        GX_Begin(GX_TRIANGLES, GX_VTXFMT0, (u16)chunk);
        for (int i = 0; i < chunk; i++)
        {
            u16 idx = (indices != NULL) ? indices[base + i] : (u16)(base + i);
            GX_Position1x16(idx);
            if (clrBuf != NULL) GX_Color1x16(idx);
            if (tex != NULL) GX_TexCoord1x16(idx);
        }
        GX_End();
        base += chunk;
        remaining -= chunk;
    }

    if (clrBuf == NULL)
    {
        GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE,
                       GX_AF_NONE);
    }
}

void rlDrawVertexArray(int offset, int count) { rlgxDrawMeshArrays(offset, count, NULL); }

void rlDrawVertexArrayElements(int offset, int count, const void* buffer)
{
    const unsigned short* indices = (const unsigned short*)buffer;

    if (indices == NULL)
    {
        RlgxBuffer* ebo = rlgxGetBuffer(RLGX.activeEboId);
        if (ebo != NULL) indices = (const unsigned short*)ebo->data;
    }

    rlgxDrawMeshArrays(offset, count, indices);
}

void rlDrawVertexArrayInstanced(int offset, int count, int instances)
{
    (void)offset;
    (void)count;
    (void)instances;
}

void rlDrawVertexArrayElementsInstanced(int offset, int count, const void* buffer, int instances)
{
    (void)offset;
    (void)count;
    (void)buffer;
    (void)instances;
}

//------------------------------------------------------------------------------------
// Functions Definition - Textures management
//------------------------------------------------------------------------------------
static void rlgxSwizzleI8(u8* dst, const void* data, int width, int height, int paddedW,
                          int paddedH)
{
    const u8* src = (const u8*)data;
    u8* out = dst;
    for (int y = 0; y < paddedH; y += 4)
    {
        for (int x = 0; x < paddedW; x += 8)
        {
            for (int ty = 0; ty < 4; ty++)
            {
                for (int tx = 0; tx < 8; tx++)
                {
                    int px = x + tx;
                    int py = y + ty;
                    *out++ = (px < width && py < height) ? src[py * width + px] : 0;
                }
            }
        }
    }
}

static void rlgxSwizzleIA8(u8* dst, const void* data, int width, int height, int paddedW,
                           int paddedH)
{
    const u8* src = (const u8*)data;
    u8* out = dst;
    for (int y = 0; y < paddedH; y += 4)
    {
        for (int x = 0; x < paddedW; x += 4)
        {
            for (int ty = 0; ty < 4; ty++)
            {
                for (int tx = 0; tx < 4; tx++)
                {
                    int px = x + tx;
                    int py = y + ty;
                    if (px < width && py < height)
                    {
                        int sidx = (py * width + px) * 2;
                        *out++ = src[sidx + 1];  // Alpha
                        *out++ = src[sidx + 0];  // Intensity (Gray)
                    }
                    else
                    {
                        *out++ = 0;
                        *out++ = 0;
                    }
                }
            }
        }
    }
}

static void rlgxSwizzleRGB565(u8* dst, const void* data, int width, int height, int paddedW,
                              int paddedH)
{
    const u16* src16 = (const u16*)data;
    u16* out16 = (u16*)dst;
    for (int y = 0; y < paddedH; y += 4)
    {
        for (int x = 0; x < paddedW; x += 4)
        {
            for (int ty = 0; ty < 4; ty++)
            {
                for (int tx = 0; tx < 4; tx++)
                {
                    int px = x + tx;
                    int py = y + ty;
                    *out16++ = (px < width && py < height) ? src16[py * width + px] : 0;
                }
            }
        }
    }
}

static void rlgxSwizzleRGB5A3(u8* dst, const void* data, int width, int height, int paddedW,
                              int paddedH, int format)
{
    const u16* src16 = (const u16*)data;
    u16* out16 = (u16*)dst;
    for (int y = 0; y < paddedH; y += 4)
    {
        for (int x = 0; x < paddedW; x += 4)
        {
            for (int ty = 0; ty < 4; ty++)
            {
                for (int tx = 0; tx < 4; tx++)
                {
                    int px = x + tx;
                    int py = y + ty;
                    u16 gxPx = 0;

                    if (px < width && py < height)
                    {
                        u16 p = src16[py * width + px];
                        if (format == RL_PIXELFORMAT_UNCOMPRESSED_R5G5B5A1)
                        {
                            u16 r5 = (p >> 11) & 0x1F;
                            u16 g5 = (p >> 6) & 0x1F;
                            u16 b5 = (p >> 1) & 0x1F;
                            u16 a1 = p & 0x01;
                            gxPx = a1 ? (0x8000 | (r5 << 10) | (g5 << 5) | b5)
                                      : (((r5 >> 1) << 8) | ((g5 >> 1) << 4) | (b5 >> 1));
                        }
                        else  // R4G4B4A4
                        {
                            u16 r4 = (p >> 12) & 0x0F;
                            u16 g4 = (p >> 8) & 0x0F;
                            u16 b4 = (p >> 4) & 0x0F;
                            u16 a4 = p & 0x0F;
                            if (a4 == 0x0F)
                            {
                                u16 r5 = (r4 << 1) | (r4 >> 3);
                                u16 g5 = (g4 << 1) | (g4 >> 3);
                                u16 b5 = (b4 << 1) | (b4 >> 3);
                                gxPx = 0x8000 | (r5 << 10) | (g5 << 5) | b5;
                            }
                            else
                            {
                                gxPx = ((a4 >> 1) << 12) | (r4 << 8) | (g4 << 4) | b4;
                            }
                        }
                    }

                    *out16++ = gxPx;
                }
            }
        }
    }
}

static void rlgxSwizzleRGBA8(u8* dst, const void* data, int width, int height, int paddedW,
                             int paddedH, int format)
{
    const u8* src = (const u8*)data;
    int bpp = (format == RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8) ? 3 : 4;
    u8* out = dst;
    for (int y = 0; y < paddedH; y += 4)
    {
        for (int x = 0; x < paddedW; x += 4)
        {
            for (int ty = 0; ty < 4; ty++)
            {
                for (int tx = 0; tx < 4; tx++)
                {
                    int px = x + tx;
                    int py = y + ty;
                    if (px < width && py < height)
                    {
                        int sidx = (py * width + px) * bpp;
                        *out++ = (bpp == 4) ? src[sidx + 3] : 255;  // A
                        *out++ = src[sidx + 0];                     // R
                    }
                    else
                    {
                        *out++ = 0;
                        *out++ = 0;
                    }
                }
            }
            for (int ty = 0; ty < 4; ty++)
            {
                for (int tx = 0; tx < 4; tx++)
                {
                    int px = x + tx;
                    int py = y + ty;
                    if (px < width && py < height)
                    {
                        int sidx = (py * width + px) * bpp;
                        *out++ = src[sidx + 1];  // G
                        *out++ = src[sidx + 2];  // B
                    }
                    else
                    {
                        *out++ = 0;
                        *out++ = 0;
                    }
                }
            }
        }
    }
}

unsigned int rlLoadTexture(const void* data, int width, int height, int format, int mipmapCount)
{
    (void)mipmapCount;

    if (width <= 0 || height <= 0)
    {
        return 0;
    }

    int slot = -1;

    for (int i = 0; i < RLGX_MAX_TEXTURES; i++)
    {
        if (!rlgxTextures[i].used)
        {
            slot = i;
            break;
        }
    }

    if (slot < 0)
    {
        TRACELOG(LOG_ERROR, "Failed to allocate texture slot, no free slots available");
        return 0;
    }

    int paddedW = (width + 3) & ~3;
    int paddedH = (height + 3) & ~3;
    u8 gxFormat = GX_TF_RGBA8;
    size_t bufSize = 0;

    switch (format)
    {
        case RL_PIXELFORMAT_UNCOMPRESSED_GRAYSCALE:
            gxFormat = GX_TF_I8;
            paddedW = (width + 7) & ~7;
            bufSize = (size_t)paddedW * paddedH;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA:
            gxFormat = GX_TF_IA8;
            bufSize = (size_t)paddedW * paddedH * 2;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R5G6B5:
            gxFormat = GX_TF_RGB565;
            bufSize = (size_t)paddedW * paddedH * 2;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R5G5B5A1:
        case RL_PIXELFORMAT_UNCOMPRESSED_R4G4B4A4:
            gxFormat = GX_TF_RGB5A3;
            bufSize = (size_t)paddedW * paddedH * 2;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8:
        case RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8:
            gxFormat = GX_TF_RGBA8;
            bufSize = (size_t)paddedW * paddedH * 4;
            break;
        default:
            TRACELOG(LOG_ERROR, "%d: Texture format not supported", format);
            return 0;
    }

    bufSize = (bufSize + 31) & ~31;
    u8* dst = (u8*)memalign(32, bufSize);
    if (!dst)
    {
        TRACELOG(LOG_ERROR, "Failed to allocate texture buffer");
        return 0;
    }

    if (data != NULL)
    {
        switch (gxFormat)
        {
            case GX_TF_I8:
                rlgxSwizzleI8(dst, data, width, height, paddedW, paddedH);
                break;
            case GX_TF_IA8:
                rlgxSwizzleIA8(dst, data, width, height, paddedW, paddedH);
                break;
            case GX_TF_RGB565:
                rlgxSwizzleRGB565(dst, data, width, height, paddedW, paddedH);
                break;
            case GX_TF_RGB5A3:
                rlgxSwizzleRGB5A3(dst, data, width, height, paddedW, paddedH, format);
                break;
            case GX_TF_RGBA8:
                rlgxSwizzleRGBA8(dst, data, width, height, paddedW, paddedH, format);
                break;
            default:
                break;
        }
    }
    else
    {
        memset(dst, 0, bufSize);
    }

    DCFlushRange(dst, bufSize);

    RlgxTexture* tex = &rlgxTextures[slot];
    tex->used = true;
    tex->data = dst;
    tex->width = width;
    tex->height = height;
    tex->gxFormat = gxFormat;
    tex->wrapS = GX_CLAMP;
    tex->wrapT = GX_CLAMP;
    tex->minFilter = GX_NEAR;
    tex->magFilter = GX_NEAR;
    tex->paddedH = paddedH;
    tex->paddedW = paddedW;
    tex->bufSize = bufSize;

    GX_InitTexObj(&tex->obj, tex->data, (u16)width, (u16)height, gxFormat, tex->wrapS, tex->wrapT,
                  GX_FALSE);
    GX_InitTexObjFilterMode(&tex->obj, tex->minFilter, tex->magFilter);
    GX_InvalidateTexAll();

    return (unsigned int)(slot + 1);
}

unsigned int rlLoadTextureDepth(int width, int height, bool useRenderBuffer)
{
    (void)width;
    (void)height;
    (void)useRenderBuffer;
    return 0;
}

unsigned int rlLoadTextureCubemap(const void* data, int size, int format, int mipmapCount)
{
    (void)data;
    (void)size;
    (void)format;
    (void)mipmapCount;
    return 0;
}

static void rlgxReadPixel(const void* data, int idx, int format, u8* r, u8* g, u8* b, u8* a)
{
    *r = *g = *b = 0;
    *a = 255;
    switch (format)
    {
        case RL_PIXELFORMAT_UNCOMPRESSED_GRAYSCALE:
        {
            u8 v = ((const u8*)data)[idx];
            *r = *g = *b = v;
            break;
        }
        case RL_PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA:
        {
            const u8* p = ((const u8*)data) + idx * 2;
            *r = *g = *b = p[0];
            *a = p[1];
            break;
        }
        case RL_PIXELFORMAT_UNCOMPRESSED_R5G6B5:
        {
            u16 p = ((const u16*)data)[idx];
            *r = (u8)(((p >> 11) & 0x1F) * 255 / 31);
            *g = (u8)(((p >> 5) & 0x3F) * 255 / 63);
            *b = (u8)((p & 0x1F) * 255 / 31);
            break;
        }
        case RL_PIXELFORMAT_UNCOMPRESSED_R5G5B5A1:
        {
            u16 p = ((const u16*)data)[idx];
            *r = (u8)(((p >> 11) & 0x1F) * 255 / 31);
            *g = (u8)(((p >> 6) & 0x1F) * 255 / 31);
            *b = (u8)(((p >> 1) & 0x1F) * 255 / 31);
            *a = (p & 1) ? 255 : 0;
            break;
        }
        case RL_PIXELFORMAT_UNCOMPRESSED_R4G4B4A4:
        {
            u16 p = ((const u16*)data)[idx];
            *r = (u8)(((p >> 12) & 0x0F) * 17);
            *g = (u8)(((p >> 8) & 0x0F) * 17);
            *b = (u8)(((p >> 4) & 0x0F) * 17);
            *a = (u8)((p & 0x0F) * 17);
            break;
        }
        case RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8:
        {
            const u8* p = ((const u8*)data) + idx * 3;
            *r = p[0];
            *g = p[1];
            *b = p[2];
            break;
        }
        case RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8:
        {
            const u8* p = ((const u8*)data) + idx * 4;
            *r = p[0];
            *g = p[1];
            *b = p[2];
            *a = p[3];
            break;
        }
        default:
            break;
    }
}

static void rlgxWriteTexel(RlgxTexture* tex, int dx, int dy, u8 r, u8 g, u8 b, u8 a)
{
    u8* base = (u8*)tex->data;

    switch (tex->gxFormat)
    {
        case GX_TF_I8:
        {
            int tilesPerRow = tex->paddedW >> 3;
            u8* tile = base + ((dy >> 2) * tilesPerRow + (dx >> 3)) * 32;
            tile[(dy & 3) * 8 + (dx & 7)] = r;
            break;
        }
        case GX_TF_IA8:
        {
            int tilesPerRow = tex->paddedW >> 2;
            u8* tile = base + ((dy >> 2) * tilesPerRow + (dx >> 2)) * 32;
            int idx = ((dy & 3) * 4 + (dx & 3)) * 2;
            tile[idx] = a;
            tile[idx + 1] = r;
            break;
        }
        case GX_TF_RGB565:
        {
            int tilesPerRow = tex->paddedW >> 2;
            u16* tile = (u16*)(base + ((dy >> 2) * tilesPerRow + (dx >> 2)) * 32);
            u16 p = (u16)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
            tile[(dy & 3) * 4 + (dx & 3)] = p;
            break;
        }
        case GX_TF_RGB5A3:
        {
            int tilesPerRow = tex->paddedW >> 2;
            u16* tile = (u16*)(base + ((dy >> 2) * tilesPerRow + (dx >> 2)) * 32);
            u16 p = (a >= 224)
                        ? (u16)(0x8000 | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3))
                        : (u16)(((a >> 5) << 12) | ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4));
            tile[(dy & 3) * 4 + (dx & 3)] = p;
            break;
        }
        case GX_TF_RGBA8:
        {
            int tilesPerRow = tex->paddedW >> 2;
            u8* tile = base + ((dy >> 2) * tilesPerRow + (dx >> 2)) * 64;
            int idx = ((dy & 3) * 4 + (dx & 3)) * 2;
            tile[idx] = a;
            tile[idx + 1] = r;
            tile[32 + idx] = g;
            tile[32 + idx + 1] = b;
            break;
        }
        default:
            break;
    }
}

void rlUpdateTexture(unsigned int id, int offsetX, int offsetY, int width, int height, int format,
                     const void* data)
{
    RlgxTexture* tex = rlgxGetTexture(id);
    if (tex == NULL || tex->data == NULL || data == NULL || width <= 0 || height <= 0) return;
    // Ruta rápida: actualización de la textura completa
    if (offsetX == 0 && offsetY == 0 && width == tex->width && height == tex->height)
    {
        switch (tex->gxFormat)
        {
            case GX_TF_I8:
                rlgxSwizzleI8((u8*)tex->data, data, width, height, tex->paddedW, tex->paddedH);
                break;
            case GX_TF_IA8:
                rlgxSwizzleIA8((u8*)tex->data, data, width, height, tex->paddedW, tex->paddedH);
                break;
            case GX_TF_RGB565:
                rlgxSwizzleRGB565((u8*)tex->data, data, width, height, tex->paddedW, tex->paddedH);
                break;
            case GX_TF_RGB5A3:
                rlgxSwizzleRGB5A3((u8*)tex->data, data, width, height, tex->paddedW, tex->paddedH,
                                  format);
                break;
            case GX_TF_RGBA8:
                rlgxSwizzleRGBA8((u8*)tex->data, data, width, height, tex->paddedW, tex->paddedH,
                                 format);
                break;
            default:
                break;
        }
    }
    else
    {
        for (int y = 0; y < height; y++)
        {
            int dy = offsetY + y;
            if (dy < 0 || dy >= tex->height) continue;
            for (int x = 0; x < width; x++)
            {
                int dx = offsetX + x;
                if (dx < 0 || dx >= tex->width) continue;
                u8 r, g, b, a;
                rlgxReadPixel(data, y * width + x, format, &r, &g, &b, &a);
                rlgxWriteTexel(tex, dx, dy, r, g, b, a);
            }
        }
    }
    DCFlushRange(tex->data, tex->bufSize);
    GX_InvalidateTexAll();
}

void rlGetGlTextureFormats(int format, unsigned int* glInternalFormat, unsigned int* glFormat,
                           unsigned int* glType)
{
    (void)format;
    if (glInternalFormat) *glInternalFormat = 0;
    if (glFormat) *glFormat = 0;
    if (glType) *glType = 0;
}

int rlGetPixelDataSize(int width, int height, int format)
{
    int dataSize = 0;
    int bpp = 0;

    switch (format)
    {
        case RL_PIXELFORMAT_UNCOMPRESSED_GRAYSCALE:
            bpp = 8;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA:
        case RL_PIXELFORMAT_UNCOMPRESSED_R5G6B5:
        case RL_PIXELFORMAT_UNCOMPRESSED_R5G5B5A1:
        case RL_PIXELFORMAT_UNCOMPRESSED_R4G4B4A4:
            bpp = 16;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8:
            bpp = 32;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8:
            bpp = 24;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R32:
            bpp = 32;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32:
            bpp = 32 * 3;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32:
            bpp = 32 * 4;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R16:
            bpp = 16;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16:
            bpp = 16 * 3;
            break;
        case RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16:
            bpp = 16 * 4;
            break;
        case RL_PIXELFORMAT_COMPRESSED_DXT1_RGB:
        case RL_PIXELFORMAT_COMPRESSED_DXT1_RGBA:
        case RL_PIXELFORMAT_COMPRESSED_ETC1_RGB:
        case RL_PIXELFORMAT_COMPRESSED_ETC2_RGB:
        case RL_PIXELFORMAT_COMPRESSED_PVRT_RGB:
        case RL_PIXELFORMAT_COMPRESSED_PVRT_RGBA:
            bpp = 4;
            break;
        case RL_PIXELFORMAT_COMPRESSED_DXT3_RGBA:
        case RL_PIXELFORMAT_COMPRESSED_DXT5_RGBA:
        case RL_PIXELFORMAT_COMPRESSED_ETC2_EAC_RGBA:
        case RL_PIXELFORMAT_COMPRESSED_ASTC_4x4_RGBA:
            bpp = 8;
            break;
        case RL_PIXELFORMAT_COMPRESSED_ASTC_8x8_RGBA:
            bpp = 2;
            break;
        default:
            break;
    }

    double bytesPerPixel = (double)bpp / 8.0;
    dataSize = (int)(bytesPerPixel * width * height);

    if (format >= RL_PIXELFORMAT_COMPRESSED_DXT1_RGB)
    {
        if ((format < RL_PIXELFORMAT_COMPRESSED_PVRT_RGB) && (dataSize < 8))
            dataSize = 8;
        else if ((format >= RL_PIXELFORMAT_COMPRESSED_PVRT_RGB) && (dataSize < 32))
            dataSize = 32;
    }

    return dataSize;
}

const char* rlGetPixelFormatName(unsigned int format)
{
    switch (format)
    {
        case RL_PIXELFORMAT_UNCOMPRESSED_GRAYSCALE:
            return "GRAYSCALE";
        case RL_PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA:
            return "GRAY_ALPHA";
        case RL_PIXELFORMAT_UNCOMPRESSED_R5G6B5:
            return "R5G6B5";
        case RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8:
            return "R8G8B8";
        case RL_PIXELFORMAT_UNCOMPRESSED_R5G5B5A1:
            return "R5G5B5A1";
        case RL_PIXELFORMAT_UNCOMPRESSED_R4G4B4A4:
            return "R4G4B4A4";
        case RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8:
            return "R8G8B8A8";
        case RL_PIXELFORMAT_COMPRESSED_DXT1_RGB:
            return "DXT1_RGB";
        case RL_PIXELFORMAT_COMPRESSED_DXT1_RGBA:
            return "DXT1_RGBA";
        default:
            return "UNKNOWN";
    }
}

void rlUnloadTexture(unsigned int id)
{
    RlgxTexture* tex = rlgxGetTexture(id);
    if (tex == NULL)
    {
        TRACELOG(LOG_WARNING, "Texture not found");
        return;
    }

    if (tex->data != NULL)
    {
        free(tex->data);
    }

    memset(tex, 0, sizeof(RlgxTexture));
    GX_InvalidateTexAll();
}

void rlGenTextureMipmaps(unsigned int id, int width, int height, int format, int* mipmaps)
{
    (void)id;
    (void)width;
    (void)height;
    (void)format;
    (void)mipmaps;
}

void* rlReadTexturePixels(unsigned int id, int width, int height, int format)
{
    (void)id;
    (void)width;
    (void)height;
    (void)format;
    return NULL;
}

unsigned char* rlReadScreenPixels(int width, int height)
{
    (void)width;
    (void)height;
    return NULL;
}

//------------------------------------------------------------------------------------
// Functions Definition - Framebuffer management (fbo)
//------------------------------------------------------------------------------------
unsigned int rlLoadFramebuffer(void)
{
    for (int i = 0; i < RLGX_MAX_FBOS; i++)
    {
        if (!rlgxFbos[i].used)
        {
            memset(&rlgxFbos[i], 0, sizeof(RlgxFramebuffer));
            rlgxFbos[i].used = true;
            return (unsigned int)(i + 1);
        }
    }
    TRACELOG(LOG_ERROR, "RLGX: No free framebuffer slots (RLGX_MAX_FBOS)");
    return 0;
}

void rlFramebufferAttach(unsigned int id, unsigned int texId, int attachType, int texType,
                         int mipLevel)
{
    (void)texType;
    (void)mipLevel;
    RlgxFramebuffer* fb = rlgxGetFbo(id);
    if (fb == NULL) return;
    if (attachType == RL_ATTACHMENT_COLOR_CHANNEL0)
        fb->colorTexId = texId;
    else if (attachType == RL_ATTACHMENT_DEPTH)
        fb->depthTexId = texId;
}

bool rlFramebufferComplete(unsigned int id)
{
    RlgxFramebuffer* fb = rlgxGetFbo(id);
    return (fb != NULL && fb->colorTexId > 0);
}

void rlUnloadFramebuffer(unsigned int id)
{
    RlgxFramebuffer* fb = rlgxGetFbo(id);
    if (fb == NULL) return;
    if (RLGX.activeFboId == id)
    {
        RLGX.activeFboId = 0;
        RLGX.fboRenderActive = false;
    }
    memset(fb, 0, sizeof(RlgxFramebuffer));
}

void rlCopyFramebuffer(int x, int y, int width, int height, int format, void* pixels)
{
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    (void)format;
    (void)pixels;
}

void rlResizeFramebuffer(int width, int height)
{
    (void)width;
    (void)height;
}

//------------------------------------------------------------------------------------
// Functions Definition - Shaders management
//------------------------------------------------------------------------------------
unsigned int rlLoadShader(const char* code, int type)
{
    (void)code;
    (void)type;
    return 0;
}

unsigned int rlLoadShaderProgram(const char* vsCode, const char* fsCode)
{
    (void)vsCode;
    (void)fsCode;
    return 0;
}

unsigned int rlLoadShaderProgramEx(unsigned int vsId, unsigned int fsId)
{
    (void)vsId;
    (void)fsId;
    return 0;
}

unsigned int rlLoadShaderProgramCompute(unsigned int csId)
{
    (void)csId;
    return 0;
}

void rlUnloadShader(unsigned int id) { (void)id; }

void rlUnloadShaderProgram(unsigned int id) { (void)id; }

int rlGetLocationUniform(unsigned int id, const char* uniformName)
{
    (void)id;
    (void)uniformName;
    return -1;
}

int rlGetLocationAttrib(unsigned int id, const char* attribName)
{
    (void)id;
    (void)attribName;
    return -1;
}

void rlSetUniform(int locIndex, const void* value, int uniformType, int count)
{
    (void)locIndex;
    (void)value;
    (void)uniformType;
    (void)count;
}

void rlSetUniformMatrix(int locIndex, Matrix mat)
{
    (void)locIndex;
    (void)mat;
}

void rlSetUniformMatrices(int locIndex, const Matrix* mat, int count)
{
    (void)locIndex;
    (void)mat;
    (void)count;
}

void rlSetUniformSampler(int locIndex, unsigned int textureId)
{
    (void)locIndex;
    (void)textureId;
}

void rlSetShader(unsigned int id, int* locs)
{
    (void)id;
    (void)locs;
}

//------------------------------------------------------------------------------------
// Functions Definition - Compute shader & SSBO management
//------------------------------------------------------------------------------------
void rlComputeShaderDispatch(unsigned int groupX, unsigned int groupY, unsigned int groupZ)
{
    (void)groupX;
    (void)groupY;
    (void)groupZ;
}

unsigned int rlLoadShaderBuffer(unsigned int size, const void* data, int usageHint)
{
    (void)size;
    (void)data;
    (void)usageHint;
    return 0;
}

void rlUnloadShaderBuffer(unsigned int ssboId) { (void)ssboId; }

void rlUpdateShaderBuffer(unsigned int id, const void* data, unsigned int dataSize,
                          unsigned int offset)
{
    (void)id;
    (void)data;
    (void)dataSize;
    (void)offset;
}

void rlBindShaderBuffer(unsigned int id, unsigned int index)
{
    (void)id;
    (void)index;
}

void rlReadShaderBuffer(unsigned int id, void* dest, unsigned int count, unsigned int offset)
{
    (void)id;
    (void)dest;
    (void)count;
    (void)offset;
}

void rlCopyShaderBuffer(unsigned int destId, unsigned int srcId, unsigned int destOffset,
                        unsigned int srcOffset, unsigned int count)
{
    (void)destId;
    (void)srcId;
    (void)destOffset;
    (void)srcOffset;
    (void)count;
}

unsigned int rlGetShaderBufferSize(unsigned int id)
{
    (void)id;
    return 0;
}

void rlBindImageTexture(unsigned int id, unsigned int index, int format, bool readonly)
{
    (void)id;
    (void)index;
    (void)format;
    (void)readonly;
}

//------------------------------------------------------------------------------------
// Functions Definition - Matrix state management
//------------------------------------------------------------------------------------
Matrix rlGetMatrixModelview(void) { return RLGX.modelview; }

Matrix rlGetMatrixProjection(void) { return RLGX.projection; }

Matrix rlGetMatrixTransform(void) { return RLGX.transform; }

Matrix rlGetMatrixProjectionStereo(int eye)
{
    (void)eye;
    return rlGetMatrixProjection();
}

Matrix rlGetMatrixViewOffsetStereo(int eye)
{
    (void)eye;
    return rlGetMatrixModelview();
}

void rlSetMatrixProjection(Matrix proj) { RLGX.projection = proj; }

void rlSetMatrixModelview(Matrix view) { RLGX.modelview = view; }

void rlSetMatrixProjectionStereo(Matrix right, Matrix left)
{
    (void)right;
    (void)left;
}

void rlSetMatrixViewOffsetStereo(Matrix right, Matrix left)
{
    (void)right;
    (void)left;
}

//------------------------------------------------------------------------------------
// Functions Definition - Quick and dirty cube/quad
//------------------------------------------------------------------------------------
void rlLoadDrawCube(void) {}

void rlLoadDrawQuad(void) {}

#endif  // RLGL_IMPLEMENTATION
