#include "demo_scene.h"

#include <random>

namespace dc
{
namespace
{
const vec3 team_colors[] = {
    {0.10f, 0.55f, 1.00f},
    {1.00f, 0.18f, 0.55f},
    {1.00f, 0.52f, 0.06f},
    {0.40f, 1.00f, 0.22f},
};
const vec3 neutral{0.70f, 0.72f, 0.78f};

vec3 radial_up(vec3 d)
{
  vec3 up{0.f, 0.f, 1.f};
  vec3 t = up - d * dot(up, d);
  return dot(t, t) < 1e-6f ? vec3{0.f, 1.f, 0.f} : normalize(t);
}

struct Rng
{
  std::mt19937 gen;
  float uniform(float a = 0.f, float b = 1.f) { return std::uniform_real_distribution<float>(a, b)(gen); }
  float normal() { return std::normal_distribution<float>(0.f, 1.f)(gen); }
};

PlanetVisual planet(float az, float el, float radius, Body body, int owner, Rng& rng)
{
  PlanetVisual p;
  p.dir = direction(az, el);
  p.radius_deg = radius;
  vec3 up = radial_up(p.dir);
  vec3 side = normalize(cross(up, p.dir));
  p.axis = normalize(up + side * rng.uniform(-0.35f, 0.35f) - p.dir * rng.uniform(-0.2f, 0.2f));
  p.spin = rng.uniform(0.f, 2.f * pi);
  p.body = body;
  p.seed = rng.uniform(0.f, 100.f);
  if (owner >= 0)
  {
    p.team = team_colors[owner];
    p.halo = 1.f;
  }
  else
  {
    p.team = neutral;
    p.halo = 0.25f;
  }
  return p;
}

void add_stream(Frame& f, const PlanetVisual& a, const PlanetVisual& b, vec3 color, int count,
                float front, float length, float width_deg, Rng& rng)
{
  vec3 da = normalize(a.dir), db = normalize(b.dir);
  float total = std::acos(std::fmax(-1.f, std::fmin(1.f, dot(da, db))));
  float t0 = a.radius_deg * deg * 1.45f / total;
  float t1 = 1.f - b.radius_deg * deg * 1.1f / total;
  float head = t0 + (t1 - t0) * front;
  float tail = std::fmax(t0, head - length);
  vec3 n = normalize(cross(da, db));
  for (int i = 0; i < count; ++i)
  {
    float u = std::pow(rng.uniform(), 0.55f);
    float t = tail + (head - tail) * u;
    float taper = 0.35f + 0.65f * std::sin(pi * std::fmin(1.f, (t - tail) / std::fmax(head - tail, 1e-4f)));
    float off = rng.normal() * width_deg * deg * taper;
    vec3 d = normalize(slerp(da, db, t) + n * off);
    float hot = std::pow(u, 6.f);
    Spark s;
    s.dir = d;
    s.size_deg = rng.uniform(0.10f, 0.17f) * (1.f + hot);
    s.color = color * (1.f - 0.6f * hot) + vec3{1.f, 1.f, 1.f} * (0.6f * hot);
    s.intensity = rng.uniform(1.6f, 2.6f) * (1.f + 1.5f * hot);
    f.sparks.push_back(s);
  }
}

void add_garrison(Frame& f, const PlanetVisual& p, int count, float time, Rng& rng)
{
  vec3 a = normalize(p.dir);
  vec3 u = radial_up(a);
  vec3 v = normalize(cross(a, u));
  for (int i = 0; i < count; ++i)
  {
    float r = p.radius_deg * deg * rng.uniform(1.45f, 1.65f);
    float t = 2.f * pi * (float(i) + rng.uniform(0.f, 0.6f)) / float(count) + time * 0.15f;
    vec3 d = normalize(a * std::cos(r) + (u * std::cos(t) + v * std::sin(t)) * std::sin(r));
    Spark s;
    s.dir = d;
    s.size_deg = 0.09f;
    s.color = p.team;
    s.intensity = 1.6f;
    f.sparks.push_back(s);
  }
}
}

Frame demo_frame(float time, std::uint32_t seed)
{
  Rng rng{std::mt19937(seed)};
  Frame f;
  f.time = time;

  PlanetVisual sun;
  sun.dir = {0.f, 0.f, 1.f};
  sun.radius_deg = 6.f;
  sun.body = Body::star;
  sun.halo = 0.f;
  sun.team = neutral;
  sun.extent = 3.2f;
  sun.seed = 3.f;
  sun.axis = {0.f, 1.f, 0.f};
  f.planets.push_back(sun);

  const Body home_bodies[] = {Body::terran, Body::ice, Body::lava, Body::gas};
  for (int t = 0; t < 4; ++t)
  {
    PlanetVisual home = planet(45.f + 90.f * float(t), 16.f, 5.2f, home_bodies[t], t, rng);
    if (home.body == Body::gas)
    {
      vec3 up = radial_up(home.dir);
      home.axis = normalize(up * 0.9f - home.dir * 0.45f);
      home.ring_inner = 1.45f;
      home.ring_outer = 2.3f;
      home.ring_opacity = 0.85f;
      home.extent = 2.45f;
    }
    f.planets.push_back(home);
  }

  const Body ring1_bodies[] = {Body::rock, Body::terran, Body::ice, Body::gas,
                               Body::lava, Body::rock, Body::terran, Body::ice};
  const int ring1_owner[] = {-1, 0, -1, 1, -1, 3, -1, -1};
  for (int i = 0; i < 8; ++i)
  {
    float az = 22.5f + 45.f * float(i) + rng.uniform(-6.f, 6.f);
    float el = 33.f + rng.uniform(-4.f, 4.f);
    f.planets.push_back(planet(az, el, rng.uniform(2.6f, 3.4f), ring1_bodies[i], ring1_owner[i], rng));
  }

  const Body ring2_bodies[] = {Body::gas, Body::rock, Body::lava, Body::terran, Body::ice, Body::rock};
  const int ring2_owner[] = {-1, -1, -1, 2, -1, -1};
  for (int i = 0; i < 6; ++i)
  {
    float az = 10.f + 60.f * float(i) + rng.uniform(-8.f, 8.f);
    float el = 55.f + rng.uniform(-4.f, 4.f);
    f.planets.push_back(planet(az, el, rng.uniform(2.2f, 2.8f), ring2_bodies[i], ring2_owner[i], rng));
  }

  for (int i = 0; i < 3; ++i)
  {
    float az = 100.f + 120.f * float(i) + rng.uniform(-10.f, 10.f);
    f.planets.push_back(planet(az, 68.f, 1.9f, Body::rock, -1, rng));
  }

  const auto& P = f.planets;
  add_stream(f, P[1], P[5], team_colors[0], 420, 0.75f, 0.45f, 0.30f, rng);
  add_stream(f, P[2], P[15], team_colors[1], 380, 0.55f, 0.40f, 0.28f, rng);
  add_stream(f, P[3], P[10], team_colors[2], 520, 0.85f, 0.50f, 0.34f, rng);
  add_stream(f, P[4], P[12], team_colors[3], 300, 0.92f, 0.35f, 0.26f, rng);
  add_stream(f, P[6], P[0], team_colors[0], 260, 0.60f, 0.40f, 0.24f, rng);

  for (const auto& p : f.planets)
    if (p.halo > 0.5f)
      add_garrison(f, p, int(p.radius_deg * 9.f), time, rng);

  return f;
}
}
