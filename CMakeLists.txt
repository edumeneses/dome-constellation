cmake_minimum_required(VERSION 3.24)
project(dome_constellation LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(DC_BUILD_GAME "Build the game (needs SDL3 and PipeWire)" ON)

find_package(OpenGL REQUIRED COMPONENTS EGL)

add_library(dc_render STATIC
  src/gl/gl.cpp
  src/render/renderer.cpp
)
target_include_directories(dc_render PUBLIC src)
target_compile_options(dc_render PRIVATE -Wall -Wextra)

add_executable(render_still
  src/tools/render_still.cpp
  src/tools/demo_scene.cpp
  src/tools/egl_context.cpp
)
target_include_directories(render_still PRIVATE src third_party/stb)
target_compile_definitions(render_still PRIVATE DC_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders")
target_link_libraries(render_still PRIVATE dc_render OpenGL::EGL)

if(DC_BUILD_GAME)
  find_package(SDL3 CONFIG QUIET)
  if(NOT SDL3_FOUND)
    message(STATUS "SDL3 not found on the system, building release-3.4.8 from source")
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
      GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
      GIT_TAG release-3.4.8
      GIT_SHALLOW TRUE
      EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(SDL3)
  endif()

  find_package(PkgConfig REQUIRED)
  pkg_check_modules(PIPEWIRE REQUIRED IMPORTED_TARGET libpipewire-0.3)

  add_library(dc_game STATIC
    src/game/sim.cpp
    src/game/bot.cpp
    src/game/controls.cpp
    src/game/view.cpp
    src/net/osc.cpp
    src/net/puara_input.cpp
    src/audio/pw_output.cpp
    src/audio/synth.cpp
    src/audio/spatial_audio.cpp
  )
  target_include_directories(dc_game PUBLIC src)
  target_compile_options(dc_game PRIVATE -Wall -Wextra)
  target_link_libraries(dc_game PUBLIC dc_render PkgConfig::PIPEWIRE)

  add_executable(dome_constellation src/app/main.cpp)
  target_compile_definitions(dome_constellation PRIVATE DC_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders")
  target_include_directories(dome_constellation PRIVATE third_party/stb)

  add_executable(sound_bank src/tools/sound_bank.cpp src/audio/synth.cpp)
  target_include_directories(sound_bank PRIVATE src)
  target_link_libraries(dome_constellation PRIVATE dc_game SDL3::SDL3)
endif()

include(GNUInstallDirs)
install(TARGETS render_still RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY shaders/ DESTINATION ${CMAKE_INSTALL_DATADIR}/dome-constellation/shaders)
if(DC_BUILD_GAME)
  install(TARGETS dome_constellation sound_bank RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES packaging/dome-constellation.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES packaging/dome-constellation.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
endif()
