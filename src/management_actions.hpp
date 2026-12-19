#ifndef FOREST_FRONTIER_SRC_MANAGEMENT_ACTIONS_HPP_
#define FOREST_FRONTIER_SRC_MANAGEMENT_ACTIONS_HPP_

#include <cstddef>
#include <string>
#include <vector>

#include "gameplay.hpp"

namespace frontier {
Action SupplyResidents(Save& save, const std::vector<int>& residents, int city,
                       const std::string& product, int target = 1);
using WorkKit = ResidentKit;
const std::vector<WorkKit>& WorkKits();
Action StoreWorkKit(Save& save, const WorkKit& kit);
Action UpdateWorkKit(Save& save, size_t index, const WorkKit& kit);
Action DeleteWorkKit(Save& save, size_t index);
bool IsCommissionProduct(const std::string& product);
Action ApplyCustomKit(Save& save, const std::vector<int>& residents, int city,
                      size_t kit);
Action DismissResident(Save& save, int npc);
Action BuildGate(Save& save, int city);
Action SetGateOpen(Save& save, size_t index, bool open);
bool ValidWorkKit(const WorkKit& kit);
Action ApplyWorkKit(Save& save, const std::vector<int>& residents, int city,
                    size_t kit);
Action PromoteProduction(Save& save, uint64_t id);
Action RemovePlant(Save& save, size_t index);
Action RepairWall(Save& save, size_t index);
Action CommissionEquipment(Save& save, int city, const std::string& product);
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_MANAGEMENT_ACTIONS_HPP_
