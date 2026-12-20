#ifndef FOREST_FRONTIER_SRC_STRATEGY_HPP_
#define FOREST_FRONTIER_SRC_STRATEGY_HPP_

#include <cstddef>
#include <string>
#include <vector>

#include "conditions.hpp"
#include "gameplay.hpp"

namespace frontier {
constexpr int kStrategyTurnSteps = 300;
constexpr float kStrategyStep = .1f;
struct CommandTarget {
  std::string kind = "ground";
  Vec position{};
  uint64_t resource{};
  bool planted{};
  int npc{-1};
  int city{-1};
  std::string label;
  std::string structure;
  int hit_points{};
  int turns_left{};
};
// Picking uses live surface objects and does not award survey progress.
CommandTarget PickCommandTarget(const World& world, const Save& save,
                                Vec position);
struct StrategyObjective {
  std::string label;
  int current;
  int target;
};
std::vector<StrategyObjective> StrategyObjectives(const Save& save);
struct StateGoal {
  std::string title;
  std::string step;
  int current;
  int target;
};
std::vector<StateGoal> StateGoals(const Save& save, int city);
int OpeningGoalIndex(const std::vector<StateGoal>& goals);
constexpr int kLeaguePartners = 3;
constexpr int kLeagueTrust = 70;
bool LinkedAlly(const Save& save, int city);
int LeaguePartners(const Save& save);
void ResolveStrategyUpkeep(Save& save);
Action ResettleResident(Save& save, int npc, int city);
Action BeginStrategyTurn(Save& save, World* world = nullptr,
                         DayRoll roll = RollDay);
// Settle the city ledger after the final simulation step. Also used by
// the headless economy probe, which does not simulate the active area.
void FinishTurnEconomy(Save& save);
// Bounded main-thread resolution, independent of render/frame time.
// Returns false while service terrain is preparing; no simulation time is lost.
bool AdvanceStrategyTurn(World& world, Save& save, Gameplay& game,
                         size_t budget = 8);
}  // namespace frontier
#endif  // FOREST_FRONTIER_SRC_STRATEGY_HPP_
