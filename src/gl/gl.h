#pragma once

#include <GL/glcorearb.h>

#define DC_GL_FUNCTIONS(X)                                                   \
  X(PFNGLGETSTRINGPROC, glGetString)                                         \
  X(PFNGLGETERRORPROC, glGetError)                                           \
  X(PFNGLGETINTEGERVPROC, glGetIntegerv)                                     \
  X(PFNGLENABLEPROC, glEnable)                                               \
  X(PFNGLDISABLEPROC, glDisable)                                             \
  X(PFNGLBLENDFUNCPROC, glBlendFunc)                                         \
  X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate)                         \
  X(PFNGLVIEWPORTPROC, glViewport)                                           \
  X(PFNGLFINISHPROC, glFinish)                                               \
  X(PFNGLPIXELSTOREIPROC, glPixelStorei)                                     \
  X(PFNGLDEBUGMESSAGECALLBACKPROC, glDebugMessageCallback)                   \
  X(PFNGLCREATESHADERPROC, glCreateShader)                                   \
  X(PFNGLSHADERSOURCEPROC, glShaderSource)                                   \
  X(PFNGLCOMPILESHADERPROC, glCompileShader)                                 \
  X(PFNGLGETSHADERIVPROC, glGetShaderiv)                                     \
  X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                           \
  X(PFNGLDELETESHADERPROC, glDeleteShader)                                   \
  X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                                 \
  X(PFNGLATTACHSHADERPROC, glAttachShader)                                   \
  X(PFNGLLINKPROGRAMPROC, glLinkProgram)                                     \
  X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                                   \
  X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)                         \
  X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                                 \
  X(PFNGLUSEPROGRAMPROC, glUseProgram)                                       \
  X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)                       \
  X(PFNGLPROGRAMUNIFORM1IPROC, glProgramUniform1i)                           \
  X(PFNGLPROGRAMUNIFORM1FPROC, glProgramUniform1f)                           \
  X(PFNGLPROGRAMUNIFORM2FPROC, glProgramUniform2f)                           \
  X(PFNGLPROGRAMUNIFORM3FPROC, glProgramUniform3f)                           \
  X(PFNGLPROGRAMUNIFORM4FPROC, glProgramUniform4f)                           \
  X(PFNGLCREATETEXTURESPROC, glCreateTextures)                               \
  X(PFNGLDELETETEXTURESPROC, glDeleteTextures)                               \
  X(PFNGLTEXTURESTORAGE2DPROC, glTextureStorage2D)                           \
  X(PFNGLTEXTURESUBIMAGE2DPROC, glTextureSubImage2D)                         \
  X(PFNGLTEXTUREPARAMETERIPROC, glTextureParameteri)                         \
  X(PFNGLGENERATETEXTUREMIPMAPPROC, glGenerateTextureMipmap)                 \
  X(PFNGLBINDTEXTUREUNITPROC, glBindTextureUnit)                             \
  X(PFNGLGETTEXTUREIMAGEPROC, glGetTextureImage)                             \
  X(PFNGLCREATEFRAMEBUFFERSPROC, glCreateFramebuffers)                       \
  X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)                       \
  X(PFNGLNAMEDFRAMEBUFFERTEXTUREPROC, glNamedFramebufferTexture)             \
  X(PFNGLCHECKNAMEDFRAMEBUFFERSTATUSPROC, glCheckNamedFramebufferStatus)     \
  X(PFNGLCLEARNAMEDFRAMEBUFFERFVPROC, glClearNamedFramebufferfv)             \
  X(PFNGLBLITNAMEDFRAMEBUFFERPROC, glBlitNamedFramebuffer)                   \
  X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)                             \
  X(PFNGLCREATEVERTEXARRAYSPROC, glCreateVertexArrays)                       \
  X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)                       \
  X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)                             \
  X(PFNGLDRAWARRAYSPROC, glDrawArrays)                                       \
  X(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced)                     \
  X(PFNGLCREATEBUFFERSPROC, glCreateBuffers)                                 \
  X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                                 \
  X(PFNGLNAMEDBUFFERDATAPROC, glNamedBufferData)                             \
  X(PFNGLNAMEDBUFFERSUBDATAPROC, glNamedBufferSubData)                       \
  X(PFNGLBINDBUFFERBASEPROC, glBindBufferBase)                               \
  X(PFNGLBINDBUFFERPROC, glBindBuffer)                                       \
  X(PFNGLMAPNAMEDBUFFERRANGEPROC, glMapNamedBufferRange)                     \
  X(PFNGLUNMAPNAMEDBUFFERPROC, glUnmapNamedBuffer)                           \
  X(PFNGLREADPIXELSPROC, glReadPixels)                                       \
  X(PFNGLFENCESYNCPROC, glFenceSync)                                         \
  X(PFNGLCLIENTWAITSYNCPROC, glClientWaitSync)                               \
  X(PFNGLDELETESYNCPROC, glDeleteSync)

namespace gl
{
#define DC_GL_DECLARE(type, name) extern type name;
DC_GL_FUNCTIONS(DC_GL_DECLARE)
#undef DC_GL_DECLARE

using GetProc = void* (*)(const char*);

bool load(GetProc get_proc);
const char* missing();
void enable_debug_output();
}

using namespace gl;
