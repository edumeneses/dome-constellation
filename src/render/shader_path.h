#pragma once

#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace dc
{
// Where the GLSL sources are: the command line, then DC_SHADERS, then
// ../share/dome-constellation/shaders next to the executable (an install or
// the AppImage), then the source tree the binary was built from.
inline std::filesystem::path find_shader_dir(const std::string& from_cli, const char* built_in)
{
  namespace fs = std::filesystem;
  std::error_code ec;
  if (!from_cli.empty())
    return from_cli;
  if (const char* env = std::getenv("DC_SHADERS"); env && *env)
    return env;
  fs::path exe = fs::read_symlink("/proc/self/exe", ec);
  if (!ec)
  {
    fs::path installed = exe.parent_path() / ".." / "share" / "dome-constellation" / "shaders";
    if (fs::exists(installed / "common.glsl", ec))
      return fs::weakly_canonical(installed, ec);
  }
  return built_in;
}
}
