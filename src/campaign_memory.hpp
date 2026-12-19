#ifndef FOREST_FRONTIER_SRC_CAMPAIGN_MEMORY_HPP_
#define FOREST_FRONTIER_SRC_CAMPAIGN_MEMORY_HPP_

#include "json.hpp"
#include "world.hpp"

namespace frontier {
nlohmann::json WriteEvent(const HistoryEntry& event);
HistoryEntry ReadEvent(const nlohmann::json& row, const Save& save);
void ReadCampaignMemory(const nlohmann::json& root, Save& save);
void WriteCampaignMemory(nlohmann::json& root, const Save& save);
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_CAMPAIGN_MEMORY_HPP_
