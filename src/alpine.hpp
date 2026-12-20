#ifndef FOREST_FRONTIER_SRC_ALPINE_HPP_
#define FOREST_FRONTIER_SRC_ALPINE_HPP_

#include "gameplay.hpp"

namespace frontier {
struct Pitch {
  const char* type;
  const char* hazard;
  int surface;
  int difficulty;
  int distance;
};
int PitchCount(const Mountain& peak);
Pitch MountainPitch(const Mountain& peak, int stage, int lane);
Mountain MountainAt(const Save& save, Vec point);
Mountain LocalMountain(const Save& save, int city, int direction);
Mountain AtlasMountain(const Save& save, Vec cursor);
bool KnownBase(const Save& save, const BaseCamp& base);
const BaseCamp* AtlasBase(const Save& save, Vec cursor);
bool RockyPeak(Vec point, uint64_t seed);
int Mineral(const Mountain& peak);
std::string MineralName(int index);
float TeamProgress(const RopeTeam& team);
RopeTeam ShoreTeam(const Save& save, const Port& port);
Vec ClimbTarget(const Save& save, const Port& port);
Action SailToRidge(Save& save, int city, const Mountain& peak);
bool Climbing(const Save& save, int npc);
Vec TeamOffset(const Save& save, int npc);
std::string AlpineTool(int tool);
std::string ToolCost(int tool);
Action AssembleKit(Save& save, int npc, int tool = 0);
Action StartClimb(Save& save, const Mountain& peak,
                  const std::vector<int>& members, int lane);
Action DirectTeam(Save& save, int leader, const std::string& command);
Action SellSample(Save& save, int city, int index);
Action JointMine(Save& save, const std::string& key, int partner);
void AdvanceAlpine(Save& save);
void ValidateAlpine(const Save& save);
}  // namespace frontier
#endif
