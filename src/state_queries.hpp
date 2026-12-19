#ifndef FOREST_FRONTIER_SRC_STATE_QUERIES_HPP_
#define FOREST_FRONTIER_SRC_STATE_QUERIES_HPP_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "gameplay.hpp"

namespace frontier {
enum class CityTaskFilter { kOpen, kAvailable, kAccepted, kClosed };
enum class CityTaskSort { kCreated, kDistance, kReward };
std::vector<uint64_t> FindCityTasks(const Save& save, bool trade, int city,
                                    CityTaskFilter filter,
                                    const std::string& query,
                                    CityTaskSort sort = CityTaskSort::kCreated);
// A journal marker identifies the delivery town; it never creates a route or
// reveals unexplored terrain. Repeated marking updates the same note.
Action MarkCityTask(Save& save, uint64_t id);
// Returned history indices are valid until the retained history changes.
std::vector<size_t> FindHistory(const Save& save, const std::string& query,
                                int city = -1);
std::vector<HistoryEntry> SearchCampaignHistory(
    const Save& save, const std::string& query, int city = -1, int state = -1,
    int person = -1, size_t offset = 0, size_t limit = 0,
    bool public_only = false);
struct ResidentComparisonRow {
  std::string label;
  std::string first;
  std::string second;
};
std::vector<ResidentComparisonRow> CompareResidents(const Save& save, int first,
                                                    int second);
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_STATE_QUERIES_HPP_
