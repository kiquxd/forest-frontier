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
void Archers(frontier::Save save, const std::filesystem::path& directory) {
  auto ids = frontier::FindResidents(save, "");
  std::erase(ids, save.controlled_npc);
  const int npc = ids.front();
  auto* c = frontier::GetCitizen(save, npc);
  c->position = {100, 100};
  c->weapons["bow"] = 1;
  ++save.weapon_copies["bow"];
  c->clothes["guard"] = 1;
  ++save.outfit_copies["guard"];
  c->cargo.ammo = 1;
  save.technologies.insert("militia");
  save.facilities.push_back({0, "school", {-260, -100}, save.next_entity++});
  save.skills.erase("gathering");
  Check(!frontier::AssignNationCitizen(save, npc, "guard", "bow", "guard").ok &&
            save.technologies.contains("militia"),
        "A saved Militia flag cannot bypass missing ancestor skills, and is "
        "not erased");
  save.skills.insert("gathering");
  Check(frontier::AssignNationCitizen(save, npc, "guard", "bow", "guard").ok,
        "A personally equipped trained defender may use a bow");
  frontier::World world(save.seed);
  world.buildings.clear();
  for (int y = -1; y <= 0; ++y) {
    for (int x = -1; x <= 0; ++x) {
      frontier::Chunk chunk;
      chunk.coord = {x, y};
      chunk.tiles.resize(frontier::kChunkTiles * frontier::kChunkTiles);
      world.chunks.emplace(chunk.coord, std::move(chunk));
    }
  }
  auto& chunk = world.chunks.at({0, 0});
  chunk.enemies = {{900001, {380, 100}, {380, 100}, {380, 100}}};
  chunk.enemies[0].hp = 100;
  // Arrow flight may cross water; it still collides with solid world geometry.
  chunk.tiles[2 * frontier::kChunkTiles + 4].terrain = frontier::Terrain::kDeep;
  frontier::Gameplay game;
  for (int i = 0; i < 15; ++i) {
    game.Tick(world, save, .1f, i * .1);
  }
  Check(c->cargo.ammo == 0 && game.projectiles.size() == 1 &&
            chunk.enemies[0].hp == 100 && c->weapons["bow"] == 1,
        "Defenders consume personal ammo to launch a real projectile, without "
        "instant hits or weapon loss");
  for (int i = 0; i < 30; ++i) {
    game.Combat(world, save, .02f);
  }
  Check(chunk.enemies[0].hp < 100,
        "Defender arrows use physical projectile collision");
  for (int i = 0; i < 15; ++i) {
    game.Tick(world, save, .1f, 2 + i * .1);
  }
  Check(game.projectiles.empty() && c->cargo.ammo == 0,
        "No ammo means no additional autonomous shots");
  c->cargo.ammo = 1;
  save.walls.push_back({0, {220, 0}, {220, 180}, 200});
  for (int i = 0; i < 15; ++i) {
    game.Tick(world, save, .1f, 4 + i * .1);
  }
  Check(c->cargo.ammo == 1 && game.projectiles.empty(),
        "Solid walls prevent ranged target selection");
  save.walls.clear();
  save.submerged = true;
  save.inventory.submarine = true;
  save.vehicle = 3;
  chunk.enemies[0].hp = 1;
  for (int i = 0; i < 15; ++i) {
    game.Tick(world, save, .1f, 6 + i * .1);
  }
  const int personal = c->cargo.leather, selected = save.inventory.leather;
  for (int i = 0; i < 30; ++i) {
    game.Combat(world, save, .02f);
  }
  Check(save.defeated.contains(900001) && c->cargo.leather == personal + 2 &&
            save.inventory.leather == selected,
        "Surface arrows work while another resident dives and loot stays with "
        "the actual defender");
  save.submerged = false;
  frontier::StoreControlled(save);
  frontier::WriteSave(directory / "archer.json", save);
  const auto loaded = frontier::LoadSave(directory / "archer.json");
  Check(frontier::GetCitizen(loaded, npc)->cargo.ammo == 0 &&
            frontier::GetCitizen(loaded, npc)->weapon == "bow",
        "Defender ammunition, assigned bow and defeat tombstones persist");
  c->cargo.ammo = 1;
  world.Request({5000, 5000}, 1);
  for (int i = 0; i < 15; ++i) {
    game.Tick(world, save, .1f, 8 + i * .1);
  }
  Check(c->cargo.ammo == 1 && game.projectiles.empty(),
        "Off-camera defenders never consume ammo, shoot or request combat "
        "service terrain");
}
}  // namespace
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
int main(int argc, char** argv) {
  const auto directory =
      std::filesystem::temp_directory_path() /
      ("frontier-editor-defenders-" +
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
    Archers(save, directory);
    std::filesystem::remove_all(directory);
    std::cout << "Kit editor, road replacement, ranged defenders and new "
                 "projects passed\n";
  } catch (const std::exception& error) {
    std::filesystem::remove_all(directory);
    std::cerr << error.what() << '\n';
    return 1;
  }
}
