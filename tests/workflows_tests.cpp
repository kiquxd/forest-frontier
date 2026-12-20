#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "adventure.hpp"
#include "management_actions.hpp"
#include "nation.hpp"
#include "obsolete_save.hpp"
#include "resident_orders.hpp"
#include "save_slots.hpp"
#include "settlement_system.hpp"

namespace {
void Check(bool value, const char* message) {
  if (!value) {
    throw std::runtime_error(message);
  }
}
void Supply(frontier::Save save, const std::filesystem::path& directory) {
  const int city = save.home_city;
  auto ids = frontier::FindResidents(save, "");
  ids.resize(2);
  save.player = frontier::Settlements()[city].pos + frontier::Vec{55, 55};
  save.inventory.axe = false;
  save.inventory.ammo = 3;
  frontier::StoreControlled(save);
  for (int id : ids) {
    auto* c = frontier::GetCitizen(save, id);
    c->position = save.player;
    c->cargo.axe = false;
    c->cargo.ammo = 3;
  }
  save.city_products[city]["axe"] = 1;
  auto before = frontier::WriteNation(save);
  Check(!frontier::SupplyResidents(save, ids, city, "axe").ok &&
            before == frontier::WriteNation(save),
        "One missing group tool rejects all allocations");
  save.city_products[city]["axe"] = 2;
  Check(frontier::SupplyResidents(save, ids, city, "axe").ok &&
            save.city_products[city]["axe"] == 0 &&
            frontier::SupplyResidents(save, ids, city, "axe").ok,
        "Tools are allocated once per resident and repeat supply reuses them");
  save.city_products[city]["ammo"] = 13;
  before = frontier::WriteNation(save);
  Check(!frontier::SupplyResidents(save, ids, city, "ammo", 10).ok &&
            before == frontier::WriteNation(save),
        "Ammo top-up is atomic and counts each resident's existing rounds");
  save.city_products[city]["ammo"] = 14;
  Check(frontier::SupplyResidents(save, ids, city, "ammo", 10).ok &&
            save.city_products[city]["ammo"] == 0 &&
            frontier::GetCitizen(save, ids[0])->cargo.ammo == 10 &&
            frontier::GetCitizen(save, ids[1])->cargo.ammo == 10,
        "Only missing consumables move from warehouse to personal cargo");
  for (const std::string item :
       {"pickaxe", "rod", "sonar", "oxygen", "potion", "repair", "campfire"}) {
    save.city_products[city][item] = 100;
    Check(frontier::SupplyResidents(save, ids, city, item, 5).ok,
          "All supported tool and consumable kinds can be issued to a group");
  }
  Check(
      !frontier::SupplyResidents(save, {ids[0], ids[0]}, city, "axe").ok &&
          !frontier::SupplyResidents(save, ids, city, "wood", 10).ok &&
          !frontier::SupplyResidents(save, ids, city, "ammo", 1001).ok,
      "Unknown products, duplicates and excessive target batches are rejected");
  // Kits must roll back even after the staged outfit transfer succeeds.
  save.city_products[city]["outfit:forager"] += 2;
  save.outfit_copies["forager"] += 2;
  save.city_products[city]["axe"] = 0;
  save.inventory.axe = false;
  for (int id : ids) {
    frontier::GetCitizen(save, id)->cargo.axe = false;
  }
  before = frontier::WriteNation(save);
  Check(!frontier::ApplyWorkKit(save, ids, city, 0).ok &&
            before == frontier::WriteNation(save),
        "A missing kit tool rolls back outfits and all warehouse transfers");
  save.city_products[city]["axe"] = 2;
  const auto money = frontier::MoneySupply(save);
  Check(frontier::ApplyWorkKit(save, ids, city, 0).ok &&
            frontier::GetCitizen(save, ids[1])->outfit == "forager" &&
            frontier::MoneySupply(save) == money,
        "Forester kit equips clothing and tools without creating money");
  frontier::WriteSave(directory / "supplies.json", save);
  const auto loaded = frontier::LoadSave(directory / "supplies.json");
  Check(frontier::GetCitizen(loaded, ids[0])->cargo.axe &&
            frontier::GetCitizen(loaded, ids[1])->cargo.ammo == 10,
        "Bulk supplies and kit copies survive save validation/reload");
}
void Production(frontier::Save save, const std::filesystem::path& directory) {
  const int city = save.home_city;
  save.facilities.push_back(
      {city, "workbench", save.player, save.next_entity++});
  const auto facility = save.facilities.back().id;
  auto* worker = frontier::GetCitizen(save, save.controlled_npc);
  worker->workplace = facility;
  worker->practice["workbench"] = 0;
  auto duration = [](const std::string& id) {
    return frontier::CraftDelay(
        *std::find_if(frontier::Recipes().begin(), frontier::Recipes().end(),
                      [&](const auto& recipe) { return recipe.id == id; }));
  };
  double due = save.production_time;
  for (const std::string recipe : {"axe", "pickaxe", "rod"}) {
    due += duration(recipe);
    save.production.push_back(
        {save.next_entity++, facility, city, city, recipe, due, {}, 0});
  }
  const auto first = save.production[0];
  const auto second = save.production[1];
  const auto third = save.production[2];
  save.production_time = first.due / 2;
  const auto money = frontier::MoneySupply(save);
  Check(frontier::PromoteProduction(save, third.id).ok &&
            save.production[0].id == first.id &&
            save.production[0].due == first.due &&
            save.production[1].id == third.id &&
            save.production[2].id == second.id &&
            save.production[1].due == first.due + duration("rod") &&
            save.production[2].due ==
                first.due + duration("rod") + duration("pickaxe") &&
            frontier::MoneySupply(save) == money,
        "Promotion preserves running progress and recomputes full waiting "
        "durations");
  Check(!frontier::PromoteProduction(save, first.id).ok &&
            !frontier::PromoteProduction(save, third.id).ok,
        "The active job is never preempted and an already-next job is not "
        "accelerated");
  frontier::WriteSave(directory / "priority.json", save);
  auto loaded = frontier::LoadSave(directory / "priority.json");
  Check(loaded.production[1].id == third.id &&
            loaded.production[1].due == save.production[1].due,
        "Production order/deadlines persist");
  Check(
      frontier::TickProduction(loaded, first.due - loaded.production_time) == 1,
      "Only the original running job completes at its unchanged deadline");
}
void Construction(frontier::Save save, const std::filesystem::path& directory) {
  save.plots.clear();
  const int city = save.home_city;
  for (const auto& skill : frontier::Skills()) {
    save.skills.insert(skill.id);
  }
  const auto center = frontier::Settlements()[city].pos;
  save.walls.push_back({city, center, center + frontier::Vec{30, 0}, 100});
  save.stocks[city][0] = 8;
  save.stocks[city][1] = 3;
  Check(frontier::RepairWall(save, 0).ok && save.walls[0].hp == 200 &&
            save.stocks[city][0] == 4 && save.stocks[city][1] == 1,
        "Half-damaged wall repairs use rounded proportional materials");
  Check(!frontier::RepairWall(save, 0).ok,
        "Intact walls cannot consume repair materials");
  save.walls[0].hp = 10;
  auto before = frontier::WriteNation(save);
  Check(!frontier::RepairWall(save, 0).ok &&
            before == frontier::WriteNation(save),
        "Insufficient repair materials preserve health and stocks");
  const auto id = save.next_entity++;
  save.plots.push_back({city,
                        2,
                        save.game_time + 180,
                        false,
                        {id, center + frontier::Vec{310, 0},
                         frontier::ResourceKind::kBerry, 0}});
  auto* worker =
      frontier::GetCitizen(save, frontier::FindResidents(save, "").back());
  worker->order.kind = "gather";
  worker->order.good = 2;
  worker->order.phase = "work";
  worker->order.target = id;
  worker->order.progress = 1;
  worker->cargo.berries = 4;
  const auto stock = save.stocks;
  Check(frontier::RemovePlant(save, 0).ok && save.plots.empty() &&
            save.stocks == stock && worker->order.phase == "seek" &&
            worker->order.target == 0 && worker->cargo.berries == 4,
        "Removing a physical planting clears worker targets without refunds or "
        "lost cargo");
  save.plots.push_back({city, 0, save.game_time + 600, false});
  Check(
      frontier::RemovePlant(save, 0).ok && !frontier::RemovePlant(save, 0).ok,
      "Legacy abstract plots can be removed and repeated removal is rejected");
  frontier::WriteSave(directory / "construction.json", save);
  Check(frontier::LoadSave(directory / "construction.json").plots.empty(),
        "Removed plots do not return after reload");
}
void Commissions(frontier::Save save, const std::filesystem::path& directory) {
  const int city = save.home_city;
  save.player = frontier::Settlements()[city].pos + frontier::Vec{55, 55};
  const auto money = frontier::MoneySupply(save);
  for (const std::string product : {"weapon:wood_sword", "outfit:traveler"}) {
    Check(frontier::CommissionEquipment(save, city, product).ok,
          "Owned towns can post both basic equipment commission types");
    const auto id = save.city_tasks.back().id;
    Check(frontier::AcceptCityTask(save, id).ok &&
              !frontier::FinishCityTask(save, id).ok,
          "Equipment projects require acceptance and spare warehouse copies");
    auto& total = product.starts_with("weapon:") ? save.weapon_copies
                                                 : save.outfit_copies;
    const int previous_total = total[product.substr(7)];
    save.city_products[city][product] += 2;
    total[product.substr(7)] += 2;
    const int trust = save.relations[city].opinion;
    Check(frontier::FinishCityTask(save, id).ok &&
              total[product.substr(7)] == previous_total &&
              save.relations[city].opinion == std::min(100, trust + 5) &&
              frontier::MoneySupply(save) == money,
          "Equipment delivery consumes only spare counted copies, grants trust "
          "and conserves money");
    Check(!frontier::FinishCityTask(save, id).ok &&
              !frontier::CommissionEquipment(save, city, product).ok,
          "Completed equipment projects cannot repeat rewards");
  }
  frontier::WriteSave(directory / "commissions.json", save);
  auto loaded = frontier::LoadSave(directory / "commissions.json");
  Check(loaded.city_tasks.back().kind == "equipment" &&
            loaded.city_tasks.back().product == "outfit:traveler" &&
            loaded.city_tasks.back().completed,
        "Commission objectives and counted gear remain compatible on reload");
  auto json =
      nlohmann::json::parse(std::ifstream(directory / "commissions.json"));
  // v16 did not support commission objectives; use an ordinary older task
  // fixture.
  json["version"] = 16;
  for (auto& task : json["nation"]["tasks"]) {
    if (task["kind"] == "equipment") {
      task["kind"] = "project";
    }
    task.erase("product");
  }
  const auto path = directory / "v16.json";
  {
    std::ofstream output(path);
    output << json;
  }
  frontier::testing::ExpectObsoleteSaveRejected(path);
}
void Sonar(frontier::Save save) {
  // North-coast generated settlements form land islands in the open sea.
  bool blocked = false;
  for (const auto& town : frontier::Settlements()) {
    save.player = town.pos + frontier::Vec{-650, 0};
    const auto target = town.pos + frontier::Vec{650, 0};
    const auto a = frontier::TerrainAt(save.player, save.seed);
    const auto b = frontier::TerrainAt(target, save.seed);
    if ((a == frontier::Terrain::kDeep || a == frontier::Terrain::kShallow) &&
        (b == frontier::Terrain::kDeep || b == frontier::Terrain::kShallow)) {
      Check(!frontier::SonarReaches(save, target),
            "Sonar cannot identify water through a land island");
      blocked = true;
      break;
    }
  }
  Check(blocked, "Seed fixture contains an offshore settlement island");
  save.player = {0, -10000};
  save.submerged = true;
  save.inventory.sonar = true;
  save.explored_underwater.clear();
  save.known_deposits.clear();
  save.sonar_ready = 0;
  frontier::World world(save.seed);
  frontier::Chunk chunk;
  chunk.coord = frontier::ChunkAt(save.player);
  chunk.underwater = {{900001, save.player + frontier::Vec{100, 0},
                       frontier::ResourceKind::kCrystal, 0},
                      {900002, save.player + frontier::Vec{120, 0},
                       frontier::ResourceKind::kPearl, 0},
                      {900003, save.player + frontier::Vec{2000, 0},
                       frontier::ResourceKind::kSalvage, 0}};
  save.harvested.insert(900002);
  world.chunks.emplace(chunk.coord, chunk);
  Check(frontier::Sonar(save, &world).ok &&
            save.known_deposits.contains(900001) &&
            !save.known_deposits.contains(900002) &&
            !save.known_deposits.contains(900003) && save.known_goods[8] &&
            save.known_deposits.at(900001).underwater,
        "Sonar identifies loaded visible minerals, excluding harvested and "
        "distant contacts");
  Check(!frontier::Sonar(save, &world).ok,
        "Identification shares the authoritative sonar cooldown");
}
}  // namespace
void BenchmarkSonar(frontier::Save save) {
  save.player = {0, -10000};
  save.submerged = true;
  save.inventory.sonar = true;
  using Clock = std::chrono::steady_clock;
  std::vector<double> samples;
  const auto stop = Clock::now() + std::chrono::seconds(5);
  while (Clock::now() < stop) {
    save.sonar_ready = 0;
    const auto start = Clock::now();
    frontier::Sonar(save);
    samples.push_back(
        std::chrono::duration<double, std::milli>(Clock::now() - start)
            .count());
  }
  std::sort(samples.begin(), samples.end());
  std::cout << "CPU sonar samples=" << samples.size()
            << " p95_ms=" << samples[static_cast<size_t>(samples.size() * .95)]
            << " max_ms=" << samples.back() << '\n';
}
int main(int argc, char** argv) {
  const auto directory =
      std::filesystem::temp_directory_path() /
      ("frontier-workflows-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    auto path = frontier::CreateSaveSlot(directory, "Workflows", 742019);
    const auto save = frontier::LoadSave(path);
    if (argc > 1 && std::string(argv[1]) == "--sonar-benchmark") {
      BenchmarkSonar(save);
    }
    Supply(save, directory);
    Production(save, directory);
    Construction(save, directory);
    Commissions(save, directory);
    Sonar(save);
    std::filesystem::remove_all(directory);
    std::cout << "Group kits, queue priorities, plots/walls, sonar and "
                 "commissions passed\n";
  } catch (const std::exception& error) {
    std::filesystem::remove_all(directory);
    std::cerr << error.what() << '\n';
    return 1;
  }
}
