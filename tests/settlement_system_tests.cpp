#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

#include "adventure.hpp"
#include "json.hpp"
#include "obsolete_save.hpp"
#include "settlement_system.hpp"

namespace {
void Check(bool ok, const char* reason) {
  if (!ok) {
    throw std::runtime_error(reason);
  }
}
int RecipeIndex(const std::string& id) {
  for (size_t i = 0; i < frontier::Recipes().size(); ++i) {
    if (frontier::Recipes()[i].id == id) {
      return static_cast<int>(i);
    }
  }
  throw std::runtime_error("Missing recipe");
}
}  // namespace
int main() {
  auto folder =
      std::filesystem::temp_directory_path() /
      ("frontier-settlement-tests-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    frontier::Save save;
    frontier::ConfigureWorld(save.seed);
    frontier::InitializeCampaign(save);
    frontier::InitializeAdventure(save);
    int home = save.home_city;
    {
      frontier::World world(save.seed);
      frontier::Gameplay game;
      game.Explore(save, 800, 600, 1, &world);
      Check(frontier::ExploredAt(save.explored,
                                 frontier::Settlements()[home].pos),
            "Approaching the hall reveals the road endpoint despite foundation "
            "occlusion");
    }
    Check(frontier::FacilityAccess(save, home, "workbench") &&
              !frontier::FacilityAccess(save, home, "school"),
          "Start has a workbench without a school");
    save.skills.insert("crafting");
    save.skills.insert("construction");
    save.inventory.wood = save.inventory.stone = 100000;
    save.coins = 10000;
    int fire = RecipeIndex("campfire");
    Check(frontier::Craft(save, fire).ok, "Craft at a local workbench");
    auto wood = save.inventory.wood;
    auto ready = save.craft_ready_at;
    Check(!frontier::Craft(save, fire).ok && save.inventory.wood == wood &&
              save.craft_ready_at == ready,
          "Cooldown blocks spam without resource loss or extending the timer");
    frontier::TickTowns(save, 59);
    Check(!frontier::Craft(save, fire).ok,
          "Common crafting remains blocked until one full game minute");
    frontier::TickTowns(save, 1);
    Check(frontier::Craft(save, fire).ok,
          "Game time releases cooldown without sleeping");
    Check(frontier::CraftDelay(
              frontier::Recipes()[RecipeIndex("vessel_flagship")]) >
              frontier::CraftDelay(frontier::Recipes()[fire]),
          "Rare crafts take longer");
    Check(frontier::CraftDelay(frontier::Recipes()[fire]) == 60 &&
              frontier::CraftDelay(
                  frontier::Recipes()[RecipeIndex("vessel_flagship")]) == 7200,
          "Craft tiers range from one minute to two hours");
    save.game_time = save.craft_ready_at;
    auto before = save.player;
    save.player = {100000, 100000};
    Check(!frontier::Craft(save, fire).ok,
          "Craft outside town territory is blocked");
    save.player = before;
    Check(frontier::ExpandCity(save, home).ok &&
              frontier::CityRadius(save, home) == 500,
          "Expansion increases territory");
    Check(frontier::BuildFacility(save, home, "school").ok &&
              !frontier::BuildFacility(save, home, "school").ok,
          "Build school once");
    int partner = (home + 1) % static_cast<int>(save.owners.size());
    save.relations[partner] = {40, frontier::Treaty::kPeace, true};
    save.facilities.push_back(
        {partner, "alchemy", frontier::Settlements()[partner].pos});
    Check(!frontier::FacilityAccess(save, home, "alchemy"),
          "Unconnected foreign building is unavailable");
    std::vector<frontier::Vec> route{frontier::Settlements()[home].pos,
                                     {1100, -1100},
                                     frontier::Settlements()[partner].pos};
    save.explored.clear();
    auto quote = frontier::QuoteRoad(save, home, partner, route);
    if (!quote.ok || quote.bridge_tiles == 0) {
      std::cerr << quote.message << " bridges " << quote.bridge_tiles << '\n';
    }
    Check(quote.ok && quote.bridge_tiles > 0 &&
              quote.wood == quote.land_tiles + quote.bridge_tiles * 4,
          "Bridge costs apply even without prior visits");
    save.inventory.wood = 0;
    auto stone = save.inventory.stone;
    Check(!frontier::BuildRoad(save, home, partner, route).ok &&
              save.roads.empty() && save.inventory.stone == stone,
          "Unaffordable complete route is atomic");
    save.inventory.wood = 100000;
    Check(frontier::BuildRoad(save, home, partner, route).ok &&
              save.roads.size() == 1 &&
              frontier::FacilityAccess(save, home, "alchemy"),
          "Complete road shares facilities");
    {
      frontier::World world(save.seed);
      world.buildings.clear();
      auto water = route[1];
      frontier::Chunk chunk;
      chunk.coord = frontier::ChunkAt(water);
      chunk.tiles.resize(256, {0, false, frontier::Terrain::kDeep});
      world.chunks.emplace(chunk.coord, std::move(chunk));
      Check(world.Clear(water, save, 12, false),
            "Bridge permits walking over deep water");
      auto no_road = save;
      no_road.roads.clear();
      Check(!world.Clear(water, no_road, 12, false),
            "Deep water remains blocked without the bridge");
    }
    save.relations[partner].treaty = frontier::Treaty::kSuspended;
    Check(!frontier::FacilityAccess(save, home, "alchemy"),
          "Suspension blocks remote facilities");
    save.coins = 10000;
    int npc = save.citizens.front().npc;
    auto* resident = frontier::GetCitizen(save, npc);
    save.inventory.weapons.insert("wood_sword");
    save.weapon_copies["wood_sword"] = 2;
    resident->weapon = "wood_sword";
    Check(frontier::LoseResident(save, npc, true, partner).ok &&
              frontier::AvailableWeapon(save, "wood_sword") == 1,
          "Captive gear remains allocated");
    Check(!frontier::AssignCitizen(save, npc, "idle", "", "").ok,
          "Captive cannot be reassigned");
    Check(frontier::RansomResident(save, npc).ok &&
              resident->weapon == "wood_sword" && resident->state == "active",
          "Ransom returns the same equipment");
    Check(!frontier::RansomResident(save, npc).ok, "Cannot pay ransom twice");
    Check(frontier::LoseResident(save, npc, false).ok &&
              save.weapon_copies["wood_sword"] == 1 && resident->weapon.empty(),
          "Death destroys assigned weapon only once");
    auto count = save.citizens.size();
    frontier::SyncCitizens(save);
    Check(save.citizens.size() == count && !frontier::ResidentActive(save, npc),
          "Dead resident does not respawn through synchronization");
    save.inventory.weapon_id = "wood_sword";
    frontier::DestroyPlayerWeapon(save);
    Check(save.weapon_copies["wood_sword"] == 0 &&
              save.inventory.weapon_id.empty() &&
              !save.inventory.weapons.contains("wood_sword"),
          "Player death removes equipped weapon without a drop");
    int captured_npc = save.citizens[1].npc;
    auto* absent = frontier::GetCitizen(save, captured_npc);
    absent->health = 1;
    absent->weapon = "wood_sword";
    save.inventory.weapons.insert("wood_sword");
    save.weapon_copies["wood_sword"] = 1;
    Check(frontier::LoseResident(save, captured_npc, true, partner).ok,
          "Reserve equipment for an absent resident");
    save.player = frontier::Settlements()[home].pos;
    std::filesystem::create_directories(folder);
    auto path = folder / "world.json";
    save.craft_ready_at = save.game_time + frontier::kMaxCraftCooldown;
    frontier::WriteSave(path, save);
    auto loaded = frontier::LoadSave(path);
    Check(frontier::CraftWait(loaded) == frontier::kMaxCraftCooldown,
          "Cooldown cannot be bypassed by reload");
    auto previous_timer = save;
    previous_timer.craft_ready_at = previous_timer.game_time + 15;
    auto previous_path = folder / "short-timer.json";
    frontier::WriteSave(previous_path, previous_timer);
    Check(frontier::CraftWait(frontier::LoadSave(previous_path)) == 15,
          "Existing short cooldowns remain readable without resetting "
          "progression");
    Check(loaded.game_time == save.game_time && loaded.roads.size() == 1 &&
              loaded.facilities.size() == save.facilities.size() &&
              frontier::GetCitizen(loaded, npc)->state == "dead",
          "v8 persists time, infrastructure and losses");
    Check(frontier::GetCitizen(loaded, captured_npc)->state == "captive" &&
              frontier::AvailableWeapon(loaded, "wood_sword") == 0,
          "Captive equipment remains reserved after reload");
    nlohmann::json legacy;
    {
      std::ifstream in(path);
      in >> legacy;
    }
    legacy["version"] = 7;
    {
      std::ofstream out(path);
      out << legacy;
    }
    frontier::testing::ExpectObsoleteSaveRejected(path);
    std::filesystem::remove_all(folder);
    std::cout << "Town construction, roads, cooldowns, captivity, tribute and "
                 "v8 migration passed\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    std::filesystem::remove_all(folder);
    return 1;
  }
}
