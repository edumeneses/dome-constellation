struct Planet
{
  vec4 dir_radius;
  vec4 axis_spin;
  vec4 team_halo;
  vec4 bbox;
  vec4 kind;
  vec4 ring;
};

layout(std430, binding = 0) readonly buffer Planets
{
  Planet planets[];
};

const int BODY_TERRAN = 0;
const int BODY_GAS = 1;
const int BODY_LAVA = 2;
const int BODY_ICE = 3;
const int BODY_ROCK = 4;
const int BODY_STAR = 5;
