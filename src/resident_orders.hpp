#ifndef FOREST_FRONTIER_SRC_RESIDENT_ORDERS_HPP_
#define FOREST_FRONTIER_SRC_RESIDENT_ORDERS_HPP_

#include <string>
#include <vector>

#include "gameplay.hpp"

namespace frontier {
inline constexpr char kNoReachableResource[] =
    "No reachable resources; waiting";
struct WorkOrderDef {
  std::string name;
  std::string kind;
  int good;
};
const std::vector<WorkOrderDef>& WorkOrders();
Action SelectVessel(Save& save, int number);
Action QuoteResidentAt(const World& world, const Save& save, int npc,
                       const std::string& command, Vec position,
                       uint64_t target = 0, bool planted = false);
Action OrderResidentAt(const World& world, Save& save, int npc,
                       const std::string& command, Vec position,
                       uint64_t target = 0, bool planted = false);
Action OrderResident(Save& save, int npc, const std::string& kind, int good);
Action OrderResidents(Save& save, const std::vector<int>& residents,
                      const std::string& kind, int good);
Action SetWorkPriority(Save& save, const std::vector<int>& residents,
                       int priority);
Action PlantSelectedAt(const World& world, Save& save, int good, Vec position);
Action CancelResidentOrders(Save& save, const std::vector<int>& residents);
Action OrderResidentRoute(const World& world, Save& save, int npc,
                          const std::vector<Vec>& waypoints);
Action CancelResidentOrder(Save& save, int npc);
void TickResidentOrder(World& world, Save& save, Citizen& resident, float dt);
void TickResidentOrders(World& world, Save& save, float dt);
std::string ResidentOrderTitle(const Citizen& resident, int language);
std::string ResidentOrderLabel(const Citizen& resident, int language = 0);
Action PlantResourceAt(const World& world, Save& save, int city, int good,
                       Vec position, Inventory& supplies);
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_RESIDENT_ORDERS_HPP_
