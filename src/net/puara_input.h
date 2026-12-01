#pragma once

#include "game/controls.h"
#include "net/osc.h"

#include <string>
#include <vector>

namespace dc
{
class PuaraInput
{
public:
  bool open(int port);
  void set_zones(std::vector<std::string> zones) { m_zones = std::move(zones); }
  void poll(Controls& controls, const Simulation& sim);
  int port() const { return m_port; }
  std::size_t messages() const { return m_messages; }

private:
  void handle(const OscMessage& msg, Controls& controls, const Simulation& sim);
  UdpSocket m_socket;
  std::vector<std::string> m_zones{"north", "east", "south", "west"};
  int m_port = 0;
  std::size_t m_messages = 0;
};
}
