#version 450 core

in vec4 v_color;
layout(location = 0) out vec4 out_color;

void main()
{
  vec2 c = gl_PointCoord * 2.0 - 1.0;
  float r2 = dot(c, c) * 9.0;
  float g = exp(-r2 * 0.5) + 0.12 * exp(-r2 * 0.08);
  out_color = vec4(v_color.rgb * g, 0.0);
}
