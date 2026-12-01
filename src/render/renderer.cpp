#include "renderer.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace dc
{
namespace
{
struct PlanetGPU
{
  float dir_radius[4];
  float axis_spin[4];
  float team_halo[4];
  float bbox[4];
  float kind[4];
  float ring[4];
};
static_assert(sizeof(PlanetGPU) == 96);

struct SparkGPU
{
  float dir_size[4];
  float color[4];
};
static_assert(sizeof(SparkGPU) == 32);

bool read_source(const std::filesystem::path& file, std::string& out, int depth)
{
  if (depth > 8)
    return false;
  std::ifstream in(file);
  if (!in)
  {
    std::fprintf(stderr, "shader: cannot open %s\n", file.c_str());
    return false;
  }
  std::string line;
  while (std::getline(in, line))
  {
    if (line.rfind("#include \"", 0) == 0)
    {
      auto end = line.find('"', 10);
      if (end == std::string::npos)
        return false;
      if (!read_source(file.parent_path() / line.substr(10, end - 10), out, depth + 1))
        return false;
      continue;
    }
    out += line;
    out += '\n';
  }
  return true;
}

GLuint compile(GLenum stage, const std::filesystem::path& file)
{
  std::string src;
  if (!read_source(file, src, 0))
    return 0;
  GLuint s = glCreateShader(stage);
  const char* ptr = src.c_str();
  glShaderSource(s, 1, &ptr, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok)
  {
    char log[8192];
    glGetShaderInfoLog(s, sizeof(log), nullptr, log);
    std::fprintf(stderr, "shader %s:\n%s\n", file.c_str(), log);
    glDeleteShader(s);
    return 0;
  }
  return s;
}

vec2 cone_bbox_extend(vec3 axis, float half_angle, vec2& lo, vec2& hi)
{
  vec3 a = normalize(axis);
  vec3 ref = std::fabs(a.z) < 0.9f ? vec3{0.f, 0.f, 1.f} : vec3{1.f, 0.f, 0.f};
  vec3 u = normalize(cross(ref, a));
  vec3 v = cross(a, u);
  float c = std::cos(half_angle), s = std::sin(half_angle);
  lo = {1e9f, 1e9f};
  hi = {-1e9f, -1e9f};
  constexpr int samples = 48;
  for (int i = 0; i < samples; ++i)
  {
    float t = 2.f * pi * float(i) / float(samples);
    vec3 d = a * c + (u * std::cos(t) + v * std::sin(t)) * s;
    vec2 f = fisheye(d);
    lo.x = std::min(lo.x, f.x);
    lo.y = std::min(lo.y, f.y);
    hi.x = std::max(hi.x, f.x);
    hi.y = std::max(hi.y, f.y);
  }
  vec2 centre = fisheye(a);
  lo.x = std::min(lo.x, centre.x);
  lo.y = std::min(lo.y, centre.y);
  hi.x = std::max(hi.x, centre.x);
  hi.y = std::max(hi.y, centre.y);
  return centre;
}
}

bool Renderer::build(Program& p, const char* vert, const char* frag)
{
  GLuint vs = compile(GL_VERTEX_SHADER, m_shader_dir / vert);
  GLuint fs = compile(GL_FRAGMENT_SHADER, m_shader_dir / frag);
  if (!vs || !fs)
    return false;
  GLuint prog = glCreateProgram();
  glAttachShader(prog, vs);
  glAttachShader(prog, fs);
  glLinkProgram(prog);
  glDeleteShader(vs);
  glDeleteShader(fs);
  GLint ok = 0;
  glGetProgramiv(prog, GL_LINK_STATUS, &ok);
  if (!ok)
  {
    char log[8192];
    glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
    std::fprintf(stderr, "link %s + %s:\n%s\n", vert, frag, log);
    glDeleteProgram(prog);
    return false;
  }
  if (p.id)
    glDeleteProgram(p.id);
  p.id = prog;
  return true;
}

Target Renderer::make_target(int w, int h, GLenum format, int levels)
{
  Target t;
  t.w = w;
  t.h = h;
  glCreateTextures(GL_TEXTURE_2D, 1, &t.tex);
  glTextureStorage2D(t.tex, levels, format, w, h);
  glTextureParameteri(t.tex, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
  glTextureParameteri(t.tex, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTextureParameteri(t.tex, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTextureParameteri(t.tex, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glCreateFramebuffers(1, &t.fbo);
  glNamedFramebufferTexture(t.fbo, GL_COLOR_ATTACHMENT0, t.tex, 0);
  if (glCheckNamedFramebufferStatus(t.fbo, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    std::fprintf(stderr, "framebuffer %dx%d incomplete\n", w, h);
  return t;
}

void Renderer::destroy(Target& t)
{
  if (t.fbo)
    glDeleteFramebuffers(1, &t.fbo);
  if (t.tex)
    glDeleteTextures(1, &t.tex);
  t = {};
}

void Renderer::fullscreen(const Target& dst)
{
  glBindFramebuffer(GL_FRAMEBUFFER, dst.fbo);
  glViewport(0, 0, dst.w, dst.h);
  glDrawArrays(GL_TRIANGLES, 0, 3);
}

bool Renderer::reload_shaders()
{
  bool ok = true;
  ok &= build(m_sky, "fullscreen.vert", "sky.frag");
  ok &= build(m_planet, "planet.vert", "planet.frag");
  ok &= build(m_spark, "spark.vert", "spark.frag");
  ok &= build(m_down, "fullscreen.vert", "bloom_down.frag");
  ok &= build(m_up, "fullscreen.vert", "bloom_up.frag");
  ok &= build(m_composite, "fullscreen.vert", "composite.frag");
  ok &= build(m_preview_prog, "fullscreen.vert", "preview.frag");
  ok &= build(m_present, "fullscreen.vert", "present.frag");
  return ok;
}

bool Renderer::init(int dome_size, const std::filesystem::path& shader_dir, float seed)
{
  m_size = dome_size;
  m_shader_dir = shader_dir;
  m_seed = seed;
  if (!reload_shaders())
    return false;

  m_background = make_target(m_size, m_size, GL_RGBA16F);
  m_hdr = make_target(m_size, m_size, GL_RGBA16F);
  int levels = 1;
  while ((m_size >> levels) > 0)
    ++levels;
  m_ldr = make_target(m_size, m_size, GL_RGBA8, levels);
  for (int s = m_size / 2; s >= 32; s /= 2)
    m_bloom.push_back(make_target(s, s, GL_RGBA16F));

  glCreateVertexArrays(1, &m_vao);
  glCreateBuffers(1, &m_planet_buffer);
  glCreateBuffers(1, &m_spark_buffer);
  return true;
}

void Renderer::shutdown()
{
  for (auto* p : {&m_sky, &m_planet, &m_spark, &m_down, &m_up, &m_composite, &m_preview_prog, &m_present})
    if (p->id)
      glDeleteProgram(p->id);
  destroy(m_background);
  destroy(m_hdr);
  destroy(m_ldr);
  destroy(m_preview);
  for (auto& t : m_bloom)
    destroy(t);
  m_bloom.clear();
  if (m_vao)
    glDeleteVertexArrays(1, &m_vao);
  GLuint bufs[] = {m_planet_buffer, m_spark_buffer};
  glDeleteBuffers(2, bufs);
}

void Renderer::render_background()
{
  glBindVertexArray(m_vao);
  glDisable(GL_BLEND);
  glProgramUniform2f(m_sky.id, m_sky.loc("u_resolution"), float(m_size), float(m_size));
  glProgramUniform1f(m_sky.id, m_sky.loc("u_seed"), m_seed);
  glUseProgram(m_sky.id);
  fullscreen(m_background);
}

void Renderer::render(const Frame& frame)
{
  glBindVertexArray(m_vao);
  glBlitNamedFramebuffer(m_background.fbo, m_hdr.fbo, 0, 0, m_size, m_size, 0, 0, m_size, m_size,
                         GL_COLOR_BUFFER_BIT, GL_NEAREST);

  std::vector<PlanetGPU> planets;
  planets.reserve(frame.planets.size());
  for (const auto& p : frame.planets)
  {
    PlanetGPU g{};
    vec3 d = normalize(p.dir);
    float radius = p.radius_deg * deg;
    g.dir_radius[0] = d.x;
    g.dir_radius[1] = d.y;
    g.dir_radius[2] = d.z;
    g.dir_radius[3] = radius;
    vec3 a = normalize(p.axis);
    g.axis_spin[0] = a.x;
    g.axis_spin[1] = a.y;
    g.axis_spin[2] = a.z;
    g.axis_spin[3] = p.spin;
    g.team_halo[0] = p.team.x;
    g.team_halo[1] = p.team.y;
    g.team_halo[2] = p.team.z;
    g.team_halo[3] = p.halo;
    float cone = std::asin(std::min(std::sin(radius) * p.extent, 0.999f));
    vec2 lo, hi;
    cone_bbox_extend(d, cone * 1.02f, lo, hi);
    float pad = 4.f / float(m_size);
    g.bbox[0] = lo.x - pad;
    g.bbox[1] = lo.y - pad;
    g.bbox[2] = hi.x + pad;
    g.bbox[3] = hi.y + pad;
    g.kind[0] = float(int(p.body));
    g.kind[1] = p.seed;
    g.kind[2] = p.selected;
    g.kind[3] = p.extent;
    g.ring[0] = p.ring_inner;
    g.ring[1] = p.ring_outer;
    g.ring[2] = p.ring_opacity;
    g.ring[3] = p.label;
    planets.push_back(g);
  }

  if (!planets.empty())
  {
    std::size_t bytes = planets.size() * sizeof(PlanetGPU);
    if (bytes > m_planet_capacity)
    {
      m_planet_capacity = bytes * 2;
      glNamedBufferData(m_planet_buffer, GLsizeiptr(m_planet_capacity), nullptr, GL_DYNAMIC_DRAW);
    }
    glNamedBufferSubData(m_planet_buffer, 0, GLsizeiptr(bytes), planets.data());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, m_planet_buffer);

    glBindFramebuffer(GL_FRAMEBUFFER, m_hdr.fbo);
    glViewport(0, 0, m_size, m_size);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    vec3 sun = normalize(frame.sun_dir) * frame.sun_distance;
    glProgramUniform2f(m_planet.id, m_planet.loc("u_resolution"), float(m_size), float(m_size));
    glProgramUniform3f(m_planet.id, m_planet.loc("u_sun_pos"), sun.x, sun.y, sun.z);
    glProgramUniform1f(m_planet.id, m_planet.loc("u_time"), frame.time);
    glUseProgram(m_planet.id);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(planets.size()));
  }

  if (!frame.sparks.empty())
  {
    std::vector<SparkGPU> sparks;
    sparks.reserve(frame.sparks.size());
    for (const auto& s : frame.sparks)
    {
      vec3 d = normalize(s.dir);
      sparks.push_back({{d.x, d.y, d.z, s.size_deg * deg}, {s.color.x, s.color.y, s.color.z, s.intensity}});
    }
    std::size_t bytes = sparks.size() * sizeof(SparkGPU);
    if (bytes > m_spark_capacity)
    {
      m_spark_capacity = bytes * 2;
      glNamedBufferData(m_spark_buffer, GLsizeiptr(m_spark_capacity), nullptr, GL_DYNAMIC_DRAW);
    }
    glNamedBufferSubData(m_spark_buffer, 0, GLsizeiptr(bytes), sparks.data());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, m_spark_buffer);

    glBindFramebuffer(GL_FRAMEBUFFER, m_hdr.fbo);
    glViewport(0, 0, m_size, m_size);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glProgramUniform2f(m_spark.id, m_spark.loc("u_resolution"), float(m_size), float(m_size));
    glUseProgram(m_spark.id);
    glDrawArrays(GL_POINTS, 0, GLsizei(sparks.size()));
    glDisable(GL_PROGRAM_POINT_SIZE);
  }

  glDisable(GL_BLEND);
  glUseProgram(m_down.id);
  GLuint src = m_hdr.tex;
  int src_size = m_size;
  for (auto& level : m_bloom)
  {
    glProgramUniform2f(m_down.id, m_down.loc("u_src_texel"), 1.f / float(src_size), 1.f / float(src_size));
    glBindTextureUnit(0, src);
    fullscreen(level);
    src = level.tex;
    src_size = level.w;
  }

  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  glUseProgram(m_up.id);
  for (std::size_t i = m_bloom.size() - 1; i > 0; --i)
  {
    const Target& from = m_bloom[i];
    glProgramUniform2f(m_up.id, m_up.loc("u_src_texel"), 1.f / float(from.w), 1.f / float(from.h));
    glBindTextureUnit(0, from.tex);
    fullscreen(m_bloom[i - 1]);
  }
  glDisable(GL_BLEND);

  glUseProgram(m_composite.id);
  glProgramUniform1i(m_composite.id, m_composite.loc("u_hdr"), 0);
  glProgramUniform1i(m_composite.id, m_composite.loc("u_bloom"), 1);
  glProgramUniform1f(m_composite.id, m_composite.loc("u_bloom_strength"), frame.bloom);
  glProgramUniform1f(m_composite.id, m_composite.loc("u_exposure"), frame.exposure);
  glProgramUniform2f(m_composite.id, m_composite.loc("u_resolution"), float(m_size), float(m_size));
  glBindTextureUnit(0, m_hdr.tex);
  glBindTextureUnit(1, m_bloom.front().tex);
  fullscreen(m_ldr);
  glGenerateTextureMipmap(m_ldr.tex);
}

void Renderer::set_preview_uniforms(const SeatView& view, float aspect)
{
  float yaw = view.yaw_deg * deg, pitch = view.pitch_deg * deg;
  vec3 forward{std::cos(pitch) * std::sin(yaw), std::cos(pitch) * std::cos(yaw), std::sin(pitch)};
  vec3 right = normalize(cross(forward, vec3{0.f, 0.f, 1.f}));
  vec3 up = cross(right, forward);
  GLuint id = m_preview_prog.id;
  glProgramUniform1i(id, m_preview_prog.loc("u_dome"), 0);
  glProgramUniform3f(id, m_preview_prog.loc("u_eye"), view.eye.x, view.eye.y, view.eye.z);
  glProgramUniform3f(id, m_preview_prog.loc("u_right"), right.x, right.y, right.z);
  glProgramUniform3f(id, m_preview_prog.loc("u_up"), up.x, up.y, up.z);
  glProgramUniform3f(id, m_preview_prog.loc("u_forward"), forward.x, forward.y, forward.z);
  glProgramUniform1f(id, m_preview_prog.loc("u_tan_half_fov"), std::tan(0.5f * view.hfov_deg * deg));
  glProgramUniform1f(id, m_preview_prog.loc("u_aspect"), aspect);
}

void Renderer::render_seat_preview(const SeatView& view, int width, int height)
{
  if (m_preview.w != width || m_preview.h != height)
  {
    destroy(m_preview);
    m_preview = make_target(width, height, GL_RGBA8);
  }
  set_preview_uniforms(view, float(width) / float(height));
  glBindVertexArray(m_vao);
  glDisable(GL_BLEND);
  glUseProgram(m_preview_prog.id);
  glBindTextureUnit(0, m_ldr.tex);
  fullscreen(m_preview);
}

void Renderer::present(int width, int height, bool preview, const SeatView& view)
{
  glBindVertexArray(m_vao);
  glDisable(GL_BLEND);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, width, height);
  glBindTextureUnit(0, m_ldr.tex);
  if (preview)
  {
    set_preview_uniforms(view, float(width) / float(std::max(height, 1)));
    glUseProgram(m_preview_prog.id);
  }
  else
  {
    glProgramUniform1i(m_present.id, m_present.loc("u_tex"), 0);
    glProgramUniform2f(m_present.id, m_present.loc("u_window"), float(width), float(height));
    glUseProgram(m_present.id);
  }
  glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Renderer::read_rgba(GLuint texture, int level, int width, int height, std::vector<std::uint8_t>& out)
{
  out.resize(std::size_t(width) * std::size_t(height) * 4);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glGetTextureImage(texture, level, GL_RGBA, GL_UNSIGNED_BYTE, GLsizei(out.size()), out.data());
}
}
