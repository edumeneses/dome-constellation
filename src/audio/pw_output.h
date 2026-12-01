#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

struct pw_thread_loop;
struct pw_stream;

namespace dc
{
// One PipeWire playback stream. In spat mode it has one mono channel per
// SpatGRIS source (patched by hand, as domedoom does). In stereo mode it has
// two channels, connects to the default sink and pans every slot.
class PipeWireOutput
{
public:
  static constexpr int rate = 48000;
  static constexpr int max_slots = 64;

  ~PipeWireOutput();
  bool init(int slots, bool stereo, const char* node_name);
  void shutdown();

  void play(int slot, std::vector<float> pcm, float gain_left, float gain_right, bool loop);
  void stop(int slot);
  bool busy(int slot) const;

  bool running() const { return m_running; }
  int slots() const { return m_slots_count; }
  bool stereo() const { return m_stereo; }

private:
  struct Slot
  {
    std::mutex lock;
    std::vector<float> pcm;
    std::atomic<std::uint32_t> pos{0};
    std::atomic<bool> active{false};
    float gain_left = 1.f;
    float gain_right = 1.f;
    bool loop = false;
  };

  static void on_process(void* data);

  pw_thread_loop* m_loop = nullptr;
  pw_stream* m_stream = nullptr;
  Slot m_slots[max_slots];
  int m_slots_count = 0;
  int m_channels = 0;
  bool m_stereo = false;
  bool m_running = false;
};
}
