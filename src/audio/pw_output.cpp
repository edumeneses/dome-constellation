#include "pw_output.h"

#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <spa/param/buffers.h>
#include <spa/pod/builder.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace dc
{
namespace
{
bool g_pw_initialised = false;
}

PipeWireOutput::~PipeWireOutput()
{
  shutdown();
}

void PipeWireOutput::on_process(void* data)
{
  auto* self = static_cast<PipeWireOutput*>(data);
  pw_buffer* buffer = pw_stream_dequeue_buffer(self->m_stream);
  if (!buffer)
    return;
  spa_data& d = buffer->buffer->datas[0];
  if (!d.data)
  {
    pw_stream_queue_buffer(self->m_stream, buffer);
    return;
  }

  const int channels = self->m_channels;
  const std::uint32_t stride = std::uint32_t(channels) * sizeof(float);
  std::uint32_t frames = d.maxsize / stride;
  if (buffer->requested > 0)
    frames = std::min<std::uint32_t>(frames, std::uint32_t(buffer->requested));
  float* out = static_cast<float*>(d.data);
  std::memset(out, 0, std::size_t(frames) * stride);

  for (int s = 0; s < self->m_slots_count; ++s)
  {
    Slot& slot = self->m_slots[s];
    std::unique_lock<std::mutex> lock(slot.lock, std::try_to_lock);
    if (!lock || !slot.active.load(std::memory_order_acquire) || slot.pcm.empty())
      continue;
    const auto size = std::uint32_t(slot.pcm.size());
    std::uint32_t pos = slot.pos.load(std::memory_order_relaxed);
    for (std::uint32_t f = 0; f < frames; ++f)
    {
      if (pos >= size)
      {
        if (!slot.loop)
          break;
        pos = 0;
      }
      float v = slot.pcm[pos++];
      if (self->m_stereo)
      {
        out[f * 2] += v * slot.gain_left;
        out[f * 2 + 1] += v * slot.gain_right;
      }
      else
      {
        out[f * std::uint32_t(channels) + std::uint32_t(s)] = v * slot.gain_left;
      }
    }
    slot.pos.store(pos, std::memory_order_relaxed);
    if (!slot.loop && pos >= size)
      slot.active.store(false, std::memory_order_release);
  }

  d.chunk->offset = 0;
  d.chunk->size = frames * stride;
  d.chunk->stride = std::int32_t(stride);
  pw_stream_queue_buffer(self->m_stream, buffer);
}

bool PipeWireOutput::init(int slots, bool stereo, const char* node_name)
{
  if (m_running)
    return true;
  if (slots < 1 || slots > max_slots)
    return false;
  if (!g_pw_initialised)
  {
    pw_init(nullptr, nullptr);
    g_pw_initialised = true;
  }

  m_slots_count = slots;
  m_stereo = stereo;
  m_channels = stereo ? 2 : slots;

  m_loop = pw_thread_loop_new("dome-constellation-audio", nullptr);
  if (!m_loop)
    return false;

  static const pw_stream_events events = [] {
    pw_stream_events e{};
    e.version = PW_VERSION_STREAM_EVENTS;
    e.process = &PipeWireOutput::on_process;
    return e;
  }();

  m_stream = pw_stream_new_simple(pw_thread_loop_get_loop(m_loop), node_name,
                                  pw_properties_new(PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Playback",
                                                    PW_KEY_MEDIA_ROLE, "Game", PW_KEY_NODE_NAME, node_name,
                                                    PW_KEY_NODE_DESCRIPTION,
                                                    stereo ? "dome-constellation [stereo]" : "dome-constellation [spat]",
                                                    nullptr),
                                  &events, this);
  if (!m_stream)
  {
    pw_thread_loop_destroy(m_loop);
    m_loop = nullptr;
    return false;
  }

  std::uint8_t pod_buffer[2048];
  spa_pod_builder b = SPA_POD_BUILDER_INIT(pod_buffer, sizeof(pod_buffer));
  spa_audio_info_raw info{};
  info.format = SPA_AUDIO_FORMAT_F32;
  info.rate = std::uint32_t(rate);
  info.channels = std::uint32_t(m_channels);
  if (stereo)
  {
    info.position[0] = SPA_AUDIO_CHANNEL_FL;
    info.position[1] = SPA_AUDIO_CHANNEL_FR;
  }
  else
  {
    for (int i = 0; i < m_channels; ++i)
      info.position[i] = SPA_AUDIO_CHANNEL_AUX0 + std::uint32_t(i);
  }
  const int bytes = m_channels * 256 * int(sizeof(float));
  const spa_pod* params[2];
  params[0] = spa_format_audio_raw_build(&b, SPA_PARAM_EnumFormat, &info);
  params[1] = static_cast<const spa_pod*>(spa_pod_builder_add_object(
      &b, SPA_TYPE_OBJECT_ParamBuffers, SPA_PARAM_Buffers, SPA_PARAM_BUFFERS_buffers,
      SPA_POD_CHOICE_RANGE_Int(2, 1, 32), SPA_PARAM_BUFFERS_blocks, SPA_POD_Int(1), SPA_PARAM_BUFFERS_size,
      SPA_POD_CHOICE_RANGE_Int(bytes, bytes / 4, bytes * 8), SPA_PARAM_BUFFERS_stride,
      SPA_POD_Int(m_channels * int(sizeof(float)))));

  auto flags = stereo ? pw_stream_flags(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS
                                        | PW_STREAM_FLAG_RT_PROCESS)
                      : pw_stream_flags(PW_STREAM_FLAG_DRIVER | PW_STREAM_FLAG_MAP_BUFFERS);
  if (pw_stream_connect(m_stream, PW_DIRECTION_OUTPUT, PW_ID_ANY, flags, params, 2) < 0)
  {
    std::fprintf(stderr, "audio: pw_stream_connect failed\n");
    pw_stream_destroy(m_stream);
    m_stream = nullptr;
    pw_thread_loop_destroy(m_loop);
    m_loop = nullptr;
    return false;
  }
  if (pw_thread_loop_start(m_loop) < 0)
  {
    shutdown();
    return false;
  }
  m_running = true;
  std::printf("audio: PipeWire stream \"%s\", %d %s\n", node_name, m_channels,
              stereo ? "channels (stereo monitor)" : "channels for SpatGRIS");
  return true;
}

void PipeWireOutput::shutdown()
{
  if (m_loop)
    pw_thread_loop_stop(m_loop);
  if (m_stream)
    pw_stream_destroy(m_stream);
  if (m_loop)
    pw_thread_loop_destroy(m_loop);
  m_stream = nullptr;
  m_loop = nullptr;
  m_running = false;
}

void PipeWireOutput::play(int slot, std::vector<float> pcm, float gain_left, float gain_right, bool loop)
{
  if (slot < 0 || slot >= m_slots_count)
    return;
  Slot& s = m_slots[slot];
  std::lock_guard<std::mutex> lock(s.lock);
  s.active.store(false, std::memory_order_release);
  s.pcm = std::move(pcm);
  s.gain_left = gain_left;
  s.gain_right = gain_right;
  s.loop = loop;
  s.pos.store(0, std::memory_order_relaxed);
  s.active.store(true, std::memory_order_release);
}

void PipeWireOutput::stop(int slot)
{
  if (slot >= 0 && slot < m_slots_count)
    m_slots[slot].active.store(false, std::memory_order_release);
}

bool PipeWireOutput::busy(int slot) const
{
  return slot >= 0 && slot < m_slots_count && m_slots[slot].active.load(std::memory_order_acquire);
}
}
