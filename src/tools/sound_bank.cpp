#include "audio/synth.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
void put32(std::FILE* f, std::uint32_t v)
{
  std::fwrite(&v, 4, 1, f);
}

void put16(std::FILE* f, std::uint16_t v)
{
  std::fwrite(&v, 2, 1, f);
}

bool write_wav(const std::string& path, const std::vector<float>& pcm)
{
  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (!f)
    return false;
  auto bytes = std::uint32_t(pcm.size() * 4);
  std::fwrite("RIFF", 1, 4, f);
  put32(f, 36 + bytes);
  std::fwrite("WAVEfmt ", 1, 8, f);
  put32(f, 16);
  put16(f, 3);
  put16(f, 1);
  put32(f, dc::synth::rate);
  put32(f, dc::synth::rate * 4);
  put16(f, 4);
  put16(f, 32);
  std::fwrite("data", 1, 4, f);
  put32(f, bytes);
  std::fwrite(pcm.data(), 4, pcm.size(), f);
  std::fclose(f);
  std::printf("wrote %s\n", path.c_str());
  return true;
}
}

int main(int argc, char** argv)
{
  std::string dir = argc > 1 ? argv[1] : ".";
  using namespace dc::synth;
  write_wav(dir + "/launch_small.wav", launch(team_pitch(0), 5.f, 1));
  write_wav(dir + "/launch_large.wav", launch(team_pitch(0), 120.f, 2));
  write_wav(dir + "/reinforce.wav", reinforce(team_pitch(1)));
  write_wav(dir + "/battle_small.wav", battle(4.f, 3));
  write_wav(dir + "/battle_large.wav", battle(150.f, 4));
  for (int t = 0; t < 4; ++t)
    write_wav(dir + "/capture_team" + std::to_string(t) + ".wav", capture(team_pitch(t)));
  write_wav(dir + "/eliminated.wav", eliminated(5));
  write_wav(dir + "/victory.wav", victory(team_pitch(2)));
  write_wav(dir + "/ambience_left.wav", ambience(24.f, 0));
  return 0;
}
