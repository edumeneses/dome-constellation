#version 450 core
#include "common.glsl"

struct Spark
{
  vec4 dir_size;
  vec4 color;
};

layout(std430, binding = 1) readonly buffer Sparks
{
  Spark sparks[];
};

uniform vec2 u_resolution;

out vec4 v_color;

void main()
{
  Spark s = sparks[gl_VertexID];
  vec2 f = dir_to_fisheye(s.dir_size.xyz);
  float pix = PI / u_resolution.x;
  float radius_px = s.dir_size.w / pix;
  gl_PointSize = max(radius_px * 6.0, 2.0);
  v_color = vec4(s.color.rgb * s.color.a, radius_px);
  gl_Position = vec4(f, 0.0, 1.0);
}
