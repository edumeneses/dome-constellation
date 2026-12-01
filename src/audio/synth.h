#pragma once

#include <cstdint>
#include <vector>

namespace dc::synth
{
constexpr int rate = 48000;

float team_pitch(int team);

std::vector<float> launch(float pitch, float size, std::uint32_t seed);
std::vector<float> reinforce(float pitch);
std::vector<float> battle(float size, std::uint32_t seed);
std::vector<float> capture(float pitch);
std::vector<float> eliminated(std::uint32_t seed);
std::vector<float> victory(float pitch);
std::vector<float> ambience(float seconds, int channel);
}
