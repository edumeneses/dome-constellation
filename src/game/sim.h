#pragma once

#include "render/dome.h"
#include "render/renderer.h"

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace dc
{
struct Planet
{
  int id = 0;
  vec3 dir{0.f, 0.f, 1.f};
  float radius_deg = 3.f;
  Body body = Body::rock;
  float seed = 0.f;
  float production = 1.f;
  float units = 0.f;
  float cap = 100.f;
  int owner = -1;
  bool home = false;
  bool core = false;
  float since_capture = 1e9f;
  float since_hit = 1e9f;
};

struct Fleet
{
  int id = 0;
  int owner = 0;
  int from = 0;
  int to = 0;
  float units = 0.f;
  float travelled = 0.f;
  float start_offset = 0.f;
  float length = 0.f;
  float speed = 0.f;
};

struct Team
{
  std::string name;
  vec3 color;
  float azimuth_deg = 0.f;
  int home = -1;
  bool alive = true;
};

enum class EventKind
{
  launch,
  reinforce,
  battle,
  capture,
  eliminated,
  victory,
};

struct Event
{
  EventKind kind;
  int team = -1;
  int planet = -1;
  vec3 dir{0.f, 0.f, 1.f};
  float magnitude = 0.f;
};

struct SimConfig
{
  int teams = 4;
  int planets_per_team = 5;
  float fleet_speed_deg = 7.f;
  float neutral_scale = 1.f;
  float home_elevation_deg = 15.f;
  std::uint32_t seed = 1;
};

const vec3& team_color(int team);
const char* team_name(int team);

class Simulation
{
public:
  void reset(const SimConfig& config);
  void step(float dt);
  bool send(int team, int from, int to, float fraction);

  const std::vector<Planet>& planets() const { return m_planets; }
  const std::vector<Fleet>& fleets() const { return m_fleets; }
  const std::vector<Team>& teams() const { return m_teams; }
  const SimConfig& config() const { return m_config; }
  std::vector<Event> take_events();

  int winner() const { return m_winner; }
  float time() const { return m_time; }
  int planet_near(vec3 dir, float slack) const;
  float team_strength(int team) const;

private:
  void generate();
  void arrive(const Fleet& f);
  void update_teams();

  SimConfig m_config;
  std::mt19937 m_rng;
  std::vector<Planet> m_planets;
  std::vector<Fleet> m_fleets;
  std::vector<Team> m_teams;
  std::vector<Event> m_events;
  int m_next_fleet = 1;
  int m_winner = -1;
  float m_time = 0.f;
};
}
