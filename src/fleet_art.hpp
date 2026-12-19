#ifndef FOREST_FRONTIER_SRC_FLEET_ART_HPP_
#define FOREST_FRONTIER_SRC_FLEET_ART_HPP_

#include "raylib.h"
#include "vessels.hpp"

namespace frontier {
struct VesselPaint {
  Color timber;
  Color trim;
  Color canvas;
};
VesselPaint Livery(int type);
int MastCount(int type);
bool ForeAndAft(int type, int mast);
void DrawObservatory(Vector2 base, float scale, Color trim);
void DrawOar(Vector2 grip, Vector2 tip, float scale, Color trim);
void DrawSubmarine(Vector2 center, Vec forward, Vec side, float scale,
                   float rotor, bool submerged);
void DrawVesselProfile(Rectangle bounds, const VesselDef& vessel, float time);
}  // namespace frontier
#endif  // FOREST_FRONTIER_SRC_FLEET_ART_HPP_
