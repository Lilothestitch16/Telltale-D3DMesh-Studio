#pragma once
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#define GL_FUNCS(X) \
 X(PFNGLBLENDFUNCSEPARATEPROC,glBlendFuncSeparate) X(PFNGLCREATESHADERPROC,glCreateShader) X(PFNGLSHADERSOURCEPROC,glShaderSource) X(PFNGLCOMPILESHADERPROC,glCompileShader) X(PFNGLGETSHADERIVPROC,glGetShaderiv) \
 X(PFNGLGETSHADERINFOLOGPROC,glGetShaderInfoLog) X(PFNGLDELETESHADERPROC,glDeleteShader) X(PFNGLCREATEPROGRAMPROC,glCreateProgram) X(PFNGLATTACHSHADERPROC,glAttachShader) \
 X(PFNGLLINKPROGRAMPROC,glLinkProgram) X(PFNGLGETPROGRAMIVPROC,glGetProgramiv) X(PFNGLGETPROGRAMINFOLOGPROC,glGetProgramInfoLog) X(PFNGLDELETEPROGRAMPROC,glDeleteProgram) \
 X(PFNGLUSEPROGRAMPROC,glUseProgram) X(PFNGLGETUNIFORMLOCATIONPROC,glGetUniformLocation) X(PFNGLGETACTIVEUNIFORMPROC,glGetActiveUniform) X(PFNGLGETUNIFORMFVPROC,glGetUniformfv) \
 X(PFNGLUNIFORM1IPROC,glUniform1i) X(PFNGLUNIFORM1FPROC,glUniform1f) X(PFNGLUNIFORM2FVPROC,glUniform2fv) X(PFNGLUNIFORM3FVPROC,glUniform3fv) X(PFNGLUNIFORM4FVPROC,glUniform4fv) \
 X(PFNGLUNIFORMMATRIX4FVPROC,glUniformMatrix4fv) X(PFNGLGENVERTEXARRAYSPROC,glGenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC,glBindVertexArray) X(PFNGLDELETEVERTEXARRAYSPROC,glDeleteVertexArrays) \
 X(PFNGLGENBUFFERSPROC,glGenBuffers) X(PFNGLBINDBUFFERPROC,glBindBuffer) X(PFNGLBUFFERDATAPROC,glBufferData) X(PFNGLBUFFERSUBDATAPROC,glBufferSubData) X(PFNGLDELETEBUFFERSPROC,glDeleteBuffers) \
 X(PFNGLENABLEVERTEXATTRIBARRAYPROC,glEnableVertexAttribArray) X(PFNGLVERTEXATTRIBPOINTERPROC,glVertexAttribPointer) X(PFNGLGENFRAMEBUFFERSPROC,glGenFramebuffers) \
 X(PFNGLBINDFRAMEBUFFERPROC,glBindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC,glFramebufferTexture2D) X(PFNGLGENRENDERBUFFERSPROC,glGenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC,glBindRenderbuffer) \
 X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC,glRenderbufferStorageMultisample) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC,glFramebufferRenderbuffer) X(PFNGLBLITFRAMEBUFFERPROC,glBlitFramebuffer) \
 X(PFNGLGENERATEMIPMAPPROC,glGenerateMipmap) X(PFNGLACTIVETEXTUREPROC,glActiveTexture) X(PFNGLCOMPRESSEDTEXIMAGE2DPROC,glCompressedTexImage2D) X(PFNGLBINDATTRIBLOCATIONPROC,glBindAttribLocation)
#define X(t, n) extern t p_##n;
GL_FUNCS(X)
#undef X
#define glBlendFuncSeparate p_glBlendFuncSeparate
#define glCreateShader p_glCreateShader
#define glShaderSource p_glShaderSource
#define glCompileShader p_glCompileShader
#define glGetShaderiv p_glGetShaderiv
#define glGetShaderInfoLog p_glGetShaderInfoLog
#define glDeleteShader p_glDeleteShader
#define glCreateProgram p_glCreateProgram
#define glAttachShader p_glAttachShader
#define glLinkProgram p_glLinkProgram
#define glGetProgramiv p_glGetProgramiv
#define glGetProgramInfoLog p_glGetProgramInfoLog
#define glDeleteProgram p_glDeleteProgram
#define glUseProgram p_glUseProgram
#define glGetUniformLocation p_glGetUniformLocation
#define glGetActiveUniform p_glGetActiveUniform
#define glGetUniformfv p_glGetUniformfv
#define glUniform1i p_glUniform1i
#define glUniform1f p_glUniform1f
#define glUniform2fv p_glUniform2fv
#define glUniform3fv p_glUniform3fv
#define glUniform4fv p_glUniform4fv
#define glUniformMatrix4fv p_glUniformMatrix4fv
#define glGenVertexArrays p_glGenVertexArrays
#define glBindVertexArray p_glBindVertexArray
#define glDeleteVertexArrays p_glDeleteVertexArrays
#define glGenBuffers p_glGenBuffers
#define glBindBuffer p_glBindBuffer
#define glBufferData p_glBufferData
#define glBufferSubData p_glBufferSubData
#define glDeleteBuffers p_glDeleteBuffers
#define glEnableVertexAttribArray p_glEnableVertexAttribArray
#define glVertexAttribPointer p_glVertexAttribPointer
#define glGenFramebuffers p_glGenFramebuffers
#define glBindFramebuffer p_glBindFramebuffer
#define glFramebufferTexture2D p_glFramebufferTexture2D
#define glGenRenderbuffers p_glGenRenderbuffers
#define glBindRenderbuffer p_glBindRenderbuffer
#define glRenderbufferStorageMultisample p_glRenderbufferStorageMultisample
#define glFramebufferRenderbuffer p_glFramebufferRenderbuffer
#define glBlitFramebuffer p_glBlitFramebuffer
#define glGenerateMipmap p_glGenerateMipmap
#define glActiveTexture p_glActiveTexture
#define glCompressedTexImage2D p_glCompressedTexImage2D
#define glBindAttribLocation p_glBindAttribLocation
bool loadGL(); // needs a current context
