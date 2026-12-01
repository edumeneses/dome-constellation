#version 450 core
#include "common.glsl"

in vec2 v_uv;
layout(location = 0) out vec4 out_color;

uniform sampler2D u_hdr;
uniform sampler2D u_bloom;
uniform float u_bloom_strength;
uniform float u_exposure;
uniform vec2 u_resolution;

void main()
{
  vec2 p = v_uv * 2.0 - 1.0;
  float r = length(p);
  vec3 c = texture(u_hdr, v_uv).rgb;
  vec3 bloom = texture(u_bloom, v_uv).rgb;
  if (any(isnan(c)))
    c = vec3(0.0);
  if (any(isnan(bloom)))
    bloom = vec3(0.0);
  c = mix(c, bloom, u_bloom_strength);
  c = aces(c * u_exposure);
  c = pow(c, vec3(1.0 / 2.2));
  c += (hash33(vec3(gl_FragCoord.xy, 7.0)) - 0.5) / 255.0;
  float mask = clamp((1.0 - r) * u_resolution.x * 0.5 + 0.5, 0.0, 1.0);
  out_color = vec4(c * mask, 1.0);
}
