#pragma once

#include <EGL/egl.h>

namespace dc
{
struct HeadlessContext
{
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLContext context = EGL_NO_CONTEXT;

  bool create();
  void destroy();
};
}
