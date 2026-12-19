#ifndef FOREST_FRONTIER_SRC_FLEET_ART_HPP_
#define FOREST_FRONTIER_SRC_FLEET_ART_HPP_

#include "raylib.h"
#include "vessels.hpp"

namespace frontier {
void DrawVesselProfile(Rectangle bounds, const VesselDef& vessel, float time);
}
#endif  // FOREST_FRONTIER_SRC_FLEET_ART_HPP_
