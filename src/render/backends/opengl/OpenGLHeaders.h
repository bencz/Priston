#pragma once

#include <SDL_opengl.h>

// Loaded after SDL makes the render context current. One render context/thread.
bool InitializeOpenGLFunctions();

using PristonGlActiveTextureFunction = void (APIENTRYP)(GLenum texture);
extern PristonGlActiveTextureFunction PristonGlActiveTexture;
#define glActiveTexture PristonGlActiveTexture

using PristonGlAttachShaderFunction = void (APIENTRYP)(GLuint program, GLuint shader);
extern PristonGlAttachShaderFunction PristonGlAttachShader;
#define glAttachShader PristonGlAttachShader

using PristonGlBindAttribLocationFunction = void (APIENTRYP)(GLuint program, GLuint index, const GLchar *name);
extern PristonGlBindAttribLocationFunction PristonGlBindAttribLocation;
#define glBindAttribLocation PristonGlBindAttribLocation

using PristonGlBindBufferFunction = void (APIENTRYP)(GLenum target, GLuint buffer);
extern PristonGlBindBufferFunction PristonGlBindBuffer;
#define glBindBuffer PristonGlBindBuffer

using PristonGlBindBufferBaseFunction = void (APIENTRYP)(GLenum target, GLuint index, GLuint buffer);
extern PristonGlBindBufferBaseFunction PristonGlBindBufferBase;
#define glBindBufferBase PristonGlBindBufferBase

using PristonGlBindFramebufferFunction = void (APIENTRYP)(GLenum target, GLuint framebuffer);
extern PristonGlBindFramebufferFunction PristonGlBindFramebuffer;
#define glBindFramebuffer PristonGlBindFramebuffer

using PristonGlBindTextureFunction = void (APIENTRYP)(GLenum target, GLuint texture);
extern PristonGlBindTextureFunction PristonGlBindTexture;
#define glBindTexture PristonGlBindTexture

using PristonGlBindSamplerFunction = void (APIENTRYP)(GLuint unit, GLuint sampler);
extern PristonGlBindSamplerFunction PristonGlBindSampler;
#define glBindSampler PristonGlBindSampler

using PristonGlBindVertexArrayFunction = void (APIENTRYP)(GLuint array);
extern PristonGlBindVertexArrayFunction PristonGlBindVertexArray;
#define glBindVertexArray PristonGlBindVertexArray

using PristonGlBeginQueryFunction = void (APIENTRYP)(GLenum target, GLuint id);
extern PristonGlBeginQueryFunction PristonGlBeginQuery;
#define glBeginQuery PristonGlBeginQuery

using PristonGlBlendFuncFunction = void (APIENTRYP)(GLenum sfactor, GLenum dfactor);
extern PristonGlBlendFuncFunction PristonGlBlendFunc;
#define glBlendFunc PristonGlBlendFunc

using PristonGlBlitFramebufferFunction = void (APIENTRYP)(GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter);
extern PristonGlBlitFramebufferFunction PristonGlBlitFramebuffer;
#define glBlitFramebuffer PristonGlBlitFramebuffer

using PristonGlBufferDataFunction = void (APIENTRYP)(GLenum target, GLsizeiptr size, const void *data, GLenum usage);
extern PristonGlBufferDataFunction PristonGlBufferData;
#define glBufferData PristonGlBufferData

using PristonGlBufferSubDataFunction = void (APIENTRYP)(GLenum target, GLintptr offset, GLsizeiptr size, const void *data);
extern PristonGlBufferSubDataFunction PristonGlBufferSubData;
#define glBufferSubData PristonGlBufferSubData

using PristonGlTexBufferFunction = void (APIENTRYP)(GLenum target, GLenum internalformat, GLuint buffer);
extern PristonGlTexBufferFunction PristonGlTexBuffer;
#define glTexBuffer PristonGlTexBuffer

using PristonGlMapBufferRangeFunction = void *(APIENTRYP)(GLenum target, GLintptr offset, GLsizeiptr length, GLbitfield access);
extern PristonGlMapBufferRangeFunction PristonGlMapBufferRange;
#define glMapBufferRange PristonGlMapBufferRange

using PristonGlUnmapBufferFunction = GLboolean (APIENTRYP)(GLenum target);
extern PristonGlUnmapBufferFunction PristonGlUnmapBuffer;
#define glUnmapBuffer PristonGlUnmapBuffer

using PristonGlCheckFramebufferStatusFunction = GLenum (APIENTRYP)(GLenum target);
extern PristonGlCheckFramebufferStatusFunction PristonGlCheckFramebufferStatus;
#define glCheckFramebufferStatus PristonGlCheckFramebufferStatus

using PristonGlClearFunction = void (APIENTRYP)(GLbitfield mask);
extern PristonGlClearFunction PristonGlClear;
#define glClear PristonGlClear

using PristonGlClearColorFunction = void (APIENTRYP)(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
extern PristonGlClearColorFunction PristonGlClearColor;
#define glClearColor PristonGlClearColor

using PristonGlClearDepthFunction = void (APIENTRYP)(GLdouble depth);
extern PristonGlClearDepthFunction PristonGlClearDepth;
#define glClearDepth PristonGlClearDepth

using PristonGlColorMaskFunction = void (APIENTRYP)(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha);
extern PristonGlColorMaskFunction PristonGlColorMask;
#define glColorMask PristonGlColorMask

using PristonGlCompileShaderFunction = void (APIENTRYP)(GLuint shader);
extern PristonGlCompileShaderFunction PristonGlCompileShader;
#define glCompileShader PristonGlCompileShader

using PristonGlCreateProgramFunction = GLuint (APIENTRYP)(void);
extern PristonGlCreateProgramFunction PristonGlCreateProgram;
#define glCreateProgram PristonGlCreateProgram

using PristonGlCreateShaderFunction = GLuint (APIENTRYP)(GLenum type);
extern PristonGlCreateShaderFunction PristonGlCreateShader;
#define glCreateShader PristonGlCreateShader

using PristonGlDeleteBuffersFunction = void (APIENTRYP)(GLsizei n, const GLuint *buffers);
extern PristonGlDeleteBuffersFunction PristonGlDeleteBuffers;
#define glDeleteBuffers PristonGlDeleteBuffers

using PristonGlDeleteFramebuffersFunction = void (APIENTRYP)(GLsizei n, const GLuint *framebuffers);
extern PristonGlDeleteFramebuffersFunction PristonGlDeleteFramebuffers;
#define glDeleteFramebuffers PristonGlDeleteFramebuffers

using PristonGlDeleteProgramFunction = void (APIENTRYP)(GLuint program);
extern PristonGlDeleteProgramFunction PristonGlDeleteProgram;
#define glDeleteProgram PristonGlDeleteProgram

using PristonGlDeleteShaderFunction = void (APIENTRYP)(GLuint shader);
extern PristonGlDeleteShaderFunction PristonGlDeleteShader;
#define glDeleteShader PristonGlDeleteShader

using PristonGlDeleteTexturesFunction = void (APIENTRYP)(GLsizei n, const GLuint *textures);
extern PristonGlDeleteTexturesFunction PristonGlDeleteTextures;
#define glDeleteTextures PristonGlDeleteTextures

using PristonGlDeleteSamplersFunction = void (APIENTRYP)(GLsizei n, const GLuint *samplers);
extern PristonGlDeleteSamplersFunction PristonGlDeleteSamplers;
#define glDeleteSamplers PristonGlDeleteSamplers

using PristonGlDeleteVertexArraysFunction = void (APIENTRYP)(GLsizei n, const GLuint *arrays);
extern PristonGlDeleteVertexArraysFunction PristonGlDeleteVertexArrays;
#define glDeleteVertexArrays PristonGlDeleteVertexArrays

using PristonGlDeleteQueriesFunction = void (APIENTRYP)(GLsizei n, const GLuint *ids);
extern PristonGlDeleteQueriesFunction PristonGlDeleteQueries;
#define glDeleteQueries PristonGlDeleteQueries

using PristonGlDepthFuncFunction = void (APIENTRYP)(GLenum func);
extern PristonGlDepthFuncFunction PristonGlDepthFunc;
#define glDepthFunc PristonGlDepthFunc

using PristonGlDepthMaskFunction = void (APIENTRYP)(GLboolean flag);
extern PristonGlDepthMaskFunction PristonGlDepthMask;
#define glDepthMask PristonGlDepthMask

using PristonGlDisableFunction = void (APIENTRYP)(GLenum cap);
extern PristonGlDisableFunction PristonGlDisable;
#define glDisable PristonGlDisable

using PristonGlDisableVertexAttribArrayFunction = void (APIENTRYP)(GLuint index);
extern PristonGlDisableVertexAttribArrayFunction PristonGlDisableVertexAttribArray;
#define glDisableVertexAttribArray PristonGlDisableVertexAttribArray

using PristonGlDrawArraysFunction = void (APIENTRYP)(GLenum mode, GLint first, GLsizei count);
extern PristonGlDrawArraysFunction PristonGlDrawArrays;
#define glDrawArrays PristonGlDrawArrays

using PristonGlDrawBufferFunction = void (APIENTRYP)(GLenum buf);
extern PristonGlDrawBufferFunction PristonGlDrawBuffer;
#define glDrawBuffer PristonGlDrawBuffer

using PristonGlDrawElementsFunction = void (APIENTRYP)(GLenum mode, GLsizei count, GLenum type, const void *indices);
extern PristonGlDrawElementsFunction PristonGlDrawElements;
#define glDrawElements PristonGlDrawElements

using PristonGlEndQueryFunction = void (APIENTRYP)(GLenum target);
extern PristonGlEndQueryFunction PristonGlEndQuery;
#define glEndQuery PristonGlEndQuery

using PristonGlEnableFunction = void (APIENTRYP)(GLenum cap);
extern PristonGlEnableFunction PristonGlEnable;
#define glEnable PristonGlEnable

using PristonGlEnableVertexAttribArrayFunction = void (APIENTRYP)(GLuint index);
extern PristonGlEnableVertexAttribArrayFunction PristonGlEnableVertexAttribArray;
#define glEnableVertexAttribArray PristonGlEnableVertexAttribArray

using PristonGlFramebufferTexture2DFunction = void (APIENTRYP)(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level);
extern PristonGlFramebufferTexture2DFunction PristonGlFramebufferTexture2D;
#define glFramebufferTexture2D PristonGlFramebufferTexture2D

using PristonGlFramebufferTextureLayerFunction = void (APIENTRYP)(GLenum target, GLenum attachment, GLuint texture, GLint level, GLint layer);
extern PristonGlFramebufferTextureLayerFunction PristonGlFramebufferTextureLayer;
#define glFramebufferTextureLayer PristonGlFramebufferTextureLayer

using PristonGlGenBuffersFunction = void (APIENTRYP)(GLsizei n, GLuint *buffers);
extern PristonGlGenBuffersFunction PristonGlGenBuffers;
#define glGenBuffers PristonGlGenBuffers

using PristonGlGenFramebuffersFunction = void (APIENTRYP)(GLsizei n, GLuint *framebuffers);
extern PristonGlGenFramebuffersFunction PristonGlGenFramebuffers;
#define glGenFramebuffers PristonGlGenFramebuffers

using PristonGlGenTexturesFunction = void (APIENTRYP)(GLsizei n, GLuint *textures);
extern PristonGlGenTexturesFunction PristonGlGenTextures;
#define glGenTextures PristonGlGenTextures

using PristonGlGenSamplersFunction = void (APIENTRYP)(GLsizei n, GLuint *samplers);
extern PristonGlGenSamplersFunction PristonGlGenSamplers;
#define glGenSamplers PristonGlGenSamplers

using PristonGlGenVertexArraysFunction = void (APIENTRYP)(GLsizei n, GLuint *arrays);
extern PristonGlGenVertexArraysFunction PristonGlGenVertexArrays;
#define glGenVertexArrays PristonGlGenVertexArrays

using PristonGlGenQueriesFunction = void (APIENTRYP)(GLsizei n, GLuint *ids);
extern PristonGlGenQueriesFunction PristonGlGenQueries;
#define glGenQueries PristonGlGenQueries

using PristonGlQueryCounterFunction = void (APIENTRYP)(GLuint id, GLenum target);
extern PristonGlQueryCounterFunction PristonGlQueryCounter;
#define glQueryCounter PristonGlQueryCounter

using PristonGlGetAttribLocationFunction = GLint (APIENTRYP)(GLuint program, const GLchar *name);
extern PristonGlGetAttribLocationFunction PristonGlGetAttribLocation;
#define glGetAttribLocation PristonGlGetAttribLocation

using PristonGlGetActiveUniformBlockivFunction = void (APIENTRYP)(GLuint program, GLuint uniformBlockIndex, GLenum pname, GLint *params);
extern PristonGlGetActiveUniformBlockivFunction PristonGlGetActiveUniformBlockiv;
#define glGetActiveUniformBlockiv PristonGlGetActiveUniformBlockiv

using PristonGlGetErrorFunction = GLenum (APIENTRYP)(void);
extern PristonGlGetErrorFunction PristonGlGetError;
#define glGetError PristonGlGetError

using PristonGlGetFloatvFunction = void (APIENTRYP)(GLenum pname, GLfloat *data);
extern PristonGlGetFloatvFunction PristonGlGetFloatv;
#define glGetFloatv PristonGlGetFloatv

using PristonGlGetIntegervFunction = void (APIENTRYP)(GLenum pname, GLint *data);
extern PristonGlGetIntegervFunction PristonGlGetIntegerv;
#define glGetIntegerv PristonGlGetIntegerv

using PristonGlGetProgramInfoLogFunction = void (APIENTRYP)(GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
extern PristonGlGetProgramInfoLogFunction PristonGlGetProgramInfoLog;
#define glGetProgramInfoLog PristonGlGetProgramInfoLog

using PristonGlGetProgramivFunction = void (APIENTRYP)(GLuint program, GLenum pname, GLint *params);
extern PristonGlGetProgramivFunction PristonGlGetProgramiv;
#define glGetProgramiv PristonGlGetProgramiv

using PristonGlGetQueryObjectuivFunction = void (APIENTRYP)(GLuint id, GLenum pname, GLuint *params);
extern PristonGlGetQueryObjectuivFunction PristonGlGetQueryObjectuiv;
#define glGetQueryObjectuiv PristonGlGetQueryObjectuiv

using PristonGlGetQueryObjectui64vFunction = void (APIENTRYP)(GLuint id, GLenum pname, GLuint64 *params);
extern PristonGlGetQueryObjectui64vFunction PristonGlGetQueryObjectui64v;
#define glGetQueryObjectui64v PristonGlGetQueryObjectui64v

using PristonGlGetShaderInfoLogFunction = void (APIENTRYP)(GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
extern PristonGlGetShaderInfoLogFunction PristonGlGetShaderInfoLog;
#define glGetShaderInfoLog PristonGlGetShaderInfoLog

using PristonGlGetShaderivFunction = void (APIENTRYP)(GLuint shader, GLenum pname, GLint *params);
extern PristonGlGetShaderivFunction PristonGlGetShaderiv;
#define glGetShaderiv PristonGlGetShaderiv

using PristonGlGetStringFunction = const GLubyte * (APIENTRYP)(GLenum name);
extern PristonGlGetStringFunction PristonGlGetString;
#define glGetString PristonGlGetString

using PristonGlGetUniformLocationFunction = GLint (APIENTRYP)(GLuint program, const GLchar *name);
extern PristonGlGetUniformLocationFunction PristonGlGetUniformLocation;
#define glGetUniformLocation PristonGlGetUniformLocation

using PristonGlGetUniformBlockIndexFunction = GLuint (APIENTRYP)(GLuint program, const GLchar *uniformBlockName);
extern PristonGlGetUniformBlockIndexFunction PristonGlGetUniformBlockIndex;
#define glGetUniformBlockIndex PristonGlGetUniformBlockIndex

using PristonGlLinkProgramFunction = void (APIENTRYP)(GLuint program);
extern PristonGlLinkProgramFunction PristonGlLinkProgram;
#define glLinkProgram PristonGlLinkProgram

using PristonGlPixelStoreiFunction = void (APIENTRYP)(GLenum pname, GLint param);
extern PristonGlPixelStoreiFunction PristonGlPixelStorei;
#define glPixelStorei PristonGlPixelStorei

using PristonGlReadPixelsFunction = void (APIENTRYP)(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void *pixels);
extern PristonGlReadPixelsFunction PristonGlReadPixels;
#define glReadPixels PristonGlReadPixels

using PristonGlReadBufferFunction = void (APIENTRYP)(GLenum src);
extern PristonGlReadBufferFunction PristonGlReadBuffer;
#define glReadBuffer PristonGlReadBuffer

using PristonGlShaderSourceFunction = void (APIENTRYP)(GLuint shader, GLsizei count, const GLchar *const*string, const GLint *length);
extern PristonGlShaderSourceFunction PristonGlShaderSource;
#define glShaderSource PristonGlShaderSource

using PristonGlTexImage2DFunction = void (APIENTRYP)(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void *pixels);
extern PristonGlTexImage2DFunction PristonGlTexImage2D;
#define glTexImage2D PristonGlTexImage2D

using PristonGlTexImage3DFunction = void (APIENTRYP)(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLsizei depth, GLint border, GLenum format, GLenum type, const void *pixels);
extern PristonGlTexImage3DFunction PristonGlTexImage3D;
#define glTexImage3D PristonGlTexImage3D

using PristonGlTexSubImage2DFunction = void (APIENTRYP)(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels);
extern PristonGlTexSubImage2DFunction PristonGlTexSubImage2D;
#define glTexSubImage2D PristonGlTexSubImage2D

using PristonGlTexParameterfFunction = void (APIENTRYP)(GLenum target, GLenum pname, GLfloat param);
extern PristonGlTexParameterfFunction PristonGlTexParameterf;
#define glTexParameterf PristonGlTexParameterf

using PristonGlTexParameteriFunction = void (APIENTRYP)(GLenum target, GLenum pname, GLint param);
extern PristonGlTexParameteriFunction PristonGlTexParameteri;
#define glTexParameteri PristonGlTexParameteri

using PristonGlSamplerParameteriFunction = void (APIENTRYP)(GLuint sampler, GLenum pname, GLint param);
extern PristonGlSamplerParameteriFunction PristonGlSamplerParameteri;
#define glSamplerParameteri PristonGlSamplerParameteri
using PristonGlSamplerParameterfFunction = void (APIENTRYP)(GLuint sampler, GLenum pname, GLfloat param);
extern PristonGlSamplerParameterfFunction PristonGlSamplerParameterf;
#define glSamplerParameterf PristonGlSamplerParameterf

using PristonGlUniform1fFunction = void (APIENTRYP)(GLint location, GLfloat v0);
extern PristonGlUniform1fFunction PristonGlUniform1f;
#define glUniform1f PristonGlUniform1f

using PristonGlUniform1iFunction = void (APIENTRYP)(GLint location, GLint v0);
extern PristonGlUniform1iFunction PristonGlUniform1i;
#define glUniform1i PristonGlUniform1i

using PristonGlUniform2fFunction = void (APIENTRYP)(GLint location, GLfloat v0, GLfloat v1);
extern PristonGlUniform2fFunction PristonGlUniform2f;
#define glUniform2f PristonGlUniform2f

using PristonGlUniform3fFunction = void (APIENTRYP)(GLint location, GLfloat v0, GLfloat v1, GLfloat v2);
extern PristonGlUniform3fFunction PristonGlUniform3f;
#define glUniform3f PristonGlUniform3f

using PristonGlUniform3fvFunction = void (APIENTRYP)(GLint location, GLsizei count, const GLfloat *value);
extern PristonGlUniform3fvFunction PristonGlUniform3fv;
#define glUniform3fv PristonGlUniform3fv

using PristonGlUniform4fFunction = void (APIENTRYP)(GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3);
extern PristonGlUniform4fFunction PristonGlUniform4f;
#define glUniform4f PristonGlUniform4f

using PristonGlUniform4fvFunction = void (APIENTRYP)(GLint location, GLsizei count, const GLfloat *value);
extern PristonGlUniform4fvFunction PristonGlUniform4fv;
#define glUniform4fv PristonGlUniform4fv

using PristonGlUniformMatrix4fvFunction = void (APIENTRYP)(GLint location, GLsizei count, GLboolean transpose, const GLfloat *value);
extern PristonGlUniformMatrix4fvFunction PristonGlUniformMatrix4fv;
#define glUniformMatrix4fv PristonGlUniformMatrix4fv

using PristonGlUniformBlockBindingFunction = void (APIENTRYP)(GLuint program, GLuint uniformBlockIndex, GLuint uniformBlockBinding);
extern PristonGlUniformBlockBindingFunction PristonGlUniformBlockBinding;
#define glUniformBlockBinding PristonGlUniformBlockBinding

using PristonGlUseProgramFunction = void (APIENTRYP)(GLuint program);
extern PristonGlUseProgramFunction PristonGlUseProgram;
#define glUseProgram PristonGlUseProgram

using PristonGlVertexAttribPointerFunction = void (APIENTRYP)(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer);
extern PristonGlVertexAttribPointerFunction PristonGlVertexAttribPointer;
#define glVertexAttribPointer PristonGlVertexAttribPointer
using PristonGlVertexAttribIPointerFunction = void (APIENTRYP)(GLuint index, GLint size, GLenum type, GLsizei stride, const void *pointer);
extern PristonGlVertexAttribIPointerFunction PristonGlVertexAttribIPointer;
#define glVertexAttribIPointer PristonGlVertexAttribIPointer

using PristonGlViewportFunction = void (APIENTRYP)(GLint x, GLint y, GLsizei width, GLsizei height);
extern PristonGlViewportFunction PristonGlViewport;
#define glViewport PristonGlViewport

using PristonGlBindRenderbufferFunction = void (APIENTRYP)(GLenum target, GLuint renderbuffer);
extern PristonGlBindRenderbufferFunction PristonGlBindRenderbuffer;
#define glBindRenderbuffer PristonGlBindRenderbuffer

using PristonGlDeleteRenderbuffersFunction = void (APIENTRYP)(GLsizei n, const GLuint *renderbuffers);
extern PristonGlDeleteRenderbuffersFunction PristonGlDeleteRenderbuffers;
#define glDeleteRenderbuffers PristonGlDeleteRenderbuffers

using PristonGlFramebufferRenderbufferFunction = void (APIENTRYP)(GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer);
extern PristonGlFramebufferRenderbufferFunction PristonGlFramebufferRenderbuffer;
#define glFramebufferRenderbuffer PristonGlFramebufferRenderbuffer

using PristonGlGenRenderbuffersFunction = void (APIENTRYP)(GLsizei n, GLuint *renderbuffers);
extern PristonGlGenRenderbuffersFunction PristonGlGenRenderbuffers;
#define glGenRenderbuffers PristonGlGenRenderbuffers

using PristonGlRenderbufferStorageMultisampleFunction = void (APIENTRYP)(GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height);
extern PristonGlRenderbufferStorageMultisampleFunction PristonGlRenderbufferStorageMultisample;
#define glRenderbufferStorageMultisample PristonGlRenderbufferStorageMultisample
using PristonGlCompressedTexImage2DFunction = void (APIENTRYP)(GLenum target, GLint level, GLenum internalformat, GLsizei width, GLsizei height, GLint border, GLsizei imageSize, const void *data);
extern PristonGlCompressedTexImage2DFunction PristonGlCompressedTexImage2D;
#define glCompressedTexImage2D PristonGlCompressedTexImage2D
using PristonGlGenerateMipmapFunction = void (APIENTRYP)(GLenum target);
extern PristonGlGenerateMipmapFunction PristonGlGenerateMipmap;
#define glGenerateMipmap PristonGlGenerateMipmap
