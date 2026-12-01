#include "synth.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

namespace dc::synth
{
namespace
{
constexpr float two_pi = 2.f * std::numbers::pi_v<float>;

struct Svf
{
  float low = 0.f, band = 0.f;
  float process(float in, float cutoff, float q)
  {
    float f = 2.f * std::sin(std::numbers::pi_v<float> * std::min(cutoff, 0.45f * float(rate)) / float(rate));
    low += f * band;
    float high = in - low - q * band;
    band += f * high;
    return band;
  }
};

std::vector<float> buffer(float seconds)
{
  return std::vector<float>(std::size_t(seconds * float(rate)), 0.f);
}

float env(float t, float attack, float decay)
{
  return t < attack ? t / attack : std::exp(-(t - attack) / decay);
}

void fade_out(std::vector<float>& v, float seconds)
{
  std::size_t n = std::min(v.size(), std::size_t(seconds * float(rate)));
  for (std::size_t i = 0; i < n; ++i)
    v[v.size() - 1 - i] *= float(i) / float(n);
}
}

float team_pitch(int team)
{
  const float notes[] = {220.f, 261.63f, 293.66f, 329.63f, 392.f, 440.f, 523.25f, 587.33f};
  return team < 0 ? 196.f : notes[team % 8];
}

std::vector<float> launch(float pitch, float size, std::uint32_t seed)
{
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> noise(-1.f, 1.f);
  float amount = std::clamp(std::log2(1.f + size) / 7.f, 0.15f, 1.f);
  auto out = buffer(0.5f + 0.5f * amount);
  Svf filter;
  float phase = 0.f;
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    float t = float(i) / float(rate);
    float k = t / (float(out.size()) / float(rate));
    float cutoff = 400.f + 4200.f * k * k;
    float whoosh = filter.process(noise(rng), cutoff, 0.35f) * 0.9f;
    phase += two_pi * pitch * (1.f + 0.5f * k) / float(rate);
    float tone = std::sin(phase) * 0.35f + std::sin(phase * 2.f) * 0.1f;
    out[i] = (whoosh + tone) * env(t, 0.02f, 0.18f + 0.25f * amount) * amount * 0.6f;
  }
  fade_out(out, 0.05f);
  return out;
}

std::vector<float> reinforce(float pitch)
{
  auto out = buffer(0.3f);
  float phase = 0.f;
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    float t = float(i) / float(rate);
    phase += two_pi * pitch * 2.f * (1.f + 0.15f * std::exp(-t * 30.f)) / float(rate);
    out[i] = std::sin(phase) * env(t, 0.005f, 0.07f) * 0.25f;
  }
  fade_out(out, 0.03f);
  return out;
}

std::vector<float> battle(float size, std::uint32_t seed)
{
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> uni(0.f, 1.f);
  float amount = std::clamp(std::log2(1.f + size) / 7.f, 0.1f, 1.f);
  float length = 0.35f + 0.9f * amount;
  auto out = buffer(length + 0.2f);
  int bursts = int(8 + 60 * amount);
  for (int b = 0; b < bursts; ++b)
  {
    float start = uni(rng) * uni(rng) * length;
    float decay = 0.004f + 0.02f * uni(rng);
    float level = (0.3f + 0.7f * uni(rng)) * (1.f - start / (length + 0.2f));
    Svf filter;
    float cutoff = 800.f + 5000.f * uni(rng);
    auto first = std::size_t(start * float(rate));
    for (std::size_t i = first; i < std::min(out.size(), first + std::size_t(decay * 8.f * float(rate))); ++i)
    {
      float t = float(i - first) / float(rate);
      out[i] += filter.process(uni(rng) * 2.f - 1.f, cutoff, 0.5f) * level * std::exp(-t / decay);
    }
  }
  float phase = 0.f;
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    float t = float(i) / float(rate);
    phase += two_pi * (55.f + 45.f * std::exp(-t * 18.f)) / float(rate);
    out[i] = (out[i] * 0.35f + std::sin(phase) * env(t, 0.003f, 0.12f) * 0.6f) * amount;
  }
  fade_out(out, 0.05f);
  return out;
}

std::vector<float> capture(float pitch)
{
  auto out = buffer(2.2f);
  const float ratios[] = {1.f, 1.5f, 2.f, 3.01f, 4.2f};
  const float levels[] = {0.35f, 0.25f, 0.2f, 0.12f, 0.08f};
  const float decays[] = {1.1f, 0.9f, 0.7f, 0.45f, 0.3f};
  for (int k = 0; k < 5; ++k)
  {
    float f = pitch * 2.f * ratios[k];
    for (std::size_t i = 0; i < out.size(); ++i)
    {
      float t = float(i) / float(rate);
      out[i] += std::sin(two_pi * f * t) * levels[k] * env(t, 0.004f, decays[k]);
    }
  }
  fade_out(out, 0.1f);
  return out;
}

std::vector<float> eliminated(std::uint32_t seed)
{
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> noise(-1.f, 1.f);
  auto out = buffer(2.5f);
  Svf filter;
  float phase = 0.f;
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    float t = float(i) / float(rate);
    phase += two_pi * (38.f + 40.f * std::exp(-t * 3.f)) / float(rate);
    float rumble = filter.process(noise(rng), 300.f, 0.6f);
    out[i] = (std::sin(phase) * 0.7f + rumble * 0.6f) * env(t, 0.01f, 0.8f);
  }
  fade_out(out, 0.2f);
  return out;
}

std::vector<float> victory(float pitch)
{
  auto out = buffer(4.f);
  const float steps[] = {1.f, 1.25f, 1.5f, 2.f, 2.5f, 3.f};
  for (int k = 0; k < 6; ++k)
  {
    float start = 0.18f * float(k);
    float f = pitch * steps[k];
    for (std::size_t i = std::size_t(start * float(rate)); i < out.size(); ++i)
    {
      float t = float(i) / float(rate) - start;
      out[i] += (std::sin(two_pi * f * t) + 0.3f * std::sin(two_pi * f * 2.f * t)) * 0.16f * env(t, 0.01f, 1.4f);
    }
  }
  fade_out(out, 0.3f);
  return out;
}

std::vector<float> ambience(float seconds, int channel)
{
  auto out = buffer(seconds);
  const float chord[] = {55.f, 82.41f, 110.f, 164.81f, 220.f};
  const float levels[] = {0.16f, 0.1f, 0.08f, 0.05f, 0.03f};
  float T = float(out.size()) / float(rate);
  for (int k = 0; k < 5; ++k)
  {
    float detune = channel == 0 ? 0.997f : 1.003f;
    float f = std::round(chord[k] * detune * T) / T;
    float lfo_f = std::round((0.05f + 0.03f * float(k)) * T) / T;
    for (std::size_t i = 0; i < out.size(); ++i)
    {
      float t = float(i) / float(rate);
      float lfo = 0.6f + 0.4f * std::sin(two_pi * lfo_f * t + float(k) + float(channel) * 1.7f);
      out[i] += std::sin(two_pi * f * t) * levels[k] * lfo;
    }
  }
  return out;
}
}
