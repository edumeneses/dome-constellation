#include "gl.h"

#include <cstdio>

namespace gl
{
#define DC_GL_DEFINE(type, name) type name = nullptr;
DC_GL_FUNCTIONS(DC_GL_DEFINE)
#undef DC_GL_DEFINE

namespace
{
const char* g_missing = nullptr;

void APIENTRY debug_callback(GLenum, GLenum type, GLuint, GLenum severity, GLsizei,
                               const GLchar* message, const void*)
{
  if (severity == GL_DEBUG_SEVERITY_NOTIFICATION)
    return;
  std::fprintf(stderr, "[gl %s] %s\n", type == GL_DEBUG_TYPE_ERROR ? "error" : "debug",
               message);
}
}

bool load(GetProc get_proc)
{
#define DC_GL_LOAD(type, name)                                \
  name = reinterpret_cast<type>(get_proc(#name));             \
  if (!name)                                                  \
  {                                                           \
    g_missing = #name;                                        \
    return false;                                             \
  }
  DC_GL_FUNCTIONS(DC_GL_LOAD)
#undef DC_GL_LOAD
  return true;
}

const char* missing()
{
  return g_missing;
}

void enable_debug_output()
{
  glEnable(GL_DEBUG_OUTPUT);
  glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
  glDebugMessageCallback(debug_callback, nullptr);
}
}
