#pragma once

// OpenGL ES 3.0, which a web browser offers as WebGL 2. It lacks parts of the
// desktop profile that the renderer calls. This header stands in for them:
// with the ES way of doing the same, or with an empty function where the
// renderer first asks a TRX_GL_HAS_* flag that is off here.

#include <GLES3/gl3.h>
#include <string.h>

// The context that the renderer asks SDL for.
#define TRX_GL_CONTEXT_MAJOR_VERSION 3
#define TRX_GL_CONTEXT_MINOR_VERSION 0
#define TRX_GL_CONTEXT_PROFILE SDL_GL_CONTEXT_PROFILE_ES
// With alpha, the page would show through where the game subtracts light, as
// it does for shadows.
#define TRX_GL_CONTEXT_ALPHA_SIZE 0

// The first lines of every shader.
#define TRX_GL_SHADER_PRELUDE                                                  \
    "#version 300 es\n"                                                        \
    "precision highp float;\n"                                                 \
    "precision highp int;\n"                                                   \
    "precision highp sampler2D;\n"                                             \
    "precision highp sampler2DArray;\n"                                        \
    "precision highp sampler3D;\n"

#define TRX_GL_HAS_BATCHING 0
#define TRX_GL_HAS_GEOMETRY_SHADERS 0
#define TRX_GL_HAS_MULTISAMPLING 0
#define TRX_GL_HAS_TIMER_QUERIES 0
#define TRX_GL_HAS_DEBUG_OUTPUT 0
// The browser shows each frame in step with the display.
#define TRX_GL_HAS_SWAP_INTERVAL 0
// WebGL answers glGetError only after the GPU has done every call before it.
#define TRX_GL_HAS_CHEAP_ERROR_CHECKS 0
// WebGL writes into a buffer only after every draw that reads it. On the tiled
// GPUs of phones, this wait also splits the frame in two.
#define TRX_GL_HAS_UNSYNCHRONIZED_WRITES 0

#define GLAPIENTRY GL_APIENTRY
#define GL_DEBUG_SEVERITY_NOTIFICATION 0x826B
#define GL_FILL 0x1B02
#define GL_GEOMETRY_SHADER 0x8DD9
#define GL_LINE 0x1B01
#define GL_MAX_TEXTURE_BUFFER_SIZE 0x8C2B
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#define GL_MULTISAMPLE 0x809D
#define GL_POLYGON_MODE 0x0B40
#define GL_STACK_OVERFLOW 0x0503
#define GL_STACK_UNDERFLOW 0x0504
#define GL_TEXTURE_2D_MULTISAMPLE 0x9100
#define GL_TEXTURE_BUFFER 0x8C2A
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#define GL_TIME_ELAPSED 0x88BF

// Emscripten links the OpenGL functions, so there is nothing to load.
#define GLEW_OK 0
#define GLEW_ARB_texture_filter_anisotropic false
#define GLEW_EXT_texture_filter_anisotropic                                    \
    (TRX_GL_ES_GetMaxAnisotropy() >= 1.0f)

static inline GLenum glewInit(void)
{
    return GLEW_OK;
}

// Returns 0 where the browser has no anisotropic filter.
static inline float TRX_GL_ES_GetMaxAnisotropy(void)
{
    static float max_anisotropy = -1.0f;
    if (max_anisotropy < 0.0f) {
        max_anisotropy = 0.0f;
        const char *extensions = (const char *)glGetString(GL_EXTENSIONS);
        if (extensions != nullptr
            && strstr(extensions, "GL_EXT_texture_filter_anisotropic")
                != nullptr) {
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &max_anisotropy);
        }
    }
    return max_anisotropy;
}

// WebGL cannot map a buffer.
static inline void TRX_GL_WriteBufferRange(
    GLenum target, GLintptr offset, GLsizeiptr size, const void *data)
{
    glBufferSubData(target, offset, size, data);
}

static inline void glClearDepth(double depth)
{
    glClearDepthf((GLfloat)depth);
}

static inline void glDrawBuffer(GLenum buf)
{
    glDrawBuffers(1, &buf);
}

static inline void glGetActiveUniformName(
    GLuint program, GLuint index, GLsizei buf_size, GLsizei *length,
    GLchar *name)
{
    GLint size;
    GLenum type;
    glGetActiveUniform(program, index, buf_size, length, &size, &type, name);
}

static inline void glVertexAttribI1ui(GLuint index, GLuint x)
{
    glVertexAttribI4ui(index, x, 0, 0, 1);
}

// A desktop driver lowers a value above its highest anisotropy to that. WebGL
// refuses it and leaves the filter off.
static inline void TRX_GL_ES_SamplerParameterf(
    GLuint sampler, GLenum pname, GLfloat param)
{
    const float max_anisotropy = TRX_GL_ES_GetMaxAnisotropy();
    if (pname == GL_TEXTURE_MAX_ANISOTROPY_EXT && param > max_anisotropy) {
        param = max_anisotropy;
    }
    glSamplerParameterf(sampler, pname, param);
}

// OpenGL ES always fills its polygons.
static inline void TRX_GL_ES_GetIntegerv(GLenum pname, GLint *data)
{
    if (pname == GL_POLYGON_MODE) {
        data[0] = GL_FILL;
        data[1] = GL_FILL;
        return;
    }
    glGetIntegerv(pname, data);
}

#define glGetIntegerv TRX_GL_ES_GetIntegerv
#define glSamplerParameterf TRX_GL_ES_SamplerParameterf

// A shader with a single output writes it to the first draw buffer.
static inline void glBindFragDataLocation(GLuint, GLuint, const GLchar *)
{
}

static inline void glPolygonMode(GLenum, GLenum)
{
}

static inline void glTexBuffer(GLenum, GLenum, GLuint)
{
}

static inline void glTexImage2DMultisample(
    GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLboolean)
{
}

static inline void glMultiDrawElementsBaseVertex(
    GLenum, const GLsizei *, GLenum, const void *const *, GLsizei,
    const GLint *)
{
}

static inline void glGetQueryObjectiv(GLuint, GLenum, GLint *params)
{
    *params = 0;
}

static inline void glGetQueryObjectui64v(GLuint, GLenum, GLuint64 *params)
{
    *params = 0;
}
