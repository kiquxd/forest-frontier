#ifndef FOREST_FRONTIER_SRC_COUNCIL_HPP_
#define FOREST_FRONTIER_SRC_COUNCIL_HPP_

#include <cstdint>
#include <string>
#include <vector>

#include "gameplay.hpp"
#include "world.hpp"

namespace frontier {
enum class CouncilRole { kGovernor, kTreasurer, kMarshal, kRuler };
struct CouncilOption {
  std::string key;
  std::string terms;
  uint64_t task{};
  bool operator==(const CouncilOption&) const = default;
};
struct Council {
  int city{-1};
  int64_t turn{};
  CouncilRole role{};
  std::string facts;
  std::vector<CouncilOption> options;
  std::string request;
  std::string choice;
  std::string reason;
  std::string benefit;
  std::string risk;
};
Council Convene(const Save& save, int city, CouncilRole role);
std::string CouncilPrompt(const Council& council);
bool ReadAdvice(Council& council, const std::string& text);
Action ApproveAdvice(Save& save, Council& council);
Action TransferBudget(Save& save, int city, bool to_town);
}  // namespace frontier
#endif  // FOREST_FRONTIER_SRC_COUNCIL_HPP_
