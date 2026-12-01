#pragma once

#include "controls.h"
#include "sim.h"

namespace dc
{
Frame build_frame(const Simulation& sim, const Controls& controls, float time);
}
