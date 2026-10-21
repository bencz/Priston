#include "render/backends/opengl/OpenGLHeaders.h"

#include <SDL.h>
#include "core/diagnostics/Log.h"

PristonGlActiveTextureFunction PristonGlActiveTexture = nullptr;
PristonGlBindRenderbufferFunction PristonGlBindRenderbuffer = nullptr;
PristonGlDeleteRenderbuffersFunction PristonGlDeleteRenderbuffers = nullptr;
PristonGlFramebufferRenderbufferFunction PristonGlFramebufferRenderbuffer = nullptr;
PristonGlGenRenderbuffersFunction PristonGlGenRenderbuffers = nullptr;
PristonGlRenderbufferStorageMultisampleFunction PristonGlRenderbufferStorageMultisample = nullptr;
PristonGlCompressedTexImage2DFunction PristonGlCompressedTexImage2D = nullptr;
PristonGlGenerateMipmapFunction PristonGlGenerateMipmap = nullptr;
PristonGlAttachShaderFunction PristonGlAttachShader = nullptr;
PristonGlBindAttribLocationFunction PristonGlBindAttribLocation = nullptr;
PristonGlBindBufferFunction PristonGlBindBuffer = nullptr;
PristonGlBindBufferBaseFunction PristonGlBindBufferBase = nullptr;
PristonGlBindFramebufferFunction PristonGlBindFramebuffer = nullptr;
PristonGlBindTextureFunction PristonGlBindTexture = nullptr;
PristonGlBindSamplerFunction PristonGlBindSampler = nullptr;
PristonGlBindVertexArrayFunction PristonGlBindVertexArray = nullptr;
PristonGlBeginQueryFunction PristonGlBeginQuery = nullptr;
PristonGlBlendFuncFunction PristonGlBlendFunc = nullptr;
PristonGlBlitFramebufferFunction PristonGlBlitFramebuffer = nullptr;
PristonGlBufferDataFunction PristonGlBufferData = nullptr;
PristonGlBufferSubDataFunction PristonGlBufferSubData = nullptr;
PristonGlTexBufferFunction PristonGlTexBuffer = nullptr;
PristonGlMapBufferRangeFunction PristonGlMapBufferRange = nullptr;
PristonGlUnmapBufferFunction PristonGlUnmapBuffer = nullptr;
PristonGlCheckFramebufferStatusFunction PristonGlCheckFramebufferStatus = nullptr;
PristonGlClearFunction PristonGlClear = nullptr;
PristonGlClearColorFunction PristonGlClearColor = nullptr;
PristonGlClearDepthFunction PristonGlClearDepth = nullptr;
PristonGlColorMaskFunction PristonGlColorMask = nullptr;
PristonGlCompileShaderFunction PristonGlCompileShader = nullptr;
PristonGlCreateProgramFunction PristonGlCreateProgram = nullptr;
PristonGlCreateShaderFunction PristonGlCreateShader = nullptr;
PristonGlDeleteBuffersFunction PristonGlDeleteBuffers = nullptr;
PristonGlDeleteFramebuffersFunction PristonGlDeleteFramebuffers = nullptr;
PristonGlDeleteProgramFunction PristonGlDeleteProgram = nullptr;
PristonGlDeleteShaderFunction PristonGlDeleteShader = nullptr;
PristonGlDeleteTexturesFunction PristonGlDeleteTextures = nullptr;
PristonGlDeleteSamplersFunction PristonGlDeleteSamplers = nullptr;
PristonGlDeleteVertexArraysFunction PristonGlDeleteVertexArrays = nullptr;
PristonGlDeleteQueriesFunction PristonGlDeleteQueries = nullptr;
PristonGlDepthFuncFunction PristonGlDepthFunc = nullptr;
PristonGlDepthMaskFunction PristonGlDepthMask = nullptr;
PristonGlDisableFunction PristonGlDisable = nullptr;
PristonGlDisableVertexAttribArrayFunction PristonGlDisableVertexAttribArray = nullptr;
PristonGlDrawArraysFunction PristonGlDrawArrays = nullptr;
PristonGlDrawBufferFunction PristonGlDrawBuffer = nullptr;
PristonGlDrawElementsFunction PristonGlDrawElements = nullptr;
PristonGlEndQueryFunction PristonGlEndQuery = nullptr;
PristonGlEnableFunction PristonGlEnable = nullptr;
PristonGlEnableVertexAttribArrayFunction PristonGlEnableVertexAttribArray = nullptr;
PristonGlFramebufferTexture2DFunction PristonGlFramebufferTexture2D = nullptr;
PristonGlFramebufferTextureLayerFunction PristonGlFramebufferTextureLayer = nullptr;
PristonGlTexImage3DFunction PristonGlTexImage3D = nullptr;
PristonGlGenBuffersFunction PristonGlGenBuffers = nullptr;
PristonGlGenFramebuffersFunction PristonGlGenFramebuffers = nullptr;
PristonGlGenTexturesFunction PristonGlGenTextures = nullptr;
PristonGlGenSamplersFunction PristonGlGenSamplers = nullptr;
PristonGlGenVertexArraysFunction PristonGlGenVertexArrays = nullptr;
PristonGlGenQueriesFunction PristonGlGenQueries = nullptr;
PristonGlQueryCounterFunction PristonGlQueryCounter = nullptr;
PristonGlGetActiveUniformBlockivFunction PristonGlGetActiveUniformBlockiv = nullptr;
PristonGlGetAttribLocationFunction PristonGlGetAttribLocation = nullptr;
PristonGlGetErrorFunction PristonGlGetError = nullptr;
PristonGlGetFloatvFunction PristonGlGetFloatv = nullptr;
PristonGlGetIntegervFunction PristonGlGetIntegerv = nullptr;
PristonGlGetProgramInfoLogFunction PristonGlGetProgramInfoLog = nullptr;
PristonGlGetProgramivFunction PristonGlGetProgramiv = nullptr;
PristonGlGetQueryObjectuivFunction PristonGlGetQueryObjectuiv = nullptr;
PristonGlGetQueryObjectui64vFunction PristonGlGetQueryObjectui64v = nullptr;
PristonGlGetShaderInfoLogFunction PristonGlGetShaderInfoLog = nullptr;
PristonGlGetShaderivFunction PristonGlGetShaderiv = nullptr;
PristonGlGetStringFunction PristonGlGetString = nullptr;
PristonGlGetUniformBlockIndexFunction PristonGlGetUniformBlockIndex = nullptr;
PristonGlGetUniformLocationFunction PristonGlGetUniformLocation = nullptr;
PristonGlLinkProgramFunction PristonGlLinkProgram = nullptr;
PristonGlPixelStoreiFunction PristonGlPixelStorei = nullptr;
PristonGlReadPixelsFunction PristonGlReadPixels = nullptr;
PristonGlReadBufferFunction PristonGlReadBuffer = nullptr;
PristonGlShaderSourceFunction PristonGlShaderSource = nullptr;
PristonGlTexImage2DFunction PristonGlTexImage2D = nullptr;
PristonGlTexSubImage2DFunction PristonGlTexSubImage2D = nullptr;
PristonGlTexParameterfFunction PristonGlTexParameterf = nullptr;
PristonGlTexParameteriFunction PristonGlTexParameteri = nullptr;
PristonGlSamplerParameteriFunction PristonGlSamplerParameteri = nullptr;
PristonGlSamplerParameterfFunction PristonGlSamplerParameterf = nullptr;
PristonGlUniform1fFunction PristonGlUniform1f = nullptr;
PristonGlUniform1iFunction PristonGlUniform1i = nullptr;
PristonGlUniform2fFunction PristonGlUniform2f = nullptr;
PristonGlUniform3fFunction PristonGlUniform3f = nullptr;
PristonGlUniform3fvFunction PristonGlUniform3fv = nullptr;
PristonGlUniform4fFunction PristonGlUniform4f = nullptr;
PristonGlUniform4fvFunction PristonGlUniform4fv = nullptr;
PristonGlUniformBlockBindingFunction PristonGlUniformBlockBinding = nullptr;
PristonGlUniformMatrix4fvFunction PristonGlUniformMatrix4fv = nullptr;
PristonGlUseProgramFunction PristonGlUseProgram = nullptr;
PristonGlVertexAttribPointerFunction PristonGlVertexAttribPointer = nullptr;
PristonGlVertexAttribIPointerFunction PristonGlVertexAttribIPointer = nullptr;
PristonGlViewportFunction PristonGlViewport = nullptr;

bool InitializeOpenGLFunctions()
{
    PristonGlActiveTexture = reinterpret_cast<PristonGlActiveTextureFunction>(SDL_GL_GetProcAddress("glActiveTexture"));
    if (!PristonGlActiveTexture)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glActiveTexture");
        return false;
    }
    PristonGlAttachShader = reinterpret_cast<PristonGlAttachShaderFunction>(SDL_GL_GetProcAddress("glAttachShader"));
    if (!PristonGlAttachShader)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glAttachShader");
        return false;
    }
    PristonGlBindAttribLocation = reinterpret_cast<PristonGlBindAttribLocationFunction>(SDL_GL_GetProcAddress("glBindAttribLocation"));
    if (!PristonGlBindAttribLocation)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBindAttribLocation");
        return false;
    }
    PristonGlBindBuffer = reinterpret_cast<PristonGlBindBufferFunction>(SDL_GL_GetProcAddress("glBindBuffer"));
    if (!PristonGlBindBuffer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBindBuffer");
        return false;
    }
    PristonGlBindBufferBase = reinterpret_cast<PristonGlBindBufferBaseFunction>(SDL_GL_GetProcAddress("glBindBufferBase"));
    if (!PristonGlBindBufferBase)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBindBufferBase");
        return false;
    }
    PristonGlBindFramebuffer = reinterpret_cast<PristonGlBindFramebufferFunction>(SDL_GL_GetProcAddress("glBindFramebuffer"));
    if (!PristonGlBindFramebuffer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBindFramebuffer");
        return false;
    }
    PristonGlBindTexture = reinterpret_cast<PristonGlBindTextureFunction>(SDL_GL_GetProcAddress("glBindTexture"));
    if (!PristonGlBindTexture)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBindTexture");
        return false;
    }
    PristonGlBindSampler = reinterpret_cast<PristonGlBindSamplerFunction>(SDL_GL_GetProcAddress("glBindSampler"));
    if (!PristonGlBindSampler)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBindSampler");
        return false;
    }
    PristonGlBindVertexArray = reinterpret_cast<PristonGlBindVertexArrayFunction>(SDL_GL_GetProcAddress("glBindVertexArray"));
    if (!PristonGlBindVertexArray)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBindVertexArray");
        return false;
    }
    PristonGlBeginQuery = reinterpret_cast<PristonGlBeginQueryFunction>(SDL_GL_GetProcAddress("glBeginQuery"));
    if (!PristonGlBeginQuery)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBeginQuery");
        return false;
    }
    PristonGlBlendFunc = reinterpret_cast<PristonGlBlendFuncFunction>(SDL_GL_GetProcAddress("glBlendFunc"));
    if (!PristonGlBlendFunc)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBlendFunc");
        return false;
    }
    PristonGlBlitFramebuffer = reinterpret_cast<PristonGlBlitFramebufferFunction>(SDL_GL_GetProcAddress("glBlitFramebuffer"));
    if (!PristonGlBlitFramebuffer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBlitFramebuffer");
        return false;
    }
    PristonGlBufferData = reinterpret_cast<PristonGlBufferDataFunction>(SDL_GL_GetProcAddress("glBufferData"));
    if (!PristonGlBufferData)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBufferData");
        return false;
    }
    PristonGlBufferSubData = reinterpret_cast<PristonGlBufferSubDataFunction>(SDL_GL_GetProcAddress("glBufferSubData"));
    if (!PristonGlBufferSubData)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBufferSubData");
        return false;
    }
    PristonGlTexBuffer = reinterpret_cast<PristonGlTexBufferFunction>(SDL_GL_GetProcAddress("glTexBuffer"));
    if (!PristonGlTexBuffer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glTexBuffer");
        return false;
    }
    PristonGlMapBufferRange = reinterpret_cast<PristonGlMapBufferRangeFunction>(SDL_GL_GetProcAddress("glMapBufferRange"));
    if (!PristonGlMapBufferRange)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glMapBufferRange");
        return false;
    }
    PristonGlUnmapBuffer = reinterpret_cast<PristonGlUnmapBufferFunction>(SDL_GL_GetProcAddress("glUnmapBuffer"));
    if (!PristonGlUnmapBuffer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUnmapBuffer");
        return false;
    }
    PristonGlCheckFramebufferStatus = reinterpret_cast<PristonGlCheckFramebufferStatusFunction>(SDL_GL_GetProcAddress("glCheckFramebufferStatus"));
    if (!PristonGlCheckFramebufferStatus)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glCheckFramebufferStatus");
        return false;
    }
    PristonGlClear = reinterpret_cast<PristonGlClearFunction>(SDL_GL_GetProcAddress("glClear"));
    if (!PristonGlClear)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glClear");
        return false;
    }
    PristonGlClearColor = reinterpret_cast<PristonGlClearColorFunction>(SDL_GL_GetProcAddress("glClearColor"));
    if (!PristonGlClearColor)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glClearColor");
        return false;
    }
    PristonGlClearDepth = reinterpret_cast<PristonGlClearDepthFunction>(SDL_GL_GetProcAddress("glClearDepth"));
    if (!PristonGlClearDepth)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glClearDepth");
        return false;
    }
    PristonGlColorMask = reinterpret_cast<PristonGlColorMaskFunction>(SDL_GL_GetProcAddress("glColorMask"));
    if (!PristonGlColorMask)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glColorMask");
        return false;
    }
    PristonGlCompileShader = reinterpret_cast<PristonGlCompileShaderFunction>(SDL_GL_GetProcAddress("glCompileShader"));
    if (!PristonGlCompileShader)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glCompileShader");
        return false;
    }
    PristonGlCreateProgram = reinterpret_cast<PristonGlCreateProgramFunction>(SDL_GL_GetProcAddress("glCreateProgram"));
    if (!PristonGlCreateProgram)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glCreateProgram");
        return false;
    }
    PristonGlCreateShader = reinterpret_cast<PristonGlCreateShaderFunction>(SDL_GL_GetProcAddress("glCreateShader"));
    if (!PristonGlCreateShader)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glCreateShader");
        return false;
    }
    PristonGlDeleteBuffers = reinterpret_cast<PristonGlDeleteBuffersFunction>(SDL_GL_GetProcAddress("glDeleteBuffers"));
    if (!PristonGlDeleteBuffers)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDeleteBuffers");
        return false;
    }
    PristonGlDeleteFramebuffers = reinterpret_cast<PristonGlDeleteFramebuffersFunction>(SDL_GL_GetProcAddress("glDeleteFramebuffers"));
    if (!PristonGlDeleteFramebuffers)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDeleteFramebuffers");
        return false;
    }
    PristonGlDeleteProgram = reinterpret_cast<PristonGlDeleteProgramFunction>(SDL_GL_GetProcAddress("glDeleteProgram"));
    if (!PristonGlDeleteProgram)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDeleteProgram");
        return false;
    }
    PristonGlDeleteShader = reinterpret_cast<PristonGlDeleteShaderFunction>(SDL_GL_GetProcAddress("glDeleteShader"));
    if (!PristonGlDeleteShader)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDeleteShader");
        return false;
    }
    PristonGlDeleteTextures = reinterpret_cast<PristonGlDeleteTexturesFunction>(SDL_GL_GetProcAddress("glDeleteTextures"));
    if (!PristonGlDeleteTextures)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDeleteTextures");
        return false;
    }
    PristonGlDeleteSamplers = reinterpret_cast<PristonGlDeleteSamplersFunction>(SDL_GL_GetProcAddress("glDeleteSamplers"));
    if (!PristonGlDeleteSamplers)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDeleteSamplers");
        return false;
    }
    PristonGlDeleteVertexArrays = reinterpret_cast<PristonGlDeleteVertexArraysFunction>(SDL_GL_GetProcAddress("glDeleteVertexArrays"));
    if (!PristonGlDeleteVertexArrays)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDeleteVertexArrays");
        return false;
    }
    PristonGlDeleteQueries = reinterpret_cast<PristonGlDeleteQueriesFunction>(SDL_GL_GetProcAddress("glDeleteQueries"));
    if (!PristonGlDeleteQueries)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDeleteQueries");
        return false;
    }
    PristonGlDepthFunc = reinterpret_cast<PristonGlDepthFuncFunction>(SDL_GL_GetProcAddress("glDepthFunc"));
    if (!PristonGlDepthFunc)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDepthFunc");
        return false;
    }
    PristonGlDepthMask = reinterpret_cast<PristonGlDepthMaskFunction>(SDL_GL_GetProcAddress("glDepthMask"));
    if (!PristonGlDepthMask)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDepthMask");
        return false;
    }
    PristonGlDisable = reinterpret_cast<PristonGlDisableFunction>(SDL_GL_GetProcAddress("glDisable"));
    if (!PristonGlDisable)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDisable");
        return false;
    }
    PristonGlDisableVertexAttribArray = reinterpret_cast<PristonGlDisableVertexAttribArrayFunction>(SDL_GL_GetProcAddress("glDisableVertexAttribArray"));
    if (!PristonGlDisableVertexAttribArray)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDisableVertexAttribArray");
        return false;
    }
    PristonGlDrawArrays = reinterpret_cast<PristonGlDrawArraysFunction>(SDL_GL_GetProcAddress("glDrawArrays"));
    if (!PristonGlDrawArrays)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDrawArrays");
        return false;
    }
    PristonGlDrawBuffer = reinterpret_cast<PristonGlDrawBufferFunction>(SDL_GL_GetProcAddress("glDrawBuffer"));
    if (!PristonGlDrawBuffer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDrawBuffer");
        return false;
    }
    PristonGlDrawElements = reinterpret_cast<PristonGlDrawElementsFunction>(SDL_GL_GetProcAddress("glDrawElements"));
    if (!PristonGlDrawElements)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDrawElements");
        return false;
    }
    PristonGlEndQuery = reinterpret_cast<PristonGlEndQueryFunction>(SDL_GL_GetProcAddress("glEndQuery"));
    if (!PristonGlEndQuery)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glEndQuery");
        return false;
    }
    PristonGlEnable = reinterpret_cast<PristonGlEnableFunction>(SDL_GL_GetProcAddress("glEnable"));
    if (!PristonGlEnable)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glEnable");
        return false;
    }
    PristonGlEnableVertexAttribArray = reinterpret_cast<PristonGlEnableVertexAttribArrayFunction>(SDL_GL_GetProcAddress("glEnableVertexAttribArray"));
    if (!PristonGlEnableVertexAttribArray)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glEnableVertexAttribArray");
        return false;
    }
    PristonGlFramebufferTextureLayer = reinterpret_cast<PristonGlFramebufferTextureLayerFunction>(SDL_GL_GetProcAddress("glFramebufferTextureLayer"));
    PristonGlTexImage3D = reinterpret_cast<PristonGlTexImage3DFunction>(SDL_GL_GetProcAddress("glTexImage3D"));
    if (!PristonGlFramebufferTextureLayer || !PristonGlTexImage3D)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL texture-array entry points");
        return false;
    }
    PristonGlFramebufferTexture2D = reinterpret_cast<PristonGlFramebufferTexture2DFunction>(SDL_GL_GetProcAddress("glFramebufferTexture2D"));
    if (!PristonGlFramebufferTexture2D)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glFramebufferTexture2D");
        return false;
    }
    PristonGlGenBuffers = reinterpret_cast<PristonGlGenBuffersFunction>(SDL_GL_GetProcAddress("glGenBuffers"));
    if (!PristonGlGenBuffers)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGenBuffers");
        return false;
    }
    PristonGlGenFramebuffers = reinterpret_cast<PristonGlGenFramebuffersFunction>(SDL_GL_GetProcAddress("glGenFramebuffers"));
    if (!PristonGlGenFramebuffers)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGenFramebuffers");
        return false;
    }
    PristonGlGenTextures = reinterpret_cast<PristonGlGenTexturesFunction>(SDL_GL_GetProcAddress("glGenTextures"));
    if (!PristonGlGenTextures)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGenTextures");
        return false;
    }
    PristonGlGenSamplers = reinterpret_cast<PristonGlGenSamplersFunction>(SDL_GL_GetProcAddress("glGenSamplers"));
    if (!PristonGlGenSamplers)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGenSamplers");
        return false;
    }
    PristonGlGenVertexArrays = reinterpret_cast<PristonGlGenVertexArraysFunction>(SDL_GL_GetProcAddress("glGenVertexArrays"));
    if (!PristonGlGenVertexArrays)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGenVertexArrays");
        return false;
    }
    PristonGlGenQueries = reinterpret_cast<PristonGlGenQueriesFunction>(SDL_GL_GetProcAddress("glGenQueries"));
    if (!PristonGlGenQueries)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGenQueries");
        return false;
    }
    PristonGlQueryCounter = reinterpret_cast<PristonGlQueryCounterFunction>(SDL_GL_GetProcAddress("glQueryCounter"));
    PristonGlGetActiveUniformBlockiv = reinterpret_cast<PristonGlGetActiveUniformBlockivFunction>(SDL_GL_GetProcAddress("glGetActiveUniformBlockiv"));
    if (!PristonGlGetActiveUniformBlockiv)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetActiveUniformBlockiv");
        return false;
    }
    PristonGlGetAttribLocation = reinterpret_cast<PristonGlGetAttribLocationFunction>(SDL_GL_GetProcAddress("glGetAttribLocation"));
    if (!PristonGlGetAttribLocation)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetAttribLocation");
        return false;
    }
    PristonGlGetError = reinterpret_cast<PristonGlGetErrorFunction>(SDL_GL_GetProcAddress("glGetError"));
    if (!PristonGlGetError)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetError");
        return false;
    }
    PristonGlGetFloatv = reinterpret_cast<PristonGlGetFloatvFunction>(SDL_GL_GetProcAddress("glGetFloatv"));
    if (!PristonGlGetFloatv)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetFloatv");
        return false;
    }
    PristonGlGetIntegerv = reinterpret_cast<PristonGlGetIntegervFunction>(SDL_GL_GetProcAddress("glGetIntegerv"));
    if (!PristonGlGetIntegerv)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetIntegerv");
        return false;
    }
    PristonGlGetProgramInfoLog = reinterpret_cast<PristonGlGetProgramInfoLogFunction>(SDL_GL_GetProcAddress("glGetProgramInfoLog"));
    if (!PristonGlGetProgramInfoLog)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetProgramInfoLog");
        return false;
    }
    PristonGlGetProgramiv = reinterpret_cast<PristonGlGetProgramivFunction>(SDL_GL_GetProcAddress("glGetProgramiv"));
    if (!PristonGlGetProgramiv)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetProgramiv");
        return false;
    }
    PristonGlGetQueryObjectuiv = reinterpret_cast<PristonGlGetQueryObjectuivFunction>(SDL_GL_GetProcAddress("glGetQueryObjectuiv"));
    if (!PristonGlGetQueryObjectuiv)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetQueryObjectuiv");
        return false;
    }
    PristonGlGetQueryObjectui64v = reinterpret_cast<PristonGlGetQueryObjectui64vFunction>(SDL_GL_GetProcAddress("glGetQueryObjectui64v"));
    PristonGlGetShaderInfoLog = reinterpret_cast<PristonGlGetShaderInfoLogFunction>(SDL_GL_GetProcAddress("glGetShaderInfoLog"));
    if (!PristonGlGetShaderInfoLog)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetShaderInfoLog");
        return false;
    }
    PristonGlGetShaderiv = reinterpret_cast<PristonGlGetShaderivFunction>(SDL_GL_GetProcAddress("glGetShaderiv"));
    if (!PristonGlGetShaderiv)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetShaderiv");
        return false;
    }
    PristonGlGetString = reinterpret_cast<PristonGlGetStringFunction>(SDL_GL_GetProcAddress("glGetString"));
    if (!PristonGlGetString)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetString");
        return false;
    }
    PristonGlGetUniformLocation = reinterpret_cast<PristonGlGetUniformLocationFunction>(SDL_GL_GetProcAddress("glGetUniformLocation"));
    if (!PristonGlGetUniformLocation)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetUniformLocation");
        return false;
    }
    PristonGlGetUniformBlockIndex = reinterpret_cast<PristonGlGetUniformBlockIndexFunction>(SDL_GL_GetProcAddress("glGetUniformBlockIndex"));
    if (!PristonGlGetUniformBlockIndex)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGetUniformBlockIndex");
        return false;
    }
    PristonGlLinkProgram = reinterpret_cast<PristonGlLinkProgramFunction>(SDL_GL_GetProcAddress("glLinkProgram"));
    if (!PristonGlLinkProgram)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glLinkProgram");
        return false;
    }
    PristonGlReadPixels = reinterpret_cast<PristonGlReadPixelsFunction>(SDL_GL_GetProcAddress("glReadPixels"));
    if (!PristonGlReadPixels)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glReadPixels");
        return false;
    }
    PristonGlPixelStorei = reinterpret_cast<PristonGlPixelStoreiFunction>(SDL_GL_GetProcAddress("glPixelStorei"));
    if (!PristonGlPixelStorei)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glPixelStorei");
        return false;
    }
    PristonGlReadBuffer = reinterpret_cast<PristonGlReadBufferFunction>(SDL_GL_GetProcAddress("glReadBuffer"));
    if (!PristonGlReadBuffer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glReadBuffer");
        return false;
    }
    PristonGlShaderSource = reinterpret_cast<PristonGlShaderSourceFunction>(SDL_GL_GetProcAddress("glShaderSource"));
    if (!PristonGlShaderSource)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glShaderSource");
        return false;
    }
    PristonGlTexImage2D = reinterpret_cast<PristonGlTexImage2DFunction>(SDL_GL_GetProcAddress("glTexImage2D"));
    if (!PristonGlTexImage2D)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glTexImage2D");
        return false;
    }
    PristonGlTexSubImage2D = reinterpret_cast<PristonGlTexSubImage2DFunction>(SDL_GL_GetProcAddress("glTexSubImage2D"));
    if (!PristonGlTexSubImage2D)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glTexSubImage2D");
        return false;
    }
    PristonGlTexParameterf = reinterpret_cast<PristonGlTexParameterfFunction>(SDL_GL_GetProcAddress("glTexParameterf"));
    if (!PristonGlTexParameterf)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glTexParameterf");
        return false;
    }
    PristonGlTexParameteri = reinterpret_cast<PristonGlTexParameteriFunction>(SDL_GL_GetProcAddress("glTexParameteri"));
    if (!PristonGlTexParameteri)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glTexParameteri");
        return false;
    }
    PristonGlSamplerParameteri = reinterpret_cast<PristonGlSamplerParameteriFunction>(SDL_GL_GetProcAddress("glSamplerParameteri"));
    if (!PristonGlSamplerParameteri)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glSamplerParameteri");
        return false;
    }
    PristonGlSamplerParameterf = reinterpret_cast<PristonGlSamplerParameterfFunction>(SDL_GL_GetProcAddress("glSamplerParameterf"));
    if (!PristonGlSamplerParameterf)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glSamplerParameterf");
        return false;
    }
    PristonGlUniform1f = reinterpret_cast<PristonGlUniform1fFunction>(SDL_GL_GetProcAddress("glUniform1f"));
    if (!PristonGlUniform1f)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUniform1f");
        return false;
    }
    PristonGlUniform1i = reinterpret_cast<PristonGlUniform1iFunction>(SDL_GL_GetProcAddress("glUniform1i"));
    if (!PristonGlUniform1i)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUniform1i");
        return false;
    }
    PristonGlUniform2f = reinterpret_cast<PristonGlUniform2fFunction>(SDL_GL_GetProcAddress("glUniform2f"));
    if (!PristonGlUniform2f)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUniform2f");
        return false;
    }
    PristonGlUniform3f = reinterpret_cast<PristonGlUniform3fFunction>(SDL_GL_GetProcAddress("glUniform3f"));
    if (!PristonGlUniform3f)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUniform3f");
        return false;
    }
    PristonGlUniform3fv = reinterpret_cast<PristonGlUniform3fvFunction>(SDL_GL_GetProcAddress("glUniform3fv"));
    if (!PristonGlUniform3fv)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUniform3fv");
        return false;
    }
    PristonGlUniform4f = reinterpret_cast<PristonGlUniform4fFunction>(SDL_GL_GetProcAddress("glUniform4f"));
    if (!PristonGlUniform4f)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUniform4f");
        return false;
    }
    PristonGlUniform4fv = reinterpret_cast<PristonGlUniform4fvFunction>(SDL_GL_GetProcAddress("glUniform4fv"));
    if (!PristonGlUniform4fv)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUniform4fv");
        return false;
    }
    PristonGlUniformBlockBinding = reinterpret_cast<PristonGlUniformBlockBindingFunction>(SDL_GL_GetProcAddress("glUniformBlockBinding"));
    if (!PristonGlUniformBlockBinding)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUniformBlockBinding");
        return false;
    }
    PristonGlUniformMatrix4fv = reinterpret_cast<PristonGlUniformMatrix4fvFunction>(SDL_GL_GetProcAddress("glUniformMatrix4fv"));
    if (!PristonGlUniformMatrix4fv)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUniformMatrix4fv");
        return false;
    }
    PristonGlUseProgram = reinterpret_cast<PristonGlUseProgramFunction>(SDL_GL_GetProcAddress("glUseProgram"));
    if (!PristonGlUseProgram)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glUseProgram");
        return false;
    }
    PristonGlVertexAttribPointer = reinterpret_cast<PristonGlVertexAttribPointerFunction>(SDL_GL_GetProcAddress("glVertexAttribPointer"));
    if (!PristonGlVertexAttribPointer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glVertexAttribPointer");
        return false;
    }
    PristonGlVertexAttribIPointer = reinterpret_cast<PristonGlVertexAttribIPointerFunction>(SDL_GL_GetProcAddress("glVertexAttribIPointer"));
    if (!PristonGlVertexAttribIPointer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glVertexAttribIPointer");
        return false;
    }
    PristonGlViewport = reinterpret_cast<PristonGlViewportFunction>(SDL_GL_GetProcAddress("glViewport"));
    if (!PristonGlViewport)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glViewport");
        return false;
    }
    PristonGlBindRenderbuffer = reinterpret_cast<PristonGlBindRenderbufferFunction>(SDL_GL_GetProcAddress("glBindRenderbuffer"));
    if (!PristonGlBindRenderbuffer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glBindRenderbuffer");
        return false;
    }
    PristonGlDeleteRenderbuffers = reinterpret_cast<PristonGlDeleteRenderbuffersFunction>(SDL_GL_GetProcAddress("glDeleteRenderbuffers"));
    if (!PristonGlDeleteRenderbuffers)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glDeleteRenderbuffers");
        return false;
    }
    PristonGlFramebufferRenderbuffer = reinterpret_cast<PristonGlFramebufferRenderbufferFunction>(SDL_GL_GetProcAddress("glFramebufferRenderbuffer"));
    if (!PristonGlFramebufferRenderbuffer)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glFramebufferRenderbuffer");
        return false;
    }
    PristonGlGenRenderbuffers = reinterpret_cast<PristonGlGenRenderbuffersFunction>(SDL_GL_GetProcAddress("glGenRenderbuffers"));
    if (!PristonGlGenRenderbuffers)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGenRenderbuffers");
        return false;
    }
    PristonGlRenderbufferStorageMultisample = reinterpret_cast<PristonGlRenderbufferStorageMultisampleFunction>(SDL_GL_GetProcAddress("glRenderbufferStorageMultisample"));
    if (!PristonGlRenderbufferStorageMultisample)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glRenderbufferStorageMultisample");
        return false;
    }
    PristonGlCompressedTexImage2D = reinterpret_cast<PristonGlCompressedTexImage2DFunction>(SDL_GL_GetProcAddress("glCompressedTexImage2D"));
    if (!PristonGlCompressedTexImage2D)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glCompressedTexImage2D");
        return false;
    }
    PristonGlGenerateMipmap = reinterpret_cast<PristonGlGenerateMipmapFunction>(SDL_GL_GetProcAddress("glGenerateMipmap"));
    if (!PristonGlGenerateMipmap)
    {
        Log::getInstance()->output(LOG_ERROR, "Missing OpenGL function: glGenerateMipmap");
        return false;
    }
    return true;
}
