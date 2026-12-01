#version 450 core
#include "planet_data.glsl"

out vec2 v_fisheye;
flat out int v_index;

void main()
{
  Planet pl = planets[gl_InstanceID];
  vec2 corner = vec2((gl_VertexID & 1) != 0 ? 1.0 : 0.0, (gl_VertexID & 2) != 0 ? 1.0 : 0.0);
  vec2 p = mix(pl.bbox.xy, pl.bbox.zw, corner);
  v_fisheye = p;
  v_index = gl_InstanceID;
  gl_Position = vec4(p, 0.0, 1.0);
}
