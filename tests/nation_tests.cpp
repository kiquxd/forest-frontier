#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <thread>

#include "adventure.hpp"
#include "careers.hpp"
#include "conditions.hpp"
#include "construction.hpp"
#include "exchange.hpp"
#include "nation.hpp"
#include "obsolete_save.hpp"
#include "progress.hpp"
#include "save_slots.hpp"
#include "settlement_system.hpp"

namespace {
void Check(bool value, const char* message) {
  if (!value) {
    throw std::runtime_error(message);
  }
}
int Recipe(const std::string& id) {
  for (int i = 0; i < static_cast<int>(frontier::Recipes().size()); ++i) {
    if (frontier::Recipes()[i].id == id) {
      return i;
    }
  }
  throw std::runtime_error("Missing recipe");
}
void Advance(frontier::Save& save, float seconds) {
  frontier::TickTowns(save, seconds);
  frontier::TickNation(save, seconds);
  frontier::TickProduction(save, seconds);
}
bool Construct(frontier::Save& save, int city, const std::string& kind) {
  const auto center = frontier::Settlements()[city].pos;
  frontier::World world(save.seed);
  world.Request(center, 1);
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (world.Pending() && std::chrono::steady_clock::now() < deadline) {
    world.Integrate(32);
    std::this_thread::yield();
  }
  Check(!world.Pending(), "Construction terrain ready");
  world.SyncInfrastructure(save);
  for (int y = -260; y <= 260; y += 16) {
    for (int x = -260; x <= 260; x += 16) {
      save.explored.insert(
          frontier::MapCell(center + frontier::Vec{float(x), float(y)}));
    }
  }
  for (int y = -220; y <= 220; y += 16) {
    for (int x = -220; x <= 220; x += 16) {
      const auto site = center + frontier::Vec{float(x), float(y)};
      if (frontier::StartConstruction(world, save, city, kind, site).ok) {
        for (int i = 0; i < frontier::BuildTurns(kind); ++i) {
          frontier::FinishConstructionTurn(world, save);
        }
        return frontier::FacilityAccess(save, city, kind);
      }
    }
  }
  return false;
}
}  // namespace
int main(int argc, char** argv) {
  auto folder =
      std::filesystem::temp_directory_path() /
      ("frontier-nation-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    auto path = frontier::CreateSaveSlot(folder, "Fresh-state", 742019);
    auto save = frontier::LoadSave(path);
    int home = save.home_city;
    int first = save.controlled_npc;
    int second = save.citizens[1].npc == first ? save.citizens[2].npc
                                               : save.citizens[1].npc;
    Check(
        save.nation && frontier::HasControlled(save) &&
            save.inventory.wood == 0 && save.stocks[home][0] > 0,
        "New campaign controls a resident with city-owned starting resources");
    auto starter = save;
    Check(frontier::TrainSkill(starter, 0).ok,
          "A new state can learn Gathering before crafting any items");
    for (uint64_t id = 90000; id < 90005; ++id) {
      Check(frontier::Harvest(
                starter, {id, starter.player, frontier::ResourceKind::kTree, 0})
                .ok,
            "Five starter gathering sites need no tool");
    }
    Check(frontier::TrainSkill(starter, 2).ok && starter.crafted == 0 &&
              frontier::GetLessonState(starter, 3).ready,
          "Craftsmanship immediately opens Tools without previous crafts");
    if (argc == 3 && std::string(argv[1]) == "--starter-fixture") {
      frontier::WriteSave(argv[2], starter);
    }
    Check(
        frontier::TrainSkill(starter, 3).ok &&
            frontier::QueueProduction(starter, Recipe("axe"), home).ok &&
            frontier::TickProduction(starter, 60) == 1 &&
            starter.city_products[home]["axe"] == 1 && starter.crafted == 1,
        "A first axe is producible at the initial workbench from city stocks");
    Check(frontier::QueueProduction(starter, Recipe("campfire"), home).ok &&
              frontier::TickProduction(starter, 60) == 1 &&
              frontier::GetLessonState(starter, 4).ready,
          "Two accessible starter crafts unlock equipment crafting practice");
    std::ifstream icon_manifest(std::string(FRONTIER_ROOT) +
                                "/assets/ui/icons.json");
    auto icon_ids =
        nlohmann::json::parse(icon_manifest).get<std::set<std::string>>();
    for (int index = 0; index < static_cast<int>(frontier::Recipes().size());
         ++index) {
      const auto status = frontier::CheckProduction(save, index, home);
      for (const auto& requirement : status.requirements) {
        Check(icon_ids.contains(requirement.icon),
              "Every material/skill/building/technology requirement has a PNG "
              "icon");
      }
    }
    auto initial_nation = frontier::WriteNation(save);
    auto locked_production =
        frontier::CheckProduction(save, Recipe("pickaxe"), home);
    Check(!locked_production.missing.empty() &&
              locked_production.requirements.size() >= 4 &&
              frontier::WriteNation(save) == initial_nation,
          "Read-only production quote reports skill/building/resources without "
          "mutation");
    auto fresh_summary = frontier::InventorySummary(save);
    Check(std::none_of(fresh_summary.begin(), fresh_summary.end(),
                       [](const auto& entry) {
                         return entry.icon.starts_with("weapon_");
                       }),
          "Fresh-world summary does not invent unowned weapon copies");
    auto total = frontier::MoneySupply(save);
    Check(total == save.money_supply, "Initial money is fully accounted for");
    save.skills.insert("gathering");
    auto original_position = save.player;
    save.player = save.player + frontier::Vec{10, 15};
    save.inventory.wood = 3;
    save.health = 73;
    Check(frontier::SelectResident(save, second).ok &&
              save.inventory.wood == 0 && save.skills.contains("gathering"),
          "Switching shares state knowledge but not cargo");
    save.inventory.reeds = 2;
    Check(frontier::SelectResident(save, first).ok &&
              save.inventory.wood == 3 && save.inventory.reeds == 0 &&
              save.health == 73 &&
              frontier::Length(save.player - original_position) > 10,
          "Switch back restores exact cargo, health and position");
    save.player = frontier::Settlements()[home].pos + frontier::Vec{110, 110};
    int wood = save.stocks[home][0];
    Check(frontier::TransferGoods(save, home, 0, 3, true).ok &&
              save.stocks[home][0] == wood + 3 && save.inventory.wood == 0,
          "Deposit transfers cargo exactly once");
    Check(!frontier::TransferGoods(save, home, 0, 1, true).ok &&
              frontier::MoneySupply(save) == total,
          "Empty deposit does not create goods or coins");
    for (const auto& skill : frontier::Skills()) {
      save.skills.insert(skill.id);
    }
    save.stocks[home][0] = save.stocks[home][1] = save.stocks[home][2] = 1000;
    Check(!frontier::BuildFacility(save, home, "forge").ok &&
              Construct(save, home, "forge") && !Construct(save, home, "forge"),
          "Small population limits new forges");
    auto poor = save;
    poor.stocks[home][0] = 0;
    auto poor_quote = frontier::CheckProduction(poor, Recipe("sword"), home);
    auto wood_requirement = std::find_if(
        poor_quote.requirements.begin(), poor_quote.requirements.end(),
        [](const auto& r) { return r.icon == "good_0"; });
    Check(
        wood_requirement != poor_quote.requirements.end() &&
            !wood_requirement->met && !poor_quote.missing.empty() &&
            !frontier::QueueProduction(poor, Recipe("sword"), home).ok &&
            poor.production.empty(),
        "Insufficient quantity dims the material and blocks actual production");
    auto ready_quote = frontier::CheckProduction(save, Recipe("sword"), home);
    Check(ready_quote.missing.empty() &&
              std::all_of(ready_quote.requirements.begin(),
                          ready_quote.requirements.end(),
                          [](const auto& r) { return r.met; }),
          "Available production has no missing requirements");
    auto runtime = save;
    Check(frontier::QueueProduction(runtime, Recipe("campfire"), home).ok &&
              frontier::QueueProduction(runtime, Recipe("campfire"), home).ok,
          "Queue two jobs for runtime-clock checks");
    const double frozen_world = runtime.game_time;
    Check(
        frontier::TickProduction(runtime, 30) == 0 &&
            runtime.game_time == frozen_world &&
            frontier::GetProductionProgress(runtime, runtime.production.front())
                    .fraction == .5 &&
            frontier::GetProductionProgress(runtime, runtime.production.back())
                    .ahead == 1,
        "Production advances live while world simulation is paused");
    frontier::WriteSave(folder / "runtime.json", runtime);
    auto runtime_loaded = frontier::LoadSave(folder / "runtime.json");
    Check(runtime_loaded.production_time == runtime.production_time &&
              runtime_loaded.production.front().due ==
                  runtime.production.front().due,
          "Reload preserves exact runtime progress without offline catch-up");
    auto legacy_json =
        nlohmann::json::parse(std::ifstream(folder / "runtime.json"));
    legacy_json["version"] = 9;
    legacy_json["game_time"] = runtime.production_time;
    legacy_json["nation"].erase("production_time");
    {
      std::ofstream out(folder / "v9.json");
      out << legacy_json;
    }
    frontier::testing::ExpectObsoleteSaveRejected(folder / "v9.json");
    Check(
        frontier::CancelProduction(runtime, runtime.production.front().id).ok &&
            frontier::GetProductionProgress(runtime, runtime.production.front())
                    .fraction == 0 &&
            frontier::TickProduction(runtime, 59) == 0 &&
            frontier::TickProduction(runtime, 1) == 1 &&
            runtime.city_products[home]["campfire"] == 1 &&
            runtime.game_time == frozen_world,
        "Canceling half-finished work gives the next job its full duration");
    Check(frontier::TickProduction(runtime, 0) == 0 &&
              frontier::TickProduction(runtime, -1) == 0 &&
              frontier::MoneySupply(runtime) == total,
          "Invalid elapsed intervals cannot create output or change money");
    auto storage_wait = save;
    Check(
        frontier::QueueProduction(storage_wait, Recipe("campfire"), home).ok &&
            frontier::QueueProduction(storage_wait, Recipe("sword"), home).ok,
        "Queue head and follower for storage back-pressure");
    storage_wait.city_products[home]["campfire"] = 1000000;
    Check(frontier::TickProduction(storage_wait, 200) == 0 &&
              storage_wait.production.size() == 2 &&
              frontier::GetProductionProgress(storage_wait,
                                              storage_wait.production.back())
                      .fraction == 0,
          "Full resources block a workshop FIFO without finishing later jobs");
    storage_wait.city_products[home]["campfire"] = 999999;
    Check(frontier::TickProduction(storage_wait, 1) == 1 &&
              storage_wait.production.size() == 1 &&
              frontier::TickProduction(storage_wait, 59) == 1,
          "Clearing space resumes the head once and then its successor");
    auto sparse_frames = save;
    Check(
        frontier::QueueProduction(sparse_frames, Recipe("campfire"), home).ok &&
            frontier::QueueProduction(sparse_frames, Recipe("campfire"), home)
                .ok &&
            frontier::TickProduction(sparse_frames, 120) == 2 &&
            sparse_frames.production.empty(),
        "A delayed inactive-window update accounts for the full elapsed time");
    auto forge = save.facilities.back().id;
    Check(forge > 0 && frontier::MoneySupply(save) == total,
          "Building fees remain in the regional fund");
    Check(frontier::QueueProduction(save, Recipe("sword"), home).ok,
          "Production reserves materials");
    Check(save.inventory.weapons.empty() && save.crafted == 0 &&
              save.production.size() == 1,
          "Queued output is not granted immediately");
    Advance(save, 59);
    Check(save.crafted == 0, "Production cannot finish early");
    Advance(save, 1);
    Check(
        save.crafted == 1 && save.city_products[home]["weapon:wood_sword"] == 1,
        "Completion places output in the city warehouse");
    auto warehouse_summary = frontier::InventorySummary(save);
    Check(std::any_of(warehouse_summary.begin(), warehouse_summary.end(),
                      [](const auto& entry) {
                        return entry.icon == "weapon_wood_sword" &&
                               entry.count == 1;
                      }),
          "Saved-world summary includes stored weapons before withdrawal");
    Check(
        frontier::TransferProduct(save, home, "weapon:wood_sword", false).ok &&
            frontier::EquipWeapon(save, "wood_sword").ok,
        "Resident takes and equips a counted warehouse copy");
    Check(!frontier::TransferProduct(save, home, "weapon:wood_sword", false).ok,
          "Warehouse copy cannot be taken twice");
    Check(frontier::SelectResident(save, second).ok &&
              !frontier::EquipWeapon(save, "wood_sword").ok,
          "Another resident cannot equip someone else's carried weapon");
    Check(frontier::SelectResident(save, first).ok, "Return to first resident");
    auto stock_before = save.stocks[home];
    Check(frontier::QueueProduction(save, Recipe("campfire"), home).ok,
          "Queue a cancellable job");
    auto job = save.production.back().id;
    Check(frontier::CancelProduction(save, job).ok &&
              save.stocks[home] == stock_before &&
              !frontier::CancelProduction(save, job).ok,
          "Cancellation returns reserved inputs once");
    Check(frontier::PlantResource(save, home, 0).ok,
          "Plant a renewable forest plot");
    Advance(save, 600);
    int grown_before = save.stocks[home][0];
    Check(frontier::HarvestPlot(save, save.plots.size() - 1).ok &&
              save.stocks[home][0] == grown_before + 20,
          "Mature trees yield a renewable wood batch");
    Check(!save.travelers.empty() &&
              frontier::AcceptTraveler(save, save.travelers[0].npc).ok,
          "A wanderer can settle with housing and food");
    int newcomer = save.travelers[0].npc;
    auto immigrant_trait = save;
    immigrant_trait.state_trait = "scout";
    Check(frontier::SelectResident(immigrant_trait, newcomer).ok &&
              frontier::PlayerCharacter(immigrant_trait).id == "scout",
          "New arrivals inherit the state's active movement/combat/gathering "
          "modifiers");
    Check(frontier::SelectResident(save, newcomer).ok &&
              frontier::SelectResident(save, first).ok,
          "Newly accepted resident can be directly controlled");
    Check(Construct(save, home, "infirmary"),
          "Build the first medical facility");
    save.health = 40;
    Check(frontier::TreatResident(save, first).ok && save.health == 80 &&
              frontier::MoneySupply(save) == total,
          "Treatment restores health and transfers its fee");
    auto task_it = std::find_if(
        save.city_tasks.begin(), save.city_tasks.end(), [&](const auto& t) {
          return t.city == home && t.reward == "recipe:outfit_forager";
        });
    Check(task_it != save.city_tasks.end(),
          "Fresh town has an introductory city project");
    auto task_id = task_it->id;
    int coins_before = save.coins;
    Check(frontier::AcceptCityTask(save, task_id).ok &&
              frontier::FinishCityTask(save, task_id).ok &&
              save.coins == coins_before &&
              save.known_recipes.contains("outfit_forager"),
          "City project grants state knowledge without coins");
    Check(!frontier::FinishCityTask(save, task_id).ok,
          "City reward cannot be claimed twice");
    int foreign = (home + 1) % static_cast<int>(save.stocks.size());
    save.relations[foreign] = {40, frontier::Treaty::kPeace, true};
    save.stocks[foreign][0] = 0;
    frontier::RefreshCityTasks(save);
    auto trade = std::find_if(
        save.city_tasks.begin(), save.city_tasks.end(),
        [&](const auto& t) { return t.city == foreign && t.kind == "trade"; });
    Check(trade != save.city_tasks.end(),
          "A foreign deficit creates a budgeted trade order");
    auto order_id = trade->id;
    int good = trade->good;
    int quantity = trade->quantity;
    int price = trade->price;
    Check(frontier::AcceptCityTask(save, order_id).ok &&
              frontier::MoneySupply(save) == total,
          "Accepted trade moves payment into escrow");
    Check(!frontier::FinishCityTask(save, order_id).ok,
          "Trade delivery cannot be completed remotely");
    save.player =
        frontier::Settlements()[foreign].pos + frontier::Vec{110, 110};
    frontier::GoodCount(save.inventory, good) = quantity;
    coins_before = save.coins;
    Check(frontier::FinishCityTask(save, order_id).ok &&
              save.coins == coins_before + price &&
              frontier::MoneySupply(save) == total,
          "Delivered goods pay from buyer escrow without minting money");
    save.player = frontier::Settlements()[home].pos + frontier::Vec{110, 110};
    frontier::StoreControlled(save);
    Check(frontier::LoseResident(save, first, true, foreign).ok &&
              !frontier::HasControlled(save),
          "Selected resident can become captive without an avatar respawn");
    Check(frontier::SelectResident(save, second).ok &&
              !frontier::EquipWeapon(save, "wood_sword").ok,
          "Captured gear remains allocated");
    Check(frontier::RansomResident(save, first).ok &&
              frontier::SelectResident(save, first).ok &&
              save.inventory.weapon_id == "wood_sword",
          "Ransom returns the same carried equipment");
    frontier::WriteSave(path, save);
    auto loaded = frontier::LoadSave(path);
    frontier::ConfigureWorld(loaded.seed);
    frontier::InitializeAdventure(loaded);
    Check(loaded.controlled_npc == first &&
              loaded.city_products == save.city_products &&
              loaded.travelers.size() == save.travelers.size() &&
              frontier::MoneySupply(loaded) == total,
          "Latest save roundtrip preserves resident cargo, new arrivals, "
          "warehouses and "
          "money");
    // Advance simulated deadlines directly; these checks never idle in real
    // time.
    auto advanced = loaded;
    advanced.region_fund -= 1000;
    advanced.coins += 1000;
    for (auto& amount : advanced.stocks[home]) {
      amount = 1000;
    }
    advanced.technologies.insert("steelworking");
    const auto forge_site =
        std::find_if(advanced.facilities.begin(), advanced.facilities.end(),
                     [&](const auto& f) { return f.id == forge; });
    Check(forge_site != advanced.facilities.end() &&
              !frontier::QueueProduction(advanced, Recipe("steel"), home, forge)
                   .ok,
          "Knowledge alone cannot operate an unstaffed forge");
    auto* smith = frontier::GetCitizen(advanced, newcomer);
    smith->position = forge_site->position + frontier::Vec{80, 0};
    smith->workplace = forge;
    Check(frontier::Study(advanced, newcomer, forge).ok,
          "Begin local smith apprenticeship");
    frontier::FinishLessons(advanced);
    const auto at_forge = smith->position;
    smith->position = frontier::Settlements()[foreign].pos;
    frontier::FinishLessons(advanced);
    Check(smith->lessons == 1, "Absence pauses training");
    smith->position = at_forge;
    frontier::FinishLessons(advanced);
    Check(frontier::Proficiency(*smith, "forge") == 1 &&
              !frontier::QueueProduction(advanced, Recipe("steel"), home, forge)
                   .ok,
          "Apprentice cannot make steel");
    Check(Construct(advanced, home, "school") &&
              frontier::Study(advanced, newcomer, forge).ok,
          "School allows advanced smith training");
    for (int lesson = 0; lesson < 3; ++lesson) {
      frontier::FinishLessons(advanced);
    }
    Check(frontier::Proficiency(*smith, "forge") == 2,
          "Training unlocks steel");
    auto closed = advanced;
    const auto close = "close:" + std::to_string(forge);
    const auto restart = "restart:" + std::to_string(forge);
    const int bill = frontier::BuildingCost(closed, home);
    const int town_cash = closed.treasury[home];
    Check(frontier::ExchangeOrder(closed, home, close).ok &&
              frontier::BuildingCost(closed, home) == bill - 1 &&
              !frontier::QueueProduction(closed, Recipe("steel"), home, forge)
                   .ok &&
              !frontier::Study(closed, newcomer, forge).ok,
          "Closed forge neither bills nor works");
    Check(frontier::ExchangeOrder(closed, home, restart).ok &&
              !frontier::ExchangeOrder(closed, home, restart).ok &&
              closed.treasury[home] == town_cash - 1 &&
              frontier::MoneySupply(closed) == closed.money_supply &&
              frontier::QueueProduction(closed, Recipe("steel"), home, forge)
                  .ok &&
              !frontier::ExchangeOrder(closed, home, close).ok,
          "Restart is paid once; a queue prevents closure");
    closed.turn_steps = 1;
    frontier::TickProduction(closed, 1);
    frontier::TickProduction(closed, 1);
    const auto active =
        std::find_if(closed.facilities.begin(), closed.facilities.end(),
                     [&](const auto& site) { return site.id == forge; });
    Check(active->shifts == 1,
          "Count a productive turn once, not once per step");
    frontier::TickProduction(
        closed, closed.production.front().due - closed.production_time);
    closed.turn_steps = 0;
    Check(active->completed == 1 &&
              frontier::ExchangeOrder(closed, home, close).ok &&
              frontier::BuildingCost(closed, home) == bill,
          "Closing cannot erase a worked period");
    const auto bench = std::find_if(
        advanced.facilities.begin(), advanced.facilities.end(),
        [&](const auto& f) { return f.city == home && f.kind == "workbench"; });
    auto* carpenter = frontier::GetCitizen(advanced, second);
    carpenter->position = bench->position + frontier::Vec{80, 0};
    carpenter->workplace = bench->id;
    carpenter->job = "idle";
    const auto smelt =
        frontier::QueueProduction(advanced, Recipe("steel"), home, forge);
    Check(smelt.ok, smelt.message.c_str());
    const auto fire =
        frontier::QueueProduction(advanced, Recipe("campfire"), home);
    Check(fire.ok, fire.message.c_str());
    auto steel_due = advanced.production[0].due;
    Check(
        frontier::QueueProduction(advanced, Recipe("steel"), home, forge).ok &&
            advanced.production.back().due > steel_due,
        "A workshop serializes its own jobs");
    Check(advanced.production[1].due < steel_due,
          "Workbench does not wait for a forge's longer job");
    const auto away = smith->position;
    smith->position = frontier::Settlements()[foreign].pos;
    Advance(advanced, 60);
    Check(advanced.production.front().due == steel_due + 60,
          "Absent smith pauses the forge only");
    smith->position = away;
    Check(advanced.city_products[home]["campfire"] == 1 &&
              advanced.production.size() == 2,
          "The independent workbench finishes while the forge remains busy");
    Check(!frontier::ResearchHospital(advanced).ok,
          "Hospital research requires medical knowledge");
    advanced.technologies.insert("medical_care");
    Check(frontier::ResearchHospital(advanced).ok &&
              Construct(advanced, home, "hospital"),
          "Medical knowledge unlocks the hospital upgrade");
    advanced.health = 1;
    Check(frontier::TreatResident(advanced, first).ok && advanced.health == 100,
          "Hospital fully restores a visiting resident");
    auto survey =
        std::find_if(advanced.city_tasks.begin(), advanced.city_tasks.end(),
                     [](const auto& t) { return t.kind == "survey"; });
    auto survey_id = survey->id;
    Check(frontier::AcceptCityTask(advanced, survey_id).ok &&
              !frontier::FinishCityTask(advanced, survey_id).ok &&
              frontier::CancelCityTask(advanced, survey_id).ok,
          "Survey requires new discoveries and can be abandoned");
    frontier::RefreshCityTasks(advanced);
    auto retry = std::find_if(
        advanced.city_tasks.begin(), advanced.city_tasks.end(),
        [](const auto& t) { return t.kind == "survey" && !t.completed; });
    Check(retry != advanced.city_tasks.end(),
          "Abandoning a knowledge project does not permanently block it");
    auto retry_id = retry->id;
    Check(frontier::AcceptCityTask(advanced, retry_id).ok,
          "Accept replacement survey");
    int discovered = 0;
    for (auto& relation : advanced.relations) {
      if (!relation.discovered && discovered < 2) {
        relation.discovered = true;
        ++discovered;
      }
    }
    Check(frontier::FinishCityTask(advanced, retry_id).ok &&
              advanced.technologies.contains("civic_charter") &&
              frontier::MoneySupply(advanced) == total,
          "New discoveries reward shared knowledge without changing money");
    frontier::WriteSave(folder / "advanced.json", advanced);
    auto advanced_loaded = frontier::LoadSave(folder / "advanced.json");
    Check(frontier::Proficiency(
              *frontier::GetCitizen(advanced_loaded, newcomer), "forge") == 2,
          "Smith qualification survives reload");
    Check(advanced_loaded.production.size() == 2 &&
              advanced_loaded.technologies.contains("hospitals"),
          "Pending workshop jobs and hospital progression survive reload");
    auto academy = advanced_loaded;
    ++academy.outfit_copies["forager"];
    ++academy.city_products[home]["outfit:forager"];
    academy.technologies.erase("apprenticeship");
    const auto school = std::find_if(
        academy.facilities.begin(), academy.facilities.end(),
        [&](const auto& f) { return f.city == home && f.kind == "school"; });
    auto* scholar = frontier::GetCitizen(academy, second);
    scholar->workplace = school->id;
    scholar->position = school->position + frontier::Vec{80, 0};
    {
      auto training = academy;
      auto* pupil = frontier::GetCitizen(training, second);
      pupil->practice.erase("geology");
      pupil->practice.erase("mining");
      training.skills.insert({"geology", "mining", "tools", "crafting"});
      training.skills.erase("gathering");
      Check(!frontier::Study(training, second, school->id, "mining").ok &&
                !frontier::Study(training, second, school->id, "climber").ok,
            "Field courses require the full knowledge branch");
      training.skills.insert("gathering");
      auto garden = training;
      garden.skills.insert("construction");
      garden.stocks[home][0] = 16;
      garden.stocks[home][1] = 8;
      garden.stocks[home][3] = 6;
      Check(!frontier::ChooseSkin(garden, second, "farming").ok &&
                frontier::Study(garden, second, school->id, "farming").ok,
            "Study farming");
      frontier::FinishLessons(garden);
      frontier::FinishLessons(garden);
      const auto* farmer = frontier::GetCitizen(garden, second);
      const auto outfit = farmer->outfit;
      const auto clothes = farmer->clothes;
      Check(farmer->skin.empty() &&
                frontier::ChooseSkin(garden, second, "farming").ok &&
                !frontier::ChooseSkin(garden, first, "farming").ok &&
                farmer->outfit == outfit && farmer->clothes == clothes,
            "Graduation unlocks a personal look without reallocating gear");
      Check(!frontier::QuoteGreenhouse(garden, home).ok &&
                !frontier::BuildGreenhouse(garden, home).ok &&
                frontier::Study(garden, second, school->id, "farming").ok,
            "Farmer 1 cannot build a greenhouse");
      for (int i = 0; i < 3; ++i) {
        frontier::FinishLessons(garden);
      }
      garden.turn = 15;
      garden.plots.push_back({home, 2, garden.game_time + 180, false});
      auto outside = garden;
      Check(frontier::QuoteGreenhouse(garden, home).ok &&
                frontier::BuildGreenhouse(garden, home).ok &&
                !frontier::QuoteGreenhouse(garden, home).ok &&
                !frontier::BuildGreenhouse(garden, home).ok &&
                garden.stocks[home][0] == 0 && garden.stocks[home][1] == 0 &&
                garden.stocks[home][3] == 0,
            "Pay once for frost protection");
      frontier::WriteSave(folder / "farm.json", garden);
      garden = frontier::LoadSave(folder / "farm.json");
      Check(frontier::GetCitizen(garden, second)->skin == "farming" &&
                frontier::ChooseSkin(garden, second, "").ok &&
                frontier::GetCitizen(garden, second)->skin.empty(),
            "The chosen look survives reload and can be reset");
      auto forged = frontier::WriteNation(garden);
      auto& model = forged["residents"].at(0);
      model["practice"].erase("climber");
      model["skin"] = "climber";
      auto copy = garden;
      bool blocked = false;
      try {
        frontier::ReadNation(forged, copy);
      } catch (const std::exception& error) {
        blocked = std::string(error.what()).find("personal qualification") !=
                  std::string::npos;
      }
      Check(blocked, "A saved look cannot bypass a missing qualification");
      for (auto* farm : {&garden, &outside}) {
        farm->game_time += 180;
        frontier::TickNation(*farm, 180);
      }
      Check(garden.plots.back().ready && !outside.plots.back().ready &&
                frontier::Proficiency(*frontier::GetCitizen(garden, second),
                                      "farming") == 2,
            "Winter protection and training survive reload");
      outside.game_time += 180;
      frontier::TickNation(outside, 180);
      Check(outside.plots.back().ready,
            "Winter delays crops without killing them");
      auto climbing = training;
      Check(frontier::Study(climbing, second, school->id, "climber").ok,
            "Mountaineer course unavailable");
      frontier::FinishLessons(climbing);
      frontier::FinishLessons(climbing);
      const auto* guide = frontier::GetCitizen(climbing, second);
      Check(frontier::Proficiency(*guide, "climber") == 1 &&
                !frontier::Proficiency(*guide, "geology"),
            "Mountaineering and geological surveys need distinct training");
      Check(frontier::Study(training, second, school->id, "geology").ok,
            "Study geology at the school");
      frontier::WriteSave(folder / "geology.json", training);
      auto resumed = frontier::LoadSave(folder / "geology.json");
      pupil = frontier::GetCitizen(resumed, second);
      const auto desk = pupil->position;
      pupil->position = frontier::Settlements()[foreign].pos;
      const int before = pupil->lessons;
      frontier::FinishLessons(resumed);
      Check(pupil->lessons == before,
            "Remote pupils earn no field qualification");
      pupil->position = desk;
      frontier::FinishLessons(resumed);
      frontier::FinishLessons(resumed);
      Check(frontier::Proficiency(*pupil, "geology") == 1 &&
                !frontier::Proficiency(*pupil, "mining") &&
                frontier::Study(resumed, second, school->id, "mining").ok,
            "Geology does not qualify a miner");
      frontier::FinishLessons(resumed);
      frontier::FinishLessons(resumed);
      Check(frontier::Proficiency(*pupil, "mining") == 1,
            "Separate Miner graduation");
      resumed.skills.insert({"fishing", "sailing"});
      resumed.skills.erase("gathering");
      Check(!frontier::Study(resumed, second, school->id, "docker").ok,
            "Dockworker bypassed Seamanship prerequisites");
      resumed.skills.insert("gathering");
      Check(frontier::Study(resumed, second, school->id, "docker").ok,
            "Dockworker course missing");
      frontier::FinishLessons(resumed);
      frontier::WriteSave(folder / "docker.json", resumed);
      auto port_school = frontier::LoadSave(folder / "docker.json");
      frontier::FinishLessons(port_school);
      Check(frontier::Proficiency(*frontier::GetCitizen(port_school, second),
                                  "docker") == 1,
            "Lost port training on reload");
    }
    Check(!frontier::Research(academy, 0).ok &&
              frontier::Study(academy, second, school->id).ok,
          "School alone cannot research without a trained scholar");
    frontier::FinishLessons(academy);
    frontier::FinishLessons(academy);
    const auto grant = frontier::Research(academy, 0);
    Check(grant.ok, grant.message.c_str());
    Check(!frontier::Research(academy, 0).ok &&
              !academy.technologies.contains("apprenticeship"),
          "Fund one project without an instant discovery");
    scholar->position = frontier::Settlements()[foreign].pos;
    frontier::AdvanceResearch(academy);
    Check(academy.research_left == 6,
          "Unstaffed school cannot advance research");
    scholar->position = school->position + frontier::Vec{80, 0};
    for (int turn = 0; turn < 6; ++turn) {
      frontier::AdvanceResearch(academy);
    }
    Check(academy.technologies.contains("apprenticeship") &&
              scholar->renown >= 5 &&
              frontier::Dedicate(academy, home, second).ok &&
              !frontier::Dedicate(academy, home, second).ok &&
              frontier::MoneySupply(academy) == total,
          "Actual scholar earns a unique dedication and research preserves "
          "money");
    auto reports = frontier::TownReports(save, frontier::MakeNpcs());
    Check(reports[0].residents == frontier::CityPopulation(save, home),
          "Town summaries include accepted wanderers");
    advanced.owners[foreign] = 0;
    advanced.relations[foreign].treaty = frontier::Treaty::kUnion;
    frontier::InitializeAdventure(advanced);
    advanced.stocks[foreign][2] = 100;
    auto relocation = advanced;
    relocation.housing[foreign] =
        frontier::CityPopulation(relocation, foreign) + 1;
    auto* migrant = frontier::GetCitizen(relocation, newcomer);
    migrant->position =
        frontier::Settlements()[foreign].pos + frontier::Vec{55, 55};
    Check(frontier::MoveResident(relocation, newcomer, foreign).ok &&
              migrant->workplace == 0 &&
              frontier::Proficiency(*migrant, "forge") == 2 &&
              migrant->origin == home,
          "Physical relocation keeps the smith's identity and releases the old "
          "post");
    Check(!frontier::MoveResident(advanced, first, foreign).ok,
          "Changing a home town cannot teleport a resident");
    advanced.player =
        frontier::Settlements()[foreign].pos + frontier::Vec{110, 110};
    Check(frontier::MoveResident(advanced, first, foreign).ok &&
              frontier::GetCitizen(advanced, first)->city == foreign,
          "Visiting an owned town permits migration with housing and food");
    Check(!frontier::ShipGoods(advanced, home, foreign, 1, 5).ok,
          "Warehouse shipment requires an explicitly built road");
    advanced.roads.push_back({home,
                              foreign,
                              {frontier::Settlements()[home].pos,
                               frontier::Settlements()[foreign].pos}});
    int destination_stock = advanced.stocks[foreign][1];
    Check(!frontier::ShipGoods(advanced, home, foreign, 1, 5).ok,
          "A road alone cannot dispatch freight without a physical cart");
    // Existing v12 timer shipments keep their original delivery semantics.
    advanced.stocks[home][1] -= 5;
    advanced.shipments.push_back(
        {advanced.next_entity++, home, foreign, 1, 5, advanced.game_time + 30});
    advanced.relations[foreign].treaty = frontier::Treaty::kSuspended;
    Advance(advanced, 1000);
    Check(advanced.stocks[foreign][1] == destination_stock &&
              !advanced.shipments.empty(),
          "Restricted transit prevents scheduled deliveries");
    advanced.relations[foreign].treaty = frontier::Treaty::kUnion;
    Advance(advanced, 1000);
    Check(advanced.stocks[foreign][1] == destination_stock + 5,
          "Peaceful access resumes delivery without duplicating cargo");
    bool specialist_checked = false;
    for (int city = 0; city < static_cast<int>(advanced.stocks.size());
         ++city) {
      const auto& type =
          frontier::GetContent().towns[frontier::Settlements()[city].type];
      if (frontier::OwnsCity(advanced, city)) {
        continue;
      }
      for (int material : type.goods) {
        if (material < 6) {
          continue;
        }
        advanced.relations[city] = {40, frontier::Treaty::kPeace, true};
        advanced.technologies.insert(type.technology);
        const auto before = frontier::WriteNation(advanced);
        Check(!frontier::OrderRareGoods(advanced, city, home, material, 1).ok &&
                  frontier::WriteNation(advanced) == before &&
                  frontier::MoneySupply(advanced) == total,
              "Specialist orders without roads cannot charge a buyer");
        specialist_checked = true;
        break;
      }
      if (specialist_checked) {
        break;
      }
    }
    Check(specialist_checked, "Fresh region contains a rare-goods specialist");
    if (argc == 3 && (std::string(argv[1]) == "--fixture" ||
                      std::string(argv[1]) == "--production-fixture" ||
                      std::string(argv[1]) == "--discovery-fixture")) {
      if (std::string(argv[1]) == "--production-fixture") {
        Check(
            frontier::QueueProduction(loaded, Recipe("campfire"), home).ok &&
                frontier::QueueProduction(loaded, Recipe("campfire"), home).ok,
            "Prepare a near-complete native timer fixture");
        frontier::TickProduction(loaded, 55);
      }
      if (std::string(argv[1]) == "--discovery-fixture") {
        loaded.player =
            frontier::Settlements()[foreign].pos + frontier::Vec{120, 120};
        loaded.explored.erase(
            frontier::MapCell(frontier::Settlements()[foreign].pos));
        for (auto& relation : loaded.relations) {
          relation.discovered = true;
        }
        loaded.relations[foreign].discovered = false;
        frontier::StoreControlled(loaded);
      }
      frontier::WriteSave(argv[2], loaded);
    }
    frontier::LoseResident(save, first, false);
    Check(save.weapon_copies["wood_sword"] == 0 &&
              frontier::GetCitizen(save, first)->state == "dead" &&
              frontier::MoneySupply(save) == total,
          "Death destroys carried gear and keeps state coins in the system");
    auto malformed = frontier::WriteNation(loaded);
    malformed["region_fund"] = loaded.region_fund + 1;
    auto invalid = loaded;
    invalid.production.clear();
    invalid.plots.clear();
    invalid.city_tasks.clear();
    invalid.shipments.clear();
    invalid.travelers.clear();
    bool rejected = false;
    try {
      frontier::ReadNation(malformed, invalid);
    } catch (const std::exception&) {
      rejected = true;
    }
    Check(rejected, "Malformed money ledger is rejected");
    frontier::Save legacy;
    legacy.seed = save.seed;
    frontier::ConfigureWorld(legacy.seed);
    frontier::InitializeCampaign(legacy, false);
    frontier::InitializeAdventure(legacy);
    legacy.skills.insert("gathering");
    legacy.inventory.wood = 7;
    legacy.inventory.weapons.insert("wood_sword");
    legacy.inventory.weapon_id = "wood_sword";
    legacy.weapon_copies["wood_sword"] = 1;
    int legacy_wood = legacy.stocks[legacy.home_city][0];
    frontier::InitializeNation(legacy);
    Check(legacy.skills.contains("gathering") && legacy.inventory.wood == 0 &&
              legacy.stocks[legacy.home_city][0] == legacy_wood + 7 &&
              legacy.inventory.weapon_id == "wood_sword",
          "Legacy migration preserves knowledge, loose goods and equipment");
    frontier::WriteSave(folder / "migrated.json", legacy);
    Check(frontier::LoadSave(folder / "migrated.json").nation,
          "Converted legacy allocations remain valid after reload");
    std::filesystem::remove_all(folder);
    std::cout << "Resident control, warehouses, production, growth, boards, "
                 "captivity and closed money ledger passed\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    std::filesystem::remove_all(folder);
    return 1;
  }
}
