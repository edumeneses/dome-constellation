#version 450 core

in vec2 v_uv;
layout(location = 0) out vec4 out_color;

uniform sampler2D u_tex;
uniform vec2 u_window;

void main()
{
  vec2 px = v_uv * u_window;
  float s = min(u_window.x, u_window.y);
  vec2 uv = (px - 0.5 * (u_window - s)) / s;
  if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))))
  {
    out_color = vec4(0.02, 0.02, 0.025, 1.0);
    return;
  }
  out_color = vec4(texture(u_tex, uv).rgb, 1.0);
}
