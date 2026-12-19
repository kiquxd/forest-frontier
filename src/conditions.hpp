#ifndef FOREST_FRONTIER_SRC_CONDITIONS_HPP_
#define FOREST_FRONTIER_SRC_CONDITIONS_HPP_

#include <string>

#include "world.hpp"

namespace frontier {
using DayRoll = DayConditions (*)(const Save&, int);
DayConditions RollDay(const Save& save, int city);
DayConditions ResolveExposure(int exposure, bool heads);
bool Interrupted(const Save& save, int city, Hazard hazard);
std::string DaySummary(const DayConditions& day);
struct LocalClimate {
  Biome biome{};
  std::string season;
  int food{};
  int wood{};
  int reeds{};
  bool fishing{};
};
LocalClimate TownClimate(const Save& save, int city);
std::string ClimateSummary(const Save& save, int city);
constexpr int kMaintenancePeriod = 36;
int BuildingCost(const Save& save, int city);
bool WorkshopBilled(const Save& save, const Facility& site);
int MaintenanceDue(const Save& save, int city);
void SettleConditions(Save& save);
}  // namespace frontier
#endif
