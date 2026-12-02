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
  int zone = -1;
  bool pointer = false;
  bool calibrated = false;
  bool centre = false;
  float aim_yaw = 0.f;
  float aim_pitch = 0.f;
  float yaw_offset = 0.f;
  int last_hover = -1;
  float hover_age = 1e9f;
  int last_own = -1;
  float own_age = 1e9f;
};

struct ControlsConfig
{
  float cursor_speed_deg = 55.f;
  float pointer_smoothing = 14.f;
  float grace_s = 0.35f;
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
  void set_zone(const std::string& key, int zone, const Simulation& sim);
  void remap_teams(const Simulation& sim);

  const std::map<std::string, Player>& players() const { return m_players; }
  std::vector<int> humans_per_team(int teams) const;
  ControlsConfig config;

private:
  int balanced_team(int teams) const;
  std::map<std::string, Player> m_players;
};
}
