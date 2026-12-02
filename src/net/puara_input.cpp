#include "puara_input.h"

#include <algorithm>
#include <cstdio>

namespace dc
{
namespace
{
std::vector<std::string_view> split(std::string_view s)
{
  std::vector<std::string_view> parts;
  std::size_t start = 1;
  while (start <= s.size())
  {
    std::size_t end = s.find('/', start);
    if (end == std::string_view::npos)
      end = s.size();
    parts.push_back(s.substr(start, end - start));
    start = end + 1;
  }
  return parts;
}

bool is_number(std::string_view s)
{
  return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
}
}

bool PuaraInput::open(int port)
{
  m_port = port;
  if (!m_socket.bind_receiver(port))
    return false;
  std::printf("puara: listening for OSC on UDP %d\n", port);
  return true;
}

void PuaraInput::poll(Controls& controls, const Simulation& sim)
{
  m_socket.poll([&](const OscMessage& msg) { handle(msg, controls, sim); });
}

void PuaraInput::handle(const OscMessage& msg, Controls& controls, const Simulation& sim)
{
  ++m_messages;
  auto parts = split(msg.address);
  if (parts.size() == 4 && parts[0] == "puara" && parts[1] == "audience" && parts[2] == "meta"
      && parts[3] == "zones" && !msg.args.empty())
  {
    m_zone_count = int(msg.args[0].number());
    return;
  }
  if (parts.size() < 4 || parts[0] != "puara" || parts[1] != "audience" || !is_number(parts[2]))
    return;
  std::string key = "puara:" + std::string(parts[2]);
  std::string_view what = parts[3];

  if (what == "status" && !msg.args.empty())
  {
    if (msg.args[0].number() > 0.5f)
      controls.player(key, sim);
    else
      controls.disconnect(key);
    return;
  }
  if (what == "zone" && msg.args.size() >= 2)
  {
    Player* existing = controls.find(key);
    int zone = int(msg.args[1].number());
    if (!existing || existing->zone != zone || !existing->connected)
      controls.set_zone(key, zone, sim);
    return;
  }
  if (what == "constellation" && parts.size() >= 5 && !msg.args.empty())
  {
    Player& p = controls.player(key, sim);
    p.idle = 0.f;
    std::string_view control = parts[4];
    if (control == "aim" && msg.args.size() >= 2)
    {
      p.pointer = true;
      p.aim_yaw = msg.args[0].number();
      p.aim_pitch = msg.args[1].number();
    }
    else if (control == "grab")
      p.button = msg.args[0].number() > 0.5f;
    else if (control == "centre" && msg.args[0].number() > 0.5f)
      p.centre = true;
    else if (control == "fraction")
      p.fraction = std::clamp(msg.args[0].number(), 0.05f, 1.f);
    return;
  }
  if (what != "domedoom" && what != "gamepad")
    return;
  if (parts.size() < 5 || msg.args.empty())
    return;

  Player& p = controls.player(key, sim);
  p.idle = 0.f;
  std::string_view control = parts[4];
  if (control == "stick" && parts.size() >= 6 && parts[5] == "left" && msg.args.size() >= 2)
  {
    p.stick_x = std::clamp(msg.args[0].number(), -1.f, 1.f);
    p.stick_y = std::clamp(msg.args[1].number(), -1.f, 1.f);
    return;
  }
  bool down = msg.args[0].number() > 0.5f;
  if (control == "south")
    p.button = down;
  else if (control == "east" && down)
    p.cancel = true;
  else if (control == "l1" && down)
    p.fraction = std::max(0.25f, p.fraction - 0.25f);
  else if (control == "r1" && down)
    p.fraction = std::min(1.f, p.fraction + 0.25f);
}
}
