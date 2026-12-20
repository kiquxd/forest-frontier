#include "strategy.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "alpine.hpp"
#include "careers.hpp"
#include "construction.hpp"
#include "discoveries.hpp"
#include "exchange.hpp"
#include "gameplay.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "politics.hpp"
#include "progress.hpp"
#include "resident_orders.hpp"
#include "settlement_system.hpp"

namespace frontier {
CommandTarget PickCommandTarget(const World& world, const Save& save,
                                Vec position) {
  CommandTarget result;
  result.position = position;
  result.label = "Invalid location";
  if (!std::isfinite(position.x) || !std::isfinite(position.y)) {
    return result;
  }
  result.label = BiomeName(BiomeAt(position, save.seed));
  float nearest = 30;
  for (const auto& resident : save.citizens) {
    if (resident.state != "active" || !OwnsCity(save, resident.city) ||
        resident.underwater || !world.ActiveAt(resident.position)) {
      continue;
    }
    const float distance = Length(resident.position - position);
    if (distance < nearest ||
        (distance == nearest && resident.npc < result.npc)) {
      nearest = distance;
      result.kind = "resident";
      result.npc = resident.npc;
      result.position = resident.position;
      result.city = resident.city;
      result.label = ResidentName(save, resident.npc);
    }
  }
  if (result.npc >= 0) {
    return result;
  }
  nearest = 40;
  for (const auto& [coord, chunk] : world.chunks) {
    for (const auto& enemy : chunk.enemies) {
      const float distance = Length(enemy.pos - position);
      if (distance < nearest && !save.defeated.contains(enemy.id) &&
          world.ActiveAt(enemy.pos) &&
          (!enemy.kind || save.relations[enemy.city].treaty == Treaty::kWar)) {
        nearest = distance;
        result.kind = "enemy";
        result.city = enemy.kind ? enemy.city : -1;
        result.position = enemy.pos;
        result.resource = enemy.id;
        result.label = enemy.kind ? "Hostile guard" : "Wolf";
        result.hit_points = enemy.hp;
      }
    }
  }
  if (result.kind == "enemy") {
    return result;
  }
  for (const auto& b : world.buildings) {
    if (Length(position - b.pos) > 1 || !world.ActiveAt(b.pos)) {
      continue;
    }
    const int city = SurfaceCityAt(save, b.pos);
    if (!OwnsCity(save, city)) {
      break;
    }
    result.city = city;
    result.kind = "building";
    result.position = b.pos;
    result.structure = b.hall               ? "hall"
                       : b.warehouse        ? "warehouse"
                       : b.facility.empty() ? "house"
                                            : b.facility;
    if (const auto* site = ProjectAt(save, b.pos)) {
      if (site->remaining) {
        result.structure = "site";
        result.label = BuildingPlan(site->kind)->name;
        result.turns_left = site->remaining;
        return result;
      }
      if (site->kind == "extension") {
        result.structure = "extended";
      }
    }
    const auto* plan = BuildingPlan(result.structure);
    result.label = plan          ? plan->name
                   : b.hall      ? "Town hall"
                   : b.warehouse ? "Warehouse"
                                 : "Extended house";
    for (const auto& facility : save.facilities) {
      if (Length(facility.position - b.pos) < .1f) {
        result.resource = facility.id;
        result.city = facility.city;
        break;
      }
    }
    return result;
  }
  nearest = 45;
  auto consider = [&](const Resource& resource, bool planted) {
    const float distance = Length(resource.pos - position);
    if (!save.harvested.contains(resource.id) &&
        (distance < nearest ||
         (distance == nearest && resource.id < result.resource))) {
      nearest = distance;
      result.kind = "resource";
      result.position = resource.pos;
      result.resource = resource.id;
      result.planted = planted;
      result.label = GoodName(ResourceGood(resource.kind));
    }
  };
  for (const auto& [coord, chunk] : world.chunks) {
    for (const auto& resource : chunk.resources) {
      consider(resource, false);
    }
  }
  for (const auto& plot : save.plots) {
    if (plot.ready && plot.resource.id &&
        world.chunks.contains(ChunkAt(plot.resource.pos))) {
      consider(plot.resource, true);
    }
  }
  if (result.resource != 0) {
    return result;
  }
  for (int city = 0; city < static_cast<int>(Settlements().size()); ++city) {
    const auto warehouse = Settlements()[city].pos + Vec{55, 55};
    if (Length(position - warehouse) < 110) {
      result.kind = "town";
      result.city = city;
      result.position = warehouse;
      result.label = Settlements()[city].name + " warehouse";
      break;
    }
  }
  return result;
}
std::vector<StateGoal> StateGoals(const Save& s, int city) {
  const auto& stock = s.stocks.at(city);
  const int population = CityPopulation(s, city);
  bool trained = false, studying = false, gathering = false, harvested = false;
  for (const auto& worker : s.citizens) {
    if (worker.city != city || worker.state != "active") {
      continue;
    }
    studying |= worker.lessons && worker.studying == "farming";
    if (!Proficiency(worker, "farming")) {
      continue;
    }
    trained = true;
    harvested |= worker.practice.at("farming") > 0;
    if (worker.order.kind == "gather" && worker.order.good == 2 &&
        !worker.order.exact) {
      gathering = true;
    }
  }
  const bool garden =
      std::any_of(s.plots.begin(), s.plots.end(), [&](const auto& plot) {
        return plot.city == city && plot.good == 2 && plot.resource.id;
      });
  const int contacts =
      std::count_if(s.relations.begin(), s.relations.end(),
                    [](const auto& r) { return r.discovered; });
  const int ships = std::count_if(
      s.ports.begin(), s.ports.end(),
      [&](const auto& p) { return OwnsCity(s, p.city) && p.ship_id != 0; });
  const int discoveries =
      std::count_if(s.registry.entries.begin(), s.registry.entries.end(),
                    [](const auto& entry) { return entry.second.state == 0; });
  return {
      {"Five turns of food", "Towns: approve Food. Keep your Farmer at work.",
       stock[2] + stock[4], std::max(1, FoodDemand(population) * 5)},
      {"Household supplies", "Alternate Timber and Reeds while food is secure.",
       std::min(stock[0], stock[3]), 5},
      {"Learn Gathering", "Knowledge: learn the free Gathering lesson.",
       HasSkill(s, "gathering"), 1},
      {"Train a Farmer",
       studying ? "Keep Balanced on. End turns to finish training."
                : "Production: workbench > Training > Approach > Study Farmer.",
       trained, 1},
      {"First farm harvest",
       !garden     ? "Work: plant berries. Keep Balanced on."
       : gathering ? "Keep Balanced on. Aim for five turns of food."
                   : "Farmer: Work > Gather berries. Keep Balanced on.",
       harvested, 1},
      {"Gather five times",
       "Leave the Farmer gathering. Use another worker for wood.", s.gathered,
       5},
      {"Learn Tools", "Knowledge: learn Craftsmanship, then Tools.",
       HasSkill(s, "tools"), 1},
      {"Craft four items",
       "Production: select a carpenter, choose Approach at the workbench, then "
       "craft.",
       s.crafted, 4},
      {"Expand the town", "Learn Construction, then choose Expand in Growth.",
       CityRadius(s, city) > 350, 1},
      {"Make contact",
       "Explore beyond town with one resident. Keep food in reserve.",
       std::max(0, contacts - 1), 1},
      {"Reach the sea",
       "Gather at ten sites, learn Fishing, catch three fish, learn "
       "Seamanship.",
       HasSkill(s, "sailing"), 1},
      {"Commission a ship",
       "Fleet: build a pier. Produce a hull, then commission it.", ships, 1},
      {"Record a discovery",
       "Explore or survey a deposit. Check the archive with F7.", discoveries,
       1}};
}
std::vector<StrategyObjective> StrategyObjectives(const Save& save) {
  const int towns = std::count(save.owners.begin(), save.owners.end(), 0);
  return {
      {"Owned towns", towns, 3},
      {"Active residents", ActiveResidents(save), 12},
      {"Explicit roads", static_cast<int>(save.roads.size()), 2},
      {"Completed commissions", save.completed_commissions, 5},
      {"Ironworking", save.technologies.contains("ironworking") ? 1 : 0, 1}};
}
int OpeningGoalIndex(const std::vector<StateGoal>& goals) {
  int index = 0;
  while (index + 1 < int(goals.size()) &&
         goals[index].current >= goals[index].target) {
    ++index;
  }
  return index;
}
bool LinkedAlly(const Save& save, int city) {
  return city >= 0 && city < static_cast<int>(save.relations.size()) &&
         OwnsCity(save, save.home_city) && !OwnsCity(save, city) &&
         save.relations[city].discovered &&
         save.relations[city].treaty == Treaty::kAlliance &&
         HasSkill(save, "diplomacy") &&
         MissingSkillPrerequisites(save, "diplomacy").empty() &&
         ConnectedCities(save, save.home_city, city);
}
int LeaguePartners(const Save& save) {
  int partners = 0;
  for (int city = 0; city < static_cast<int>(save.relations.size()); ++city) {
    if (save.relations[city].opinion >= kLeagueTrust &&
        LinkedAlly(save, city)) {
      ++partners;
    }
  }
  return partners;
}
void ResolveStrategyUpkeep(Save& save) {
  if (save.city_morale.size() != save.stocks.size()) {
    save.city_morale.assign(save.stocks.size(), 70);
  }
  for (int city = 0; city < static_cast<int>(save.stocks.size()); ++city) {
    if (!OwnsCity(save, city)) {
      continue;
    }
    if (save.turn_steps && save.cabinets.at(city).plan > CivicPlan::kHold) {
      // The municipal forecast already consumed this town's food and morale.
      continue;
    }
    const int demand = CityPopulation(save, city);
    if (demand == 0) {
      continue;
    }
    const int remaining = ConsumeMeals(save.stocks[city], demand);
    int& morale = save.city_morale[city];
    const int bonus = remaining ? 0 : IssueHouseholdPiece(save, city, demand);
    morale = std::clamp(morale + bonus + (remaining == 0 ? 3 : -10), 0, 100);
    if (remaining > 0) {
      RecordHistory(save, "food_shortage",
                    "Food shortage: " + std::to_string(remaining) +
                        " resident(s) unfed; morale " + std::to_string(morale),
                    city);
    }
  }
  for (int city = 0; city < static_cast<int>(save.relations.size()); ++city) {
    auto& relation = save.relations[city];
    if (relation.opinion >= kLeagueTrust || !LinkedAlly(save, city)) {
      continue;
    }
    ++relation.opinion;
    save.city_opinions[save.home_city][city] = relation.opinion;
    save.city_opinions[city][save.home_city] = relation.opinion;
    if (relation.opinion == kLeagueTrust) {
      RecordHistory(save, "treaty",
                    Settlements()[city].name + " reached League trust", city);
    }
  }
  if (save.charter_victory) {
    return;
  }
  const auto goals = StrategyObjectives(save);
  const bool charter =
      std::all_of(goals.begin(), goals.end(),
                  [](const auto& goal) { return goal.current >= goal.target; });
  // Both routes finish the same campaign. Keep one persisted completion latch.
  if (charter || LeaguePartners(save) >= kLeaguePartners) {
    save.charter_victory = true;
    RecordHistory(save, "victory",
                  charter ? "Frontier Charter victory achieved"
                          : "Frontier League victory achieved");
  }
}
Action ResettleResident(Save& save, int npc, int city) {
  StoreControlled(save);
  auto* resident = GetCitizen(save, npc);
  if (!save.strategy_mode || save.turn_steps > 0 || !resident ||
      resident->state != "active" || !OwnsCity(save, resident->city) ||
      !OwnsCity(save, city) || resident->city == city || resident->underwater ||
      SurfaceCityAt(save, resident->position) != city ||
      Length(resident->position - (Settlements()[city].pos + Vec{55, 55})) >
          90 ||
      CityPopulation(save, city) >= save.housing[city]) {
    return {false,
            "Resident must reach another owned warehouse with free housing"};
  }
  return MoveResident(save, npc, city);
}
Action BeginStrategyTurn(Save& save, World* world, DayRoll roll) {
  if (!save.nation || !save.strategy_mode || save.turn_steps != 0 ||
      save.turn >= 1000000000) {
    return {false, "Finish the current strategy turn first"};
  }
  StoreControlled(save);
  ApplyMandates(save);
  if (RefreshTownDecisions(save) || PendingTown(save) >= 0) {
    return {false,
            "Review the remaining town plans before resolving this turn"};
  }
  const auto committed = CommitCivicOrders(save, world);
  if (!committed.ok) {
    return committed;
  }
  AssignWorkshopShifts(save);
  const auto natives = MakeNpcs();
  for (int city = 0; city < static_cast<int>(save.cabinets.size()); ++city) {
    if (!OwnsCity(save, city)) {
      PlanExchange(save, city);
    }
    auto& office = save.cabinets[city];
    office.day = roll(save, city);
    office.maintenance = MaintenanceDue(save, city);
    office.paid = 0;
    if (!OwnsCity(save, city)) {
      office.workforce = PlanForeignEconomy(save, city, natives).available;
    } else if (office.plan > CivicPlan::kHold) {
      office.workforce = office.approved_terms.available;
    }
  }
  // Charge the same sites as the frozen bill, not sites that finish later
  // during the final simulation step.
  if ((save.turn + 1) % kMaintenancePeriod == 0) {
    for (auto& site : save.facilities) {
      if (WorkshopBilled(save, site)) {
        ++site.charges;
      }
    }
  }
  save.turn_steps = kStrategyTurnSteps;
  return {true, "Resolving resident orders and the economy"};
}
void FinishTurnEconomy(Save& save) {
  if (save.turn_steps != 1) {
    return;
  }
  AdvanceResearch(save);
  FinishLessons(save);
  FinishForeignEconomies(save);
  ResolveStrategyUpkeep(save);
  SettleConditions(save);
  FinishExchange(save);
  AdvancePorts(save);
  AdvanceAlpine(save);
  AdvanceRegistry(save);
  save.turn_steps = 0;
  ++save.turn;
  if (save.turn == kPlanets.at(save.planet).turns) {
    int towns = 0;
    for (int i = 0; i < int(save.owners.size()); ++i) {
      towns += OwnsCity(save, i);
    }
    RecordHistory(
        save, "legend",
        "Campaign milestone · " + std::to_string(save.turn) + " turns · " +
            std::to_string(save.turn / kTurnsPerYear) + " years · towns " +
            std::to_string(towns) + " · explored cells " +
            std::to_string(save.explored.size()) + " · " +
            (save.circumnavigator >= 0
                 ? "first world circuit: " + save.circumnavigation_ship
                 : "world circuit incomplete"),
        save.home_city);
  }
  FinishPolitics(save);
  PlanIndependentWorkshops(save);
  CloseAccounts(save);
  for (auto& office : save.cabinets) {
    office.plan = CivicPlan::kReview;
    office.workforce = 0;
    office.approved_terms = {};
  }
}
bool AdvanceStrategyTurn(World& world, Save& save, Gameplay& game,
                         size_t budget) {
  if (!save.nation || !save.strategy_mode || save.turn_steps <= 0) {
    return true;
  }
  StoreControlled(save);
  world.Integrate();
  if (!game.PrepareOrders(world, save)) {
    return false;
  }
  for (size_t step = 0; step < budget && save.turn_steps > 0; ++step) {
    game.Advance(kStrategyStep);
    world.Tick(kStrategyStep, save, save.game_time);
    game.Tick(world, save, kStrategyStep, save.game_time + kStrategyStep);
    game.Combat(world, save, kStrategyStep);
    TickProduction(save, kStrategyStep);
    StoreControlled(save);
    if (save.turn_steps > 1) {
      AdvanceSailing(save);
      --save.turn_steps;
      continue;
    }
    // Keep the final step open so upkeep and production share the same date.
    FinishConstructionTurn(world, save);
    FinishTurnEconomy(save);
  }
  return true;
}
}  // namespace frontier
