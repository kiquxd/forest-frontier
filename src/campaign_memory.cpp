#include "campaign_memory.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "management_actions.hpp"
#include "npc_chat.hpp"

namespace frontier {
namespace {
void Require(bool condition, const char* message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}
}  // namespace
nlohmann::json WriteEvent(const HistoryEntry& e) {
  return {{"kind", e.kind},
          {"description", e.description},
          {"timestamp", e.timestamp},
          {"city", e.city},
          {"turn", e.turn},
          {"state", e.state},
          {"other_state", e.other_state},
          {"person", e.person},
          {"id", e.id},
          {"cause", e.cause},
          {"amount", e.amount},
          {"other_city", e.other_city}};
}
HistoryEntry ReadEvent(const nlohmann::json& row, const Save& save) {
  HistoryEntry e{row.at("kind"), row.at("description"), row.at("timestamp"),
                 row.at("city")};
  e.turn = row.value("turn", int64_t{0});
  e.state = row.value("state", -1);
  e.other_state = row.value("other_state", -1);
  e.person = row.value("person", -1);
  e.id = row.value("id", uint64_t{0});
  e.cause = row.value("cause", uint64_t{0});
  e.amount = row.value("amount", 0);
  e.other_city = row.value("other_city", -1);
  const int n = static_cast<int>(save.relations.size());
  Require(!e.kind.empty() && e.kind.size() <= 64 &&
              e.description.size() <= 512 && e.timestamp >= 0 && e.city >= -1 &&
              e.city < n && e.other_city >= -1 && e.other_city < n &&
              e.state >= -1 && e.state <= n && e.other_state >= -1 &&
              e.other_state <= n && e.person >= -1 && e.person < 1000000 &&
              e.turn >= -1000000 && e.turn <= 1000000000 &&
              (!e.cause || e.cause < e.id),
          "Invalid history entry");
  return e;
}
void WriteCampaignMemory(nlohmann::json& root, const Save& save) {
  root["history_archive"] = nlohmann::json::array();
  for (const auto& event : save.history_archive) {
    root["history_archive"].push_back(WriteEvent(event));
  }
  root["custom_kits"] = nlohmann::json::array();
  for (const auto& kit : save.custom_kits) {
    root["custom_kits"].push_back({{"name", kit.name},
                                   {"weapon", kit.weapon},
                                   {"outfit", kit.outfit},
                                   {"tools", kit.tools},
                                   {"quantities", kit.quantities}});
  }
  root["npc_memory"] = nlohmann::json::array();
  std::vector<int> ids;
  for (const auto& [npc, exchanges] : save.npc_memory) {
    ids.push_back(npc);
  }
  std::sort(ids.begin(), ids.end());
  for (int npc : ids) {
    auto exchanges = nlohmann::json::array();
    for (const auto& exchange : save.npc_memory.at(npc)) {
      exchanges.push_back(
          {{"user", exchange.user}, {"assistant", exchange.assistant}});
    }
    root["npc_memory"].push_back({{"npc", npc}, {"exchanges", exchanges}});
  }
}
void ReadCampaignMemory(const nlohmann::json& root, Save& save) {
  for (const auto& wall : root.at("walls")) {
    Require(wall.contains("gate") && wall.contains("open"),
            "Gate state missing from save");
  }
  if (save.nation) {
    for (const auto& cart : root.at("nation").at("freight_carts")) {
      Require(cart.contains("product"), "Freight product missing from save");
    }
  }
  Require(root.contains("history_archive") && root.contains("custom_kits") &&
              root.contains("npc_memory"),
          "Campaign memory missing from save");

  const auto& archive = root.at("history_archive");
  Require(archive.is_array(), "Invalid campaign archive");
  for (const auto& row : archive) {
    save.history_archive.push_back(ReadEvent(row, save));
  }
  uint64_t sequence = 0;
  for (auto* log : {&save.history_archive, &save.history}) {
    for (auto& event : *log) {
      ++sequence;
      Require(!event.id || event.id == sequence, "Broken chronicle sequence");
      event.id = sequence;
    }
  }
  for (const auto& office : save.cabinets) {
    Require(office.last_event <= sequence, "Invalid diplomatic record");
  }
  for (const auto& d : save.dispatches) {
    Require(d.event > 0 && d.event <= sequence, "Invalid dispatch record");
  }
  for (const auto& task : save.city_tasks) {
    Require(task.commitment <= sequence, "Invalid contract record");
  }
  const auto kits = root.value("custom_kits", nlohmann::json::array());
  Require(kits.is_array() && kits.size() <= 16, "Too many custom kits");
  for (const auto& row : kits) {
    WorkKit kit{row.at("name"), row.at("outfit"),
                row.at("tools").get<std::vector<std::string>>(),
                row.at("weapon")};

    Require(row.contains("quantities"), "Kit quantities missing from save");

    kit.quantities =
        row.value("quantities", std::unordered_map<std::string, int>{});
    Require(ValidWorkKit(kit), "Invalid custom kit");
    save.custom_kits.push_back(std::move(kit));
  }
  const auto memory = root.value("npc_memory", nlohmann::json::array());
  Require(memory.is_array() && memory.size() <= 128, "Too much NPC memory");
  for (const auto& row : memory) {
    const int npc = row.at("npc");
    const auto& exchanges = row.at("exchanges");
    Require(npc >= 0 && npc <= 10000 && !save.npc_memory.contains(npc) &&
                exchanges.is_array() && !exchanges.empty() &&
                exchanges.size() <= 4,
            "Invalid saved conversation");
    for (const auto& exchange : exchanges) {
      const std::string user = exchange.at("user");
      const std::string assistant = exchange.at("assistant");
      Require(StoreChatExchange(save, npc, user, assistant),
              "Invalid saved chat exchange");
    }
  }
}
}  // namespace frontier
