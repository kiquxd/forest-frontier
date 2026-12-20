#ifndef FOREST_FRONTIER_SRC_CONSTRUCTION_HPP_
#define FOREST_FRONTIER_SRC_CONSTRUCTION_HPP_

#include <string>

#include "settlement_system.hpp"

namespace frontier {
const FacilityDef* BuildingPlan(const std::string& kind);
int BuildTurns(const std::string& kind);
const BuildingProject* ProjectAt(const Save& save, Vec point);
bool ValidProjectSite(const Save& save, const BuildingProject& project);
Action ProposeSite(const World& world, Save& save, int city,
                   const std::string& kind);
void ProposeHousing(const World& world, Save& save);
// Shared by the catalogue and placement. No terrain checks or reservations.
Action QuoteBuilding(const Save& save, int city, const std::string& kind);
Action QuoteConstruction(const World& world, const Save& save, int city,
                         const std::string& kind, Vec point);
Action ReserveConstruction(const World& world, Save& save, int city,
                           const std::string& kind, Vec point);
Action StartConstruction(World& world, Save& save, int city,
                         const std::string& kind, Vec point);
void FinishConstructionTurn(World& world, Save& save);
}  // namespace frontier
#endif  // FOREST_FRONTIER_SRC_CONSTRUCTION_HPP_
