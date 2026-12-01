#version 450 core
#include "common.glsl"
#include "planet_data.glsl"

in vec2 v_fisheye;
flat in int v_index;
layout(location = 0) out vec4 out_color;

uniform vec2 u_resolution;
uniform vec3 u_sun_pos;
uniform float u_time;

struct Surface
{
  vec3 albedo;
  float spec;
  float shininess;
  vec3 emission;
  vec3 night;
};

vec3 atmosphere_color(int body)
{
  if (body == BODY_TERRAN)
    return vec3(0.30, 0.55, 1.00);
  if (body == BODY_GAS)
    return vec3(0.75, 0.70, 0.60);
  if (body == BODY_ICE)
    return vec3(0.55, 0.85, 1.00);
  if (body == BODY_LAVA)
    return vec3(1.00, 0.32, 0.08);
  return vec3(0.0);
}

Surface surface_terran(vec3 p, float seed, vec3 lights)
{
  Surface s;
  vec3 q = p * 2.1 + seed * 7.31;
  float h = fbm(q, 7) + 0.06;
  float lat = abs(p.z);
  float moist = fbm(q * 1.7 + 13.0, 4);
  vec3 sea = mix(vec3(0.008, 0.035, 0.12), vec3(0.02, 0.16, 0.30), smoothstep(-0.22, 0.0, h));
  vec3 land = mix(vec3(0.06, 0.17, 0.045), vec3(0.40, 0.30, 0.15), smoothstep(-0.12, 0.18, moist));
  land = mix(land, vec3(0.24, 0.21, 0.19), smoothstep(0.22, 0.42, h));
  float land_mask = smoothstep(-0.006, 0.006, h);
  float ice = smoothstep(0.74, 0.80, lat + 0.10 * fbm(q * 3.0, 3));
  ice = max(ice, smoothstep(0.40, 0.48, h));
  s.albedo = mix(mix(sea, land, land_mask), vec3(0.86, 0.90, 0.95), ice);
  s.spec = (1.0 - land_mask) * (1.0 - ice) * 0.9;
  s.shininess = 70.0;
  s.emission = vec3(0.0);
  float cities = smoothstep(0.18, 0.42, fbm(q * 9.0 + 5.0, 4) + 0.15 * fbm(q * 40.0, 2));
  s.night = lights * cities * land_mask * (1.0 - ice);
  return s;
}

Surface surface_gas(vec3 p, float seed, float turb_time)
{
  Surface s;
  float lat = p.z;
  float lon = atan(p.y, p.x);
  float turb = fbm(vec3(p.xy * 2.5, p.z * 7.0) + seed + vec3(0.0, 0.0, turb_time), 5);
  float freq = 9.0 + 7.0 * fract(seed * 0.618);
  float bands = sin((lat + 0.07 * turb) * freq + seed * 3.0);
  float fine = fbm(vec3(p.xy * 1.2, lat * 26.0) + seed * 1.3 + 0.4 * turb, 4);
  vec3 h = hash33(vec3(seed * 13.0, 1.0, 2.0));
  vec3 c1, c2, c3, storm_color;
  if (h.x < 0.5)
  {
    c1 = vec3(0.80, 0.66, 0.48);
    c2 = vec3(0.52, 0.30, 0.16);
    c3 = vec3(0.92, 0.86, 0.74);
    storm_color = vec3(0.70, 0.26, 0.12);
  }
  else
  {
    c1 = vec3(0.42, 0.62, 0.80);
    c2 = vec3(0.14, 0.26, 0.55);
    c3 = vec3(0.85, 0.92, 0.96);
    storm_color = vec3(0.95, 0.97, 1.0);
  }
  vec3 albedo = mix(c1, c2, smoothstep(-0.6, 0.6, bands));
  albedo = mix(albedo, c3, smoothstep(0.05, 0.35, fine) * 0.55);
  float slon = h.y * 2.0 * PI - PI;
  float slat = mix(-0.35, 0.35, h.z);
  float dl = atan(sin(lon - slon), cos(lon - slon));
  float e = length(vec2(dl * 0.45, (lat - slat) * 1.2));
  albedo = mix(albedo, storm_color, smoothstep(0.12, 0.06, e + 0.03 * turb) * 0.85);
  s.albedo = albedo;
  s.spec = 0.05;
  s.shininess = 8.0;
  s.emission = vec3(0.0);
  s.night = vec3(0.0);
  return s;
}

Surface surface_lava(vec3 p, float seed, float t)
{
  Surface s;
  vec3 q = p * 2.6 + seed * 5.1;
  float cr = ridged(q, 5);
  float base = fbm(q * 2.0, 4);
  vec3 crust = mix(vec3(0.035, 0.028, 0.025), vec3(0.11, 0.07, 0.05), smoothstep(-0.3, 0.3, base));
  float crack = smoothstep(0.80, 0.97, cr);
  float pulse = 0.75 + 0.25 * sin(t * 1.3 + base * 9.0);
  s.albedo = crust * (1.0 - crack);
  s.spec = 0.15;
  s.shininess = 20.0;
  s.emission = vec3(4.5, 1.1, 0.15) * crack * pulse + vec3(0.5, 0.08, 0.0) * smoothstep(0.6, 0.85, cr) * 0.4;
  s.night = vec3(0.0);
  return s;
}

Surface surface_ice(vec3 p, float seed, vec3 lights)
{
  Surface s;
  vec3 q = p * 2.4 + seed * 3.3;
  float cr = ridged(q * 1.6, 5);
  float base = fbm(q, 5);
  vec3 albedo = mix(vec3(0.66, 0.77, 0.88), vec3(0.88, 0.93, 0.98), smoothstep(-0.3, 0.3, base));
  float crack = smoothstep(0.82, 0.95, cr);
  s.albedo = mix(albedo, vec3(0.18, 0.42, 0.68), crack * 0.8);
  s.spec = 0.5;
  s.shininess = 40.0;
  s.emission = vec3(0.0);
  s.night = lights * crack * 0.8;
  return s;
}

Surface surface_rock(vec3 p, float seed, vec3 lights)
{
  Surface s;
  vec3 q = p * 2.0 + seed * 9.7;
  vec3 hh = hash33(vec3(seed * 7.0, 3.0, 5.0));
  vec3 c1 = mix(vec3(0.42, 0.30, 0.22), vec3(0.52, 0.24, 0.13), hh.x);
  vec3 albedo = mix(c1 * 0.5, c1, smoothstep(-0.35, 0.35, fbm(q * 1.5, 6)));
  float shade = 1.0;
  float crater_floor = 0.0;
  for (int k = 0; k < 3; ++k)
  {
    float sc = 3.0 * pow(2.1, float(k));
    vec2 w = worley(p * sc + seed * float(k + 1) * 3.1);
    float on = step(w.y, 0.55);
    float rad = 0.30 + 0.18 * fract(w.y * 7.0);
    float inside = smoothstep(rad, rad * 0.6, w.x) * on;
    shade *= mix(1.0, 0.70, inside);
    float rim = (w.x - rad) / 0.05;
    shade += 0.20 * exp(-rim * rim) * on;
    crater_floor = max(crater_floor, inside);
  }
  s.albedo = albedo * shade;
  s.spec = 0.05;
  s.shininess = 10.0;
  s.emission = vec3(0.0);
  s.night = lights * crater_floor * smoothstep(0.1, 0.4, fbm(q * 6.0, 3));
  return s;
}

Surface surface_star(vec3 p, float seed, float t)
{
  Surface s;
  vec2 g = worley(p * 7.0 + vec3(0.0, 0.0, t * 0.15));
  float gran = smoothstep(0.0, 0.9, g.x);
  float spots = smoothstep(0.35, 0.5, fbm(p * 3.0 + seed, 4));
  s.albedo = vec3(0.0);
  s.spec = 0.0;
  s.shininess = 1.0;
  s.emission = vec3(1.0, 0.80, 0.52) * (7.0 - 2.5 * gran) * (1.0 - 0.7 * spots);
  s.night = vec3(0.0);
  return s;
}

vec3 spin_z(vec3 v, float a)
{
  float c = cos(a), s = sin(a);
  return vec3(c * v.x - s * v.y, s * v.x + c * v.y, v.z);
}

float segment_dist(vec2 p, vec2 a, vec2 b)
{
  vec2 pa = p - a, ba = b - a;
  float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
  return length(pa - ba * h);
}

float digit_dist(vec2 p, int digit)
{
  const int masks[10] = int[10](0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F);
  int m = masks[clamp(digit, 0, 9)];
  const vec2 A = vec2(0.0, 1.0), B = vec2(0.5, 1.0), C = vec2(0.5, 0.5);
  const vec2 D = vec2(0.0, 0.5), E = vec2(0.0, 0.0), F = vec2(0.5, 0.0);
  float dd = 1e9;
  if ((m & 1) != 0) dd = min(dd, segment_dist(p, A, B));
  if ((m & 2) != 0) dd = min(dd, segment_dist(p, B, C));
  if ((m & 4) != 0) dd = min(dd, segment_dist(p, C, F));
  if ((m & 8) != 0) dd = min(dd, segment_dist(p, E, F));
  if ((m & 16) != 0) dd = min(dd, segment_dist(p, D, E));
  if ((m & 32) != 0) dd = min(dd, segment_dist(p, A, D));
  if ((m & 64) != 0) dd = min(dd, segment_dist(p, D, C));
  return dd;
}

float number_dist(vec2 p, int value)
{
  value = clamp(value, 0, 9999);
  int n = value >= 1000 ? 4 : value >= 100 ? 3 : value >= 10 ? 2 : 1;
  float pitch = 0.72;
  float x0 = -0.5 * (float(n) * 0.5 + float(n - 1) * 0.22);
  float dd = 1e9;
  int v = value;
  for (int i = n - 1; i >= 0; --i)
  {
    dd = min(dd, digit_dist(p - vec2(x0 + float(i) * pitch, -0.5), v % 10));
    v /= 10;
  }
  return dd;
}

void main()
{
  Planet pl = planets[v_index];
  if (length(v_fisheye) > 1.0)
    discard;

  vec3 d = fisheye_to_dir(v_fisheye);
  vec3 P = pl.dir_radius.xyz;
  float R = sin(pl.dir_radius.w);
  int body = int(pl.kind.x + 0.5);
  float seed = pl.kind.y;
  float selected = pl.kind.z;
  float extent = pl.kind.w;
  vec3 team = pl.team_halo.rgb;
  float halo = pl.team_halo.a;
  float owned = smoothstep(0.3, 0.6, halo);
  float pix = PI / u_resolution.x;

  float b = dot(d, P);
  if (b <= 0.0)
    discard;
  float h2 = max(1.0 - b * b, 0.0);
  float h = sqrt(h2);
  float xr = h / R;
  if (xr > extent)
    discard;

  vec3 V = -d;
  vec3 Lc = normalize(u_sun_pos - P);
  vec3 limb_normal = normalize(d * b - P);
  float coverage = clamp((R - h) / pix + 0.5, 0.0, 1.0);
  float edge_fade = 1.0 - smoothstep(extent * 0.85, extent, xr);
  float x = max(xr - 1.0, 0.0);

  vec3 glow = vec3(0.0);
  if (body == BODY_STAR)
  {
    mat3 fr = basis_from_axis(P);
    vec3 wv = d * b - P;
    float ang = atan(dot(wv, fr[1]), dot(wv, fr[0]));
    float streak = fbm(vec3(cos(ang) * 2.5, sin(ang) * 2.5, xr * 0.8 - u_time * 0.04) + seed, 5);
    float xc = max(xr, 1.0);
    float corona = 1.2 * pow(xc, -5.0) + 0.5 * pow(xc, -2.6) * smoothstep(-0.2, 0.5, streak);
    glow += vec3(1.0, 0.62, 0.30) * corona * 2.2;
  }
  else
  {
    glow += team * halo * exp(-x * 6.0) * 0.55;
    float lit = smoothstep(-0.2, 0.5, dot(limb_normal, Lc));
    glow += atmosphere_color(body) * exp(-x * 22.0) * lit * 0.8;
  }
  float pulse = 0.5 + 0.5 * sin(u_time * 5.0);
  float ring_r = 1.32 + 0.06 * selected;
  float ring_w = 0.035 + 2.0 * pix / R + 0.03 * selected;
  float rq = (xr - ring_r) / ring_w;
  float ring = exp(-rq * rq);
  glow += team * ring * 1.6 * owned * (1.0 + selected * (1.0 + pulse));
  glow *= edge_fade;

  vec4 ring_layer = vec4(0.0);
  bool ring_front = false;
  if (pl.ring.z > 0.0)
  {
    vec3 A = normalize(pl.axis_spin.xyz);
    float dn = dot(d, A);
    if (abs(dn) > 1e-5)
    {
      float tr = dot(P, A) / dn;
      if (tr > 0.0)
      {
        vec3 Xr = d * tr;
        float rad = length(Xr - P) / R;
        if (rad > pl.ring.x && rad < pl.ring.y)
        {
          float u = (rad - pl.ring.x) / (pl.ring.y - pl.ring.x);
          float dens = 0.55 + 0.45 * sin(u * 38.0 + seed) * sin(u * 11.0 + seed * 2.0);
          dens *= smoothstep(0.0, 0.06, u) * smoothstep(1.0, 0.88, u);
          dens *= 1.0 - 0.85 * smoothstep(0.54, 0.56, u) * smoothstep(0.62, 0.60, u);
          vec3 L = normalize(u_sun_pos - Xr);
          vec3 oc = Xr - P;
          float sb = dot(oc, L);
          float sc = dot(oc, oc) - R * R;
          float shadow = (sb < 0.0 && sb * sb - sc > 0.0) ? 0.12 : 1.0;
          vec3 rc = vec3(0.78, 0.70, 0.58) * (0.25 + 0.75 * abs(dot(A, L))) * shadow;
          float a = clamp(dens * pl.ring.z, 0.0, 1.0);
          ring_layer = vec4(rc * a, a);
          ring_front = tr < b;
        }
      }
    }
  }

  vec4 sphere = vec4(0.0);
  if (coverage > 0.0)
  {
    float disc = R * R - h2;
    vec3 X;
    vec3 N;
    if (disc > 0.0)
    {
      X = d * (b - sqrt(disc));
      N = (X - P) / R;
    }
    else
    {
      X = d * b;
      N = limb_normal;
    }
    mat3 frame = basis_from_axis(pl.axis_spin.xyz);
    vec3 local0 = transpose(frame) * N;
    vec3 local = spin_z(local0, pl.axis_spin.w);
    vec3 lights = team * 2.2 * owned;

    Surface s;
    if (body == BODY_TERRAN)
      s = surface_terran(local, seed, lights);
    else if (body == BODY_GAS)
      s = surface_gas(local, seed, u_time * 0.01);
    else if (body == BODY_LAVA)
      s = surface_lava(local, seed, u_time);
    else if (body == BODY_ICE)
      s = surface_ice(local, seed, lights);
    else if (body == BODY_STAR)
      s = surface_star(local, seed, u_time);
    else
      s = surface_rock(local, seed, lights);

    float ndv = clamp(dot(N, V), 0.0, 1.0);
    vec3 color;
    if (body == BODY_STAR)
    {
      color = s.emission * (0.35 + 0.65 * pow(ndv, 0.45));
      color += team * owned * pow(1.0 - ndv, 3.0) * 2.0;
    }
    else
    {
      vec3 L = normalize(u_sun_pos - X);
      float ndl = dot(N, L);
      float day = smoothstep(-0.12, 0.18, ndl);
      float diff = clamp((ndl + 0.08) / 1.08, 0.0, 1.0);
      vec3 H = normalize(L + V);
      float spec = pow(max(dot(N, H), 0.0), s.shininess) * s.spec * day;
      vec3 lit = s.albedo * (diff * 1.3 + 0.02);
      vec3 night = s.night;
      if (body == BODY_TERRAN)
      {
        vec3 cl_local = spin_z(local0, pl.axis_spin.w * 1.35 + 0.7);
        float cl = smoothstep(0.02, 0.32, fbm(cl_local * 3.2 + seed * 2.0, 6));
        lit = mix(lit, vec3(0.95) * (diff * 1.3 + 0.02), cl * 0.85);
        night *= 1.0 - 0.7 * cl;
      }
      color = lit + vec3(1.0, 0.95, 0.85) * spec * 0.8;
      color += night * (1.0 - day);
      color += s.emission;
      color += atmosphere_color(body) * pow(1.0 - ndv, 2.5) * smoothstep(-0.25, 0.4, ndl) * 0.9;
      color += team * halo * pow(1.0 - ndv, 3.5) * 0.8;
    }
    sphere = vec4(color * coverage, coverage);
  }

  vec4 result = vec4(glow, 0.0);
  if (!ring_front)
    result = ring_layer + result * (1.0 - ring_layer.a);
  result = sphere + result * (1.0 - sphere.a);
  if (ring_front)
    result = ring_layer + result * (1.0 - ring_layer.a);
  if (pl.ring.w >= 0.0)
  {
    vec3 up_t = abs(P.z) > 0.9999 ? vec3(0.0, -1.0, 0.0) : normalize(vec3(0.0, 0.0, 1.0) - P * P.z);
    vec3 right_t = normalize(cross(P, up_t));
    vec3 w = d / max(b, 1e-4) - P;
    float H = max(0.62 * R, sin(1.25 * PI / 180.0));
    vec2 lp = vec2(dot(w, right_t), dot(w, up_t)) / H;
    float dist = number_dist(lp, int(pl.ring.w));
    float aa = pix / H;
    float stroke = 0.075;
    float text = 1.0 - smoothstep(stroke - aa, stroke + aa, dist);
    float outline = 1.0 - smoothstep(stroke + 0.11 - aa, stroke + 0.11 + aa, dist);
    vec3 tc = (owned > 0.5 ? mix(team, vec3(1.0), 0.6) : vec3(0.82)) * 1.25;
    float backing = 0.75;
    if (body == BODY_STAR)
    {
      tc = owned > 0.5 ? team * 0.25 : vec3(0.02);
      backing = 0.0;
    }
    vec4 shadow = vec4(0.0, 0.0, 0.0, backing * outline);
    result = shadow + result * (1.0 - shadow.a);
    vec4 glyph = vec4(tc * text, text);
    result = glyph + result * (1.0 - glyph.a);
  }
  out_color = any(isnan(result)) || any(isinf(result)) ? vec4(0.0) : result;
}
