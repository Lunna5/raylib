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

static int rlgxDefaultShaderLocs[RL_MAX_SHADER_LOCATIONS] = {0};

// Now the GPU + CPU can work in parallel, so we can start drawing the next frame while the previous
// is being rendered
#define RLGX_FIFO_SIZE (256 * 1024)

static void* rlgxFifoBuffer = NULL;
static GXColor rlgxClearColor = {0, 0, 0, 255};

//------------------------------------------------------------------------------------
// Functions Definition - Matrix operations
//------------------------------------------------------------------------------------
void rlMatrixMode(int mode) { (void)mode; }

void rlPushMatrix(void) {}

void rlPopMatrix(void) {}

void rlLoadIdentity(void) {}

void rlTranslatef(float x, float y, float z)
{
    (void)x;
    (void)y;
    (void)z;
}

void rlRotatef(float angle, float x, float y, float z)
{
    (void)angle;
    (void)x;
    (void)y;
    (void)z;
}

void rlScalef(float x, float y, float z)
{
    (void)x;
    (void)y;
    (void)z;
}

void rlMultMatrixf(const float* matf) { (void)matf; }

void rlFrustum(float left, float right, float bottom, float top, float znear, float zfar)
{
    (void)left;
    (void)right;
    (void)bottom;
    (void)top;
    (void)znear;
    (void)zfar;
}

void rlOrtho(float left, float right, float bottom, float top, float znear, float zfar)
{
    (void)left;
    (void)right;
    (void)bottom;
    (void)top;
    (void)znear;
    (void)zfar;
}

void rlViewport(int x, int y, int width, int height)
{
    (void)x;
    (void)y;
    (void)width;
    (void)height;
}

void rlSetClipPlanes(float nearPlane, float farPlane)
{
    (void)nearPlane;
    (void)farPlane;
}

float rlGetCullDistanceNear(void) { return RL_CULL_DISTANCE_NEAR; }

float rlGetCullDistanceFar(void) { return RL_CULL_DISTANCE_FAR; }

//------------------------------------------------------------------------------------
// Functions Definition - Vertex level operations
//------------------------------------------------------------------------------------
void rlBegin(int mode) { (void)mode; }

void rlEnd(void) {}

void rlVertex2i(int x, int y)
{
    (void)x;
    (void)y;
}

void rlVertex2f(float x, float y)
{
    (void)x;
    (void)y;
}

void rlVertex3f(float x, float y, float z)
{
    (void)x;
    (void)y;
    (void)z;
}

void rlTexCoord2f(float x, float y)
{
    (void)x;
    (void)y;
}

void rlNormal3f(float x, float y, float z)
{
    (void)x;
    (void)y;
    (void)z;
}

void rlColor4ub(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    (void)r;
    (void)g;
    (void)b;
    (void)a;
}

void rlColor3f(float x, float y, float z)
{
    (void)x;
    (void)y;
    (void)z;
}

void rlColor4f(float x, float y, float z, float w)
{
    (void)x;
    (void)y;
    (void)z;
    (void)w;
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

void rlEnableVertexBuffer(unsigned int id) { (void)id; }

void rlDisableVertexBuffer(void) {}

void rlEnableVertexBufferElement(unsigned int id) { (void)id; }

void rlDisableVertexBufferElement(void) {}

void rlEnableVertexAttribute(unsigned int index) { (void)index; }

void rlDisableVertexAttribute(unsigned int index) { (void)index; }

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

void rlEnableTexture(unsigned int id) { (void)id; }

void rlDisableTexture(void) {}

void rlEnableTextureCubemap(unsigned int id) { (void)id; }

void rlDisableTextureCubemap(void) {}

void rlTextureParameters(unsigned int id, int param, int value)
{
    (void)id;
    (void)param;
    (void)value;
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
void rlEnableFramebuffer(unsigned int id) { (void)id; }

void rlDisableFramebuffer(void) {}

unsigned int rlGetActiveFramebuffer(void) { return 0; }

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
void rlEnableColorBlend(void) {}

void rlDisableColorBlend(void) {}

void rlEnableDepthTest(void) {}

void rlDisableDepthTest(void) {}

void rlEnableDepthMask(void) {}

void rlDisableDepthMask(void) {}

void rlEnableBackfaceCulling(void) {}

void rlDisableBackfaceCulling(void) {}

void rlColorMask(bool r, bool g, bool b, bool a)
{
    (void)r;
    (void)g;
    (void)b;
    (void)a;
}

void rlSetCullFace(int mode) { (void)mode; }

void rlEnableScissorTest(void) {}

void rlDisableScissorTest(void) {}

void rlScissor(int x, int y, int width, int height)
{
    (void)x;
    (void)y;
    (void)width;
    (void)height;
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

void rlClearScreenBuffers(void) {}

void rlCheckErrors(void) {}

void rlSetBlendMode(int mode) { (void)mode; }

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

    GXRModeObj* videoMode = VIDEO_GetPreferredMode(NULL);

    GX_SetCopyClear(rlgxClearColor, GX_MAX_Z24);
    GX_SetViewport(0.0f, 0.0f, (f32)videoMode->fbWidth, (f32)videoMode->efbHeight, 0.0f, 1.0f);

    f32 yscale = GX_GetYScaleFactor(videoMode->efbHeight, videoMode->xfbHeight);
    u32 xfbHeight = GX_SetDispCopyYScale(yscale);
    GX_SetScissor(0, 0, videoMode->fbWidth, videoMode->efbHeight);
    GX_SetDispCopySrc(0, 0, videoMode->fbWidth, videoMode->efbHeight);
    GX_SetDispCopyDst(videoMode->fbWidth, xfbHeight);
    GX_SetCopyFilter(videoMode->aa, videoMode->sample_pattern, GX_TRUE, videoMode->vfilter);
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

    (void)width;
    (void)height;
}

void rlglClose(void)
{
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

void rlSetFramebufferWidth(int width) { (void)width; }

int rlGetFramebufferWidth(void) { return 0; }

void rlSetFramebufferHeight(int height) { (void)height; }

int rlGetFramebufferHeight(void) { return 0; }

unsigned int rlGetTextureIdDefault(void) { return 0; }

unsigned int rlGetShaderIdDefault(void) { return 0; }

int* rlGetShaderLocsDefault(void) { return rlgxDefaultShaderLocs; }

//------------------------------------------------------------------------------------
// Functions Definition - Render batch management
//------------------------------------------------------------------------------------
rlRenderBatch rlLoadRenderBatch(int numBuffers, int bufferElements)
{
    (void)numBuffers;
    (void)bufferElements;
    rlRenderBatch batch = {0};
    return batch;
}

void rlUnloadRenderBatch(rlRenderBatch batch) { (void)batch; }

void rlDrawRenderBatch(rlRenderBatch* batch) { (void)batch; }

void rlSetRenderBatchActive(rlRenderBatch* batch) { (void)batch; }

void rlDrawRenderBatchActive(void) {}

bool rlCheckRenderBatchLimit(int vCount)
{
    (void)vCount;
    return false;
}

void rlSetTexture(unsigned int id) { (void)id; }

//------------------------------------------------------------------------------------
// Functions Definition - Vertex buffers management
//------------------------------------------------------------------------------------
unsigned int rlLoadVertexArray(void) { return 0; }

unsigned int rlLoadVertexBuffer(const void* buffer, int size, bool dynamic)
{
    (void)buffer;
    (void)size;
    (void)dynamic;
    return 0;
}

unsigned int rlLoadVertexBufferElement(const void* buffer, int size, bool dynamic)
{
    (void)buffer;
    (void)size;
    (void)dynamic;
    return 0;
}

void rlUpdateVertexBuffer(unsigned int bufferId, const void* data, int dataSize, int offset)
{
    (void)bufferId;
    (void)data;
    (void)dataSize;
    (void)offset;
}

void rlUpdateVertexBufferElements(unsigned int id, const void* data, int dataSize, int offset)
{
    (void)id;
    (void)data;
    (void)dataSize;
    (void)offset;
}

void rlUnloadVertexArray(unsigned int vaoId) { (void)vaoId; }

void rlUnloadVertexBuffer(unsigned int vboId) { (void)vboId; }

void rlSetVertexAttribute(unsigned int index, int compSize, int type, bool normalized, int stride,
                          int offset)
{
    (void)index;
    (void)compSize;
    (void)type;
    (void)normalized;
    (void)stride;
    (void)offset;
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

void rlDrawVertexArray(int offset, int count)
{
    (void)offset;
    (void)count;
}

void rlDrawVertexArrayElements(int offset, int count, const void* buffer)
{
    (void)offset;
    (void)count;
    (void)buffer;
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
unsigned int rlLoadTexture(const void* data, int width, int height, int format, int mipmapCount)
{
    (void)data;
    (void)width;
    (void)height;
    (void)format;
    (void)mipmapCount;
    return 0;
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

void rlUpdateTexture(unsigned int id, int offsetX, int offsetY, int width, int height, int format,
                     const void* data)
{
    (void)id;
    (void)offsetX;
    (void)offsetY;
    (void)width;
    (void)height;
    (void)format;
    (void)data;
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

void rlUnloadTexture(unsigned int id) { (void)id; }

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
unsigned int rlLoadFramebuffer(void) { return 0; }

void rlFramebufferAttach(unsigned int id, unsigned int texId, int attachType, int texType,
                         int mipLevel)
{
    (void)id;
    (void)texId;
    (void)attachType;
    (void)texType;
    (void)mipLevel;
}

bool rlFramebufferComplete(unsigned int id)
{
    (void)id;
    return false;
}

void rlUnloadFramebuffer(unsigned int id) { (void)id; }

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
Matrix rlGetMatrixModelview(void)
{
    Matrix mat = {0};
    mat.m0 = 1.0f;
    mat.m5 = 1.0f;
    mat.m10 = 1.0f;
    mat.m15 = 1.0f;
    return mat;
}

Matrix rlGetMatrixProjection(void)
{
    Matrix mat = {0};
    mat.m0 = 1.0f;
    mat.m5 = 1.0f;
    mat.m10 = 1.0f;
    mat.m15 = 1.0f;
    return mat;
}

Matrix rlGetMatrixTransform(void)
{
    Matrix mat = {0};
    mat.m0 = 1.0f;
    mat.m5 = 1.0f;
    mat.m10 = 1.0f;
    mat.m15 = 1.0f;
    return mat;
}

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

void rlSetMatrixProjection(Matrix proj) { (void)proj; }

void rlSetMatrixModelview(Matrix view) { (void)view; }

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
