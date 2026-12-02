#include "audio/spatial_audio.h"
#include "game/bot.h"
#include "game/controls.h"
#include "game/sim.h"
#include "game/view.h"
#include "gl/gl.h"
#include "net/puara_input.h"
#include "render/renderer.h"
#include "render/shader_path.h"

#include <SDL3/SDL.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
struct Options
{
  int teams = 0;
  int planets_per_team = 5;
  int dome_size = 4096;
  int width = 1024;
  int height = 1024;
  int puara_port = 9000;
  bool puara = true;
  dc::AudioConfig audio;
  bool fullscreen = false;
  bool bots = true;
  std::uint32_t seed = 0;
  std::string shaders;
  int frames = 0;
  float seconds = 0.f;
  bool log_sends = false;
  float warp = 0.f;
  std::string screenshot;
};

void usage()
{
  std::printf(
      "dome_constellation [options]\n"
      "  --teams N|auto       teams, 2 to 8; auto follows the puara zone count (auto, 4 until known)\n"
      "  --planets N          neutral worlds per team (5)\n"
      "  --seed N             map seed (random)\n"
      "  --dome-size N        domemaster resolution (4096)\n"
      "  --window WxH         window size (1024x1024)\n"
      "  --fullscreen\n"
      "  --no-bots            bots stay off for teams without players\n"
      "  --puara-port N       UDP port for puara-server OSC (9000)\n"
      "  --no-puara\n"
      "  --no-audio\n"
      "  --stereo             stereo monitor mix to the default output\n"
      "  --spatgris HOST:PORT SpatGRIS OSC destination (127.0.0.1:18032)\n"
      "  --sources N          SpatGRIS sources and PipeWire channels (32)\n"
      "  --no-bed             no ambience on sources 1 and 2\n"
      "  --shaders DIR\n"
      "  --frames N           quit after N frames (testing)\n"
      "  --seconds S          quit after S seconds (testing)\n"
      "  --log-sends          print every player send\n"
      "  --warp S             run the simulation S seconds before the first frame\n"
      "  --screenshot FILE    write the domemaster (1024 px PNG) when quitting\n"
      "\nKeys: Esc quit, P seat preview, arrows turn the preview, R new map, Tab mouse team,\n"
      "      B bots on/off, 1-4 send 25-100 %%, M release the mouse player, F5 reload shaders,\n"
      "      F11 fullscreen. Mouse: press on your world, release on a target.\n"
      "Gamepads: left stick moves the cursor, South holds and releases, East cancels,\n"
      "      shoulders change the fraction, Back changes team.\n");
}

bool parse(int argc, char** argv, Options& o)
{
  for (int i = 1; i < argc; ++i)
  {
    std::string a = argv[i];
    auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "--teams")
    {
      std::string v = next();
      o.teams = v == "auto" ? 0 : std::atoi(v.c_str());
    }
    else if (a == "--planets")
      o.planets_per_team = std::atoi(next().c_str());
    else if (a == "--seed")
      o.seed = std::uint32_t(std::strtoul(next().c_str(), nullptr, 10));
    else if (a == "--dome-size")
      o.dome_size = std::atoi(next().c_str());
    else if (a == "--window")
    {
      std::string v = next();
      std::sscanf(v.c_str(), "%dx%d", &o.width, &o.height);
    }
    else if (a == "--fullscreen")
      o.fullscreen = true;
    else if (a == "--no-bots")
      o.bots = false;
    else if (a == "--puara-port")
      o.puara_port = std::atoi(next().c_str());
    else if (a == "--no-puara")
      o.puara = false;
    else if (a == "--no-audio")
      o.audio.enabled = false;
    else if (a == "--stereo")
      o.audio.stereo = true;
    else if (a == "--spatgris")
    {
      std::string v = next();
      auto colon = v.rfind(':');
      o.audio.spatgris_host = v.substr(0, colon);
      if (colon != std::string::npos)
        o.audio.spatgris_port = std::atoi(v.substr(colon + 1).c_str());
    }
    else if (a == "--sources")
      o.audio.sources = std::atoi(next().c_str());
    else if (a == "--no-bed")
      o.audio.bed = false;
    else if (a == "--shaders")
      o.shaders = next();
    else if (a == "--frames")
      o.frames = std::atoi(next().c_str());
    else if (a == "--seconds")
      o.seconds = float(std::atof(next().c_str()));
    else if (a == "--log-sends")
      o.log_sends = true;
    else if (a == "--warp")
      o.warp = float(std::atof(next().c_str()));
    else if (a == "--screenshot")
      o.screenshot = next();
    else
    {
      usage();
      return false;
    }
  }
  return true;
}

dc::vec3 window_to_direction(float mx, float my, int w, int h, bool preview, const dc::SeatView& seat)
{
  using namespace dc;
  if (!preview)
  {
    float s = float(std::min(w, h));
    float px = (mx - 0.5f * (float(w) - s)) / s * 2.f - 1.f;
    float py = -((my - 0.5f * (float(h) - s)) / s * 2.f - 1.f);
    float r = std::sqrt(px * px + py * py);
    if (r > 0.98f)
    {
      px *= 0.98f / r;
      py *= 0.98f / r;
    }
    return fisheye_to_direction({px, py});
  }
  float yaw = seat.yaw_deg * deg, pitch = seat.pitch_deg * deg;
  vec3 forward{std::cos(pitch) * std::sin(yaw), std::cos(pitch) * std::cos(yaw), std::sin(pitch)};
  vec3 right = normalize(cross(forward, vec3{0.f, 0.f, 1.f}));
  vec3 up = cross(right, forward);
  float t = std::tan(0.5f * seat.hfov_deg * deg);
  float aspect = float(w) / float(std::max(h, 1));
  float nx = mx / float(w) * 2.f - 1.f;
  float ny = -(my / float(h) * 2.f - 1.f);
  vec3 dir = normalize(forward + right * (nx * t) + up * (ny * t / aspect));
  float b = dot(seat.eye, dir);
  float c = dot(seat.eye, seat.eye) - 1.f;
  float hit = -b + std::sqrt(std::max(b * b - c, 0.f));
  vec3 q = seat.eye + dir * hit;
  if (q.z < 0.03f)
    q.z = 0.03f;
  return normalize(q);
}

std::uint32_t random_seed()
{
  return std::uint32_t(std::chrono::steady_clock::now().time_since_epoch().count() & 0x7fffffff);
}
}

int main(int argc, char** argv)
{
  Options opt;
  if (!parse(argc, argv, opt))
    return 1;
  if (opt.seed == 0)
    opt.seed = random_seed();

  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
  {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 5);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
  if (opt.fullscreen)
    flags |= SDL_WINDOW_FULLSCREEN;
  SDL_Window* window = SDL_CreateWindow("dome-constellation", opt.width, opt.height, flags);
  if (!window)
  {
    std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
    return 1;
  }
  SDL_GLContext context = SDL_GL_CreateContext(window);
  if (!context)
  {
    std::fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError());
    return 1;
  }
  SDL_GL_MakeCurrent(window, context);
  SDL_GL_SetSwapInterval(1);
  if (!gl::load([](const char* name) { return reinterpret_cast<void*>(SDL_GL_GetProcAddress(name)); }))
  {
    std::fprintf(stderr, "missing GL function %s\n", gl::missing());
    return 1;
  }
  std::printf("GL %s on %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
  gl::enable_debug_output();

  dc::Renderer renderer;
  auto shader_dir = dc::find_shader_dir(opt.shaders, DC_SHADER_DIR);
  std::printf("shaders: %s\n", shader_dir.c_str());
  if (!renderer.init(opt.dome_size, shader_dir, float(opt.seed % 97)))
    return 1;
  renderer.render_background();

  dc::SimConfig sim_config;
  sim_config.teams = opt.teams > 0 ? opt.teams : 4;
  sim_config.planets_per_team = opt.planets_per_team;
  sim_config.seed = opt.seed;
  dc::Simulation sim;
  sim.reset(sim_config);

  std::vector<dc::Bot> bots;
  auto make_bots = [&]() {
    bots.clear();
    for (int t = 0; t < int(sim.teams().size()); ++t)
      bots.emplace_back(t, sim_config.seed);
  };
  make_bots();

  dc::Controls controls;
  controls.config.log_sends = opt.log_sends;
  dc::PuaraInput puara;
  if (opt.puara)
    puara.open(opt.puara_port);

  dc::SpatialAudio audio;
  audio.init(opt.audio);

  bool running = true;
  bool preview = false;
  bool bots_on = opt.bots;
  int mouse_team = 0;
  float mouse_fraction = 0.5f;
  dc::SeatView seat;
  seat.hfov_deg = 105.f;
  std::vector<SDL_Gamepad*> pads;

  auto restart = [&]() {
    sim_config.seed = random_seed();
    sim.reset(sim_config);
    make_bots();
    controls.reset_cursors(sim);
    std::printf("new map, seed %u\n", sim_config.seed);
  };

  const float step = 1.f / 60.f;
  for (float t = 0.f; t < opt.warp; t += step)
  {
    for (auto& bot : bots)
      bot.update(sim, step);
    sim.step(step);
    sim.take_events();
  }
  int frame_count = 0;
  float accumulator = 0.f;
  float clock = 0.f;
  float since_victory = 0.f;
  float title_timer = 0.f;
  int frames = 0;
  auto last = std::chrono::steady_clock::now();

  while (running)
  {
    SDL_Event ev;
    while (SDL_PollEvent(&ev))
    {
      switch (ev.type)
      {
        case SDL_EVENT_QUIT:
          running = false;
          break;
        case SDL_EVENT_KEY_DOWN:
          switch (ev.key.key)
          {
            case SDLK_ESCAPE:
              running = false;
              break;
            case SDLK_P:
              preview = !preview;
              break;
            case SDLK_LEFT:
              seat.yaw_deg -= 15.f;
              break;
            case SDLK_RIGHT:
              seat.yaw_deg += 15.f;
              break;
            case SDLK_UP:
              seat.pitch_deg = std::min(85.f, seat.pitch_deg + 10.f);
              break;
            case SDLK_DOWN:
              seat.pitch_deg = std::max(5.f, seat.pitch_deg - 10.f);
              break;
            case SDLK_R:
              restart();
              break;
            case SDLK_TAB:
              mouse_team = (mouse_team + 1) % int(sim.teams().size());
              controls.set_team("mouse", mouse_team, sim);
              break;
            case SDLK_B:
              bots_on = !bots_on;
              break;
            case SDLK_M:
              controls.disconnect("mouse");
              break;
            case SDLK_1:
            case SDLK_2:
            case SDLK_3:
            case SDLK_4:
              mouse_fraction = 0.25f * float(ev.key.key - SDLK_1 + 1);
              if (auto* p = controls.find("mouse"))
                p->fraction = mouse_fraction;
              break;
            case SDLK_F5:
              if (renderer.reload_shaders())
                renderer.render_background();
              break;
            case SDLK_F11:
              SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
              break;
            default:
              break;
          }
          break;
        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
          int w = 0, h = 0;
          SDL_GetWindowSize(window, &w, &h);
          float mx = 0.f, my = 0.f;
          SDL_MouseButtonFlags buttons = SDL_GetMouseState(&mx, &my);
          auto* existing = controls.find("mouse");
          if (!existing && ev.type != SDL_EVENT_MOUSE_BUTTON_DOWN)
            break;
          auto& p = controls.player("mouse", sim);
          if (!existing)
          {
            p.absolute = true;
            p.fraction = mouse_fraction;
            controls.set_team("mouse", mouse_team, sim);
          }
          p.cursor = window_to_direction(mx, my, w, h, preview, seat);
          p.button = (buttons & SDL_BUTTON_LMASK) != 0;
          if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_RIGHT)
            p.cancel = true;
          break;
        }
        case SDL_EVENT_GAMEPAD_ADDED:
          if (SDL_Gamepad* pad = SDL_OpenGamepad(ev.gdevice.which))
          {
            pads.push_back(pad);
            auto& p = controls.player("pad:" + std::to_string(ev.gdevice.which), sim);
            std::printf("gamepad %u joined team %s\n", unsigned(ev.gdevice.which), dc::team_name(p.team));
          }
          break;
        case SDL_EVENT_GAMEPAD_REMOVED:
          controls.disconnect("pad:" + std::to_string(ev.gdevice.which));
          break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        {
          auto& p = controls.player("pad:" + std::to_string(ev.gaxis.which), sim);
          float v = float(ev.gaxis.value) / 32767.f;
          if (std::fabs(v) < 0.15f)
            v = 0.f;
          if (ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX)
            p.stick_x = v;
          else if (ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)
            p.stick_y = v;
          break;
        }
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
        {
          std::string key = "pad:" + std::to_string(ev.gbutton.which);
          auto& p = controls.player(key, sim);
          bool down = ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
          p.idle = 0.f;
          switch (ev.gbutton.button)
          {
            case SDL_GAMEPAD_BUTTON_SOUTH:
              p.button = down;
              break;
            case SDL_GAMEPAD_BUTTON_EAST:
              if (down)
                p.cancel = true;
              break;
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
              if (down)
                p.fraction = std::max(0.25f, p.fraction - 0.25f);
              break;
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
              if (down)
                p.fraction = std::min(1.f, p.fraction + 0.25f);
              break;
            case SDL_GAMEPAD_BUTTON_BACK:
              if (down)
                controls.set_team(key, (p.team + 1) % int(sim.teams().size()), sim);
              break;
            default:
              break;
          }
          break;
        }
        default:
          break;
      }
    }

    if (opt.puara)
    {
      puara.poll(controls, sim);
      if (opt.teams == 0 && puara.zone_count() > 0)
      {
        int wanted = std::clamp(puara.zone_count(), 2, 8);
        if (wanted != int(sim.teams().size()))
        {
          sim_config.teams = wanted;
          restart();
          controls.remap_teams(sim);
          std::printf("puara reports %d zones: %d teams\n", puara.zone_count(), wanted);
        }
      }
    }

    auto now = std::chrono::steady_clock::now();
    float dt = std::min(0.25f, std::chrono::duration<float>(now - last).count());
    last = now;
    accumulator += dt;
    clock += dt;
    while (accumulator >= step)
    {
      auto humans = controls.humans_per_team(int(sim.teams().size()));
      for (auto& bot : bots)
        if (bots_on && humans[std::size_t(bot.team())] == 0)
          bot.update(sim, step);
      controls.update(sim, step);
      sim.step(step);
      audio.handle(sim.take_events(), sim);
      accumulator -= step;
    }
    audio.update(dt);

    if (sim.winner() >= 0)
    {
      since_victory += dt;
      if (since_victory > 8.f)
      {
        since_victory = 0.f;
        restart();
      }
    }

    renderer.render(dc::build_frame(sim, controls, clock));
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    renderer.present(pw, ph, preview, seat);
    SDL_GL_SwapWindow(window);
    if (opt.frames > 0 && ++frame_count >= opt.frames)
      running = false;
    if (opt.seconds > 0.f && clock >= opt.seconds)
      running = false;

    ++frames;
    title_timer += dt;
    if (title_timer >= 1.f)
    {
      int connected = 0;
      for (const auto& [key, p] : controls.players())
        connected += p.connected ? 1 : 0;
      char title[256];
      std::snprintf(title, sizeof(title),
                    "dome-constellation | %d fps | %d players | mouse: %s %d%% | bots %s | %s%s",
                    int(float(frames) / title_timer + 0.5f), connected, dc::team_name(mouse_team),
                    int(mouse_fraction * 100.f), bots_on ? "on" : "off", preview ? "seat view" : "domemaster",
                    sim.winner() >= 0 ? " | victory" : "");
      SDL_SetWindowTitle(window, title);
      frames = 0;
      title_timer = 0.f;
    }
  }

  if (!opt.screenshot.empty())
  {
    int small = opt.dome_size / 4;
    std::vector<std::uint8_t> rgba;
    renderer.read_rgba(renderer.dome_texture(), 2, small, small, rgba);
    std::vector<std::uint8_t> rgb(std::size_t(small) * std::size_t(small) * 3);
    for (std::size_t i = 0; i < std::size_t(small) * std::size_t(small); ++i)
      std::memcpy(&rgb[i * 3], &rgba[i * 4], 3);
    stbi_flip_vertically_on_write(1);
    if (stbi_write_png(opt.screenshot.c_str(), small, small, 3, rgb.data(), small * 3))
      std::printf("wrote %s\n", opt.screenshot.c_str());
  }
  std::printf("time %.1f s, fleets %zu, winner %s, puara messages %zu\n", sim.time(), sim.fleets().size(),
              sim.winner() >= 0 ? dc::team_name(sim.winner()) : "none", puara.messages());

  audio.shutdown();
  for (auto* pad : pads)
    SDL_CloseGamepad(pad);
  renderer.shutdown();
  SDL_GL_DestroyContext(context);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
