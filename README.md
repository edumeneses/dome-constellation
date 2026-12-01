# dome-constellation

A multiplayer capture game for the Satosphère (the 18 m dome at the Société des arts technologiques, Montréal). Teams sit in sectors of the room, each team owns a home world on its slice of the horizon, and fleets stream across the sky to capture worlds and the star at the zenith. The game renders straight into a 4096×4096 domemaster frame, so nothing is warped from a flat view.

The name is a working title.

## Status

Playable prototype:

- Rendering: planets are ray-traced spheres drawn as small quads in fisheye space (no meshes, no 3D scene), with procedural surfaces (terran, gas giant with optional rings, lava, ice, rock, star), lighting from the zenith star, team halos and ownership rings, unit counts in seven-segment digits, particle fleets, bloom and ACES tone mapping. A full 4096² frame takes about 2.5 ms on an RTX 4080 Super.
- Game: symmetric maps for 2 to 8 teams, production, fleets on great circles, captures, elimination and victory, bots for teams without players (the game plays itself when nobody is connected).
- Input: puara-server phones over OSC, SDL3 gamepads, and the mouse for development.
- Audio: synthesized one-shots on a 32-channel PipeWire stream, one channel per SpatGRIS source, with positions sent as `/spat/serv` (the domedoom format). A stereo monitor mode pans the same sounds for a desk.

Not done yet: NDI and Sh4lt video output (to port from domedoom), moving sound sources for fleets in flight, a team status display, and a crowd voting mode (see "Open questions").

## Build

Requirements: CMake 3.24 or later, a C++20 compiler, OpenGL 4.5 with EGL, PipeWire 0.3 headers. SDL3 is used from the system when CMake finds it, and is otherwise built from source (release 3.4.8).

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

## Run

```sh
./build/dome_constellation                 # window shows the domemaster, bots play
./build/dome_constellation --stereo        # hear the game on the default output
./build/dome_constellation --spatgris 192.168.1.20:18032
./build/dome_constellation --help
```

Keys: Esc quits, P toggles a perspective view from a seat (arrows turn it), R makes a new map, Tab changes the mouse team, B turns bots on and off, 1 to 4 set the send fraction (25 to 100 %), M releases the mouse player, F5 reloads the shaders, F11 toggles full screen.

Mouse: press on one of your worlds, drag, release on a target. The right button cancels.

## Controls for players

Every player (phone, gamepad or mouse) has a cursor in their team colour.

- Move the cursor with the left stick.
- Hold ✕ (South) on one of your worlds, move to a target, release to send.
- ○ (East) cancels a drag. L1 and R1 lower and raise the send fraction (the cursor grows with it).
- A player can send again after 1.5 s.

Teams without connected players are run by bots unless `--no-bots` is given.

## puara-server

The game listens for puara-server OSC on UDP 9000 (`--puara-port`). Add the game to `oscDestinations` in `config/puara.yaml` and draw the `domedoom` surface (the `gamepad` surface works too). The game reads:

- `/puara/audience/<id>/status` to add and remove players,
- `/puara/audience/<id>/domedoom/stick/left` and `/puara/audience/<id>/domedoom/{south,east,l1,r1}` (same under `gamepad/`),
- `/puara/audience/<id>/zone s` to put a phone on the team of its zone (zone index in `north, east, south, west` order, modulo the number of teams).

puara-server does not send the per-phone zone yet. Until it does, new phones are spread over the teams with the fewest players.

## Audio and SpatGRIS

The PipeWire node `dome-constellation` has one mono channel per SpatGRIS source (`--sources`, 32 by default). Patch channel N to SpatGRIS input N, as with domedoom. Sources 1 and 2 carry an ambience bed (`--no-bed` turns it off). Every game event takes the next free source and sends its position before it plays:

```
/spat/serv "deg" <source> <azimuth> <elevation> <distance> 0.0 0.0
```

`./build/sound_bank DIR` writes every synthesized sound to a WAV file for listening.

## Render a still frame

`render_still` creates a headless OpenGL 4.5 context through EGL, renders a demo scene and writes PNG files:

```sh
./build/render_still --out out
```

It writes `domemaster_4096.png`, a 1024 px copy, and three perspective previews from seats inside the dome (`preview_seat_*.png`). Options: `--size N`, `--time T`, `--seed S`, `--shaders DIR`, `--only INDEX` (render one planet), `--no-sparks`, `--no-planets`.

The game itself runs without a display through SDL's offscreen driver, which is how the tests run:

```sh
SDL_VIDEO_DRIVER=offscreen ./build/dome_constellation --no-audio --seconds 5 --warp 40 --screenshot shot.png
```

## Dome conventions

These match the SpatGRIS dome mode used by domedoom, so a sound and the object that makes it share one position:

- World frame: +x right, +y front, +z zenith.
- Azimuth in degrees, clockwise seen from above, 0 at the front and 90 on the right. Elevation 0 on the spring line, 90 at the zenith.
- Domemaster: equidistant fisheye, zenith at the centre, spring line on the circle, front at the bottom edge of the image and right on the right edge.

The front-at-bottom orientation is the usual domemaster layout. It still has to be checked against the Satosphère playback chain (see domedoom's `r_cubemap_*` options for the reference).

## Open questions

- Crowd control: every phone currently commands its team directly, with a cooldown. With hundreds of phones a team vote on routes may play better.
- Zone names and their order around the room, so that seating matches the team sectors.
- Which video path the Satosphère takes from a game today (NDI, Sh4lt or PipeWire).

## Layout

- `shaders/`: GLSL 4.50 sources, loaded at run time with a small `#include` resolver.
- `src/render/`: dome math and the renderer (background, planets, fleets, bloom, composite, seat preview, window presentation).
- `src/game/`: simulation, map generation, bots, player controls and the frame builder.
- `src/net/`: OSC parsing and UDP, puara-server input.
- `src/audio/`: PipeWire output, synthesis and the SpatGRIS link.
- `src/app/`: the SDL3 application.
- `src/tools/`: the headless still renderer and the sound bank.
- `third_party/stb/`: `stb_image_write.h` (public domain), pinned commit in `COMMIT`.

## Licence

GPL-3.0-or-later. The PipeWire output and the SpatGRIS message format are adapted from domedoom, which is GPL-3.0.
