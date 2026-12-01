#version 450 core

in vec2 v_uv;
layout(location = 0) out vec4 out_color;

uniform sampler2D u_src;
uniform vec2 u_src_texel;

void main()
{
  vec2 t = u_src_texel;
  vec3 r = texture(u_src, v_uv).rgb * 4.0;
  r += (texture(u_src, v_uv + vec2(0.0, t.y)).rgb + texture(u_src, v_uv - vec2(0.0, t.y)).rgb
        + texture(u_src, v_uv + vec2(t.x, 0.0)).rgb + texture(u_src, v_uv - vec2(t.x, 0.0)).rgb) * 2.0;
  r += texture(u_src, v_uv + t).rgb + texture(u_src, v_uv - t).rgb
       + texture(u_src, v_uv + vec2(t.x, -t.y)).rgb + texture(u_src, v_uv + vec2(-t.x, t.y)).rgb;
  out_color = vec4(r / 16.0, 1.0);
}
