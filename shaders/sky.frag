#version 450 core
#include "common.glsl"

in vec2 v_uv;
layout(location = 0) out vec4 out_color;

uniform vec2 u_resolution;
uniform float u_seed;

vec3 star_tint(float t)
{
  vec3 c = mix(vec3(0.62, 0.74, 1.0), vec3(1.0, 0.97, 0.92), smoothstep(0.0, 0.5, t));
  return mix(c, vec3(1.0, 0.70, 0.42), smoothstep(0.65, 1.0, t));
}

vec3 star_layer(vec3 d, float cells, float probability, float brightness, float falloff,
                float size_px, float pix)
{
  vec3 p = d * cells;
  vec3 ip = floor(p);
  vec3 acc = vec3(0.0);
  for (int z = -1; z <= 1; ++z)
    for (int y = -1; y <= 1; ++y)
      for (int x = -1; x <= 1; ++x)
      {
        vec3 c = ip + vec3(x, y, z);
        vec3 h = hash33(c + vec3(u_seed * 131.0, 7.0, 3.0));
        if (h.x > probability)
          continue;
        vec3 h2 = hash33(c * 1.7 + vec3(51.0, u_seed, 11.0));
        vec3 sp = c + h2;
        if (abs(length(sp) - cells) > 0.5)
          continue;
        vec3 sd = normalize(sp);
        vec3 diff = d - sd;
        float size = pix * size_px * mix(0.6, 1.4, h2.x);
        float mag = pow(h.y, falloff) * brightness;
        acc += star_tint(h.z) * mag * exp(-dot(diff, diff) / (size * size));
      }
  return acc;
}

void main()
{
  vec2 p = v_uv * 2.0 - 1.0;
  if (length(p) > 1.002)
  {
    out_color = vec4(0.0, 0.0, 0.0, 1.0);
    return;
  }
  vec3 d = fisheye_to_dir(p);
  float pix = PI / u_resolution.x;

  vec3 q = d * 1.6 + vec3(u_seed * 3.7, -u_seed, u_seed * 0.3);
  vec3 w = vec3(fbm(q + vec3(1.7, 9.2, 3.1), 4), fbm(q + vec3(8.3, 2.8, 5.5), 4),
                fbm(q + vec3(4.1, 6.3, 1.2), 4));
  float n = fbm(q * 1.4 + 2.2 * w, 6);
  float density = smoothstep(-0.08, 0.5, n);
  float detail = fbm(q * 5.0 + 3.0 * w, 5);
  density *= 0.55 + 0.9 * smoothstep(-0.3, 0.4, detail);
  float dust = smoothstep(0.02, 0.32, fbm(q * 3.2 - w * 1.5 + 17.0, 5));

  vec3 indigo = vec3(0.10, 0.05, 0.30);
  vec3 magenta = vec3(0.48, 0.07, 0.34);
  vec3 teal = vec3(0.02, 0.30, 0.40);
  vec3 neb = mix(indigo, magenta, smoothstep(-0.35, 0.35, w.x));
  neb = mix(neb, teal, smoothstep(0.05, 0.45, w.y));
  vec3 color = neb * density * (1.0 - 0.75 * dust) * 0.16;

  vec3 band_normal = normalize(vec3(0.35, -0.55, 0.75));
  float band_x = dot(d, band_normal) / 0.24;
  float band = exp(-band_x * band_x);
  float band_detail = smoothstep(-0.2, 0.5, fbm(d * 6.0 + 4.0, 6));
  color += vec3(0.50, 0.45, 0.40) * band * band_detail * (1.0 - 0.85 * dust) * 0.05;

  color += star_layer(d, 420.0, 0.05 * (1.0 + 2.5 * band), 0.9, 7.0, 0.85, pix);
  color += star_layer(d, 95.0, 0.10, 3.5, 4.0, 1.25, pix);

  out_color = vec4(color, 1.0);
}
