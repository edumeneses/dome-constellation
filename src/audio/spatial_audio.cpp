#include "spatial_audio.h"

#include "audio/synth.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dc
{
bool SpatialAudio::init(const AudioConfig& config)
{
  m_config = config;
  if (!config.enabled)
    return false;
  int slots = std::clamp(config.sources, 4, PipeWireOutput::max_slots);
  if (!m_out.init(slots, config.stereo, "dome-constellation"))
  {
    std::fprintf(stderr, "audio: PipeWire unavailable, running silent\n");
    return false;
  }
  m_placements.assign(std::size_t(slots), {});
  if (!config.stereo)
  {
    m_osc.open_sender(config.spatgris_host, config.spatgris_port);
    std::printf("audio: SpatGRIS positions to %s:%d, sources 1-%d\n", config.spatgris_host.c_str(),
                config.spatgris_port, slots);
  }

  m_first_voice = 0;
  if (config.bed)
  {
    m_first_voice = 2;
    float g = config.volume * 0.5f;
    m_out.play(0, synth::ambience(24.f, 0), g, config.stereo ? 0.f : g, true);
    m_out.play(1, synth::ambience(24.f, 1), config.stereo ? 0.f : g, g, true);
    send_position(0, -90.f, 35.f, 1.f);
    send_position(1, 90.f, 35.f, 1.f);
  }
  m_next = m_first_voice;
  return true;
}

void SpatialAudio::shutdown()
{
  m_out.shutdown();
  m_osc.close();
}

void SpatialAudio::send_position(int slot, float azimuth_deg, float elevation_deg, float distance)
{
  if (slot < 0 || slot >= int(m_placements.size()))
    return;
  while (azimuth_deg > 180.f)
    azimuth_deg -= 360.f;
  while (azimuth_deg < -180.f)
    azimuth_deg += 360.f;
  m_placements[std::size_t(slot)] = {azimuth_deg, elevation_deg, distance, true};
  if (!m_osc.is_open())
    return;
  OscWriter msg("/spat/serv", "sifffff");
  msg.s("deg").i(slot + 1).f(azimuth_deg).f(elevation_deg).f(distance).f(0.f).f(0.f);
  m_osc.send(msg.bytes());
}

void SpatialAudio::play(std::vector<float> pcm, vec3 dir, float gain)
{
  if (!m_out.running())
    return;
  int slots = m_out.slots();
  int chosen = -1;
  for (int k = 0; k < slots - m_first_voice; ++k)
  {
    int s = m_first_voice + (m_next - m_first_voice + k) % (slots - m_first_voice);
    if (!m_out.busy(s))
    {
      chosen = s;
      break;
    }
  }
  if (chosen < 0)
    chosen = m_next;
  m_next = m_first_voice + (chosen - m_first_voice + 1) % (slots - m_first_voice);

  float az = 0.f, el = 0.f;
  azimuth_elevation(dir, az, el);
  send_position(chosen, az, el, 1.f);
  float g = gain * m_config.volume;
  float gl = g, gr = g;
  if (m_config.stereo)
  {
    float pan = std::sin(az * deg) * std::cos(el * deg);
    gl = g * std::cos((pan + 1.f) * 0.25f * pi);
    gr = g * std::sin((pan + 1.f) * 0.25f * pi);
  }
  m_out.play(chosen, std::move(pcm), gl, gr, false);
}

void SpatialAudio::handle(const std::vector<Event>& events, const Simulation& sim)
{
  if (!m_out.running())
    return;
  int launches = 0, battles = 0;
  for (const auto& e : events)
  {
    float pitch = synth::team_pitch(e.team);
    switch (e.kind)
    {
      case EventKind::launch:
        if (launches++ < 4)
          play(synth::launch(pitch, e.magnitude, m_seed++), e.dir, 0.9f);
        break;
      case EventKind::reinforce:
        play(synth::reinforce(pitch), e.dir, 0.6f);
        break;
      case EventKind::battle:
        if (battles++ < 4)
          play(synth::battle(e.magnitude, m_seed++), e.dir, 1.f);
        break;
      case EventKind::capture:
        play(synth::capture(pitch), e.dir, 0.9f);
        break;
      case EventKind::eliminated:
        play(synth::eliminated(m_seed++), e.dir, 1.f);
        break;
      case EventKind::victory:
        play(synth::victory(pitch), {0.f, 0.f, 1.f}, 1.f);
        break;
    }
  }
  (void)sim;
}

void SpatialAudio::update(float dt)
{
  m_resend -= dt;
  if (m_resend > 0.f || !m_osc.is_open())
    return;
  m_resend = 2.f;
  for (std::size_t s = 0; s < m_placements.size(); ++s)
  {
    const auto& p = m_placements[s];
    if (!p.set)
      continue;
    OscWriter msg("/spat/serv", "sifffff");
    msg.s("deg").i(int(s) + 1).f(p.azimuth).f(p.elevation).f(p.distance).f(0.f).f(0.f);
    m_osc.send(msg.bytes());
  }
}
}
