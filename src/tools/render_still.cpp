#include "demo_scene.h"
#include "egl_context.h"
#include "render/renderer.h"
#include "render/shader_path.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace
{
void* egl_proc(const char* name)
{
  return reinterpret_cast<void*>(eglGetProcAddress(name));
}

bool write_png(const std::string& path, const std::vector<std::uint8_t>& rgba, int w, int h)
{
  std::vector<std::uint8_t> rgb(std::size_t(w) * std::size_t(h) * 3);
  for (std::size_t i = 0, n = std::size_t(w) * std::size_t(h); i < n; ++i)
    std::memcpy(&rgb[i * 3], &rgba[i * 4], 3);
  stbi_flip_vertically_on_write(1);
  stbi_write_png_compression_level = 6;
  bool ok = stbi_write_png(path.c_str(), w, h, 3, rgb.data(), w * 3) != 0;
  std::printf("%s %s (%dx%d)\n", ok ? "wrote" : "FAILED", path.c_str(), w, h);
  return ok;
}

void usage()
{
  std::printf("render_still [--size N] [--time T] [--seed S] [--out DIR] [--shaders DIR] [--only INDEX] [--no-sparks] [--no-planets]\n");
}
}

int main(int argc, char** argv)
{
  int size = 4096;
  float time = 12.f;
  unsigned seed = 7;
  std::string out = ".";
  std::string shaders;
  int only = -1;
  bool no_sparks = false, no_planets = false;
  for (int i = 1; i < argc; ++i)
  {
    std::string a = argv[i];
    auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "--size")
      size = std::atoi(next());
    else if (a == "--time")
      time = float(std::atof(next()));
    else if (a == "--seed")
      seed = unsigned(std::atoi(next()));
    else if (a == "--out")
      out = next();
    else if (a == "--shaders")
      shaders = next();
    else if (a == "--only")
      only = std::atoi(next());
    else if (a == "--no-sparks")
      no_sparks = true;
    else if (a == "--no-planets")
      no_planets = true;
    else
    {
      usage();
      return a == "--help" ? 0 : 1;
    }
  }

  dc::HeadlessContext egl;
  if (!egl.create())
    return 1;
  if (!gl::load(egl_proc))
  {
    std::fprintf(stderr, "missing GL function %s\n", gl::missing());
    return 1;
  }
  std::printf("GL %s on %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
  gl::enable_debug_output();

  dc::Renderer renderer;
  if (!renderer.init(size, dc::find_shader_dir(shaders, DC_SHADER_DIR), float(seed % 97)))
    return 1;

  auto t0 = std::chrono::steady_clock::now();
  renderer.render_background();
  glFinish();
  auto t1 = std::chrono::steady_clock::now();
  dc::Frame frame = dc::demo_frame(time, seed);
  if (only >= 0 && only < int(frame.planets.size()))
  {
    frame.planets = {frame.planets[std::size_t(only)]};
    frame.sparks.clear();
  }
  if (no_sparks)
    frame.sparks.clear();
  if (no_planets)
    frame.planets.clear();
  renderer.render(frame);
  glFinish();
  auto t2 = std::chrono::steady_clock::now();
  auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
  std::printf("background %.1f ms, frame %.1f ms\n", ms(t0, t1), ms(t1, t2));

  std::vector<std::uint8_t> pixels;
  renderer.read_rgba(renderer.dome_texture(), 0, size, size, pixels);
  write_png(out + "/domemaster_" + std::to_string(size) + ".png", pixels, size, size);
  int small = size / 4;
  renderer.read_rgba(renderer.dome_texture(), 2, small, small, pixels);
  write_png(out + "/domemaster_" + std::to_string(small) + ".png", pixels, small, small);

  const struct
  {
    const char* name;
    dc::SeatView view;
  } seats[] = {
      {"seat_front", {{0.f, -0.45f, 0.06f}, 0.f, 32.f, 100.f}},
      {"seat_side", {{-0.4f, 0.1f, 0.06f}, 80.f, 28.f, 100.f}},
      {"seat_up", {{0.f, -0.2f, 0.06f}, 0.f, 70.f, 110.f}},
  };
  for (const auto& s : seats)
  {
    renderer.render_seat_preview(s.view, 1920, 1080);
    renderer.read_rgba(renderer.preview_texture(), 0, 1920, 1080, pixels);
    write_png(out + "/preview_" + s.name + ".png", pixels, 1920, 1080);
  }

  renderer.shutdown();
  egl.destroy();
  return 0;
}
