#include "state_queries.hpp"

#include <algorithm>
#include <array>
#include <exception>
#include <unordered_map>
#include <utility>

#include "adventure.hpp"
#include "atlas_notes.hpp"
#include "gameplay.hpp"
#include "nation.hpp"
#include "politics.hpp"
#include "search.hpp"

namespace frontier {
std::vector<uint64_t> FindCityTasks(const Save& save, bool trade, int city,
                                    CityTaskFilter filter,
                                    const std::string& query,
                                    CityTaskSort sort) {
  std::vector<uint64_t> results;
  for (const auto& task : save.city_tasks) {
    if (task.city < 0 || task.city >= static_cast<int>(save.relations.size()) ||
        (!save.relations[task.city].discovered && !OwnsCity(save, task.city)) ||
        (task.kind == "trade") != trade || (city >= 0 && task.city != city)) {
      continue;
    }
    bool matches = filter == CityTaskFilter::kClosed ? task.completed
                   : filter == CityTaskFilter::kAvailable
                       ? !task.completed && !task.accepted
                   : filter == CityTaskFilter::kAccepted
                       ? !task.completed && task.accepted
                       : !task.completed;
    if (matches && MatchesSearch(Settlements()[task.city].name + " " +
                                     task.kind + " " + GoodName(task.good) +
                                     " " + task.product + " " + task.reward,
                                 query)) {
      results.push_back(task.id);
    }
  }
  std::unordered_map<uint64_t, const CityTask*> by_id;
  for (const auto& task : save.city_tasks) {
    by_id.emplace(task.id, &task);
  }
  if (sort != CityTaskSort::kCreated) {
    std::stable_sort(
        results.begin(), results.end(), [&](uint64_t a, uint64_t b) {
          const auto& left = *by_id.at(a);
          const auto& right = *by_id.at(b);
          if (sort == CityTaskSort::kDistance) {
            float da = Length(Settlements()[left.city].pos - save.player);
            float db = Length(Settlements()[right.city].pos - save.player);
            return da != db ? da < db : a < b;
          }
          // Knowledge, housing and care are incomparable rewards. Group them by
          // their authored identifier; only monetary rewards have a numeric
          // rank.
          if (left.price != right.price) {
            return left.price > right.price;
          }
          return left.reward != right.reward ? left.reward < right.reward
                                             : a < b;
        });
  }
  return results;
}
Action MarkCityTask(Save& save, uint64_t id) {
  auto task = std::find_if(save.city_tasks.begin(), save.city_tasks.end(),
                           [&](const auto& item) { return item.id == id; });
  if (task == save.city_tasks.end() || task->completed || task->city < 0 ||
      task->city >= static_cast<int>(save.relations.size()) ||
      (!save.relations[task->city].discovered && !OwnsCity(save, task->city))) {
    return {false, "Choose an open task in a known town"};
  }
  const std::string title = "Task #" + std::to_string(id);
  const std::string text = "Deliver at " + Settlements()[task->city].name +
                           ". See Projects or Trade for current progress. "
                           "This is a location marker, not an automatic route.";
  int index = -1;
  for (size_t i = 0; i < save.map_notes.size(); ++i) {
    if (save.map_notes[i].title == title && save.map_notes[i].text == text) {
      index = static_cast<int>(i);
      break;
    }
  }
  try {
    StoreMapNote(save, index, Settlements()[task->city].pos + Vec{55, 55},
                 false, title, text);
  } catch (const std::exception& error) {
    return {false, error.what()};
  }
  return {true, "Delivery town marked in the map journal"};
}
std::vector<size_t> FindHistory(const Save& save, const std::string& query,
                                int city) {
  std::vector<size_t> results;
  for (size_t i = save.history.size(); i > 0; --i) {
    const auto& event = save.history[i - 1];
    if (city >= 0 && event.city != city) {
      continue;
    }
    const std::string town =
        event.city >= 0 ? Settlements().at(event.city).name : "State";
    if (MatchesSearch(event.kind + " " + event.description + " " + town,
                      query)) {
      results.push_back(i - 1);
    }
  }
  return results;
}
std::vector<HistoryEntry> SearchCampaignHistory(const Save& save,
                                                const std::string& query,
                                                int city, int state, int person,
                                                size_t offset, size_t limit,
                                                bool public_only) {
  std::vector<HistoryEntry> results;
  auto visible = [&](int town) {
    return town < 0 || OwnsCity(save, town) ||
           save.relations.at(town).discovered;
  };
  auto search = [&](const auto& events) {
    for (auto it = events.rbegin(); it != events.rend(); ++it) {
      if (limit && results.size() >= limit) {
        return;
      }
      if ((public_only && (!visible(it->city) || !visible(it->other_city))) ||
          (city >= 0 && it->city != city && it->other_city != city) ||
          (state >= 0 && it->state != state && it->other_state != state) ||
          (person >= 0 && it->person != person)) {
        continue;
      }
      const std::string town =
          it->city < 0 ? "State" : Settlements().at(it->city).name;
      if (query.empty() ||
          (query.front() == '#'
               ? query == "#" + std::to_string(it->id) ||
                     query == "#" + std::to_string(it->cause)
               : MatchesSearch(
                     it->kind + " " + it->description + " " + town + " " +
                         StateName(save, it->state) + " turn " +
                         std::to_string(it->turn) + " #" +
                         std::to_string(it->id) +
                         (it->person >= 0 ? " " + ResidentName(save, it->person)
                                          : ""),
                     query))) {
        if (offset) {
          --offset;
          continue;
        }
        results.push_back(*it);
      }
    }
  };
  search(save.history);
  search(save.history_archive);
  return results;
}
std::vector<ResidentComparisonRow> CompareResidents(const Save& save, int first,
                                                    int second) {
  const auto* a = GetCitizen(save, first);
  const auto* b = GetCitizen(save, second);
  if (!a || !b || !OwnsCity(save, a->city) || !OwnsCity(save, b->city)) {
    return {};
  }
  auto values = [&](const Citizen& resident) {
    const bool controlled =
        resident.npc == save.controlled_npc && resident.state == "active";
    const auto& cargo = controlled ? save.inventory : resident.cargo;
    const std::string weapon =
        controlled ? save.inventory.weapon_id : resident.weapon;
    const std::string outfit = controlled ? save.outfit_id : resident.outfit;
    Vec position = controlled ? save.player : resident.position;
    int goods = 0;
    for (int good = 0; good < kGoodTypes; ++good) {
      goods += GoodCount(cargo, good);
    }
    std::string tools;
    for (const auto& [owned, name] : {std::pair{cargo.axe, "Axe"},
                                      {cargo.pickaxe, "Pickaxe"},
                                      {cargo.rod, "Rod"},
                                      {cargo.sonar, "Sonar"}}) {
      if (owned) {
        tools += (tools.empty() ? "" : ", ") + std::string(name);
      }
    }
    return std::array<std::string, 10>{
        ResidentName(save, resident.npc),
        resident.state,
        resident.job,
        std::to_string(controlled ? save.health : resident.health),
        Settlements().at(resident.city).name,
        weapon.empty() ? "None" : Weapon(weapon).name,
        outfit.empty() ? "None" : Outfit(outfit).name,
        std::to_string(goods) + " units",
        tools.empty() ? "None" : tools,
        std::to_string(static_cast<int>(position.x)) + ", " +
            std::to_string(static_cast<int>(position.y))};
  };
  const auto left = values(*a), right = values(*b);
  const std::array<std::string, 10> labels{
      "Name",   "State",   "Profession",    "Health",         "Home town",
      "Weapon", "Clothes", "Carried goods", "Personal tools", "Position"};
  std::vector<ResidentComparisonRow> rows;
  for (size_t i = 0; i < labels.size(); ++i) {
    rows.push_back({labels[i], left[i], right[i]});
  }
  const auto& first_cargo =
      a->npc == save.controlled_npc && a->state == "active" ? save.inventory
                                                            : a->cargo;
  const auto& second_cargo =
      b->npc == save.controlled_npc && b->state == "active" ? save.inventory
                                                            : b->cargo;
  for (int good = 0; good < kGoodTypes; ++good) {
    const int first_count = GoodCount(first_cargo, good);
    const int second_count = GoodCount(second_cargo, good);
    if (first_count || second_count) {
      rows.push_back({GoodName(good), std::to_string(first_count),
                      std::to_string(second_count)});
    }
  }
  return rows;
}
}  // namespace frontier
