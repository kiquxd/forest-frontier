#ifndef FOREST_FRONTIER_SRC_POLITICS_HPP_
#define FOREST_FRONTIER_SRC_POLITICS_HPP_

#include <string>

#include "gameplay.hpp"

namespace frontier {
void InitializeRealms(Save& save);
void FinishPolitics(Save& save);
std::string StateName(const Save& save, int state);
std::string HouseName(const Save& save, int city);
std::string DispatchTerms(const Save& save, const Dispatch& letter);
Action AnswerDispatch(Save& save, uint64_t id, const std::string& answer);
Action AppointGovernor(Save& save, int city, int npc);
Action StaffOffice(Save& save, int city, int role, int npc);
std::string AdviserOpinion(const Save& save, int city, int role);
Action SetMandate(Save& save, int city, int allowance, int reserve);
void RememberDeal(Save& save, CityTask& task, const std::string& outcome);
void ChangeOwner(Save& save, int city, int owner, const std::string& reason);
Action CommissionUnit(Save& save, int commander,
                      const std::vector<int>& members);
Action MarchUnit(const World& world, Save& save, int commander, Vec goal,
                 bool commit);
}  // namespace frontier
#endif
