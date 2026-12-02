#include "controls.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dc
{
namespace
{
vec3 home_cursor(const Simulation& sim, int team)
{
  const auto& teams = sim.teams();
  if (team < 0 || team >= int(teams.size()))
    return {0.f, 0.f, 1.f};
  return direction(teams[std::size_t(team)].azimuth_deg, sim.config().home_elevation_deg + 12.f);
}
}

int Controls::balanced_team(int teams) const
{
  auto counts = humans_per_team(teams);
  return int(std::min_element(counts.begin(), counts.end()) - counts.begin());
}

std::vector<int> Controls::humans_per_team(int teams) const
{
  std::vector<int> counts(std::size_t(std::max(teams, 1)), 0);
  for (const auto& [key, p] : m_players)
    if (p.connected && p.team >= 0 && p.team < teams)
      ++counts[std::size_t(p.team)];
  return counts;
}

Player& Controls::player(const std::string& key, const Simulation& sim)
{
  auto it = m_players.find(key);
  if (it != m_players.end())
  {
    if (!it->second.connected)
    {
      it->second.connected = true;
      it->second.idle = 0.f;
    }
    return it->second;
  }
  Player p;
  p.key = key;
  p.team = balanced_team(int(sim.teams().size()));
  p.cursor = home_cursor(sim, p.team);
  return m_players.emplace(key, p).first->second;
}

Player* Controls::find(const std::string& key)
{
  auto it = m_players.find(key);
  return it == m_players.end() ? nullptr : &it->second;
}

void Controls::set_team(const std::string& key, int team, const Simulation& sim)
{
  Player& p = player(key, sim);
  if (team == p.team || team < 0 || team >= int(sim.teams().size()))
    return;
  p.team = team;
  p.source = -1;
  p.calibrated = false;
  p.cursor = home_cursor(sim, team);
}

void Controls::set_zone(const std::string& key, int zone, const Simulation& sim)
{
  Player& p = player(key, sim);
  p.zone = zone;
  if (zone >= 0)
    set_team(key, zone % int(sim.teams().size()), sim);
}

void Controls::remap_teams(const Simulation& sim)
{
  int teams = int(sim.teams().size());
  for (auto& [key, p] : m_players)
  {
    p.source = -1;
    p.calibrated = false;
    if (p.zone >= 0)
      p.team = p.zone % teams;
    else if (p.team >= teams)
      p.team = balanced_team(teams);
    p.cursor = home_cursor(sim, p.team);
  }
}

void Controls::disconnect(const std::string& key)
{
  if (auto* p = find(key))
  {
    p->connected = false;
    p->source = -1;
  }
}

void Controls::reset_cursors(const Simulation& sim)
{
  for (auto& [key, p] : m_players)
  {
    p.source = -1;
    if (!p.absolute)
      p.cursor = home_cursor(sim, p.team);
  }
}

void Controls::update(Simulation& sim, float dt)
{
  for (auto& [key, p] : m_players)
  {
    if (!p.connected)
      continue;
    p.cooldown = std::max(0.f, p.cooldown - dt);
    bool moving = std::fabs(p.stick_x) > 0.01f || std::fabs(p.stick_y) > 0.01f;
    p.idle = (moving || p.button) ? 0.f : p.idle + dt;
    if (!p.absolute && p.idle > config.idle_timeout_s)
    {
      p.connected = false;
      p.source = -1;
      continue;
    }

    if (p.pointer)
    {
      const auto& teams = sim.teams();
      float home = teams[std::size_t(std::clamp(p.team, 0, int(teams.size()) - 1))].azimuth_deg;
      if (!p.calibrated || p.centre)
      {
        p.yaw_offset = home - p.aim_yaw;
        p.calibrated = true;
      }
      p.centre = false;
      vec3 target = direction(p.aim_yaw + p.yaw_offset, std::clamp(p.aim_pitch, 2.f, 90.f));
      float k = 1.f - std::exp(-config.pointer_smoothing * dt);
      p.cursor = normalize(slerp(p.cursor, target, k));
    }
    else if (!p.absolute && moving)
    {
      vec3 up = radial_up(p.cursor);
      vec3 right = normalize(cross(p.cursor, up));
      float step = config.cursor_speed_deg * deg * dt;
      vec3 d = p.cursor + (right * p.stick_x - up * p.stick_y) * step;
      d = normalize(d);
      if (d.z < 0.03f)
        d = normalize(vec3{d.x, d.y, 0.03f});
      p.cursor = d;
    }

    if (p.cancel)
    {
      p.source = -1;
      p.cancel = false;
    }

    bool pressed = p.button && !p.button_prev;
    bool released = !p.button && p.button_prev;
    p.button_prev = p.button;

    int hover = sim.planet_near(p.cursor, p.pointer ? 2.f : 1.6f);
    p.hover_age += dt;
    p.own_age += dt;
    if (hover >= 0)
    {
      p.last_hover = hover;
      p.hover_age = 0.f;
      if (sim.planets()[std::size_t(hover)].owner == p.team)
      {
        p.last_own = hover;
        p.own_age = 0.f;
      }
    }
    if (hover < 0 && p.hover_age < config.grace_s)
      hover = p.last_hover;
    if (pressed)
    {
      if (p.own_age < config.grace_s && sim.planets()[std::size_t(p.last_own)].owner == p.team)
        p.source = p.last_own;
      if (config.log_sends)
      {
        float az = 0.f, el = 0.f;
        azimuth_elevation(p.cursor, az, el);
        std::printf("grab: %s (%s) on world %d, source %d, cursor %.1f %.1f, aim %.1f %.1f, offset %.1f\n",
                    p.key.c_str(), team_name(p.team), hover, p.source, az, el, p.aim_yaw, p.aim_pitch, p.yaw_offset);
      }
    }
    if (p.source >= 0 && sim.planets()[std::size_t(p.source)].owner != p.team)
      p.source = -1;
    if (released && config.log_sends)
      std::printf("release: %s (%s) on world %d, source %d, cooldown %.2f\n", p.key.c_str(), team_name(p.team), hover,
                  p.source, p.cooldown);
    if (released && p.source >= 0)
    {
      if (hover >= 0 && hover != p.source && p.cooldown <= 0.f)
      {
        if (sim.send(p.team, p.source, hover, p.fraction))
        {
          p.cooldown = config.cooldown_s;
          if (config.log_sends)
            std::printf("send: %s (%s) %d%% from world %d to world %d\n", p.key.c_str(), team_name(p.team),
                        int(p.fraction * 100.f), p.source, hover);
        }
      }
      p.source = -1;
    }
  }
}
}
