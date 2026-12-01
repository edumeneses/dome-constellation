#pragma once

#include "sim.h"

#include <map>
#include <string>
#include <vector>

namespace dc
{
struct Player
{
  std::string key;
  int team = 0;
  vec3 cursor{0.f, 0.f, 1.f};
  float stick_x = 0.f;
  float stick_y = 0.f;
  bool absolute = false;
  bool button = false;
  bool button_prev = false;
  bool cancel = false;
  int source = -1;
  float fraction = 0.5f;
  float cooldown = 0.f;
  float idle = 0.f;
  bool connected = true;
};

struct ControlsConfig
{
  float cursor_speed_deg = 55.f;
  float cooldown_s = 1.5f;
  float idle_timeout_s = 90.f;
  bool log_sends = false;
};

class Controls
{
public:
  Player& player(const std::string& key, const Simulation& sim);
  Player* find(const std::string& key);
  void set_team(const std::string& key, int team, const Simulation& sim);
  void disconnect(const std::string& key);
  void update(Simulation& sim, float dt);
  void reset_cursors(const Simulation& sim);

  const std::map<std::string, Player>& players() const { return m_players; }
  std::vector<int> humans_per_team(int teams) const;
  ControlsConfig config;

private:
  int balanced_team(int teams) const;
  std::map<std::string, Player> m_players;
};
}
