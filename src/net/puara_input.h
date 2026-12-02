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
  void poll(Controls& controls, const Simulation& sim);
  int port() const { return m_port; }
  std::size_t messages() const { return m_messages; }
  int zone_count() const { return m_zone_count; }

private:
  void handle(const OscMessage& msg, Controls& controls, const Simulation& sim);
  UdpSocket m_socket;
  int m_port = 0;
  std::size_t m_messages = 0;
  int m_zone_count = 0;
};
}
