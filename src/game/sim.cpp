#include "sim.h"

#include <algorithm>
#include <cmath>

namespace dc
{
namespace
{
const vec3 k_team_colors[] = {
    {0.10f, 0.55f, 1.00f}, {1.00f, 0.18f, 0.55f}, {1.00f, 0.52f, 0.06f}, {0.40f, 1.00f, 0.22f},
    {0.70f, 0.30f, 1.00f}, {0.10f, 0.95f, 0.85f}, {1.00f, 0.90f, 0.15f}, {1.00f, 0.30f, 0.20f},
};
const char* k_team_names[] = {"blue", "rose", "amber", "lime", "violet", "teal", "gold", "red"};
const vec3 k_neutral{0.70f, 0.72f, 0.78f};

float uniform(std::mt19937& rng, float a, float b)
{
  return std::uniform_real_distribution<float>(a, b)(rng);
}
}

const vec3& team_color(int team)
{
  if (team < 0)
    return k_neutral;
  return k_team_colors[team % 8];
}

const char* team_name(int team)
{
  return team < 0 ? "neutral" : k_team_names[team % 8];
}

void Simulation::reset(const SimConfig& config)
{
  m_config = config;
  m_config.teams = std::clamp(m_config.teams, 2, 8);
  m_rng.seed(config.seed);
  m_planets.clear();
  m_fleets.clear();
  m_teams.clear();
  m_events.clear();
  m_next_fleet = 1;
  m_winner = -1;
  m_time = 0.f;
  generate();
}

void Simulation::generate()
{
  const int n = m_config.teams;
  const float sector = 360.f / float(n);
  const float scale = std::clamp(std::sqrt(4.f / float(n)), 0.7f, 1.2f);

  Planet core;
  core.dir = {0.f, 0.f, 1.f};
  core.radius_deg = 5.5f;
  core.body = Body::star;
  core.seed = 3.f;
  core.production = 3.2f;
  core.units = 80.f * m_config.neutral_scale;
  core.cap = 500.f;
  core.core = true;
  m_planets.push_back(core);

  const Body home_bodies[] = {Body::terran, Body::ice, Body::lava, Body::gas,
                              Body::terran, Body::ice, Body::lava, Body::gas};
  for (int t = 0; t < n; ++t)
  {
    Team team;
    team.name = team_name(t);
    team.color = team_color(t);
    team.azimuth_deg = 0.5f * sector + sector * float(t);
    team.home = int(m_planets.size());
    m_teams.push_back(team);

    Planet home;
    home.dir = direction(team.azimuth_deg, m_config.home_elevation_deg);
    home.radius_deg = 5.f * scale;
    home.body = home_bodies[t];
    home.seed = uniform(m_rng, 0.f, 100.f);
    home.production = 2.f;
    home.units = 40.f;
    home.cap = 300.f;
    home.owner = t;
    home.home = true;
    m_planets.push_back(home);
  }

  struct Candidate
  {
    float rel_az, el, radius;
    Body body;
  };
  std::vector<Candidate> templ;
  auto fits = [&](float rel_az, float el, float radius) {
    for (int t = 0; t < n; ++t)
    {
      vec3 d = direction(m_teams[std::size_t(t)].azimuth_deg + rel_az, el);
      for (const auto& p : m_planets)
        if (angle_between(d, p.dir) / deg < (radius + p.radius_deg) * 1.45f + 2.5f)
          return false;
      for (const auto& c : templ)
        for (int u = 0; u < n; ++u)
        {
          vec3 e = direction(m_teams[std::size_t(u)].azimuth_deg + c.rel_az, c.el);
          if (angle_between(d, e) / deg < (radius + c.radius) * 1.45f + 2.5f)
            return false;
        }
    }
    return true;
  };

  const Body bodies[] = {Body::rock, Body::terran, Body::ice, Body::lava, Body::rock, Body::gas};
  for (int attempt = 0; attempt < 4000 && int(templ.size()) < m_config.planets_per_team; ++attempt)
  {
    float radius = uniform(m_rng, 1.9f, 3.4f) * scale;
    float rel_az = uniform(m_rng, -0.5f * sector, 0.5f * sector);
    float el = uniform(m_rng, 24.f, 74.f);
    if (!fits(rel_az, el, radius))
      continue;
    Body body = radius > 3.0f * scale ? Body::gas : bodies[std::uniform_int_distribution<int>(0, 4)(m_rng)];
    templ.push_back({rel_az, el, radius, body});
  }

  for (const auto& c : templ)
  {
    float garrison = std::round((4.f + c.radius * 6.f * uniform(m_rng, 0.75f, 1.25f)) * m_config.neutral_scale);
    float seed = uniform(m_rng, 0.f, 100.f);
    for (int t = 0; t < n; ++t)
    {
      Planet p;
      p.dir = direction(m_teams[std::size_t(t)].azimuth_deg + c.rel_az, c.el);
      p.radius_deg = c.radius;
      p.body = c.body;
      p.seed = seed + 17.f * float(t);
      p.production = 0.4f * c.radius;
      p.units = garrison;
      p.cap = 60.f * c.radius;
      m_planets.push_back(p);
    }
  }

  for (std::size_t i = 0; i < m_planets.size(); ++i)
    m_planets[i].id = int(i);
}

bool Simulation::send(int team, int from, int to, float fraction)
{
  if (m_winner >= 0 || from == to || from < 0 || to < 0 || from >= int(m_planets.size())
      || to >= int(m_planets.size()))
    return false;
  Planet& src = m_planets[std::size_t(from)];
  if (src.owner != team)
    return false;
  float units = std::floor(src.units * std::clamp(fraction, 0.f, 1.f));
  if (units < 1.f)
    return false;
  src.units -= units;

  const Planet& dst = m_planets[std::size_t(to)];
  Fleet f;
  f.id = m_next_fleet++;
  f.owner = team;
  f.from = from;
  f.to = to;
  f.units = units;
  float total = angle_between(src.dir, dst.dir);
  f.start_offset = src.radius_deg * deg * 1.45f;
  f.length = std::max(total - f.start_offset - dst.radius_deg * deg * 1.0f, 1.f * deg);
  f.speed = m_config.fleet_speed_deg * deg;
  m_fleets.push_back(f);
  m_events.push_back({EventKind::launch, team, from, src.dir, units});
  return true;
}

void Simulation::arrive(const Fleet& f)
{
  Planet& p = m_planets[std::size_t(f.to)];
  p.since_hit = 0.f;
  if (p.owner == f.owner)
  {
    p.units += f.units;
    m_events.push_back({EventKind::reinforce, f.owner, p.id, p.dir, f.units});
    return;
  }
  float before = p.units;
  p.units -= f.units;
  m_events.push_back({EventKind::battle, f.owner, p.id, p.dir, std::min(before, f.units)});
  if (p.units < 0.f)
  {
    p.units = -p.units;
    p.owner = f.owner;
    p.since_capture = 0.f;
    m_events.push_back({EventKind::capture, f.owner, p.id, p.dir, p.radius_deg});
  }
}

void Simulation::update_teams()
{
  std::vector<int> presence(m_teams.size(), 0);
  for (const auto& p : m_planets)
    if (p.owner >= 0)
      ++presence[std::size_t(p.owner)];
  for (const auto& f : m_fleets)
    ++presence[std::size_t(f.owner)];

  int alive = 0, last = -1;
  for (std::size_t t = 0; t < m_teams.size(); ++t)
  {
    if (m_teams[t].alive && presence[t] == 0)
    {
      m_teams[t].alive = false;
      const Planet& home = m_planets[std::size_t(m_teams[t].home)];
      m_events.push_back({EventKind::eliminated, int(t), home.id, home.dir, 1.f});
    }
    if (m_teams[t].alive)
    {
      ++alive;
      last = int(t);
    }
  }
  if (m_winner < 0 && alive == 1)
  {
    m_winner = last;
    m_events.push_back({EventKind::victory, last, -1, {0.f, 0.f, 1.f}, 1.f});
  }
}

void Simulation::step(float dt)
{
  m_time += dt;
  for (auto& p : m_planets)
  {
    p.since_capture += dt;
    p.since_hit += dt;
    if (p.owner >= 0 && p.units < p.cap)
      p.units = std::min(p.cap, p.units + p.production * dt);
  }

  std::vector<Fleet> arrived;
  for (auto& f : m_fleets)
  {
    f.travelled += f.speed * dt;
    if (f.travelled >= f.length)
      arrived.push_back(f);
  }
  std::erase_if(m_fleets, [](const Fleet& f) { return f.travelled >= f.length; });
  for (const auto& f : arrived)
    arrive(f);

  update_teams();
}

std::vector<Event> Simulation::take_events()
{
  std::vector<Event> out;
  out.swap(m_events);
  return out;
}

int Simulation::planet_near(vec3 dir, float slack) const
{
  int best = -1;
  float best_score = 1e9f;
  for (const auto& p : m_planets)
  {
    float a = angle_between(dir, p.dir) / deg;
    float score = a / (p.radius_deg * slack);
    if (score < 1.f && score < best_score)
    {
      best_score = score;
      best = p.id;
    }
  }
  return best;
}

float Simulation::team_strength(int team) const
{
  float s = 0.f;
  for (const auto& p : m_planets)
    if (p.owner == team)
      s += p.units;
  for (const auto& f : m_fleets)
    if (f.owner == team)
      s += f.units;
  return s;
}
}
