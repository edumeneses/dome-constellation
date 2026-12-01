# dome-constellation

A multiplayer capture game for the Satosphère (the 18 m dome at the Société des arts technologiques, Montréal). Teams sit in sectors of the room, each team owns a home world on its slice of the horizon, and fleets stream across the sky to capture worlds and the star at the zenith. The game renders straight into a 4096×4096 domemaster frame, so nothing is warped from a flat view.

The name is a working title.

## Status

- Rendering: done for stills. Planets are ray-traced spheres drawn as small quads in fisheye space (no meshes, no 3D scene), with procedural surfaces (terran, gas giant with optional rings, lava, ice, rock, star), lighting from the zenith star, team halos and ownership rings, particle fleets, bloom and ACES tone mapping.
- Simulation, input (puara-server over OSC, gamepads), SpatGRIS audio and NDI/Sh4lt output: in progress.

## Build

Requirements: CMake 3.24 or later, a C++20 compiler, OpenGL 4.5 and EGL.

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

## Render a still frame

`render_still` creates a headless OpenGL 4.5 context through EGL, renders the demo scene and writes PNG files:

```sh
./build/render_still --out out
```

It writes `domemaster_4096.png`, a 1024 px copy, and three perspective previews from seats inside the dome (`preview_seat_*.png`). Options: `--size N`, `--time T`, `--seed S`, `--shaders DIR`, `--only INDEX` (render one planet), `--no-sparks`, `--no-planets`.

## Dome conventions

These match the SpatGRIS dome mode used by domedoom, so a sound and the object that makes it share one position:

- World frame: +x right, +y front, +z zenith.
- Azimuth in degrees, clockwise seen from above, 0 at the front and 90 on the right. Elevation 0 on the spring line, 90 at the zenith.
- Domemaster: equidistant fisheye, zenith at the centre, spring line on the circle, front at the bottom edge of the image and right on the right edge.

The front-at-bottom orientation is the usual domemaster layout. It still has to be checked against the Satosphère playback chain (see domedoom's `r_cubemap_*` options for the reference).

## Layout

- `shaders/`: GLSL 4.50 sources, loaded at run time with a small `#include` resolver.
- `src/render/`: dome math and the renderer (background, planets, fleets, bloom, composite, seat preview).
- `src/gl/`: a minimal OpenGL loader.
- `src/tools/`: the headless still renderer and its demo scene.
- `third_party/stb/`: `stb_image_write.h` (public domain), pinned commit in `COMMIT`.

## Licence

GPL-3.0-or-later. The audio and video output code is adapted from domedoom, which is GPL-3.0.
