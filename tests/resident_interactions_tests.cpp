#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "adventure.hpp"
#include "nation.hpp"
#include "npc_chat.hpp"
#include "obsolete_save.hpp"
#include "resident_orders.hpp"
#include "save_slots.hpp"
#include "search.hpp"
#include "settlement_system.hpp"
#include "work_scheduler.hpp"

namespace {
void Check(bool ok, const char* message) {
  if (!ok) {
    throw std::runtime_error(message);
  }
}
void ChatContext(const frontier::Save& original) {
  auto save = original;
  save.known_recipes.insert("PRIVATE_WORLD_LABEL");
  auto people = frontier::MakeNpcs();
  const auto before = frontier::WriteNation(save);
  auto prompt = frontier::NpcChatPrompt(people[save.controlled_npc], save);
  std::string step;
  const auto sea = frontier::NpcChatPrompt(people[save.controlled_npc], save,
                                           "What stops us?",
                                           "How do we explore water?", &step);
  Check(step.find("Gathering") != std::string::npos,
        "First missing sailing lesson shown independently of generated prose");
  Check(sea.find("Build pier") != std::string::npos &&
            sea.find("Seamanship") != std::string::npos &&
            sea.find("PRIVATE_WORLD_LABEL") == std::string::npos,
        "Water follow-up retrieves fleet rules and actual progression");
  const auto food =
      frontier::NpcChatPrompt(people[save.controlled_npc], save,
                              "Why is morale falling?", "explore water");
  Check(food.find("hunger costs ten") != std::string::npos &&
            food.find("free_workers") != std::string::npos &&
            food.find("Build pier") == std::string::npos,
        "Advice follows current topic");
  const auto context = nlohmann::json::parse(prompt.substr(prompt.find('{')));
  Check(
      context.at("name") == people[save.controlled_npc].name &&
          context.at("town") == frontier::Settlements()[save.home_city].name &&
          context.contains("profession") && context.contains("introduction"),
      "Chat has the actual resident's authored identity, town and work");
  Check(prompt.find("PRIVATE_WORLD_LABEL") == std::string::npos &&
            !context.contains("inventory") && !context.contains("nation") &&
            !context.contains("player"),
        "Prompt whitelists context rather than serializing the save or files");
  Check(before == frontier::WriteNation(save),
        "Preparing a chat cannot mutate authoritative state");
  for (const auto& npc : people) {
    auto text = frontier::NpcChatPrompt(npc, save);
    Check(text.size() < 8192, "All shipped NPC prompts remain bounded");
  }
}
void ResidentSearch(const frontier::Save& original) {
  auto save = original;
  auto everyone = frontier::FindResidents(save, "");
  Check(
      everyone.size() >= 2 && frontier::FindResidents(save, " \t ") == everyone,
      "Empty and whitespace searches retain all owned residents");
  auto* resident = frontier::GetCitizen(save, everyone.back());
  resident->job = "scholar";
  resident->state = "captive";
  const auto before = frontier::WriteNation(save);
  Check(frontier::FindResidents(save, "SCAPED-NONEXISTENT-NAME").empty(),
        "Unknown search does not silently retain the full list");
  Check(frontier::FindResidents(save, "  SCHOLAR\tCAPTIVE ") ==
            std::vector<int>{resident->npc},
        "Case-insensitive search combines profession and state terms");
  const auto named = frontier::FindResidents(
      save, frontier::ResidentName(save, resident->npc));
  Check(std::find(named.begin(), named.end(), resident->npc) != named.end(),
        "Resident names are searchable without changing stable IDs");
  Check(frontier::FindResidents(save,
                                frontier::Settlements()[save.home_city].name)
                .size() == everyone.size(),
        "Home town names match the same resident rows");
  Check(before == frontier::WriteNation(save),
        "Filtering does not select, assign, ransom or modify residents");
  save.owners[save.home_city] = 1;
  Check(frontier::FindResidents(save, "").empty(),
        "Search never exposes foreign residents as owned controls");
}
void SonarPersistence(frontier::Save save,
                      const std::filesystem::path& folder) {
  const int first = save.controlled_npc;
  const auto residents = frontier::FindResidents(save, "");
  const int second =
      residents.front() == first ? residents.back() : residents.front();
  save.game_time = 100;
  save.inventory.sonar = save.inventory.submarine = true;
  save.submerged = true;
  save.vehicle = 3;
  Check(frontier::Sonar(save).ok && save.sonar_ready == 110,
        "Successful sonar creates a ten-second simulation deadline");
  const auto explored = save.explored_underwater;
  Check(!frontier::Sonar(save).ok && save.sonar_ready == 110 &&
            explored == save.explored_underwater,
        "Repeated direct sonar actions cannot bypass the cooldown");
  const auto path = folder / "sonar.json";
  frontier::WriteSave(path, save);
  auto loaded = frontier::LoadSave(path);
  Check(loaded.sonar_ready == 110 && !frontier::Sonar(loaded).ok,
        "Reload preserves sonar's remaining cooldown without offline credit");
  Check(frontier::SelectResident(loaded, second).ok && loaded.sonar_ready == 0,
        "A different resident retains their own sonar deadline");
  Check(frontier::SelectResident(loaded, first).ok &&
            loaded.sonar_ready == 110 && !frontier::Sonar(loaded).ok,
        "Switching away and back cannot reset the original resident's sonar");
  frontier::TickTowns(loaded, 9.5f);
  Check(!frontier::Sonar(loaded).ok,
        "Cooldown lasts until the authoritative simulation deadline");
  frontier::TickTowns(loaded, .5f);
  Check(frontier::Sonar(loaded).ok && loaded.sonar_ready == 120,
        "Exactly ten simulation seconds allow the next sonar pulse");

  auto json = nlohmann::json::parse(std::ifstream(path));
  json["version"] = 14;
  json.erase("sonar_ready");
  for (auto& row : json["nation"]["residents"]) {
    row.erase("sonar_ready");
  }
  {
    std::ofstream output(path);
    output << json;
  }
  frontier::testing::ExpectObsoleteSaveRejected(path);
  frontier::WriteSave(path, save);
  auto invalid = nlohmann::json::parse(std::ifstream(path));
  invalid["nation"]["residents"][0]["sonar_ready"] = -1;
  {
    std::ofstream output(path);
    output << invalid;
  }
  bool rejected = false;
  try {
    (void)frontier::LoadSave(path);
  } catch (const std::exception&) {
    rejected = true;
  }
  Check(rejected, "Invalid saved sonar deadlines are rejected");
}
void RecycleHistory(frontier::Save save, const std::filesystem::path& folder) {
  const int city = save.home_city;
  const int base = static_cast<int>(frontier::MakeNpcs().size());
  save.travelers.clear();
  for (int i = 0; i < 128; ++i) {
    save.travelers.push_back(
        {base + i, "Visitor " + std::to_string(i), city, false, true});
  }
  const int offered = save.travelers.front().npc;
  save.game_time = 359;
  frontier::TickTowns(save, 1);
  frontier::TickNation(save, 1);
  Check(save.travelers.size() == 128 && !save.travelers.front().declined &&
            save.travelers.front().npc == offered,
        "A full visitor list recycles a declined offer with a stable ID");
  Check(frontier::AcceptTraveler(save, offered).ok,
        "A returning declined visitor can be accepted normally");
  Check(frontier::LoseResident(save, offered, false).ok,
        "A returned immigrant can become a persistent tombstone");
  save.game_time = 719;
  frontier::TickTowns(save, 1);
  frontier::TickNation(save, 1);
  Check(frontier::GetCitizen(save, offered)->state == "dead" &&
            save.travelers.front().accepted && !save.travelers[1].declined,
        "Recycling skips accepted/dead identities and offers another visitor");
  frontier::WriteSave(folder / "visitors.json", save);
  auto restored = frontier::LoadSave(folder / "visitors.json");
  Check(frontier::GetCitizen(restored, offered)->state == "dead",
        "Returned visitor IDs and tombstones survive reload");

  save.city_tasks.clear();
  const uint64_t permanent = save.next_entity++;
  save.city_tasks.push_back({permanent, city, "project", 0, 6, 0, 0, true, true,
                             "recipe:outfit_forager", 0, 0});
  const uint64_t active = save.next_entity++;
  save.treasury[city] -= 9;
  save.city_tasks.push_back({active, city, "trade", 0, 1, 9, 9, true, false, "",
                             0, save.game_time + 600});
  for (int i = 0; i < 2038; ++i) {
    save.city_tasks.push_back(
        {save.next_entity++, city, "trade", 0, 1, 0, 0, true, true, "", 0, 1});
  }
  const auto money = frontier::MoneySupply(save);
  frontier::RefreshCityTasks(save);
  auto retained = [&](uint64_t id) {
    return std::any_of(save.city_tasks.begin(), save.city_tasks.end(),
                       [&](const auto& task) { return task.id == id; });
  };
  Check(save.city_tasks.size() < 1536 && retained(permanent) &&
            retained(active) && frontier::MoneySupply(save) == money,
        "Board recycling preserves unique rewards, active tasks and escrow");
  Check(
      frontier::MatchesSearch("Steel Sword", "  SWORD steel ") &&
          !frontier::MatchesSearch("Steel Sword", "bow"),
      "Warehouse queries match case-insensitive terms without altering goods");
}
void Conquest(frontier::Save save, const std::filesystem::path& folder) {
  int city = save.home_city == 0 ? 1 : 0;
  save.relations[city].discovered = true;
  save.relations[city].treaty = frontier::Treaty::kWar;
  const auto money = frontier::MoneySupply(save);
  const auto stock = save.stocks[city];
  Check(!frontier::CaptureTown(save, city).ok,
        "A distant town cannot be captured through its management panel");
  save.player = frontier::Settlements()[city].pos + frontier::Vec{55, 55};
  Check(!frontier::CaptureTown(save, city).ok,
        "Reaching the hall does not bypass living local guards");
  for (int guard = 0; guard < frontier::kTownGuards; ++guard) {
    uint64_t id = frontier::TownGuardId(city, guard, save.seed);
    Check(id == frontier::ObjectId(city, guard, save.seed ^ 0xbcbcULL),
          "Town guard IDs retain compatibility with existing defeated saves");
    save.defeated.insert(id);
  }
  save.relations[city].treaty = frontier::Treaty::kPeace;
  Check(!frontier::CaptureTown(save, city).ok,
        "Peaceful foreign towns cannot be claimed by force");
  save.relations[city].treaty = frontier::Treaty::kWar;
  Check(
      frontier::CaptureTown(save, city).ok && frontier::OwnsCity(save, city) &&
          frontier::CityPopulation(save, city) > 0 &&
          frontier::MoneySupply(save) == money && save.stocks[city] == stock,
      "Local victory transfers the town and residents without loot or minting");
  const auto count = save.citizens.size();
  Check(!frontier::CaptureTown(save, city).ok && save.citizens.size() == count,
        "Claiming twice cannot duplicate residents or rewards");
  frontier::WriteSave(folder / "conquest.json", save);
  auto restored = frontier::LoadSave(folder / "conquest.json");
  Check(frontier::OwnsCity(restored, city) &&
            frontier::RemainingTownGuards(restored, city) == 0 &&
            frontier::MoneySupply(restored) == money,
        "Captured ownership, defeated guards and the money ledger persist");
}
void ResidentRoutes(frontier::Save save, const std::filesystem::path& folder) {
  const auto residents = frontier::FindResidents(save, "");
  int npc = residents.front() == save.controlled_npc ? residents.back()
                                                     : residents.front();
  auto* resident = frontier::GetCitizen(save, npc);
  const auto centre = frontier::Settlements()[resident->city].pos;
  resident->position = centre + frontier::Vec{24, 24};
  for (int y = -8; y <= 8; ++y) {
    for (int x = -8; x <= 8; ++x) {
      save.explored.insert(
          {frontier::MapCell(centre).x + x, frontier::MapCell(centre).y + y});
    }
  }
  frontier::World world(save.seed);
  auto ready = [&] {
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (world.Pending()) {
      world.Integrate(64);
      Check(std::chrono::steady_clock::now() < deadline,
            "Route terrain timeout");
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    world.buildings.clear();
    for (auto& [coord, chunk] : world.chunks) {
      chunk.resources.clear();
      chunk.enemies.clear();
    }
  };
  world.Request(centre, 1);
  ready();
  resident->order.kind = "gather";
  resident->order.progress = .7f;
  const auto before = frontier::WriteNation(save);
  Check(!frontier::OrderResidentRoute(world, save, npc,
                                      {centre + frontier::Vec{2000, 0}})
                .ok &&
            before == frontier::WriteNation(save),
        "An invalid route is rejected atomically without replacing work");
  const std::vector<frontier::Vec> points{centre + frontier::Vec{120, 24},
                                          centre + frontier::Vec{120, 120}};
  const auto assigned = frontier::OrderResidentRoute(world, save, npc, points);
  Check(assigned.ok, "Assign explicit local resident waypoints");
  frontier::WorkScheduler scheduler;
  auto step = [&](frontier::WorkScheduler& queue) {
    save.game_time += .1;
    queue.Tick(world, save, .1f);
  };
  for (int i = 0; i < 5; ++i) {
    step(scheduler);
  }
  Check(frontier::Length(resident->position -
                         (centre + frontier::Vec{24, 24})) > 10,
        "Residents walk toward route points rather than teleporting");
  frontier::WriteSave(folder / "route.json", save);
  save = frontier::LoadSave(folder / "route.json");
  resident = frontier::GetCitizen(save, npc);
  Check(
      resident->order.kind == "route" && resident->order.waypoints.size() == 2,
      "Explicit route points and current progress survive reload");
  const auto position = resident->position;
  world.Request({10000, -10000}, 1);
  frontier::WorkScheduler resumed;
  for (int i = 0; i < 20; ++i) {
    step(resumed);
  }
  Check(frontier::Length(resident->position - position) < .001f &&
            resumed.LastStep().terrain_chunks == 0,
        "Ordinary resident movement neither loads service terrain nor runs "
        "remotely");
  world.Request(centre, 1);
  ready();
  for (int i = 0; i < 100; ++i) {
    step(resumed);
  }
  Check(resident->order.kind == "idle" &&
            frontier::Length(resident->position - points.back()) < 8,
        "Returning to the active area resumes and finishes the saved route");
  Check(frontier::OrderResidentRoute(world, save, npc, {points.front()}).ok &&
            frontier::CancelResidentOrder(save, npc).ok,
        "Movement routes use the same explicit cancellation as work orders");
}
void BenchmarkChatContext(const frontier::Save& save) {
  using Clock = std::chrono::steady_clock;
  const auto people = frontier::MakeNpcs();
  const auto deadline = Clock::now() + std::chrono::seconds(5);
  std::vector<double> times;
  double total = 0;
  size_t bytes = 0;
  while (Clock::now() < deadline) {
    const auto begin = Clock::now();
    auto prompt =
        frontier::NpcChatPrompt(people[times.size() % people.size()], save);
    double elapsed =
        std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
    bytes += prompt.size();
    times.push_back(elapsed);
    total += elapsed;
  }
  std::sort(times.begin(), times.end());
  std::cout << "CPU chat context construction, 5 seconds: " << times.size()
            << " prompts; mean_ms=" << total / times.size()
            << ", p95_ms=" << times[times.size() * 95 / 100]
            << ", max_ms=" << times.back() << ", bytes=" << bytes << '\n';
}
}  // namespace
int main(int argc, char** argv) {
  const auto folder =
      std::filesystem::temp_directory_path() /
      ("frontier-interactions-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    const auto path = frontier::CreateSaveSlot(folder, "Interactions", 742019);
    auto save = frontier::LoadSave(path);
    if (argc == 2 && std::string(argv[1]) == "--benchmark") {
      BenchmarkChatContext(save);
      std::filesystem::remove_all(folder);
      return 0;
    }
    ChatContext(save);
    ResidentSearch(save);
    SonarPersistence(save, folder);
    RecycleHistory(save, folder);
    Conquest(save, folder);
    ResidentRoutes(save, folder);
    std::filesystem::remove_all(folder);
    std::cout << "NPC context, search, sonar, recycling, conquest and resident "
                 "routes passed\n";
  } catch (const std::exception& error) {
    std::filesystem::remove_all(folder);
    std::cerr << error.what() << '\n';
    return 1;
  }
}
