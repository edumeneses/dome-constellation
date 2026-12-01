#pragma once

#include <cmath>
#include <numbers>

namespace dc
{
struct vec2
{
  float x{}, y{};
};

struct vec3
{
  float x{}, y{}, z{};
  vec3 operator+(vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
  vec3 operator-(vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
  vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

inline float dot(vec3 a, vec3 b)
{
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline vec3 cross(vec3 a, vec3 b)
{
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline vec3 normalize(vec3 v)
{
  float l = std::sqrt(dot(v, v));
  return l > 0.f ? v * (1.f / l) : vec3{0.f, 0.f, 1.f};
}

constexpr float pi = std::numbers::pi_v<float>;
constexpr float deg = pi / 180.f;

// World frame: +x right, +y front, +z zenith. Azimuth is clockwise seen from
// above, 0 = front, 90 = right (the SpatGRIS convention). Elevation 0 = spring
// line, 90 = zenith.
inline vec3 direction(float azimuth_deg, float elevation_deg)
{
  float a = azimuth_deg * deg, e = elevation_deg * deg;
  return {std::cos(e) * std::sin(a), std::cos(e) * std::cos(a), std::sin(e)};
}

inline void azimuth_elevation(vec3 d, float& azimuth_deg, float& elevation_deg)
{
  d = normalize(d);
  azimuth_deg = std::atan2(d.x, d.y) / deg;
  elevation_deg = std::asin(std::fmax(-1.f, std::fmin(1.f, d.z))) / deg;
}

// Equidistant fisheye (domemaster): zenith at the centre, spring line on the
// unit circle, front at the bottom edge, right on the right edge. Output in
// [-1, 1]^2 with y up (GL convention).
inline vec2 fisheye(vec3 d)
{
  d = normalize(d);
  float theta = std::acos(std::fmax(-1.f, std::fmin(1.f, d.z)));
  float r = theta / (0.5f * pi);
  float h = std::sqrt(d.x * d.x + d.y * d.y);
  if (h < 1e-6f)
    return {0.f, 0.f};
  return {r * d.x / h, -r * d.y / h};
}

inline vec3 fisheye_to_direction(vec2 p)
{
  float r = std::sqrt(p.x * p.x + p.y * p.y);
  float theta = r * 0.5f * pi;
  float hx = r > 1e-7f ? p.x / r : 0.f;
  float hy = r > 1e-7f ? p.y / r : -1.f;
  float s = std::sin(theta);
  return {s * hx, -s * hy, std::cos(theta)};
}

inline float angle_between(vec3 a, vec3 b)
{
  return std::acos(std::fmax(-1.f, std::fmin(1.f, dot(normalize(a), normalize(b)))));
}

// Unit tangent at d pointing toward the zenith along the dome. At the zenith
// itself it points to the back, which reads upright for someone facing front.
inline vec3 radial_up(vec3 d)
{
  vec3 up{0.f, 0.f, 1.f};
  vec3 t = up - d * dot(up, d);
  return dot(t, t) < 1e-8f ? vec3{0.f, -1.f, 0.f} : normalize(t);
}

inline vec3 slerp(vec3 a, vec3 b, float t)
{
  float c = std::fmax(-1.f, std::fmin(1.f, dot(a, b)));
  float omega = std::acos(c);
  if (omega < 1e-5f)
    return a;
  float s = std::sin(omega);
  return a * (std::sin((1.f - t) * omega) / s) + b * (std::sin(t * omega) / s);
}
}
