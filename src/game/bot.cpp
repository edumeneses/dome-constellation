#include "bot.h"

#include <algorithm>

namespace dc
{
Bot::Bot(int team, std::uint32_t seed)
    : m_team(team)
    , m_timer(1.f + float(team) * 0.37f)
    , m_rng(seed * 7919u + std::uint32_t(team))
{
}

void Bot::update(Simulation& sim, float dt)
{
  m_timer -= dt;
  if (m_timer > 0.f)
    return;
  m_timer = std::uniform_real_distribution<float>(1.4f, 2.8f)(m_rng);

  const auto& planets = sim.planets();
  std::vector<int> mine;
  for (const auto& p : planets)
    if (p.owner == m_team)
      mine.push_back(p.id);
  if (mine.empty())
    return;
  std::sort(mine.begin(), mine.end(),
            [&](int a, int b) { return planets[std::size_t(a)].units > planets[std::size_t(b)].units; });

  float speed = sim.config().fleet_speed_deg * deg;
  std::vector<float> incoming(planets.size(), 0.f);
  for (const auto& f : sim.fleets())
    incoming[std::size_t(f.to)] += f.owner == m_team ? f.units : 0.f;

  for (std::size_t k = 0; k < std::min<std::size_t>(2, mine.size()); ++k)
  {
    const Planet& src = planets[std::size_t(mine[k])];
    if (src.units < 12.f)
      continue;
    float best = 0.f;
    int target = -1;
    float need_units = 0.f;
    for (const auto& dst : planets)
    {
      if (dst.owner == m_team || dst.id == src.id)
        continue;
      float eta = angle_between(src.dir, dst.dir) / speed;
      float defense = dst.units + (dst.owner >= 0 ? dst.production * eta : 0.f) - incoming[std::size_t(dst.id)];
      float need = std::max(defense, 0.f) + 2.f;
      if (need > src.units * 0.85f)
        continue;
      float value = dst.production * (dst.core ? 2.f : 1.f) * (dst.owner >= 0 ? 1.3f : 1.f);
      float score = value / (need + 6.f) / (1.f + eta / 12.f);
      if (score > best)
      {
        best = score;
        target = dst.id;
        need_units = need;
      }
    }
    if (target >= 0)
    {
      float fraction = std::clamp(need_units * 1.25f / src.units, 0.3f, 0.85f);
      sim.send(m_team, src.id, target, fraction);
    }
  }
}
}
