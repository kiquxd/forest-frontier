#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "adventure.hpp"
#include "freight.hpp"
#include "management_actions.hpp"
#include "nation.hpp"
#include "obsolete_save.hpp"
#include "settlement_system.hpp"

namespace {
void Check(bool value, const char* message) {
  if (!value) {
    throw std::runtime_error(message);
  }
}
frontier::Save Initial() {
  frontier::Save save;
  frontier::ConfigureWorld(save.seed);
  frontier::InitializeCampaign(save, true);
  frontier::InitializeAdventure(save);
  frontier::InitializeNation(save);
  for (const auto& skill : frontier::Skills()) {
    save.skills.insert(skill.id);
  }
  for (auto& stock : save.stocks) {
    stock.fill(10000);
  }
  save.player = {55, 55};
  frontier::StoreControlled(save);
  save.owners[1] = 0;
  save.relations[0] = save.relations[1] = {50, frontier::Treaty::kPeace, true};
  for (int y = -10; y <= 35; ++y) {
    for (int x = -10; x <= 55; ++x) {
      save.explored.insert({x, y});
    }
  }
  return save;
}
void Kits(frontier::Save save, const std::filesystem::path& directory) {
  const int npc = save.controlled_npc;
  save.city_products[0]["ammo"] = 12;
  save.city_products[0]["potion"] = 3;
  save.city_products[0]["rod"] = 1;
  save.inventory.ammo = 3;
  frontier::StoreControlled(save);
  frontier::WorkKit kit{"Original",
                        "traveler",
                        {"ammo", "potion", "rod"},
                        "",
                        {{"ammo", 15}, {"potion", 4}}};
  Check(frontier::StoreWorkKit(save, kit).ok,
        "Store a kit with multiple supplies and targets");
  const auto before = frontier::WriteNation(save);
  Check(!frontier::ApplyCustomKit(save, {npc}, 0, 0).ok &&
            before == frontier::WriteNation(save),
        "One missing potion rejects the whole multi-item transaction");
  save.city_products[0]["potion"] = 4;
  Check(frontier::ApplyCustomKit(save, {npc}, 0, 0).ok &&
            save.inventory.ammo == 15 && save.inventory.potions == 4 &&
            save.inventory.rod && save.city_products[0]["ammo"] == 0,
        "Each consumable tops up to its own target and tools remain single "
        "flags");
  kit.name = "River reserve";
  kit.quantities["ammo"] = 21;
  kit.outfit = "traveler";
  Check(frontier::UpdateWorkKit(save, 0, kit).ok &&
            save.custom_kits[0].name == "River reserve" &&
            save.inventory.ammo == 15,
        "Renaming/editing definitions never issues additional cargo");
  const auto original = save.custom_kits[0];
  kit.quantities["rod"] = 2;
  Check(!frontier::UpdateWorkKit(save, 0, kit).ok &&
            save.custom_kits[0] == original,
        "Flag quantities cannot create duplicate tools");
  kit = original;
  kit.quantities["ammo"] = 1001;
  Check(!frontier::UpdateWorkKit(save, 0, kit).ok, "Quantities remain bounded");
  frontier::WriteSave(directory / "kits.json", save);
  auto loaded = frontier::LoadSave(directory / "kits.json");
  Check(loaded.custom_kits[0] == original &&
            frontier::DeleteWorkKit(loaded, 0).ok &&
            loaded.custom_kits.empty() && loaded.inventory.ammo == 15 &&
            !frontier::DeleteWorkKit(loaded, 0).ok,
        "Full definitions persist and deletion frees a slot without taking "
        "personal items");
  auto json = nlohmann::json::parse(std::ifstream(directory / "kits.json"));
  json["version"] = 18;
  json["custom_kits"][0].erase("quantities");
  const auto path = directory / "v18.json";
  {
    std::ofstream output(path);
    output << json;
  }
  frontier::testing::ExpectObsoleteSaveRejected(path);
}
void Roads(frontier::Save save, const std::filesystem::path& directory) {
  const std::vector<frontier::Vec> old{{0, 0}, {1000, 350}, {2000, 700}};
  save.roads = {{0, 1, old}};
  auto points = old;
  points[1] = {1000, 450};
  const auto quote = frontier::QuoteRoad(save, 0, 1, points, 0);
  Check(quote.ok, "Replacement preview permits its own endpoint pair");
  const int wood = save.stocks[0][0], stone = save.stocks[0][1];
  Check(frontier::ReplaceRoad(save, 0, points).ok && save.roads.size() == 1 &&
            save.roads[0].points[1].y == 450 &&
            save.stocks[0][0] == wood - quote.wood &&
            save.stocks[0][1] == stone - quote.stone,
        "Road replacement preserves its index and charges the full validated "
        "cost once");
  const auto before = frontier::WriteNation(save);
  const auto stocks = save.stocks;
  points.front() = {50, 0};
  Check(!frontier::ReplaceRoad(save, 0, points).ok && save.stocks == stocks &&
            save.roads[0].points[1].y == 450 &&
            before == frontier::WriteNation(save),
        "Invalid endpoints leave the road and every material untouched");
  points.front() = {0, 0};
  save.stocks[0][0] = 0;
  Check(!frontier::ReplaceRoad(save, 0, points).ok &&
            save.roads[0].points[1].y == 450,
        "Unaffordable replacement cannot dismantle a working road");
  save.stocks[0][0] = 10000;
  Check(frontier::BuildFreightCart(save, 0).ok &&
            frontier::DispatchFreight(save, 0, 1, 0, 2).ok,
        "Start a real road trip");
  Check(!frontier::ReplaceRoad(save, 0, old).ok,
        "Active freight references block road replacement");
  frontier::WriteSave(directory / "roads.json", save);
  auto loaded = frontier::LoadSave(directory / "roads.json");
  Check(loaded.roads[0].points[1].y == 450 &&
            loaded.freight_carts[0].quantity == 2,
        "Edited geometry and unrelated freight cargo survive reload");
}
void Commissions(frontier::Save save, const std::filesystem::path& directory) {
  const auto money = frontier::MoneySupply(save);
  const auto copies = save.weapon_copies;
  for (const std::string item : {"axe", "potion", "repair"}) {
    Check(frontier::CommissionEquipment(save, 0, item).ok,
          "Post each new workshop product commission");
    const auto id = save.city_tasks.back().id;
    Check(frontier::AcceptCityTask(save, id).ok &&
              !frontier::FinishCityTask(save, id).ok,
          "New objectives still need accepted spare warehouse copies");
    save.city_products[0][item] = 2;
    Check(frontier::FinishCityTask(save, id).ok &&
              save.city_products[0][item] == 0 &&
              frontier::MoneySupply(save) == money &&
              save.weapon_copies == copies &&
              !frontier::CommissionEquipment(save, 0, item).ok,
          "Product projects consume two real copies once and grant no coins or "
          "fake weapon counts");
  }
  frontier::WriteSave(directory / "projects.json", save);
  Check(frontier::LoadSave(directory / "projects.json")
                .city_tasks.back()
                .product == "repair",
        "New commission products pass persisted objective validation");
}
void BenchmarkProjectiles(frontier::Save save) {
  frontier::World world(save.seed);
  world.buildings.clear();
  for (int y = -1; y <= 1; ++y) {
    for (int x = -1; x <= 1; ++x) {
      frontier::Chunk chunk;
      chunk.coord = {x, y};
      chunk.tiles.resize(frontier::kChunkTiles * frontier::kChunkTiles);
      world.chunks.emplace(chunk.coord, std::move(chunk));
    }
  }
  frontier::Gameplay game;
  using Clock = std::chrono::steady_clock;
  const auto stop = Clock::now() + std::chrono::seconds(5);
  std::vector<double> samples;
  while (Clock::now() < stop) {
    game.projectiles.assign(128, {{100, 100}, {650, 0}, 1, 1});
    const auto start = Clock::now();
    game.Combat(world, save, 1.f / 60);
    samples.push_back(
        std::chrono::duration<double, std::milli>(Clock::now() - start)
            .count());
  }
  std::sort(samples.begin(), samples.end());
  std::cout << "CPU 128-projectile sample n=" << samples.size()
            << " p95_ms=" << samples[samples.size() * 95 / 100]
            << " max_ms=" << samples.back() << '\n';
}
}  // namespace
int main(int argc, char** argv) {
  const auto directory =
      std::filesystem::temp_directory_path() /
      ("frontier-editor-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    const auto save = Initial();
    if (argc > 1 && std::string(argv[1]) == "--projectile-benchmark") {
      BenchmarkProjectiles(save);
    }
    Kits(save, directory);
    Roads(save, directory);
    Commissions(save, directory);
    std::filesystem::remove_all(directory);
    std::cout << "Kit editor, road replacement and new "
                 "projects passed\n";
  } catch (const std::exception& error) {
    std::filesystem::remove_all(directory);
    std::cerr << error.what() << '\n';
    return 1;
  }
}
