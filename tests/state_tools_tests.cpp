#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "adventure.hpp"
#include "freight.hpp"
#include "nation.hpp"
#include "progress.hpp"
#include "resident_orders.hpp"
#include "save_slots.hpp"
#include "settlement_system.hpp"
#include "state_queries.hpp"

namespace {
void Check(bool condition, const char* message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}
void GroupOrders(frontier::Save save, const std::filesystem::path& directory) {
  const auto residents = frontier::FindResidents(save, "");
  Check(residents.size() >= 3, "Fixture needs three residents");
  auto others = residents;
  std::erase(others, save.controlled_npc);
  const int a = save.controlled_npc, b = others[0], c = others[1];
  for (const auto& skill : frontier::Skills()) {
    save.skills.insert(skill.id);
  }
  save.inventory.wood = 7;
  frontier::StoreControlled(save);
  const auto stock = save.stocks;
  const auto money = frontier::MoneySupply(save);
  Check(frontier::OrderResidents(save, {b, a}, "gather", 0).ok,
        "A group can receive one supported work order in any input order");
  Check(frontier::GetCitizen(save, a)->order.good == 0 &&
            frontier::GetCitizen(save, b)->order.kind == "gather" &&
            frontier::GetCitizen(save, c)->order.kind == "idle" &&
            save.stocks == stock && frontier::MoneySupply(save) == money,
        "Group assignment touches only chosen orders, not stocks or coins");
  auto before = frontier::WriteNation(save);
  Check(
      !frontier::OrderResidents(save, {a, a}, "plant", 0).ok &&
          !frontier::OrderResidents(save, {}, "plant", 0).ok &&
          !frontier::OrderResidents(save, {a, -1}, "plant", 0).ok &&
          before == frontier::WriteNation(save),
      "Duplicate, empty and unknown groups leave every previous order intact");
  save.inventory.rod = true;
  frontier::StoreControlled(save);
  // FindResidents preserves citizen order; ensure the actor with a rod is a.
  frontier::GetCitizen(save, a)->cargo.rod = true;
  frontier::GetCitizen(save, b)->cargo.rod = false;
  before = frontier::WriteNation(save);
  Check(!frontier::OrderResidents(save, {a, b}, "gather", 4).ok &&
            before == frontier::WriteNation(save),
        "One missing personal rod rejects the whole fishing group");
  frontier::GetCitizen(save, b)->cargo.rod = true;
  Check(frontier::OrderResidents(save, {a, b}, "gather", 4).ok,
        "All independently equipped residents can receive fishing orders");
  frontier::WriteSave(directory / "group.json", save);
  auto loaded = frontier::LoadSave(directory / "group.json");
  Check(
      frontier::GetCitizen(loaded, a)->order.good == 4 &&
          frontier::GetCitizen(loaded, b)->order.good == 4 &&
          loaded.inventory.wood == 7,
      "Group orders use existing individual save records without cargo copies");
  frontier::GetCitizen(save, b)->state = "captive";
  before = frontier::WriteNation(save);
  Check(!frontier::CancelResidentOrders(save, {a, b}).ok &&
            before == frontier::WriteNation(save),
        "An ineligible group member prevents partial cancellation");
  frontier::GetCitizen(save, b)->state = "active";
  Check(frontier::CancelResidentOrders(save, {a, b}).ok &&
            frontier::GetCitizen(save, a)->order.kind == "idle" &&
            frontier::GetCitizen(save, b)->order.kind == "idle" &&
            save.inventory.wood == 7,
        "Group cancellation stops orders and preserves each actor's cargo");
}
void Comparison(frontier::Save save) {
  const int first = save.controlled_npc;
  const auto residents = frontier::FindResidents(save, "");
  const int second =
      residents.front() == first ? residents.back() : residents.front();
  save.health = 37;
  save.inventory.wood = 9;
  save.inventory.berries = 2;
  frontier::GetCitizen(save, first)->health = 100;
  frontier::GetCitizen(save, first)->cargo.wood = 500;
  frontier::GetCitizen(save, second)->health = 82;
  frontier::GetCitizen(save, second)->cargo.wood = 4;
  const auto before = frontier::WriteNation(save);
  const auto comparison = frontier::CompareResidents(save, first, second);
  auto row =
      [&](const std::string& label) -> const frontier::ResidentComparisonRow& {
    const auto it =
        std::find_if(comparison.begin(), comparison.end(),
                     [&](const auto& item) { return item.label == label; });
    Check(it != comparison.end(), "Missing comparison metric");
    return *it;
  };
  Check(row("Health").first == "37" && row("Health").second == "82" &&
            row(frontier::GoodName(0)).first == "9" &&
            row(frontier::GoodName(0)).second == "4",
        "Comparison uses live selected-resident state rather than stale "
        "compatibility copies");
  Check(before == frontier::WriteNation(save) && save.health == 37 &&
            save.inventory.wood == 9,
        "Comparison never selects actors or synchronizes/transfers gear and "
        "cargo");
  Check(frontier::CompareResidents(save, -1, second).empty(),
        "Unknown residents cannot be compared");
  const int foreign = save.home_city == 0 ? 1 : 0;
  frontier::GetCitizen(save, second)->city = foreign;
  Check(frontier::CompareResidents(save, first, second).empty(),
        "An owned-resident comparison cannot inspect foreign citizen "
        "allocations");
}
void BoardQueries(frontier::Save save) {
  using Filter = frontier::CityTaskFilter;
  const int city = save.home_city;
  const int foreign = city == 0 ? 1 : 0;
  const int hidden = city == 2 ? 3 : 2;
  save.relations[foreign].discovered = true;
  save.relations[hidden].discovered = false;
  save.city_tasks = {
      {1, city, "project", 0, 6, 0, 0, false, false, "recipe:outfit_forager"},
      {2, city, "project", 2, 4, 0, 0, true, false, "care"},
      {3, city, "project", 0, 6, 0, 0, true, true, "recipe:outfit_forager"},
      {4, foreign, "trade", 0, 4, 0, 0, false, false},
      {5, hidden, "trade", 0, 4, 0, 0, false, false},
      {6, city, "project", 0, 6, 0, 0, false, true, "housing"}};
  const auto before = frontier::WriteNation(save);
  Check(frontier::FindCityTasks(save, false, city, Filter::kOpen, "") ==
                std::vector<uint64_t>({1, 2}) &&
            frontier::FindCityTasks(save, false, city, Filter::kAvailable,
                                    "FORAGER") == std::vector<uint64_t>{1} &&
            frontier::FindCityTasks(save, false, city, Filter::kAccepted,
                                    "CARE") == std::vector<uint64_t>{2} &&
            frontier::FindCityTasks(save, false, city, Filter::kClosed, "") ==
                std::vector<uint64_t>({3, 6}),
        "Board filters distinguish available, accepted and completed saved "
        "tasks");
  Check(
      frontier::FindCityTasks(save, true, -1, Filter::kOpen, "") ==
              std::vector<uint64_t>{4} &&
          frontier::FindCityTasks(save, true, city, Filter::kOpen, "").empty(),
      "All-town trade search respects discovery and explicit town scope");
  Check(before == frontier::WriteNation(save),
        "Searching completed records does not repeat rewards or change escrow");
}
void HistoryQueries(frontier::Save save,
                    const std::filesystem::path& directory) {
  save.history.clear();
  frontier::RecordHistory(save, "construction", "Built a town forge",
                          save.home_city);
  frontier::RecordHistory(save, "trade", "Delivered wood cargo",
                          save.home_city);
  frontier::RecordHistory(save, "skill", "Learned Fishing");
  const auto events = save.history;
  const auto before = frontier::WriteNation(save);
  Check(
      frontier::FindHistory(save, "") == std::vector<size_t>({2, 1, 0}) &&
          frontier::FindHistory(save, "WOOD TRADE") == std::vector<size_t>{1} &&
          frontier::FindHistory(save, "", save.home_city) ==
              std::vector<size_t>({1, 0}) &&
          frontier::FindHistory(save, "missing event").empty(),
      "History search is newest-first, case-insensitive and town-scoped");
  Check(before == frontier::WriteNation(save) &&
            save.history.size() == events.size() &&
            save.history.back().description == events.back().description,
        "History search does not record new events or mutate world state");
  frontier::WriteSave(directory / "history.json", save);
  auto loaded = frontier::LoadSave(directory / "history.json");
  Check(frontier::FindHistory(loaded, "WOOD") == std::vector<size_t>{1},
        "Search uses persisted campaign history after reload");
  for (int i = 0; i < 512; ++i) {
    frontier::RecordHistory(save, "later", "Newer event");
  }
  Check(
      save.history.size() == 512 && frontier::FindHistory(save, "WOOD").empty(),
      "Search never reconstructs events outside the retained history cap");
}
void RoadRemoval(frontier::Save save, const std::filesystem::path& directory) {
  for (const auto& skill : frontier::Skills()) {
    save.skills.insert(skill.id);
  }
  save.owners[0] = save.owners[1] = 0;
  save.relations[0] = save.relations[1] = {50, frontier::Treaty::kPeace, true};
  for (auto& stock : save.stocks) {
    stock.fill(1000);
  }
  for (int y = -50; y <= 50; ++y) {
    for (int x = -50; x <= 50; ++x) {
      save.explored.insert({x, y});
    }
  }
  save.roads.clear();
  save.roads.push_back(
      {0, 2, {frontier::Settlements()[0].pos, frontier::Settlements()[2].pos}});
  save.roads.push_back(
      {0, 1, {frontier::Settlements()[0].pos, frontier::Settlements()[1].pos}});
  Check(frontier::BuildFreightCart(save, 0).ok &&
            frontier::DispatchFreight(save, 0, 1, 0, 10).ok,
        "Set up a cart using the second road");
  const auto stock = save.stocks;
  const auto money = frontier::MoneySupply(save);
  auto before = frontier::WriteNation(save);
  const auto count = save.roads.size();
  Check(!frontier::RemoveRoad(save, 1).ok &&
            !frontier::RemoveRoad(save, 900).ok && save.roads.size() == count &&
            before == frontier::WriteNation(save),
        "Active freight roads and invalid indices cannot be dismantled");
  Check(frontier::RemoveRoad(save, 0).ok && save.roads.size() == 1 &&
            save.freight_carts.front().quantity == 10 && save.stocks == stock &&
            frontier::MoneySupply(save) == money,
        "Removing another road preserves all real cargo, materials and coins");
  for (const auto& point : save.freight_carts.front().route) {
    Check(
        point.road == -1 || point.road == 0,
        "Every retained cart waypoint is rebased to the surviving road index");
  }
  frontier::WriteSave(directory / "roads.json", save);
  auto restored = frontier::LoadSave(directory / "roads.json");
  Check(restored.roads.size() == 1 &&
            restored.freight_carts.front().quantity == 10,
        "Reindexed active cart routes remain valid after save/load");
  Check(!frontier::RemoveRoad(restored, 0).ok,
        "Reload cannot bypass the in-use-road guard");
  // A separate idle state proves demolition disconnects facility access.
  restored = save;
  restored.freight_carts.clear();
  Check(frontier::ConnectedCities(restored, 0, 1) &&
            frontier::RemoveRoad(restored, 0).ok &&
            !frontier::ConnectedCities(restored, 0, 1),
        "Dismantling the last idle road immediately removes network "
        "connectivity");
  restored.roads.push_back(
      {2, 3, {frontier::Settlements()[2].pos, frontier::Settlements()[3].pos}});
  Check(!frontier::RemoveRoad(restored, 0).ok,
        "Roads without an owned endpoint cannot be dismantled");
  restored = save;
  restored.freight_carts.clear();
  const frontier::Vec water{0, -10000};
  Check(frontier::TerrainAt(water, restored.seed) == frontier::Terrain::kDeep,
        "Bridge safety fixture is deep water");
  restored.player = water;
  restored.submerged = false;
  restored.roads = {{0,
                     1,
                     {frontier::Settlements()[0].pos, water,
                      frontier::Settlements()[1].pos}}};
  Check(!frontier::RemoveRoad(restored, 0).ok && restored.roads.size() == 1,
        "A stale resident compatibility position cannot hide the live player "
        "on a bridge");
  restored.roads.push_back({0,
                            2,
                            {frontier::Settlements()[0].pos, water,
                             frontier::Settlements()[2].pos}});
  Check(frontier::RemoveRoad(restored, 0).ok &&
            frontier::BridgeAt(restored, water, 12),
        "An overlapping surviving bridge keeps actors supported after "
        "demolition");
}
}  // namespace
int main() {
  const auto directory =
      std::filesystem::temp_directory_path() /
      ("frontier-state-tools-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    const auto path =
        frontier::CreateSaveSlot(directory, "State tools", 742019);
    auto save = frontier::LoadSave(path);
    GroupOrders(save, directory);
    Comparison(save);
    BoardQueries(save);
    HistoryQueries(save, directory);
    RoadRemoval(save, directory);
    std::filesystem::remove_all(directory);
    std::cout << "Atomic group work, comparisons, board/history search and "
                 "safe road removal passed\n";
  } catch (const std::exception& error) {
    std::filesystem::remove_all(directory);
    std::cerr << error.what() << '\n';
    return 1;
  }
}
