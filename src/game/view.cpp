#include "view.h"

#include <algorithm>
#include <cmath>

namespace dc
{
namespace
{
float hash01(std::uint32_t a, std::uint32_t b)
{
  std::uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return float(h & 0xFFFFFFu) / float(0x1000000);
}

float hash_normal(std::uint32_t a, std::uint32_t b)
{
  float u1 = std::max(hash01(a, b * 2u + 1u), 1e-6f);
  float u2 = hash01(a, b * 2u + 2u);
  return std::sqrt(-2.f * std::log(u1)) * std::cos(2.f * pi * u2);
}

vec3 tilted_axis(const Planet& p)
{
  vec3 up = radial_up(p.dir);
  vec3 side = normalize(cross(up, p.dir));
  float a = std::fmod(p.seed * 0.37f, 1.f) - 0.5f;
  float b = std::fmod(p.seed * 0.73f, 1.f) - 0.5f;
  if (p.body == Body::gas)
    return normalize(up * 0.9f - p.dir * 0.45f + side * (0.3f * a));
  return normalize(up + side * (0.7f * a) - p.dir * (0.4f * b));
}

void add_fleet(Frame& f, const Simulation& sim, const Fleet& fl, float time)
{
  const Planet& a = sim.planets()[std::size_t(fl.from)];
  const Planet& b = sim.planets()[std::size_t(fl.to)];
  float total = angle_between(a.dir, b.dir);
  vec3 n = normalize(cross(a.dir, b.dir));
  vec3 color = team_color(fl.owner);
  int count = int(std::min(420.f, 10.f + fl.units * 1.6f));
  float head = fl.start_offset + fl.travelled;
  float tail_len = std::min(fl.travelled + 0.5f * deg, (1.5f + std::sqrt(fl.units) * 0.45f) * deg);
  float width = (0.12f + 0.025f * std::sqrt(fl.units)) * deg;
  for (int i = 0; i < count; ++i)
  {
    std::uint32_t id = std::uint32_t(fl.id);
    float u = std::pow(hash01(id, std::uint32_t(i)), 0.55f);
    float s = head - tail_len * (1.f - u);
    float t = std::clamp(s / std::max(total, 1e-4f), 0.f, 1.f);
    float taper = 0.35f + 0.65f * std::sin(pi * std::min(1.f, u));
    float wobble = std::sin(time * 3.f + float(i) * 0.7f) * 0.15f;
    float off = (hash_normal(id, std::uint32_t(i)) + wobble) * width * taper;
    vec3 d = normalize(slerp(a.dir, b.dir, t) + n * off);
    float hot = std::pow(u, 6.f);
    Spark sp;
    sp.dir = d;
    sp.size_deg = (0.10f + 0.07f * hash01(id + 99u, std::uint32_t(i))) * (1.f + hot);
    sp.color = color * (1.f - 0.6f * hot) + vec3{1.f, 1.f, 1.f} * (0.6f * hot);
    sp.intensity = (1.6f + hash01(id + 7u, std::uint32_t(i))) * (1.f + 1.5f * hot);
    f.sparks.push_back(sp);
  }
}

void add_garrison(Frame& f, const Planet& p, float time)
{
  int count = std::clamp(int(p.units / 4.f), 0, 48);
  if (count == 0)
    return;
  vec3 a = p.dir;
  vec3 u = radial_up(a);
  vec3 v = normalize(cross(a, u));
  for (int i = 0; i < count; ++i)
  {
    float r = p.radius_deg * deg * (1.47f + 0.16f * hash01(std::uint32_t(p.id), std::uint32_t(i)));
    float t = 2.f * pi * (float(i) + 0.5f * hash01(std::uint32_t(p.id) + 5u, std::uint32_t(i))) / float(count)
              + time * 0.18f;
    Spark s;
    s.dir = normalize(a * std::cos(r) + (u * std::cos(t) + v * std::sin(t)) * std::sin(r));
    s.size_deg = 0.09f;
    s.color = team_color(p.owner);
    s.intensity = 1.5f;
    f.sparks.push_back(s);
  }
}

void add_aim(Frame& f, const Planet& from, vec3 cursor, vec3 color, float time)
{
  float total = angle_between(from.dir, cursor);
  int count = int(total / (0.9f * deg));
  for (int i = 1; i < count; ++i)
  {
    float t = (float(i) + std::fmod(time * 2.f, 1.f)) / float(count);
    Spark s;
    s.dir = slerp(from.dir, cursor, t);
    s.size_deg = 0.12f;
    s.color = color;
    s.intensity = 1.2f;
    f.sparks.push_back(s);
  }
}
}

Frame build_frame(const Simulation& sim, const Controls& controls, float time)
{
  Frame f;
  f.time = time;

  std::vector<int> selected(sim.planets().size(), 0);
  for (const auto& [key, pl] : controls.players())
    if (pl.connected && pl.source >= 0)
      selected[std::size_t(pl.source)] = 1;

  for (const auto& p : sim.planets())
  {
    PlanetVisual v;
    v.dir = p.dir;
    v.radius_deg = p.radius_deg;
    v.axis = p.body == Body::star ? radial_up(vec3{0.001f, 0.f, 1.f}) : tilted_axis(p);
    v.spin = time * (0.06f + 0.05f * std::fmod(p.seed, 1.f)) + p.seed;
    v.body = p.body;
    v.seed = p.seed;
    v.team = team_color(p.owner);
    float flash = std::exp(-p.since_capture * 2.5f);
    float hit = std::exp(-p.since_hit * 6.f);
    v.halo = (p.owner >= 0 ? 1.f : 0.25f) + 2.5f * flash + 0.6f * hit;
    if (p.core && p.owner < 0)
      v.halo = 0.f;
    v.selected = float(selected[std::size_t(p.id)]);
    v.extent = p.body == Body::star ? 3.2f : 1.7f;
    if (p.body == Body::gas && std::fmod(p.seed, 3.f) < 1.4f)
    {
      v.ring_inner = 1.45f;
      v.ring_outer = 2.3f;
      v.ring_opacity = 0.85f;
      v.extent = 2.45f;
    }
    v.label = std::floor(p.units);
    f.planets.push_back(v);
    if (p.owner >= 0)
      add_garrison(f, p, time);
  }

  for (const auto& fl : sim.fleets())
    add_fleet(f, sim, fl, time);

  for (const auto& [key, pl] : controls.players())
  {
    if (!pl.connected)
      continue;
    vec3 color = team_color(pl.team);
    if (pl.source >= 0)
      add_aim(f, sim.planets()[std::size_t(pl.source)], pl.cursor, color, time);
    Spark c;
    c.dir = pl.cursor;
    c.size_deg = 0.28f * (0.6f + pl.fraction);
    c.color = color * 0.6f + vec3{0.4f, 0.4f, 0.4f};
    c.intensity = pl.cooldown > 0.f ? 1.f : 3.f;
    f.sparks.push_back(c);
  }
  return f;
}
}
