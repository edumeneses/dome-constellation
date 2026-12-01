#include "egl_context.h"

#include <EGL/eglext.h>

#include <cstdio>

namespace dc
{
bool HeadlessContext::create()
{
  auto query_devices = reinterpret_cast<PFNEGLQUERYDEVICESEXTPROC>(eglGetProcAddress("eglQueryDevicesEXT"));
  auto platform_display
      = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));

  if (query_devices && platform_display)
  {
    EGLDeviceEXT devices[8];
    EGLint count = 0;
    if (query_devices(8, devices, &count))
    {
      for (EGLint i = 0; i < count && display == EGL_NO_DISPLAY; ++i)
      {
        EGLDisplay d = platform_display(EGL_PLATFORM_DEVICE_EXT, devices[i], nullptr);
        if (d != EGL_NO_DISPLAY && eglInitialize(d, nullptr, nullptr))
          display = d;
      }
    }
  }
  if (display == EGL_NO_DISPLAY)
  {
    display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr))
    {
      std::fprintf(stderr, "egl: no display\n");
      return false;
    }
  }

  if (!eglBindAPI(EGL_OPENGL_API))
  {
    std::fprintf(stderr, "egl: desktop OpenGL unavailable\n");
    return false;
  }

  const EGLint config_attribs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
                                   EGL_NONE};
  EGLConfig config;
  EGLint num = 0;
  if (!eglChooseConfig(display, config_attribs, &config, 1, &num) || num < 1)
  {
    std::fprintf(stderr, "egl: no config\n");
    return false;
  }

  const EGLint context_attribs[] = {EGL_CONTEXT_MAJOR_VERSION,
                                    4,
                                    EGL_CONTEXT_MINOR_VERSION,
                                    5,
                                    EGL_CONTEXT_OPENGL_PROFILE_MASK,
                                    EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
                                    EGL_NONE};
  context = eglCreateContext(display, config, EGL_NO_CONTEXT, context_attribs);
  if (context == EGL_NO_CONTEXT)
  {
    std::fprintf(stderr, "egl: cannot create a 4.5 core context\n");
    return false;
  }
  if (!eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context))
  {
    std::fprintf(stderr, "egl: surfaceless make-current failed\n");
    return false;
  }
  return true;
}

void HeadlessContext::destroy()
{
  if (display != EGL_NO_DISPLAY)
  {
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (context != EGL_NO_CONTEXT)
      eglDestroyContext(display, context);
    eglTerminate(display);
  }
  display = EGL_NO_DISPLAY;
  context = EGL_NO_CONTEXT;
}
}
