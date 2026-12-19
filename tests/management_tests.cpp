#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "adventure.hpp"
#include "atlas_notes.hpp"
#include "json.hpp"
#include "music_mix.hpp"
#include "nation.hpp"
#include "obsolete_save.hpp"
#include "resident_orders.hpp"
#include "save_slots.hpp"
#include "settlement_system.hpp"
#include "state_queries.hpp"
#include "work_scheduler.hpp"

namespace {
void Check(bool ok, const char* message) {
  if (!ok) {
    throw std::runtime_error(message);
  }
}
void WriteJson(const std::filesystem::path& path, const nlohmann::json& json) {
  std::ofstream file(path);
  file << json;
}
void Board(frontier::Save save) {
  using Filter = frontier::CityTaskFilter;
  using Sort = frontier::CityTaskSort;
  save.relations[0].discovered = save.relations[1].discovered = true;
  save.player = frontier::Settlements()[1].pos;
  save.city_tasks = {{1, 0, "trade", 0, 3, 8},
                     {2, 1, "trade", 0, 3, 12},
                     {3, 1, "trade", 0, 3, 5}};
  const auto before = frontier::WriteNation(save);
  Check(frontier::FindCityTasks(save, true, -1, Filter::kOpen, "",
                                Sort::kDistance) ==
            std::vector<uint64_t>({2, 3, 1}),
        "Distance sort uses live resident position and deterministic ID ties");
  Check(frontier::FindCityTasks(save, true, -1, Filter::kOpen, "",
                                Sort::kReward) ==
                std::vector<uint64_t>({2, 1, 3}) &&
            before == frontier::WriteNation(save),
        "Reward sorting ranks coins descending without allocating any payment");
  save.explored.clear();
  Check(!frontier::MarkCityTask(save, 2).ok && save.map_notes.empty(),
        "An objective marker cannot expose unexplored delivery terrain");
  const auto position = frontier::Settlements()[1].pos + frontier::Vec{55, 55};
  save.explored.insert(frontier::MapCell(position));
  const auto explored = save.explored;
  Check(frontier::MarkCityTask(save, 2).ok &&
            frontier::MarkCityTask(save, 2).ok && save.map_notes.size() == 1 &&
            save.explored == explored && !save.map_notes[0].underwater,
        "Repeated task marking updates one surface note without exploration");
  save.map_notes[0].text = "Personal reminder";
  Check(frontier::MarkCityTask(save, 2).ok && save.map_notes.size() == 2 &&
            save.map_notes[0].text == "Personal reminder",
        "Marking again preserves the user's edited journal note");
  save.city_tasks[1].completed = true;
  Check(!frontier::MarkCityTask(save, 2).ok,
        "Closed tasks cannot create fresh objective markers");
  while (save.map_notes.size() < 128) {
    save.map_notes.push_back({position, false, "User note", "Keep me"});
  }
  Check(!frontier::MarkCityTask(save, 3).ok && save.map_notes.size() == 128,
        "Objective marking respects the shared journal cap");
}
void Deadlines(frontier::Save save, const std::filesystem::path& directory) {
  const int city = save.home_city == 0 ? 1 : 0;
  save.relations[city] = {40, frontier::Treaty::kPeace, true};
  save.city_tasks = {{save.next_entity++, city, "trade", 0, 4, 12, 0, false,
                      false, "", 0, save.game_time + 100}};
  const auto id = save.city_tasks[0].id;
  const auto supply = frontier::MoneySupply(save);
  const int buyer = save.treasury[city];
  Check(frontier::AcceptCityTask(save, id).ok &&
            save.city_tasks[0].expires == save.game_time + 900 &&
            save.city_tasks[0].escrow == 12,
        "Accepting a deficit request starts a fifteen-minute simulation "
        "deadline");
  frontier::WriteSave(directory / "deadline.json", save);
  auto loaded = frontier::LoadSave(directory / "deadline.json");
  Check(loaded.city_tasks[0].expires == save.city_tasks[0].expires &&
            frontier::MoneySupply(loaded) == supply,
        "Reload preserves exact deadline and reserved payment without offline "
        "time");
  loaded.game_time = loaded.city_tasks[0].expires;
  loaded.economy_cycle = static_cast<int64_t>(loaded.game_time / 120);
  const auto goods = loaded.stocks;
  Check(
      !frontier::FinishCityTask(loaded, id).ok,
      "An overdue task cannot receive rewards before the next simulation tick");
  frontier::TickNation(loaded, .1f);
  Check(loaded.city_tasks[0].completed && !loaded.city_tasks[0].accepted &&
            loaded.city_tasks[0].escrow == 0 &&
            loaded.treasury[city] == buyer &&
            loaded.relations[city].opinion == 38 && loaded.stocks == goods &&
            frontier::MoneySupply(loaded) == supply,
        "Expiry refunds escrow once, costs two trust, consumes no cargo and "
        "mints no coins");
  const auto history_size = loaded.history.size();
  frontier::TickNation(loaded, .1f);
  Check(loaded.treasury[city] == buyer && loaded.history.size() == history_size,
        "Repeated ticks do not repeat deadline penalties or refunds");
  auto captured = save;
  captured.owners[city] = 0;
  Check(!frontier::FinishCityTask(captured, id).ok,
        "Captured-town trade cannot pay the state using its own goods");
  captured.city_tasks[0].accepted = false;
  Check(!frontier::AcceptCityTask(captured, id).ok,
        "A stale owned-town trade offer cannot reserve new money");
  auto expired_offer = save;
  expired_offer.city_tasks[0].accepted = false;
  expired_offer.game_time = expired_offer.city_tasks[0].expires;
  Check(!frontier::AcceptCityTask(expired_offer, id).ok,
        "An expired offer cannot restart its timer by being accepted late");
  // Keep escrow reserved when no receiving-account space exists.
  loaded = save;
  loaded.game_time = loaded.city_tasks[0].expires;
  loaded.economy_cycle = static_cast<int64_t>(loaded.game_time / 120);
  loaded.treasury[city] = 10000000;
  loaded.money_supply = frontier::MoneySupply(loaded);
  frontier::TickNation(loaded, .1f);
  Check(!loaded.city_tasks[0].completed && loaded.city_tasks[0].escrow == 12 &&
            !frontier::FinishCityTask(loaded, id).ok,
        "A full buyer account leaves the refund reserved and delivery locked");
  loaded.treasury[city] -= 12;
  loaded.region_fund += 12;
  frontier::TickNation(loaded, .1f);
  Check(loaded.city_tasks[0].completed && loaded.city_tasks[0].escrow == 0 &&
            frontier::MoneySupply(loaded) == loaded.money_supply,
        "A waiting refund completes when space returns, preserving the ledger");
  auto legacy =
      nlohmann::json::parse(std::ifstream(directory / "deadline.json"));
  legacy["version"] = 15;
  for (auto& resident : legacy["nation"]["residents"]) {
    resident.erase("work_priority");
  }
  const auto path = directory / "legacy15.json";
  WriteJson(path, legacy);
  frontier::testing::ExpectObsoleteSaveRejected(path);
  frontier::WriteSave(path, save);
  auto invalid = nlohmann::json::parse(std::ifstream(path));
  invalid["nation"]["residents"][0]["work_priority"] = 3;
  WriteJson(directory / "bad-priority.json", invalid);
  bool rejected = false;
  try {
    (void)frontier::LoadSave(directory / "bad-priority.json");
  } catch (const std::exception&) {
    rejected = true;
  }
  Check(rejected, "Save validation rejects invalid resident work priorities");
}
void Forecast(frontier::Save save) {
  const int city = save.home_city;
  save.plots = {{city, 0, save.game_time + 600, false},
                {city, 2, save.game_time + 180, false}};
  auto physical = save.plots[0];
  physical.resource = {
      save.next_entity++, {310, 0}, frontier::ResourceKind::kTree, 0};
  save.plots.push_back(physical);
  save.facilities.push_back(
      {city, "forge", frontier::Settlements()[city].pos, save.next_entity++});
  save.production.push_back({save.next_entity++,
                             save.facilities.back().id,
                             city,
                             city,
                             "steel",
                             save.production_time + 40,
                             {},
                             0});
  const auto before = frontier::WriteNation(save);
  Check(frontier::ForecastGoods(save, city, 0) == 20 &&
            frontier::ForecastGoods(save, city, 2) == 12 &&
            frontier::ForecastGoods(save, city, 10) == 3 &&
            before == frontier::WriteNation(save),
        "Forecast counts pending management harvest and steel, excludes "
        "physical sites and is read-only");
  save.relations[city].treaty = frontier::Treaty::kWar;
  Check(frontier::ForecastGoods(save, city, 10) == 0,
        "An inaccessible production queue is not a promised supply");
  save.relations[city].treaty = frontier::Treaty::kPeace;
  for (auto& relation : save.relations) {
    relation.discovered = false;
  }
  save.relations[city].discovered = true;
  save.stocks[city][0] = 40;
  save.stocks[city][2] = save.stocks[city][3] = 200;
  save.city_tasks = {{save.next_entity++, city, "project", 0, 6, 0, 0, true,
                      true, "recipe:outfit_forager"}};
  frontier::RefreshCityTasks(save);
  Check(std::none_of(save.city_tasks.begin(), save.city_tasks.end(),
                     [&](const auto& task) {
                       return !task.completed && task.kind == "project" &&
                              task.good == 0;
                     }),
        "Deficit generation does not request wood already expected from a "
        "management plot");
  save.plots.clear();
  frontier::RefreshCityTasks(save);
  Check(std::any_of(save.city_tasks.begin(), save.city_tasks.end(),
                    [&](const auto& task) {
                      return !task.completed && task.good == 0 &&
                             task.quantity == 10;
                    }),
        "Removing the forecast restores the exact uncovered warehouse need");
  // Isolate steel demand from the introductory/survey templates.
  for (auto& task : save.city_tasks) {
    task.accepted = true;
    task.completed = true;
  }
  save.stocks[city][0] = 100;
  save.stocks[city][10] = 10;
  save.technologies.insert("steelworking");
  frontier::RefreshCityTasks(save);
  Check(std::none_of(save.city_tasks.begin(), save.city_tasks.end(),
                     [](const auto& task) {
                       return !task.completed && task.good == 10;
                     }),
        "Queued steel covers the remaining two-unit steel need");
  save.production.clear();
  frontier::RefreshCityTasks(save);
  Check(std::any_of(save.city_tasks.begin(), save.city_tasks.end(),
                    [](const auto& task) {
                      return !task.completed && task.good == 10 &&
                             task.quantity == 2;
                    }),
        "Cancelling steel production restores the uncovered steel request");
}
void Equipment(frontier::Save save, const std::filesystem::path& directory) {
  const int city = save.home_city;
  const auto residents = frontier::FindResidents(save, "");
  const std::vector<int> chosen{residents[0], residents[1]};
  const std::string weapon = "wood_sword";
  int missing = 0;
  for (int npc : chosen) {
    auto* c = frontier::GetCitizen(save, npc);
    c->position = frontier::Settlements()[city].pos + frontier::Vec{55, 55};
    if (!c->weapons.contains(weapon) || c->weapons.at(weapon) == 0) {
      ++missing;
    }
  }
  save.player = frontier::Settlements()[city].pos + frontier::Vec{55, 55};
  frontier::StoreControlled(save);
  Check(missing > 0, "Equipment fixture needs a resident without this weapon");
  save.city_products[city]["weapon:" + weapon] += missing - 1;
  save.weapon_copies[weapon] += missing - 1;
  const auto before = frontier::WriteNation(save);
  Check(!frontier::EquipResidents(save, chosen, city, weapon, "traveler").ok &&
            before == frontier::WriteNation(save),
        "Insufficient equipment rejects the whole group without partial "
        "transfers");
  ++save.city_products[city]["weapon:" + weapon];
  ++save.weapon_copies[weapon];
  const auto copies = save.weapon_copies;
  const auto money = frontier::MoneySupply(save);
  Check(frontier::EquipResidents(save, chosen, city, weapon, "traveler").ok &&
            save.weapon_copies == copies &&
            frontier::MoneySupply(save) == money,
        "Loadouts allocate existing copies, reusing personal ones without "
        "money or duplication");
  const int stock = save.city_products[city]["weapon:" + weapon];
  Check(frontier::EquipResidents(save, chosen, city, weapon, "traveler").ok &&
            save.city_products[city]["weapon:" + weapon] == stock,
        "Applying the same loadout twice never withdraws a second copy");
  const auto assigned = frontier::WriteNation(save);
  Check(
      !frontier::EquipResidents(save, {chosen[0], chosen[0]}, city, weapon, "")
              .ok &&
          !frontier::EquipResidents(save, chosen, city, "unknown", "").ok &&
          assigned == frontier::WriteNation(save),
      "Duplicate IDs and unknown equipment leave group allocations untouched");
  auto* remote = frontier::GetCitizen(save, chosen[1]);
  remote->position = frontier::Settlements()[city].pos + frontier::Vec{3000, 0};
  if (remote->npc == save.controlled_npc) {
    save.player = remote->position;
  }
  Check(!frontier::EquipResidents(save, chosen, city, weapon, "traveler").ok,
        "Group loadouts cannot teleport gear to a distant resident");
  remote->position = frontier::Settlements()[city].pos + frontier::Vec{55, 55};
  if (remote->npc == save.controlled_npc) {
    save.player = remote->position;
  }
  frontier::WriteSave(directory / "equipment.json", save);
  auto loaded = frontier::LoadSave(directory / "equipment.json");
  for (int npc : chosen) {
    Check(frontier::GetCitizen(loaded, npc)->weapon == weapon,
          "Allocated group equipment survives save/reload");
  }
}
void Walls(frontier::Save save, const std::filesystem::path& directory) {
  const int city = save.home_city;
  save.skills.insert("construction");
  save.stocks[city][0] = 200;
  save.stocks[city][1] = 200;
  for (int i = 0; i < 11; ++i) {
    Check(frontier::Diplomacy(save, city, 6).ok, "Build complete wall ring");
  }
  const auto removed = save.walls[3];
  auto stocks = save.stocks;
  stocks[city][0] += 4;
  ++stocks[city][1];
  Check(frontier::RemoveWall(save, 3).ok && save.walls.size() == 10 &&
            save.stocks == stocks,
        "Sound walls return only part of their original materials");
  Check(frontier::Diplomacy(save, city, 6).ok && save.walls.size() == 11 &&
            frontier::Length(save.walls.back().a - removed.a) < 1 &&
            frontier::Length(save.walls.back().b - removed.b) < 1,
        "Rebuilding fills the actual missing ring slot rather than duplicating "
        "the last segment");
  for (size_t i = 0; i < save.walls.size(); ++i) {
    for (size_t j = i + 1; j < save.walls.size(); ++j) {
      Check(frontier::Length(save.walls[i].a - save.walls[j].a) > 1,
            "Rebuilt ring has no duplicate wall segments");
    }
  }
  save.owners[city] = 1;
  Check(!frontier::RemoveWall(save, 0).ok &&
            !frontier::RemoveWall(save, save.walls.size()).ok,
        "Foreign walls and invalid indices cannot be dismantled");
  save.owners[city] = 0;
  save.walls[2].hp = 0;
  const auto damaged = save.stocks;
  frontier::RemoveWall(save, 2);
  Check(damaged == save.stocks, "Rubble provides no salvage");
  frontier::WriteSave(directory / "walls.json", save);
  Check(frontier::LoadSave(directory / "walls.json").walls.size() == 10,
        "Demolished walls stay absent after reload");
}
void LocalActions(frontier::Save save, const std::filesystem::path& directory) {
  frontier::World world(save.seed);
  world.buildings.clear();
  // Deterministic CPU-only terrain; no window, generation request or GPU calls.
  const auto home = frontier::Settlements()[save.home_city].pos;
  const auto low_chunk = frontier::ChunkAt(home - frontier::Vec{500, 500});
  const auto high_chunk = frontier::ChunkAt(home + frontier::Vec{500, 500});
  for (int y = low_chunk.y; y <= high_chunk.y; ++y) {
    for (int x = low_chunk.x; x <= high_chunk.x; ++x) {
      frontier::Chunk chunk;
      chunk.coord = {x, y};
      chunk.tiles.resize(frontier::kChunkTiles * frontier::kChunkTiles);
      world.chunks.emplace(chunk.coord, std::move(chunk));
    }
  }
  const int city = save.home_city;
  frontier::Vec site{};
  bool found = false;
  for (int x = -330; x <= 330 && !found; x += 10) {
    for (int y = -330; y <= 330; y += 10) {
      frontier::Vec point =
          frontier::Settlements()[city].pos +
          frontier::Vec{static_cast<float>(x), static_cast<float>(y)};
      auto terrain = frontier::TerrainAt(point, save.seed);
      if (frontier::Length(point - frontier::Settlements()[city].pos) < 340 &&
          !frontier::PathAt(point) &&
          (terrain == frontier::Terrain::kForest ||
           terrain == frontier::Terrain::kSand)) {
        site = point;
        found = true;
        break;
      }
    }
  }
  Check(found, "Find a dry local planting site");
  save.skills.insert("gathering");
  save.player = site + frontier::Vec{10, 0};
  save.inventory.wood = save.inventory.berries = 2;
  for (int y = -5; y <= 5; ++y) {
    for (int x = -5; x <= 5; ++x) {
      save.explored.insert(
          frontier::MapCell(home + frontier::Vec{x * frontier::kMapCellSize,
                                                 y * frontier::kMapCellSize}));
    }
  }
  const auto stock = save.stocks;
  const auto planted = frontier::PlantSelectedAt(world, save, 2, site);
  if (!planted.ok) {
    throw std::runtime_error("Manual planting: " + planted.message);
  }
  Check(
      planted.ok && save.inventory.wood == 0 && save.inventory.berries == 0 &&
          save.stocks == stock && save.plots.back().resource.id != 0 &&
          frontier::Length(save.plots.back().resource.pos - site) < .01f,
      "Manual planting creates an exact physical site from personal supplies");
  const auto count = save.plots.size();
  save.inventory.wood = save.inventory.berries = 2;
  Check(!frontier::PlantSelectedAt(world, save, 2, site).ok &&
            !frontier::PlantSelectedAt(world, save, 2,
                                       site + frontier::Vec{90, 0})
                 .ok &&
            !frontier::PlantSelectedAt(
                 world, save, 2, {std::numeric_limits<float>::quiet_NaN(), 0})
                 .ok &&
            save.plots.size() == count && save.inventory.wood == 2,
        "Occupied, distant and nonfinite sites fail without consuming planting "
        "cargo");
  auto workers = frontier::FindResidents(save, "");
  std::erase(workers, save.controlled_npc);
  Check(workers.size() >= 2, "Priority fixture needs two workers");
  const int low = workers[0], high = workers[1];
  for (int npc : {low, high}) {
    frontier::GetCitizen(save, npc)->position = home + frontier::Vec{24, 24};
    Check(frontier::OrderResident(save, npc, "gather", 2).ok, "Assign worker");
    frontier::GetCitizen(save, npc)->order.next_update = 0;
  }
  Check(frontier::SetWorkPriority(save, {low}, 0).ok &&
            frontier::SetWorkPriority(save, {high}, 2).ok,
        "Owned active residents accept low/high work priorities");
  const auto before = frontier::WriteNation(save);
  Check(!frontier::SetWorkPriority(save, {low, -1}, 2).ok &&
            !frontier::SetWorkPriority(save, {low}, 3).ok &&
            before == frontier::WriteNation(save),
        "Invalid groups/priorities cannot partially change work priority");
  frontier::WorkScheduler scheduler;
  scheduler.Tick(world, save, .1f, 1);
  Check(frontier::GetCitizen(save, high)->order.next_update > 0 &&
            frontier::GetCitizen(save, low)->order.next_update == 0,
        "The bounded queue runs high-priority work before an equal-deadline "
        "lower-ID worker");
  save.game_time = frontier::GetCitizen(save, high)->order.next_update;
  scheduler.Tick(world, save, .1f, 1);
  Check(frontier::GetCitizen(save, low)->order.next_update > 0,
        "An older low-priority deadline still runs before newer high-priority "
        "work");
  Check(frontier::SetWorkPriority(save, {low}, 2).ok &&
            frontier::SetWorkPriority(save, {high}, 0).ok,
        "Work priority can change while events are already queued");
  const double tied_due = frontier::GetCitizen(save, high)->order.next_update;
  save.game_time = tied_due;
  scheduler.Tick(world, save, .1f, 1);
  Check(frontier::GetCitizen(save, low)->order.next_update > tied_due &&
            frontier::GetCitizen(save, high)->order.next_update == tied_due,
        "Priority changes invalidate stale tickets rather than executing the "
        "old rank");
  frontier::SetWorkPriority(save, {low}, 0);
  frontier::SetWorkPriority(save, {high}, 2);
  frontier::WriteSave(directory / "local.json", save);
  auto loaded = frontier::LoadSave(directory / "local.json");
  Check(frontier::GetCitizen(loaded, high)->work_priority == 2 &&
            frontier::GetCitizen(loaded, low)->work_priority == 0 &&
            frontier::Length(loaded.plots.back().resource.pos - site) < .01f,
        "Work priorities and manually planted physical sites persist");
}
void Music() {
  frontier::MusicMix mix;
  mix.Tick(1, .75f);
  Check(std::abs(mix.Gains()[0] - .5f) < .001f,
        "First music track fades in rather than starting at full volume");
  const auto gains = mix.Gains();
  mix.Tick(2, 0);
  Check(mix.Gains() == gains,
        "Retargeting starts at current gains without a jump");
  mix.Tick(2, .75f);
  Check(std::abs(mix.Gains()[0] - .25f) < .001f &&
            std::abs(mix.Gains()[1] - .5f) < .001f,
        "Old and new tracks overlap during a crossfade");
  mix.Tick(3, .2f);
  Check(std::accumulate(mix.Gains().begin(), mix.Gains().end(), 0.f) <= 1.001f,
        "Rapid retargeting keeps total gain bounded without extra volume");
  const auto valid = mix.Gains();
  mix.Tick(0, std::numeric_limits<float>::quiet_NaN());
  Check(mix.Gains() == valid,
        "Nonfinite frame time cannot corrupt music gains");
  mix.Tick(0, 1.5f);
  Check(mix.Gains() == std::array<float, 3>{},
        "Off fades all active tracks to exact zero");
}
}  // namespace
int main() {
  const auto directory =
      std::filesystem::temp_directory_path() /
      ("frontier-management-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    auto path = frontier::CreateSaveSlot(directory, "Management", 742019);
    const auto save = frontier::LoadSave(path);
    Board(save);
    Deadlines(save, directory);
    Forecast(save);
    Equipment(save, directory);
    Walls(save, directory);
    LocalActions(save, directory);
    Music();
    std::filesystem::remove_all(directory);
    std::cout << "Ten management improvements passed CPU validation\n";
  } catch (const std::exception& error) {
    std::filesystem::remove_all(directory);
    std::cerr << error.what() << '\n';
    return 1;
  }
}
