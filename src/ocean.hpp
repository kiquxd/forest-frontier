#ifndef FOREST_FRONTIER_SRC_OCEAN_HPP_
#define FOREST_FRONTIER_SRC_OCEAN_HPP_

#include <string>

#include "gameplay.hpp"
#include "world.hpp"

namespace frontier {
inline constexpr float kWorldLane = -24000;
bool MeridianPair(const Save& save, Vec a, Vec b);
bool WrapSurvey(const Save& save, Vec a, Vec b);
inline constexpr size_t kVoyageArchive = 128;
// Longitude and latitude in radians. The equator is a great circle of
// circumference 2 * Meridian(); the local chart stays planar for orders.
Vec GlobeAngles(const Save& save, Vec point);
Vec AtlasPoint(const Save& save, Vec angles);
double OrbitDegrees(const Save& save, const Port& port);
inline constexpr int kChartColumns = 216;
Vec PodPosition(const Save& save, int pod, int64_t turn);
struct SeaConditions {
  bool fog{};
  bool ice{};
  bool night{};
  float current{};
};
SeaConditions OceanConditions(Vec position, uint64_t seed, int64_t turn);
int SchoolSize(const Save& save, Vec position);
int HaulNets(Save& save, Vec position, int capacity);
std::string MissionName(Mission mission);
std::string ShipName(const Save& save, const Port& port);
Action NameHull(Save& save, int city, int berth, const std::string& name);
int ColonyPassenger(const Save& save, int city, int berth);
Action SetSupplyLine(Save& save, int city, int berth, int region, int trips);
Action Descend(Save& save, int city, int berth);
Action SendMission(Save& save, int city, int berth, int region, Mission mission,
                   int variety = 0);
std::string CoastNation(int region);
std::string CoastManual(int region);
Vec SurveySummit(const Save& save, int region);
int SummitHeight(const Save& save, Vec summit);
bool ClimbingStorm(const Save& save, int region, int proficiency);
std::string CoastPolicy(const Coast& coast);
std::string CoastName(int region, CoastRole role);
std::string CoastJob(CoastRole role);
int AccordLimit(const Coast& coast);
std::string OceanGood(int lot);
std::string FeatureName(const Save& save, int region, int feature);
Action NameFeature(Save& save, int region, int feature,
                   const std::string& name);
Action ChooseGovernor(Save& save, int region, int npc);
int ImportPrice(const Save& save, int city, int lot);
Action SellImport(Save& save, int city, int lot);
void VisitCoast(Save& save, Port& ship);
void AdvanceOcean(Save& save);
void SailCoastalFleets(Save& save);
bool SettledAbroad(const Save& save, int npc);
std::string ColonyStage(const Coast& coast);
void LogPosition(Port& ship);
void RecordCircuit(Save& save, Port& ship);
void FinishLog(Save& save, Port& ship, bool lost);
void ValidateOcean(const Save& save);
}  // namespace frontier
#endif
