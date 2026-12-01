#pragma once

#include "sim.h"

#include <random>

namespace dc
{
class Bot
{
public:
  explicit Bot(int team, std::uint32_t seed);
  void update(Simulation& sim, float dt);
  int team() const { return m_team; }

private:
  int m_team;
  float m_timer;
  std::mt19937 m_rng;
};
}
