const float PI = 3.14159265359;

vec3 fisheye_to_dir(vec2 p)
{
  float r = length(p);
  float theta = r * 0.5 * PI;
  vec2 h = r > 1e-7 ? p / r : vec2(0.0, -1.0);
  float s = sin(theta);
  return vec3(s * h.x, -s * h.y, cos(theta));
}

vec2 dir_to_fisheye(vec3 d)
{
  d = normalize(d);
  float theta = acos(clamp(d.z, -1.0, 1.0));
  float l = length(d.xy);
  if (l < 1e-7)
    return vec2(0.0);
  return (theta / (0.5 * PI)) * vec2(d.x, -d.y) / l;
}

uvec3 pcg3d(uvec3 v)
{
  v = v * 1664525u + 1013904223u;
  v.x += v.y * v.z;
  v.y += v.z * v.x;
  v.z += v.x * v.y;
  v ^= v >> 16u;
  v.x += v.y * v.z;
  v.y += v.z * v.x;
  v.z += v.x * v.y;
  return v;
}

vec3 hash33(vec3 p)
{
  return vec3(pcg3d(uvec3(ivec3(floor(p)) + ivec3(1 << 20)))) * (1.0 / 4294967295.0);
}

float hash13(vec3 p)
{
  return hash33(p).x;
}

float gnoise(vec3 x)
{
  vec3 i = floor(x);
  vec3 f = x - i;
  vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  float n000 = dot(hash33(i + vec3(0, 0, 0)) * 2.0 - 1.0, f - vec3(0, 0, 0));
  float n100 = dot(hash33(i + vec3(1, 0, 0)) * 2.0 - 1.0, f - vec3(1, 0, 0));
  float n010 = dot(hash33(i + vec3(0, 1, 0)) * 2.0 - 1.0, f - vec3(0, 1, 0));
  float n110 = dot(hash33(i + vec3(1, 1, 0)) * 2.0 - 1.0, f - vec3(1, 1, 0));
  float n001 = dot(hash33(i + vec3(0, 0, 1)) * 2.0 - 1.0, f - vec3(0, 0, 1));
  float n101 = dot(hash33(i + vec3(1, 0, 1)) * 2.0 - 1.0, f - vec3(1, 0, 1));
  float n011 = dot(hash33(i + vec3(0, 1, 1)) * 2.0 - 1.0, f - vec3(0, 1, 1));
  float n111 = dot(hash33(i + vec3(1, 1, 1)) * 2.0 - 1.0, f - vec3(1, 1, 1));
  return mix(mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y),
             mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y), u.z);
}

const mat3 OCTAVE_ROT = mat3(0.00, 0.80, 0.60, -0.80, 0.36, -0.48, -0.60, -0.48, 0.64);

float fbm(vec3 p, int octaves)
{
  float sum = 0.0;
  float amp = 0.5;
  for (int i = 0; i < octaves; ++i)
  {
    sum += amp * gnoise(p);
    p = OCTAVE_ROT * p * 2.02;
    amp *= 0.5;
  }
  return sum;
}

float ridged(vec3 p, int octaves)
{
  float sum = 0.0;
  float amp = 0.5;
  float norm = 0.0;
  for (int i = 0; i < octaves; ++i)
  {
    float n = max(1.0 - abs(gnoise(p) * 1.8), 0.0);
    sum += amp * n * n;
    norm += amp;
    p = OCTAVE_ROT * p * 2.03;
    amp *= 0.5;
  }
  return sum / norm;
}

vec2 worley(vec3 p)
{
  vec3 i = floor(p);
  vec3 f = p - i;
  float best = 8.0;
  float id = 0.0;
  for (int z = -1; z <= 1; ++z)
    for (int y = -1; y <= 1; ++y)
      for (int x = -1; x <= 1; ++x)
      {
        vec3 o = vec3(x, y, z);
        vec3 h = hash33(i + o);
        vec3 r = o + h - f;
        float d = dot(r, r);
        if (d < best)
        {
          best = d;
          id = h.z;
        }
      }
  return vec2(sqrt(best), id);
}

vec3 aces(vec3 x)
{
  const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
  return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

mat3 basis_from_axis(vec3 axis)
{
  vec3 w = normalize(axis);
  vec3 ref = abs(w.z) < 0.9 ? vec3(0, 0, 1) : vec3(1, 0, 0);
  vec3 u = normalize(cross(ref, w));
  vec3 v = cross(w, u);
  return mat3(u, v, w);
}
