#pragma once

#include "audio/pw_output.h"
#include "game/sim.h"
#include "net/osc.h"

#include <string>
#include <vector>

namespace dc
{
struct AudioConfig
{
  bool enabled = true;
  bool stereo = false;
  bool bed = true;
  int sources = 32;
  std::string spatgris_host = "127.0.0.1";
  int spatgris_port = 18032;
  float volume = 0.8f;
};

// Plays game events as one-shot voices, one PipeWire channel per SpatGRIS
// source, and sends each voice's position as /spat/serv "deg" (the format
// domedoom uses). Channels 1 and 2 hold the ambience bed when it is on.
class SpatialAudio
{
public:
  bool init(const AudioConfig& config);
  void shutdown();
  void handle(const std::vector<Event>& events, const Simulation& sim);
  void update(float dt);
  bool running() const { return m_out.running(); }

private:
  void play(std::vector<float> pcm, vec3 dir, float gain);
  void send_position(int slot, float azimuth_deg, float elevation_deg, float distance);

  AudioConfig m_config;
  PipeWireOutput m_out;
  UdpSocket m_osc;
  int m_first_voice = 0;
  int m_next = 0;
  std::uint32_t m_seed = 1;
  float m_resend = 0.f;
  struct Placement
  {
    float azimuth = 0.f, elevation = 0.f, distance = 1.f;
    bool set = false;
  };
  std::vector<Placement> m_placements;
};
}
