cmake_minimum_required(VERSION 3.24)
project(dome_constellation LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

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
