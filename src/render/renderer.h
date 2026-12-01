#pragma once

#include "dome.h"
#include "gl/gl.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace dc
{
enum class Body : int
{
  terran = 0,
  gas = 1,
  lava = 2,
  ice = 3,
  rock = 4,
  star = 5,
};

struct PlanetVisual
{
  vec3 dir{0.f, 0.f, 1.f};
  float radius_deg = 3.f;
  vec3 axis{0.f, 0.f, 1.f};
  float spin = 0.f;
  vec3 team{0.7f, 0.7f, 0.75f};
  float halo = 0.25f;
  Body body = Body::rock;
  float seed = 0.f;
  float selected = 0.f;
  float extent = 1.6f;
  float ring_inner = 0.f;
  float ring_outer = 0.f;
  float ring_opacity = 0.f;
  float label = -1.f;
};

struct Spark
{
  vec3 dir;
  float size_deg = 0.2f;
  vec3 color{1.f, 1.f, 1.f};
  float intensity = 1.f;
};

struct Frame
{
  std::vector<PlanetVisual> planets;
  std::vector<Spark> sparks;
  vec3 sun_dir{0.f, 0.f, 1.f};
  float sun_distance = 1.7f;
  float time = 0.f;
  float exposure = 1.f;
  float bloom = 0.06f;
};

struct SeatView
{
  vec3 eye{0.f, -0.45f, 0.06f};
  float yaw_deg = 0.f;
  float pitch_deg = 32.f;
  float hfov_deg = 100.f;
};

struct Program
{
  GLuint id = 0;
  GLint loc(const char* name) const { return glGetUniformLocation(id, name); }
};

struct Target
{
  GLuint tex = 0;
  GLuint fbo = 0;
  int w = 0;
  int h = 0;
};

class Renderer
{
public:
  bool init(int dome_size, const std::filesystem::path& shader_dir, float seed);
  void shutdown();

  bool reload_shaders();
  void render_background();
  void render(const Frame& frame);
  void render_seat_preview(const SeatView& view, int width, int height);

  int dome_size() const { return m_size; }
  GLuint dome_texture() const { return m_ldr.tex; }
  GLuint dome_framebuffer() const { return m_ldr.fbo; }
  GLuint preview_texture() const { return m_preview.tex; }
  void present(int width, int height, bool preview, const SeatView& view);

  void read_rgba(GLuint texture, int level, int width, int height, std::vector<std::uint8_t>& out);

private:
  bool build(Program& p, const char* vert, const char* frag);
  Target make_target(int w, int h, GLenum format, int levels = 1);
  void destroy(Target& t);
  void fullscreen(const Target& dst);
  void set_preview_uniforms(const SeatView& view, float aspect);

  std::filesystem::path m_shader_dir;
  int m_size = 0;
  float m_seed = 0.f;

  Program m_sky, m_planet, m_spark, m_down, m_up, m_composite, m_preview_prog, m_present;
  Target m_background, m_hdr, m_ldr, m_preview;
  std::vector<Target> m_bloom;
  GLuint m_vao = 0;
  GLuint m_planet_buffer = 0;
  GLuint m_spark_buffer = 0;
  std::size_t m_planet_capacity = 0;
  std::size_t m_spark_capacity = 0;
};
}
