#version 450 core
#include "common.glsl"

in vec2 v_uv;
layout(location = 0) out vec4 out_color;

uniform sampler2D u_dome;
uniform vec3 u_eye;
uniform vec3 u_right;
uniform vec3 u_up;
uniform vec3 u_forward;
uniform float u_tan_half_fov;
uniform float u_aspect;

void main()
{
  vec2 ndc = v_uv * 2.0 - 1.0;
  vec3 dir = normalize(u_forward + u_right * ndc.x * u_tan_half_fov
                       + u_up * ndc.y * u_tan_half_fov / u_aspect);
  float b = dot(u_eye, dir);
  float c = dot(u_eye, u_eye) - 1.0;
  float t = -b + sqrt(max(b * b - c, 0.0));
  vec3 q = u_eye + dir * t;
  if (q.z < 0.0)
  {
    float fade = clamp(-q.z * 4.0, 0.0, 1.0);
    out_color = vec4(mix(vec3(0.05), vec3(0.025, 0.025, 0.03), fade), 1.0);
    return;
  }
  vec2 f = dir_to_fisheye(q);
  out_color = vec4(texture(u_dome, f * 0.5 + 0.5).rgb, 1.0);
}
