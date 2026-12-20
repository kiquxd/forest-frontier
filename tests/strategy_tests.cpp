#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "adventure.hpp"
#include "careers.hpp"
#include "construction.hpp"
#include "council.hpp"
#include "exchange.hpp"
#include "json.hpp"
#include "management_actions.hpp"
#include "mine_fixture.hpp"
#include "nation.hpp"
#include "obsolete_save.hpp"
#include "politics.hpp"
#include "progress.hpp"
#include "resident_orders.hpp"
#include "save_slots.hpp"
#include "settlement_system.hpp"
#include "state_queries.hpp"
#include "strategy.hpp"
#include "vessels.hpp"

namespace {
void Check(bool condition, const char* message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}
frontier::DayConditions ClearDay(const frontier::Save&, int) {
  return {};
}
// Reproducible weather tape for comparisons, not the live campaign source.
frontier::DayConditions TestDay(const frontier::Save& save, int city) {
  const auto bits = frontier::Hash(save.seed + save.turn * 10007 + city);
  return frontier::ResolveExposure(bits % 16, (bits & 16) != 0);
}
frontier::Save Initial() {
  frontier::Save save;
  frontier::ConfigureWorld(save.seed);
  frontier::InitializeCampaign(save, true);
  frontier::InitializeAdventure(save);
  frontier::InitializeNation(save);
  save.strategy_mode = true;
  save.player = {90, 90};
  frontier::StoreControlled(save);
  for (int y = -8; y <= 8; ++y) {
    for (int x = -8; x <= 8; ++x) {
      save.explored.insert({x, y});
    }
  }
  return save;
}
void CouncilDecisions(frontier::Save save) {
  using frontier::CouncilRole;
  const int town = save.home_city;
  const int other = (town + 1) % save.relations.size();
  auto advice = [](const std::string& key) {
    return "{\"choice\":\"" + key +
           "\",\"reason\":\"Local "
           "needs\",\"benefit\":\"Stability\",\"risk\":\"Less flexibility\"}";
  };
  const auto supply = frontier::MoneySupply(save);
  const int coins = save.coins;
  auto c = Convene(save, town, CouncilRole::kGovernor);
  Check(!ReadAdvice(c, advice("war")) && !ReadAdvice(c, "{}"),
        "Reject unlisted and malformed proposals");
  Check(ReadAdvice(c, advice("fund")) && save.coins == coins,
        "Advice does not spend money");
  Check(ApproveAdvice(save, c).ok && !ApproveAdvice(save, c).ok &&
            save.coins == coins - 10 && frontier::MoneySupply(save) == supply,
        "Approval transfers once");
  save.relations[other].discovered = true;
  save.relations[other].opinion = 45;
  save.relations[other].treaty = frontier::Treaty::kPeace;
  for (const auto& skill : frontier::Skills()) {
    save.skills.insert(skill.id);
  }
  c = Convene(save, other, CouncilRole::kRuler);
  c.request = "gift";
  Check(ReadAdvice(c, advice("alliance")), "Foreign ruler can counter");
  save.turn++;
  Check(!ApproveAdvice(save, c).ok &&
            save.relations[other].treaty == frontier::Treaty::kPeace,
        "Stale treaty refused");
  c = Convene(save, other, CouncilRole::kRuler);
  Check(ReadAdvice(c, advice("alliance")) && ApproveAdvice(save, c).ok &&
            save.relations[other].treaty == frontier::Treaty::kAlliance,
        "Alliance uses normal diplomacy");
  save.city_tasks.clear();
  save.treasury[other] = 100;
  save.city_tasks.push_back({save.next_entity++, other, "trade", 2, 4, 12});
  const auto before = frontier::MoneySupply(save);
  c = Convene(save, other, CouncilRole::kRuler);
  Check(ReadAdvice(c, advice("trade")), "Trade offer available");
  save.city_tasks.front().id = save.next_entity++;
  Check(!ApproveAdvice(save, c).ok && !save.city_tasks.front().accepted,
        "Cannot retarget identical order");
  c = Convene(save, other, CouncilRole::kRuler);
  Check(ReadAdvice(c, advice("trade")) && ApproveAdvice(save, c).ok &&
            save.city_tasks.front().escrow == 12 &&
            frontier::MoneySupply(save) == before,
        "Trade reserves actual escrow");
  c = Convene(save, other, CouncilRole::kMarshal);
  Check(ReadAdvice(c, advice("war")), "Marshal may suggest breaking alliance");
  save.skills.erase("gathering");
  Check(!ApproveAdvice(save, c).ok &&
            save.relations[other].treaty == frontier::Treaty::kAlliance,
        "Lost ancestor blocks war");
}
void Terrain(frontier::World& world) {
  world.buildings.clear();
  world.chunks.clear();
  for (int y = -2; y <= 2; ++y) {
    for (int x = -2; x <= 2; ++x) {
      frontier::Chunk chunk;
      chunk.coord = {x, y};
      chunk.tiles.assign(frontier::kChunkTiles * frontier::kChunkTiles,
                         {0, false, frontier::Terrain::kForest});
      world.chunks.emplace(chunk.coord, std::move(chunk));
    }
  }
  world.Request({90, 90}, 1);
}
void AdvanceReady(frontier::World& world, frontier::Save& save,
                  frontier::Gameplay& game, size_t budget) {
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(5);
  // The local fixture is ready, but remote claims can request real terrain.
  const int steps = save.turn_steps;
  while (!frontier::AdvanceStrategyTurn(world, save, game, budget)) {
    Check(
        save.turn_steps == steps && std::chrono::steady_clock::now() < deadline,
        "Waiting for service terrain must not spend turn steps or deadlock");
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
}
void Finish(frontier::World& world, frontier::Save& save,
            frontier::Gameplay& game, size_t budget = 8) {
  int calls = 0;
  while (save.turn_steps > 0 && calls++ < 1000) {
    AdvanceReady(world, save, game, budget);
  }
  Check(save.turn_steps == 0, "Turn resolution remains bounded");
}
void Chronicle(frontier::World& world, frontier::Save save,
               const std::filesystem::path& directory) {
  const auto path = directory / "long.json";
  const int town = 1;
  save.relations[town].discovered = false;
  const auto founding =
      frontier::RecordHistory(save, "marker", "Old crown marker", town);
  Check(frontier::SearchCampaignHistory(save, "Old crown marker", -1, -1, -1, 0,
                                        1, true)
            .empty(),
        "Undiscovered history is hidden");
  save.relations[town].discovered = true;
  for (int i = 0; i < 4100; ++i) {
    frontier::RecordHistory(save, "record", "Public record");
  }
  const int former = save.owners[town];
  frontier::ChangeOwner(save, town, 0, "Conquest");
  frontier::SyncCitizens(save);
  auto uninterrupted = save;
  auto run = [&](frontier::Save& campaign, bool reload) {
    frontier::Gameplay game;
    for (int i = 0; i < 100; ++i) {
      frontier::ApproveTowns(campaign, false);
      Check(frontier::BeginStrategyTurn(campaign, nullptr, TestDay).ok,
            "Begin long campaign turn");
      if (reload && i % 19 == 0) {
        AdvanceReady(world, campaign, game, 11);
        frontier::WriteSave(path, campaign);
        campaign = frontier::LoadSave(path);
      }
      Finish(world, campaign, game, 300);
    }
  };
  run(uninterrupted, false);
  Terrain(world);
  run(save, true);
  const auto old =
      frontier::SearchCampaignHistory(save, "Old crown marker", town, former);
  Check(old.size() == 1 && old[0].id == founding && old[0].state == former &&
            frontier::SearchCampaignHistory(save, "dissolution", town, former)
                    .size() == 1,
        "Extinct crown remains addressable after repeated mid-turn reloads");
  const auto resumed = frontier::WriteNation(save);
  const auto baseline = frontier::WriteNation(uninterrupted);
  for (const auto& [key, value] : baseline.items()) {
    if (resumed.at(key) != value) {
      std::cerr << "Diverged after reload: " << key << '\n';
    }
  }
  Check(save.fishing_pressure == uninterrupted.fishing_pressure,
        "Reload changed actual fishing pressure");
  Check(save.turn == 100 &&
            save.history.back().id == uninterrupted.history.back().id &&
            save.stocks == uninterrupted.stocks &&
            save.treasury == uninterrupted.treasury &&
            save.city_morale == uninterrupted.city_morale &&
            resumed == baseline,
        "100 turns with interrupted saves reproduce the uninterrupted economy "
        "and government");
}
void Letters(frontier::Save save, const std::filesystem::path& directory) {
  const int home = save.home_city;
  const int town = 1;
  save.relations[town] = {45, frontier::Treaty::kPeace, true};
  auto rescue = save;
  rescue.turn = 36;
  rescue.region_fund += rescue.treasury[town];
  rescue.treasury[town] = 0;
  rescue.cabinets[town].maintenance = frontier::BuildingCost(rescue, town);
  frontier::FinishPolitics(rescue);
  auto request = [&](const std::string& kind) {
    for (const auto& offer : rescue.dispatches) {
      if (offer.city == town && offer.kind == kind) {
        return offer.id;
      }
    }
    return uint64_t{};
  };
  const int purse = rescue.coins;
  Check(frontier::AnswerDispatch(rescue, request("road"), "accept").ok &&
            rescue.roads.empty() && rescue.coins == purse,
        "Road negotiations never auto-build or charge");
  rescue.turn = 69;
  rescue.cabinets[town].maintenance = 0;
  frontier::FinishPolitics(rescue);
  const auto grant = request("grant");
  Check(grant != 0, "Cash-poor neighbor requests its exact shortfall");
  const auto grant_path = directory / "grant.json";
  frontier::WriteSave(grant_path, rescue);
  rescue = frontier::LoadSave(grant_path);
  ++rescue.treasury[town];
  Check(!frontier::AnswerDispatch(rescue, grant, "accept").ok,
        "Revalidate a grant when the needy town earns money");
  --rescue.treasury[town];
  Check(frontier::AnswerDispatch(rescue, grant, "accept").ok &&
            !frontier::AnswerDispatch(rescue, grant, "accept").ok &&
            rescue.treasury[town] == frontier::BuildingCost(rescue, town) &&
            rescue.coins == purse - rescue.treasury[town] &&
            frontier::MoneySupply(rescue) == rescue.money_supply,
        "A saved grant transfers state coins exactly once");
  save.stocks[home][2] = save.stocks[home][4] = 0;
  save.stocks[town][2] = save.stocks[town][4] = 0;
  save.city_tasks.clear();
  frontier::RefreshCityTasks(save);
  frontier::FinishPolitics(save);
  uint64_t aid = 0, trade = 0, task = 0;
  for (const auto& d : save.dispatches) {
    if (d.kind == "aid" && d.city == home) {
      aid = d.id;
    }
    if (d.kind == "trade" && d.city == town) {
      trade = d.id;
      task = d.task;
    }
  }
  Check(aid && trade && frontier::AnswerDispatch(save, trade, "counter").ok,
        "Local warning and foreign terms arrive without Council");
  const auto path = directory / "offers.json";
  frontier::WriteSave(path, save);
  save = frontier::LoadSave(path);
  const auto money = frontier::MoneySupply(save);
  save.stocks[home][2] = 100;
  Check(!frontier::AnswerDispatch(save, aid, "accept").ok,
        "Recovered town cannot dispatch stale aid");
  auto war = save;
  war.relations[town].treaty = frontier::Treaty::kWar;
  Check(!frontier::AnswerDispatch(war, trade, "accept").ok &&
            frontier::MoneySupply(war) == money,
        "War blocks a pending agreement");
  Check(frontier::AnswerDispatch(save, trade, "accept").ok &&
            !frontier::AnswerDispatch(save, trade, "accept").ok &&
            frontier::CancelCityTask(save, task).ok &&
            save.cabinets[town].broken == 1 &&
            frontier::MoneySupply(save) == money,
        "Saved terms reserve once and default refunds once");
}
void ForeignEconomy(frontier::Save save) {
  const int town = 1;
  const auto natives = frontier::MakeNpcs();
  const auto home_stock = save.stocks[save.home_city];
  save.relations[town].discovered = true;
  save.relations[town].treaty = frontier::Treaty::kPeace;
  save.relations[town].opinion = 40;
  save.stocks[town][0] = 40;
  save.stocks[town][3] = 20;
  save.stocks[town][2] = save.stocks[town][4] = 0;
  save.city_morale[town] = 35;
  const auto total = frontier::MoneySupply(save);
  const auto before = frontier::WriteNation(save);
  const auto plan = frontier::PlanForeignEconomy(save, town, natives);
  Check(
      plan.unfed == 4 && plan.workers == 4 && plan.morale == 25 &&
          frontier::WriteNation(save) == before,
      "Foreign forecast excludes visitors and rulers and cannot feed the town");
  frontier::FinishForeignEconomies(save);
  Check(save.stocks[save.home_city] == home_stock &&
            save.stocks[town][2] > plan.workers &&
            save.city_morale[town] == 25 && save.stocks[town][0] == 39 &&
            save.stocks[town][3] == 19,
        "Hungry neighbors prioritize recovery while consuming local supplies");
  const auto order = std::find_if(
      save.city_tasks.begin(), save.city_tasks.end(), [&](const auto& task) {
        return task.city == town && task.kind == "trade" && task.good == 2 &&
               !task.completed;
      });
  Check(order != save.city_tasks.end() &&
            frontier::AcceptCityTask(save, order->id).ok,
        "Food shortages create funded supply orders");
  const auto id = order->id;
  const int escrow = order->escrow;
  const auto council =
      frontier::Convene(save, town, frontier::CouncilRole::kRuler);
  const auto facts = nlohmann::json::parse(council.facts);
  Check(facts.at("morale") == 25 && facts.at("food") == save.stocks[town][2] &&
            facts.at("people") == 4,
        "Foreign negotiations use the buyer's actual reserves and morale");
  save.stocks[town][4] = 60;
  save.stocks[town][0] = 70;
  save.stocks[town][3] = 40;
  save.turn = 3;
  const int coins = save.treasury[town];
  save.relations[town].treaty = frontier::Treaty::kWar;
  const auto war = frontier::PlanForeignEconomy(save, town, natives);
  Check(war.export_good == -1 && war.stock[0] == 69,
        "Distressed towns suspend fortification to recover");
  save.city_morale[town] = 70;
  const auto supplied = frontier::PlanForeignEconomy(save, town, natives);
  Check(supplied.export_good == -1 && supplied.stock[0] == 67,
        "War uses timber and blocks exports");
  save.relations[town].treaty = frontier::Treaty::kPeace;
  const auto market = frontier::PlanForeignEconomy(save, town, natives);
  frontier::FinishForeignEconomies(save);
  Check(market.proceeds > 0 &&
            save.treasury[town] == coins + market.proceeds - market.overhead &&
            save.stocks[town][market.export_good] ==
                market.stock[market.export_good] - 2 &&
            frontier::MoneySupply(save) == total,
        "Regional market pays from its budget and consumes surplus once");
  Check(escrow > 0 &&
            std::any_of(save.city_tasks.begin(), save.city_tasks.end(),
                        [&](const auto& task) {
                          return task.id == id && task.accepted &&
                                 !task.completed && task.escrow == escrow;
                        }),
        "A recovered buyer honors its accepted contract");
  save.region_fund = 0;
  Check(frontier::PlanForeignEconomy(save, town, natives).export_good == -1,
        "Empty regional budget cannot create export income");
  Check(std::none_of(save.city_tasks.begin(), save.city_tasks.end(),
                     [&](const auto& task) {
                       return task.city == town && task.kind == "trade" &&
                              !task.completed && !task.accepted;
                     }),
        "Covered deficits withdraw unaccepted offers");
  const int port = 2;
  save.stocks[port][2] = save.stocks[port][4] = 0;
  const auto fishing = frontier::PlanForeignEconomy(save, port, natives);
  Check(fishing.stock[4] > 0 && fishing.stock[2] == 0,
        "Coastal workforce replenishes fish instead of berries");
}
void TownDecisions(frontier::Save save,
                   const std::filesystem::path& directory) {
  using frontier::CivicPlan;
  const int home = save.home_city;
  const auto money = frontier::MoneySupply(save);
  const auto before = frontier::WriteNation(save);
  Check(frontier::PendingTown(save) == home &&
            !frontier::BeginStrategyTurn(save).ok &&
            frontier::WriteNation(save) == before,
        "Undecided towns block resolution without charging the player");
  save.relations[1] = {40, frontier::Treaty::kPeace, true};
  const auto independent =
      frontier::PlanForeignEconomy(save, 1, frontier::MakeNpcs());
  frontier::ChangeOwner(save, 1, 0, "Union");
  frontier::SyncCitizens(save);
  const auto joined = frontier::PreviewTown(save, 1, CivicPlan::kBalanced);
  Check(independent.available == joined.available &&
            independent.stock == joined.stock &&
            independent.morale == joined.morale &&
            independent.proceeds == joined.proceeds &&
            independent.overhead == joined.overhead,
        "Switching ownership alone does not change economic output");
  save.stocks[home][2] =
      frontier::FoodDemand(frontier::CityPopulation(save, home));
  save.stocks[home][4] = 0;
  const auto free = frontier::ForecastMeals(save, home).available;
  Check(
      frontier::DecideTown(save, home, CivicPlan::kFood).ok &&
          frontier::OrderResident(save, save.controlled_npc, "gather", 2).ok &&
          frontier::PendingTown(save) == home,
      "A changed crew reopens the approved town plan");
  frontier::ApproveTowns(save, false);
  const auto shared = frontier::ForecastMeals(save, home);
  Check(shared.relief < 0 && shared.stalled < 0,
        "Keep active food gatherers at work");
  {
    auto stressed = save;
    auto* worker = frontier::GetCitizen(stressed, stressed.controlled_npc);
    worker->order.good = 0;
    const int reserve = 3 * frontier::FoodDemand(shared.workers);
    stressed.stocks[home][2] = reserve;
    Check(frontier::ForecastMeals(stressed, home).relief < 0,
          "Three turns of food is not a crisis");
    --stressed.stocks[home][2];
    Check(frontier::ForecastMeals(stressed, home).relief == worker->npc,
          "Name the busy worker under three turns");
    worker->order.status = frontier::kNoReachableResource;
    const auto hint = frontier::ForecastMeals(stressed, home);
    Check(hint.stalled == worker->npc && hint.available == shared.available &&
              worker->order.kind == "gather" &&
              stressed.stocks[home][2] == reserve - 1,
          "Stall advice does not cancel orders or consume food");
    worker->order.phase = "deliver";
    Check(frontier::ForecastMeals(stressed, home).relief < 0,
          "Never suggest stopping a delivery");
    stressed.stocks[home][2] = 10 * reserve;
    for (auto& c : stressed.citizens) {
      if (c.city == home && c.state == "active") {
        c.order.kind = "gather";
      }
    }
    Check(frontier::ForecastMeals(stressed, home).short_staffed,
          "A large reserve must not hide a missing municipal workforce");
    Check(frontier::DecideTown(stressed, home, frontier::CivicPlan::kHold).ok &&
              !frontier::ForecastMeals(stressed, home).short_staffed,
          "Explicit Hold is not a staffing shortage");
  }
  Check(save.cabinets[home].plan > CivicPlan::kHold &&
            shared.available == free - 1 && shared.harvest > 0 &&
            save.cabinets[1].plan != CivicPlan::kReview,
        "Bulk approval uses remaining workers alongside personal orders");
  auto cancelled = save;
  Check(frontier::CancelResidentOrder(cancelled, save.controlled_npc).ok &&
            frontier::PendingTown(cancelled) == home &&
            cancelled.cabinets[1].plan == save.cabinets[1].plan &&
            frontier::ForecastMeals(cancelled, home).available == free,
        "Cancellation returns one worker and reopens only the affected town");
  Check(frontier::DecideTown(cancelled, home, CivicPlan::kHold).ok &&
            frontier::OrderResident(cancelled, save.controlled_npc, "gather", 2)
                .ok &&
            cancelled.cabinets[home].plan == CivicPlan::kHold &&
            frontier::ForecastMeals(cancelled, home).harvest == 0,
        "Explicit Keep orders remains in force");
  Check(frontier::DecideTown(save, 1, CivicPlan::kReeds).ok &&
            !frontier::DecideTown(save, 2, CivicPlan::kFood).ok,
        "Edit an owned town only");
  const auto quote = frontier::PreviewTown(save, 1, CivicPlan::kReeds);
  ++save.stocks[1][0];
  Check(
      !frontier::BeginStrategyTurn(save).ok && frontier::PendingTown(save) == 1,
      "Stale stock forecast needs a fresh decision");
  --save.stocks[1][0];
  Check(frontier::SetTownRestrictions(save, 1, false, 0).ok &&
            frontier::DecideTown(save, 1, CivicPlan::kReeds).ok,
        "Protect timber and prohibit investment");
  Check(frontier::BeginStrategyTurn(save, nullptr, ClearDay).ok &&
            !frontier::DecideTown(save, 1, CivicPlan::kHold).ok,
        "Committed plans are locked");
  const auto path = directory / "decisions.json";
  frontier::WriteSave(path, save);
  save = frontier::LoadSave(path);
  Check(save.cabinets[1].plan == CivicPlan::kReeds &&
            !save.cabinets[1].allow_mill &&
            save.cabinets[1].protected_good == 0,
        "Committed plan and restrictions survive a reload");
  save.turn_steps = 1;
  frontier::FinishTurnEconomy(save);
  frontier::FinishTurnEconomy(save);
  Check(save.stocks[home][2] + save.stocks[home][4] == shared.harvest &&
            frontier::GetCitizen(save, save.controlled_npc)->order.kind ==
                "gather",
        "After reload the remaining crew harvests once without cancelling the "
        "order");
  Check(frontier::PendingTown(save) == home && save.stocks[1] == quote.stock &&
            frontier::MoneySupply(save) == money,
        "Reload preserves an edited plan and applies food exactly once");
  const auto stock = save.stocks[home];
  save.game_time = 120;
  frontier::TickNation(save, 30);
  Check(save.stocks[home] == stock,
        "No second automatic sale outside municipal approval");
  save.stocks[1][10] = 0;
  const auto shortage = frontier::MarketPrice(save, 1, 10, true);
  save.stocks[1][10] = 40;
  Check(frontier::MarketPrice(save, 1, 10, true) < shortage,
        "Scarcity raises the ask");
}
void MunicipalProjects(frontier::Save save,
                       const std::filesystem::path& directory) {
  using frontier::Authority;
  const int city = save.home_city;
  const auto& bench = *std::find_if(
      save.facilities.begin(), save.facilities.end(),
      [&](const auto& f) { return f.city == city && f.kind == "workbench"; });
  save.player = bench.position;
  frontier::StoreControlled(save);
  save.stocks[city].fill(40);
  for (auto& c : save.citizens) {
    c.workplace = c.npc == save.controlled_npc ? bench.id : 0;
  }
  auto rules = save.cabinets[city].rules;
  rules.recipe = "specialty_village";
  rules.until[static_cast<int>(Authority::kLabor)] = 1;
  Check(frontier::SetDirectives(save, city, rules).ok &&
            !frontier::Delegated(save, city) &&
            !frontier::BeginStrategyTurn(save).ok,
        "Labor mandate alone cannot reserve a workshop");
  rules.until[static_cast<int>(Authority::kWorkshop)] = 1;
  const auto money = frontier::MoneySupply(save);
  Check(frontier::SetDirectives(save, city, rules).ok &&
            frontier::Delegated(save, city) &&
            frontier::BeginStrategyTurn(save, nullptr, ClearDay).ok,
        "Covered plan can begin without a prompt");
  const auto terms = save.cabinets[city].approved_terms;
  Check(terms.order.artisan == save.controlled_npc &&
            std::find(terms.crew.begin(), terms.crew.end(),
                      save.controlled_npc) == terms.crew.end() &&
            save.production.size() == 1 && save.stocks[city][0] == 36,
        "Only the named craft worker reserves the inputs");
  const auto path = directory / "mandate.json";
  frontier::WriteSave(path, save);
  save = frontier::LoadSave(path);
  Check(save.cabinets[city].approved_terms == terms,
        "Approved roster and reservation survive reload");
  save.stocks[city][1] += 4;
  save.turn_steps = 1;
  frontier::FinishTurnEconomy(save);
  const auto& office = save.cabinets[city];
  Check(!frontier::Delegated(save, city) &&
            !frontier::BeginStrategyTurn(save).ok &&
            office.report.find("0/4") != std::string::npos &&
            frontier::MoneySupply(save) == money,
        "Expiry returns review to player and reports unplanned stock changes");
  const int treasurer = office.advisers[0].npc;
  Check(treasurer >= 0 && office.advisers[1].npc >= 0 &&
            treasurer != office.advisers[1].npc,
        "Active local residents hold distinct offices");
  Check(frontier::StaffOffice(save, city, 0, -1).ok, "Dismiss treasurer");
  frontier::FinishPolitics(save);
  Check(office.advisers[0].npc == -1 &&
            frontier::StaffOffice(save, city, 0, treasurer).ok,
        "Deliberate vacancy persists until appointment");
  rules.until.fill(save.turn + 5);
  Check(frontier::SetDirectives(save, city, rules).ok &&
            frontier::AppointGovernor(save, city, treasurer).ok &&
            office.rules.until[0] == 0 && office.advisers[0].npc == -1,
        "Promotion vacates previous office and cancels mandates");
  frontier::GetCitizen(save, treasurer)->state = "dead";
  frontier::FinishPolitics(save);
  Check(office.governor >= 0 && office.governor != treasurer,
        "Death triggers succession");
  save.stocks[1][2] = save.stocks[1][4] = 0;
  frontier::UpdateObjective(save, 1);
  Check(save.cabinets[1].objective == "Food security",
        "A food crisis interrupts long term investment");
  save.stocks[1].fill(40);
  frontier::UpdateObjective(save, 1);
  Check(save.cabinets[1].objective == "Food security",
        "Ruler retains the objective across a good harvest");
}
void RegionalCraft(frontier::Save save,
                   const std::filesystem::path& directory) {
  const int home = save.home_city;
  const auto* local = frontier::Specialty("specialty:village");
  Check(local && frontier::RequiredLevel(*local) == 1 &&
            frontier::RequiredLevel(
                *frontier::Specialty("specialty:ancients")) == 3,
        "Regional recipes scale from apprentices to masters");
  const int index = static_cast<int>(local - frontier::Recipes().data());
  const auto& bench = *std::find_if(
      save.facilities.begin(), save.facilities.end(), [&](const auto& site) {
        return site.city == home && site.kind == "workbench";
      });
  save.player = bench.position;
  frontier::StoreControlled(save);
  save.stocks[home].fill(30);
  for (auto& c : save.citizens) {
    c.workplace = 0;
  }
  Check(!frontier::QueueProduction(save, index, home).ok,
        "No automatic regional output without a local artisan");
  auto* worker = frontier::GetCitizen(save, save.controlled_npc);
  worker->workplace = bench.id;
  {
    auto shared = save;
    for (auto& c : shared.citizens) {
      if (c.city == home && c.state == "active") {
        c.workplace = bench.id;
        c.position = bench.position;
        c.practice["workbench"] = 0;
      }
    }
    auto crew = [&] {
      return frontier::PreviewTown(shared, home, frontier::CivicPlan::kFood)
          .crew;
    };
    const auto everyone = crew();
    const int artisan = frontier::CheckProduction(shared, index, home).artisan;
    Check(everyone.size() > 1 && artisan >= 0 &&
              frontier::QueueProduction(shared, index, home).ok &&
              shared.production.back().artisan == artisan,
          "Manual orders bind the quoted artisan immediately");
    auto expected = everyone;
    std::erase(expected, artisan);
    Check(crew() == expected && expected.size() + 1 == everyone.size(),
          "Other residents assigned to the same bench can harvest");
    frontier::ApproveTowns(shared, false);
    Check(frontier::OrderResident(shared, artisan, "gather", 0).ok &&
              frontier::PendingTown(shared) == home,
          "Reassigning the artisan reopens the changed municipal crew");
    const auto substitute =
        frontier::WorkshopArtisan(shared, shared.production.front());
    Check(substitute >= 0 && substitute != artisan,
          "Find a qualified replacement");
    std::erase(expected, substitute);
    Check(crew() == expected, "The replacement cannot also harvest");
    auto cancelled = shared;
    Check(frontier::CancelProduction(cancelled, cancelled.production.front().id)
                  .ok &&
              frontier::PreviewTown(cancelled, home, frontier::CivicPlan::kFood)
                          .crew.size() +
                      1 ==
                  everyone.size(),
          "Cancellation releases the substitute but not the personal worker");
    frontier::ApproveTowns(shared, false);
    Check(frontier::BeginStrategyTurn(shared, nullptr, ClearDay).ok &&
              shared.production.front().artisan == substitute &&
              shared.cabinets[home].approved_terms.crew == expected,
          "Commit the same worker and municipal crew as the forecast");
    const auto path = directory / "shift.json";
    frontier::WriteSave(path, shared);
    shared = frontier::LoadSave(path);
    Check(shared.production.front().artisan == substitute &&
              frontier::TickProduction(shared, 60) == 1 &&
              frontier::GetCitizen(shared, substitute)
                      ->practice.at("workbench") == 1,
          "Only the named replacement gets practice after reload");
  }
  Check(frontier::QueueProduction(save, index, home).ok &&
            save.stocks[home][0] == 26 && save.stocks[home][3] == 28,
        "Local specialty reserves town materials");
  const auto path = directory / "specialty.json";
  frontier::WriteSave(path, save);
  save = frontier::LoadSave(path);
  save.player.x += 200;
  Check(frontier::TickProduction(save, 60) == 0,
        "Absent artisan pauses the regional queue");
  save.player.x -= 200;
  Check(frontier::TickProduction(save, 60) == 1 &&
            save.city_products[home].at(local->result) == 2,
        "Staffed production adds exactly one warehouse piece");
  const auto* foreign = frontier::Specialty("specialty:academy");
  const auto status = frontier::CheckProduction(
      save, static_cast<int>(foreign - frontier::Recipes().data()), home);
  Check(std::any_of(status.missing.begin(), status.missing.end(),
                    [](const auto& reason) {
                      return reason.starts_with("Regional workshop:");
                    }),
        "An imported tradition cannot be crafted in an unrelated town");
}
void IndependentCraft(frontier::Save save,
                      const std::filesystem::path& directory) {
  auto guilds = save;
  guilds.turn = 4;
  for (int town = 1; town <= 8; ++town) {
    guilds.relations[town].treaty = frontier::Treaty::kPeace;
    guilds.stocks[town].fill(40);
  }
  frontier::PlanIndependentWorkshops(guilds);
  for (int town = 1; town <= 8; ++town) {
    const auto quote = frontier::InspectLocalCraft(guilds, town);
    Check(quote.job && quote.artisan &&
              quote.job->materials == quote.recipe->cost &&
              frontier::Proficiency(*quote.artisan, quote.recipe->workshop) >=
                  frontier::RequiredLevel(*quote.recipe),
          "All eight traditions need their qualified local teacher and actual "
          "inputs");
  }
  const int city = 2;
  save.relations[city] = {-5, frontier::Treaty::kPeace, false};
  save.turn = 4;
  save.stocks[city].fill(40);
  const auto initial = frontier::InspectLocalCraft(save, city);
  Check(initial.ready && initial.artisan && initial.recipe->origin == "port",
        "Local shipwright can make a tide clock before discovery");
  const int npc = initial.artisan->npc;
  const int crafted = save.crafted;
  const auto money = frontier::MoneySupply(save);
  frontier::PlanIndependentWorkshops(save);
  frontier::PlanIndependentWorkshops(save);
  const auto queued = frontier::InspectLocalCraft(save, city);
  Check(queued.job && queued.job->artisan == npc &&
            save.stocks[city][7] == 38 && save.stocks[city][0] == 37 &&
            !frontier::CancelProduction(save, queued.job->id).ok,
        "Independent order reserves materials once and cannot be cancelled by "
        "player");
  const auto labor =
      frontier::PlanForeignEconomy(save, city, frontier::MakeNpcs());
  Check(labor.available == labor.workers - 1,
        "A named artisan cannot also harvest");
  frontier::ApproveTowns(save, true);
  Check(frontier::BeginStrategyTurn(save, nullptr, ClearDay).ok,
        "Begin artisan shift");
  auto outage = save;
  outage.cabinets[city].day = {frontier::Hazard::kBreakdown, true};
  frontier::TickProduction(outage, 300);
  const auto paused = frontier::InspectLocalCraft(outage, city);
  Check(paused.stock == 1 && paused.job &&
            std::abs(paused.job->due - outage.production_time - 300) < .001,
        "Breakdown preserves unfinished jobs, materials and remaining time");
  frontier::TickProduction(save, 30);
  const auto path = directory / "guild.json";
  frontier::WriteSave(path, save);
  save = frontier::LoadSave(path);
  auto master =
      std::find_if(save.local_artisans.begin(), save.local_artisans.end(),
                   [&](const auto& c) { return c.npc == npc; });
  Check(master != save.local_artisans.end(), "Saved local teacher exists");
  const auto station = master->position;
  master->position.x += 300;
  frontier::TickProduction(save, 300);
  master->position = station;
  frontier::TickProduction(save, 269);
  Check(frontier::InspectLocalCraft(save, city).stock == 1,
        "Work pauses off site and preserves remaining time across reload");
  frontier::TickProduction(save, 1);
  Check(frontier::InspectLocalCraft(save, city).stock == 2 &&
            save.crafted == crafted && master->practice.at("shipyard") == 1 &&
            frontier::MoneySupply(save) == money,
        "Only the local guild receives the piece and practice");
  save.turn_steps = 0;
  save.city_products[city]["specialty:port"] = 0;
  save.stocks[city][7] = 0;
  frontier::PlanIndependentWorkshops(save);
  Check(frontier::InspectLocalCraft(save, city).missing == 7,
        "No replacement from missing copper");
  save.stocks[city][7] = 2;
  frontier::PlanIndependentWorkshops(save);
  frontier::ChangeOwner(save, city, 0, "Union");
  frontier::SyncCitizens(save);
  const auto* joined = frontier::GetCitizen(save, npc);
  Check(joined && joined->practice.at("shipyard") == 1 &&
            frontier::Length(joined->position - station) < .1f,
        "Joining retains the teacher and workshop");
  frontier::TickProduction(save, 300);
  Check(save.city_products[city].at("specialty:port") == 1 &&
            save.stocks[city][7] == 0,
        "An annexed order finishes once with its original inputs");
}
void Conditions(frontier::Save save, const std::filesystem::path& directory) {
  using frontier::Hazard;
  const int home = save.home_city;
  const auto spring = frontier::TownClimate(save, home);
  for (const auto& planet : frontier::kPlanets) {
    Check(frontier::CalendarYear(planet.turns - 1) == planet.turns / 20 &&
              frontier::CalendarDay(planet.turns) == 1,
          "Campaign calendar drift");
  }
  for (int turn = 0; turn < 40; ++turn) {
    save.turn = turn;
    const int t = turn % 20;
    Check(frontier::TownClimate(save, home).season == (t < 5    ? "Spring"
                                                       : t < 10 ? "Summer"
                                                       : t < 15 ? "Autumn"
                                                                : "Winter") &&
              frontier::CalendarDay(turn) == 1 + 18 * t,
          "Wrong seasonal boundary");
  }
  save.turn = 15;
  Check(frontier::TownClimate(save, home).food < spring.food,
        "Winter reduces local capacity");
  save.turn = 35;
  auto service = save;
  for (auto& worker : service.citizens) {
    if (worker.city == home) {
      worker.position = frontier::Settlements()[home].pos;
    }
  }
  service.player = frontier::Settlements()[home].pos;
  auto& warehouse = service.stocks[home];
  warehouse[0] = 80;
  warehouse[3] = 60;
  warehouse[2] = 80;
  auto& office = service.cabinets[home];
  office.allow_exports = false;
  office.allow_mill = false;
  office.rules.product_target = 0;
  office.rules.expand_housing = false;
  auto trading = service;
  trading.cabinets[home].allow_exports = true;
  Check(!frontier::PreviewTown(trading, home, frontier::CivicPlan::kBalanced)
             .repairs,
        "Solvent exporters keep materials for trade");
  trading.treasury[home] = 1;
  Check(frontier::PreviewTown(trading, home, frontier::CivicPlan::kBalanced)
                .repairs > 0,
        "Exporters facing a shortfall can use spare pairs");
  const auto forecast =
      frontier::PreviewTown(service, home, frontier::CivicPlan::kBalanced);
  Check(forecast.repairs > 0 && forecast.repairs * 2 <= forecast.available,
        "Release spare pairs on a billing turn");
  Check(frontier::DecideTown(service, home, frontier::CivicPlan::kBalanced).ok,
        "Approve the repair quote");
  frontier::ApproveTowns(service, false);
  Check(frontier::BeginStrategyTurn(
            service, nullptr,
            [](const auto&, int) { return frontier::DayConditions{}; })
            .ok,
        "Commit local repairs");
  const int due = office.maintenance;
  service.turn_steps = 1;
  frontier::FinishTurnEconomy(service);
  const auto& statement = service.exchange.accounts[home].latest;
  Check(statement.repairs == forecast.repairs &&
            statement.billed == due - forecast.repairs &&
            warehouse[0] == forecast.stock[0] &&
            warehouse[3] == forecast.stock[3] &&
            frontier::MoneySupply(service) == service.money_supply,
        "Work and supplies settle against one bill");
  const auto report_path = directory / "period.json";
  frontier::WriteSave(report_path, service);
  const auto restored = frontier::LoadSave(report_path);
  Check(restored.exchange.accounts[home].latest.repairs == statement.repairs &&
            restored.exchange.accounts[home].latest.cash == statement.cash,
        "Keep closed statements across reload");
  save.stocks[home][2] = 10;
  save.stocks[home][4] = 0;
  // The first upkeep bill falls in winter. Half a turn of growth is
  // enough to ripen this crop unless the failure stops growth entirely.
  save.plots.push_back({home, 2, save.game_time + 15, false});
  const auto balance = frontier::MoneySupply(save);
  const auto upkeep = frontier::BuildingCost(save, home);
  for (int city = 0; city < static_cast<int>(save.stocks.size()); ++city) {
    Check(frontier::BuildingCost(save, city) ==
              9 + frontier::Settlements()[city].rarity,
          "Equal size towns start with equal upkeep regardless of ownership");
  }
  auto expanded = save;
  expanded.facilities.push_back(
      {home, "school", {}, expanded.next_entity++, true});
  Check(frontier::BuildingCost(expanded, home) == upkeep + 1,
        "New facilities cost extra outside the founding district");
  const auto treasury = save.treasury[home];
  frontier::ApproveTowns(save, false);
  auto spared = save;
  Check(frontier::BeginStrategyTurn(
            spared, nullptr,
            [](const auto&, int) { return frontier::ResolveExposure(0, true); })
            .ok,
        "Heads averts warning");
  Check(
      frontier::BeginStrategyTurn(
          save, nullptr,
          [](const auto&, int) { return frontier::ResolveExposure(0, false); })
          .ok,
      "Tails spoils harvest");
  const auto path = directory / "weather.json";
  frontier::WriteSave(path, save);
  save = frontier::LoadSave(path);
  Check(frontier::Interrupted(save, home, Hazard::kCropFailure) &&
            !frontier::BeginStrategyTurn(save).ok,
        "Reload cannot reroll the current day");
  for (auto* world : {&save, &spared}) {
    world->game_time += 30;
    frontier::TickNation(*world, 30);
    world->turn_steps = 1;
    frontier::FinishTurnEconomy(*world);
  }
  Check(
      !save.plots.front().ready && spared.plots.front().ready &&
          save.stocks[home][2] ==
              10 - frontier::FoodDemand(frontier::CityPopulation(save, home)) &&
          spared.stocks[home][2] > save.stocks[home][2] &&
          save.stocks[home][0] == spared.stocks[home][0],
      "Lost food and delayed growth do not release extra labor");
  Check(save.cabinets[home].paid == upkeep &&
            frontier::MoneySupply(save) == balance &&
            save.treasury[home] <= treasury - upkeep + 6,
        "Upkeep goes to the regional account");
  save.turn = 71;
  save.region_fund += save.treasury[home] - 2;
  save.treasury[home] = 2;
  save.city_morale[home] = 60;
  save.stocks[home][2] = 40;
  frontier::ApproveTowns(save, true);
  Check(frontier::BeginStrategyTurn(save, nullptr, ClearDay).ok,
        "Hold still owes building upkeep");
  save.turn_steps = 1;
  frontier::FinishTurnEconomy(save);
  frontier::FinishTurnEconomy(save);
  Check(save.cabinets[home].paid == 2 && save.treasury[home] == 0 &&
            save.city_morale[home] == 58 &&
            frontier::MoneySupply(save) == balance,
        "Short payment cannot overdraw or charge twice");
}
uint64_t OpeningSeed(int n) {
  return n < 6 ? std::array<int, 6>{42, 742019, 814013, 12233, 90321, 503}[n]
               : 99995 + n;
}

void MineralAudit() {
  using namespace frontier;
  std::cout << "seed,tiles,iron,copper,crystal,ordinary_iron\n";
  for (int n = 0; n < 12; ++n) {
    const auto seed = OpeningSeed(n);
    ConfigureWorld(seed);
    int tiles = 0, iron = 0, copper = 0, crystal = 0, ordinary = 0;
    for (int y = -880; y < -570; ++y) {
      for (int x = -515; x < 515; ++x) {
        const Vec p{(x + .5f) * kTileSize, (y + .5f) * kTileSize};
        if (BiomeAt(p, seed) != Biome::kTundra || PathAt(p) ||
            std::any_of(
                Settlements().begin(), Settlements().end(),
                [&](const auto& t) { return Length(p - t.pos) <= 370; })) {
          continue;
        }
        ++tiles;
        const auto id = ObjectId(x, y, seed);
        const auto site = ForestResource(p, id, Biome::kTundra, seed);
        const auto control = ForestResource(p, id, Biome::kWoodland, seed);
        ordinary += control && control->kind == ResourceKind::kOre;
        if (site) {
          iron += site->kind == ResourceKind::kOre;
          copper += site->kind == ResourceKind::kCopperOutcrop;
          crystal += site->kind == ResourceKind::kCrystalOutcrop;
        }
      }
    }
    std::cout << seed << ',' << tiles << ',' << iron << ',' << copper << ','
              << crystal << ',' << ordinary << '\n';
    Check(tiles > 0 && iron > ordinary * 3 && copper && crystal,
          "Tundra mineral density");
  }
}
void SiteAudit() {
  using namespace frontier;
  std::cout << "seed,city,trees,stone,berries,ore,reachable,reachable_berries,"
               "copper,crystal,tundra,people,garden\n";
  for (int n = 0; n < 30; ++n) {
    const auto seed = OpeningSeed(n);
    World world(seed);
    for (int city = 0; city < int(Settlements().size()); ++city) {
      Save s;
      s.seed = seed;
      InitializeCampaign(s, false, city);
      InitializeAdventure(s);
      InitializeNation(s);
      s.strategy_mode = true;
      world.chunks.clear();
      const auto center = Settlements()[city].pos;
      const auto first = ChunkAt(center - Vec{450, 450});
      const auto last = ChunkAt(center + Vec{450, 450});
      for (int y = first.y; y <= last.y; ++y) {
        for (int x = first.x; x <= last.x; ++x) {
          Coord key{x, y};
          world.chunks.emplace(key, GenerateChunk(key, seed));
        }
      }
      world.SyncInfrastructure(s);
      Check(UnlockProgress(s, "gathering").ok, "Starter gathering");
      FoundBerryGarden(s);
      const int people = CityPopulation(s, city);
      Check(s.plots.size() == (people < 7 ? 2u : 3u),
            "Garden sized for founding population");
      for (const auto& plot : s.plots) {
        const auto& bush = plot.resource;
        const auto quote = QuoteResidentAt(world, s, s.controlled_npc,
                                           "harvest", bush.pos, bush.id, true);
        Check(plot.ready && bush.kind == ResourceKind::kBerry && quote.ok,
              "Ripe founding bush must be accessible");
        Check(world.Clear(bush.pos, s, 30, false, true),
              "Garden needs clear planting ground");
      }
      s.explored.clear();
      auto miner = s;
      miner.skills.insert({"crafting", "tools"});
      miner.technologies.insert(
          {"ironworking", "shipbuilding", "crystallurgy"});
      miner.inventory.pickaxe = true;
      StoreControlled(miner);
      std::array<int, 6> count{};
      int reachable = 0, berries = 0;
      for (const auto& [key, chunk] : world.chunks) {
        for (const auto& r : chunk.resources) {
          if (Length(r.pos - center) > CityRadius(s, city)) {
            continue;
          }
          Check(ChunkAt(r.pos) == key, "Starter resource belongs to its chunk");
          if (ResourceGood(r.kind) >= 6) {
            Check(
                !QuoteResidentAt(world, s, s.controlled_npc, "harvest", r.pos,
                                 r.id)
                        .ok &&
                    QuoteResidentAt(world, miner, miner.controlled_npc,
                                    "harvest", r.pos, r.id)
                        .ok,
                "Mineral requires equipment and knowledge, then a valid route");
            ++count.at(ResourceGood(r.kind) - 3);
            continue;
          }
          ++count.at(ResourceGood(r.kind));
          const auto quote = QuoteResidentAt(world, s, s.controlled_npc,
                                             "harvest", r.pos, r.id);
          if (quote.ok) {
            ++reachable;
            berries += r.kind == ResourceKind::kBerry;
          }
        }
      }
      const bool tundra = BiomeAt(center, seed) == Biome::kTundra;
      std::cout << seed << ',' << city << ',' << count[0] << ',' << count[1]
                << ',' << count[2] << ',' << count[3] << ',' << reachable << ','
                << berries << ',' << count[4] << ',' << count[5] << ','
                << tundra << ',' << people << ',' << s.plots.size() << '\n';
      Check(count == (tundra ? std::array{6, 2, 2, 3, 1, 1}
                             : std::array{6, 2, 2, 1, 0, 0}),
            "Starting resources and tundra bonus");
      Check(reachable == 10 && berries == 2,
            "All basic sites accessible before exploration");
    }
  }
}

void OpeningAudit(const std::string& mode) {
  using namespace frontier;
  const bool variations = mode != "--opening";
  const bool resilience = mode == "--resilience";
  const bool seasons = mode == "--seasons" || resilience;
  const std::vector<std::string> policies =
      resilience
          ? std::vector<std::string>{"winter_break", "alternate_shifts",
                                     "two_short_shifts", "one_with_reserve",
                                     "two_with_reserve"}
      : seasons ? std::vector<std::string>{"approve",
                                           "one_busy",
                                           "two_busy_recover",
                                           "skip_fifth",
                                           "rotate",
                                           "mixed",
                                           "one_busy_skip_fifth"}
      : variations
          ? std::vector<std::string>{"balanced",
                                     "food",
                                     "timber",
                                     "reeds",
                                     "industry",
                                     "rotate",
                                     "mixed",
                                     "skip_fifth",
                                     "skip_third",
                                     "skip_half",
                                     "skip_first_three",
                                     "two_busy",
                                     "half_busy",
                                     "two_busy_food",
                                     "two_busy_recover",
                                     "one_busy_skip_fifth"}
          : std::vector<std::string>{"approve", "one_free", "all_busy",
                                     "keep",    "guided",   "one_busy"};
  std::cout << "seed,city,town,type,biome,fishing,policy,population,start_food,"
               "hungry_turns,min_morale,end_morale,end_food,min_end_food"
            << (resilience ? ",personal_worker_turns" : "") << '\n';
  for (int n = 0; n < (seasons ? 6 : 30); ++n) {
    const uint64_t seed = OpeningSeed(n);
    ConfigureWorld(seed);
    for (int city = 0; city < int(Settlements().size()); ++city) {
      for (const auto& policy : policies) {
        Save s;
        s.seed = seed;
        InitializeCampaign(s, false, city);
        InitializeAdventure(s);
        InitializeNation(s);
        s.strategy_mode = true;
        const auto money = MoneySupply(s);
        const int people = CityPopulation(s, city);
        auto food = [&] { return s.stocks[city][2] + s.stocks[city][4]; };
        const int initial = food();
        int hungry = 0, low = s.city_morale[city], minimum = 100000;
        int work_days = 0;
        World world(seed);
        world.SyncInfrastructure(s);
        for (int turn = 0; turn < (seasons ? 360 : 50); ++turn) {
          // Synthetic labor pressure: reserve residents without crediting
          // personal deliveries. No path simulation in this economy fixture.
          const bool recover =
              (policy == "guided" && food() < FoodDemand(people) * 5) ||
              (policy == "two_busy_recover" && food() < FoodDemand(people) * 3);
          int free = people;
          if (policy == "all_busy") {
            free = 0;
          } else if (policy == "one_free" || (policy == "guided" && !recover)) {
            free = 1;
          } else if (policy.starts_with("two_busy") && !recover) {
            free -= 2;
          } else if (policy == "half_busy") {
            free -= people / 2;
          } else if (policy.starts_with("one_busy")) {
            --free;
          } else if (policy == "winter_break" &&
                     frontier::SeasonIndex(turn) != 3) {
            --free;
          } else if (policy == "alternate_shifts" && turn % 2 == 0) {
            --free;
          } else if (policy == "two_short_shifts" && turn % 3 == 0) {
            free -= 2;
          } else if (policy.ends_with("_with_reserve") &&
                     food() >= FoodDemand(people) * 5 &&
                     s.stocks[city][0] >= 5 && s.stocks[city][3] >= 5) {
            free -= policy == "two_with_reserve" ? 2 : 1;
          }
          work_days += people - free;
          for (auto& c : s.citizens) {
            if (c.city == city && c.state == "active") {
              c.order.kind = free > 0 ? "idle" : "move";
              --free;
            }
          }
          const auto previous = s.history.empty() ? 0 : s.history.back().id;
          PlanExchange(s, city);
          if (policy == "one_busy") {
            MarkTownOrder(s, city);
          }
          const bool skip = (policy.ends_with("skip_fifth") && turn % 5 == 4) ||
                            (policy == "skip_third" && turn % 3 == 2) ||
                            (policy == "skip_half" && turn % 2 == 1) ||
                            (policy == "skip_first_three" && turn < 3);
          if (variations && !resilience && !skip && policy != "approve" &&
              policy != "one_busy") {
            constexpr std::array choices{CivicPlan::kBalanced, CivicPlan::kFood,
                                         CivicPlan::kTimber, CivicPlan::kReeds,
                                         CivicPlan::kIndustry};
            const auto plan =
                policy == "rotate" ? choices[turn % choices.size()]
                : policy == "mixed"
                    ? choices[Hash(seed + city * 101 + turn) % choices.size()]
                : policy == "two_busy_food" || policy == "food"
                    ? CivicPlan::kFood
                : policy == "timber"   ? CivicPlan::kTimber
                : policy == "reeds"    ? CivicPlan::kReeds
                : policy == "industry" ? CivicPlan::kIndustry
                                       : CivicPlan::kBalanced;
            Check(DecideTown(s, city, plan).ok, "Manual plan");
          }
          ApproveTowns(s, policy == "keep" || skip);
          if (recover) {
            Check(DecideTown(s, city, CivicPlan::kFood).ok, "Food plan");
          }
          Check(BeginStrategyTurn(s, nullptr, TestDay).ok, "Opening turn");
          RunMineTravel(world, s);
          s.game_time += 30;
          TickNation(s, 30);
          TickProduction(s, 30);
          s.turn_steps = 1;
          FinishTurnEconomy(s);
          Check(MoneySupply(s) == money, "Opening money");
          hungry += std::any_of(
              s.history.rbegin(), s.history.rend(), [&](const auto& event) {
                return event.id > previous && event.city == city &&
                       event.kind == "food_shortage";
              });
          low = std::min(low, s.city_morale[city]);
          minimum = std::min(minimum, food());
        }
        const auto& town = Settlements()[city];
        std::cout << seed << ',' << city << ',' << town.name << ',' << town.type
                  << ',' << BiomeName(BiomeAt(town.pos, seed)) << ','
                  << TownClimate(s, city).fishing << ',' << policy << ','
                  << people << ',' << initial << ',' << hungry << ',' << low
                  << ',' << s.city_morale[city] << ',' << food() << ','
                  << minimum;
        if (resilience) {
          std::cout << ',' << work_days;
        }
        std::cout << '\n';
      }
    }
  }
}
void Balance(frontier::DayRoll roll, int turns = 1000, bool holdout = false) {
  std::vector<uint64_t> seeds{42, 742019, 814013, 12233, 90321, 503};
  if (holdout) {
    seeds.clear();
    for (int i = 1; i <= 24; ++i) {
      seeds.push_back(100000 + i);
    }
  }
  for (uint64_t seed : seeds) {
    frontier::Save save;
    save.seed = seed;
    frontier::ConfigureWorld(seed);
    frontier::InitializeCampaign(save, false);
    frontier::InitializeAdventure(save);
    frontier::InitializeNation(save);
    save.strategy_mode = true;
    const auto money = frontier::MoneySupply(save);
    const int count = static_cast<int>(save.stocks.size());
    const auto opening = frontier::BuildingCost(save, save.home_city);
    frontier::World mines(seed);
    mines.SyncInfrastructure(save);
    // The founding grant is a transfer from the home town, not a loss.
    auto balances = save.treasury;
    int shortages = 0;
    int exhausted = 0;
    int setbacks = 0, bills = 0, missed = 0;
    int hungry = 0, low_food = 0, low_morale = 0, broke = 0, home_missed = 0;
    std::vector<int> dry(count), longest(count), defaults(count);
    std::vector<int> awards(count);
    int total_awards = 0;
    // This fixture has no migration. Use the same headcount as the economy,
    // including the independent natives who are not in the owned roster.
    const auto natives = frontier::MakeNpcs();
    std::vector<int> mouths(count);
    for (int city = 0; city < count; ++city) {
      mouths[city] =
          frontier::OwnsCity(save, city)
              ? frontier::CityPopulation(save, city)
              : frontier::PlanForeignEconomy(save, city, natives).workers;
    }
    std::vector<int> drought(count), worst(count);
    int first_leader = -1;
    int lead_changes = 0;
    int previous = -1;
    int lowest = -1;
    for (int turn = 1; turn <= turns; ++turn) {
      frontier::PlanExchange(save, save.home_city);
      frontier::ApproveTowns(save, false);
      Check(frontier::BeginStrategyTurn(save, nullptr, roll).ok,
            "Economy fixture plan approval");
      frontier::RunMineTravel(mines, save);
      save.game_time += 30;
      frontier::TickNation(save, 30);
      frontier::TickProduction(save, 30);
      for (int city = 0; city < count; ++city) {
        const auto& stock = save.stocks[city];
        const int food = stock[2] + stock[4];
        shortages += food == 0;
        hungry += food < frontier::FoodDemand(mouths[city]);
        low_food += food < 3 * frontier::FoodDemand(mouths[city]);
      }
      save.turn_steps = 1;
      frontier::FinishTurnEconomy(save);
      Check(frontier::MoneySupply(save) == money,
            "Economic simulation must conserve money");
      int64_t inflow = 0;
      for (const auto& account : save.exchange.accounts) {
        inflow += account.trade + account.financing;
      }
      Check(inflow + frontier::OutsideCash(save) == frontier::kOutsideCapital,
            "Domestic cash flows must reconcile with the outside ledger");
      for (const auto& buyer : save.exchange.houses) {
        Check(buyer.cash >= 0 && buyer.inventory >= 0, "No external overdraft");
        Check(buyer.manufactured ==
                  buyer.local_sales + buyer.overseas_sales + buyer.kits,
              "Count finished stock once");
      }
      if (save.exchange.award.city >= 0 && turn % 120 == 12) {
        ++total_awards;
        ++awards[save.exchange.award.city];
      }
      for (int city = 0; city < count; ++city) {
        Check(*std::min_element(save.stocks[city].begin(),
                                save.stocks[city].end()) >= 0 &&
                  save.treasury[city] >= 0,
              "No negative stocks or treasury");
        exhausted += save.city_morale[city] == 0;
        drought[city] = save.city_morale[city] == 0 ? drought[city] + 1 : 0;
        worst[city] = std::max(worst[city], drought[city]);
        const auto& office = save.cabinets[city];
        setbacks += office.day.hit;
        bills += office.paid;
        missed += office.paid < office.maintenance;
        defaults[city] += office.paid < office.maintenance;
        home_missed +=
            city == save.home_city && office.paid < office.maintenance;
        low_morale += save.city_morale[city] < 30;
        broke += save.treasury[city] == 0;
        dry[city] = save.treasury[city] == 0 ? dry[city] + 1 : 0;
        longest[city] = std::max(longest[city], dry[city]);
      }
      balances = save.treasury;
      balances[save.home_city] += save.coins;
      const auto leader =
          std::max_element(balances.begin(), balances.end()) - balances.begin();
      if (previous >= 0 && balances[previous] < balances[leader]) {
        ++lead_changes;
      }
      previous = static_cast<int>(leader);
      if (turn != 100 && turn != 500 && turn != 1000 && turn != 5000 &&
          turn % 5000 != 0 && turn != turns) {
        continue;
      }
      if (turn == 100) {
        first_leader = previous;
        lowest = static_cast<int>(
            std::min_element(balances.begin(), balances.end()) -
            balances.begin());
      }
      int total = 0, poor = 0, mills = 0;
      for (int city = 0; city < count; ++city) {
        if (turn == turns && (worst[city] > 30 || save.treasury[city] == 0)) {
          auto plan =
              frontier::OwnsCity(save, city)
                  ? frontier::PreviewTown(save, city,
                                          frontier::GovernorChoice(save, city))
                  : frontier::PlanForeignEconomy(save, city,
                                                 frontier::MakeNpcs());
          const auto& stock = save.stocks[city];
          std::cout << seed << " distressed=" << city << " "
                    << frontier::BiomeName(
                           frontier::TownClimate(save, city).biome)
                    << " labor=" << plan.available << "/" << plan.workers
                    << " wood=" << stock[0] << " reeds=" << stock[3]
                    << " food=" << stock[2] + stock[4]
                    << " mill=" << save.cabinets[city].sawmill
                    << " coins=" << save.treasury[city] << " war="
                    << (save.relations[city].treaty == frontier::Treaty::kWar)
                    << " dry=" << dry[city] << " worst=" << worst[city] << " "
                    << plan.priority << '\n';
        }
        total += balances[city];
        poor += save.treasury[city] <= 40;
        mills += save.cabinets[city].sawmill;
      }
      int64_t imported = 0, overseas = 0;
      for (const auto& house : save.exchange.houses) {
        imported += house.local_sales;
        overseas += house.overseas_sales;
      }
      std::cout << seed << " T" << turn << " towns=" << count
                << " home=" << balances[save.home_city] << " bill=" << opening
                << " inflow=" << inflow
                << " buyers=" << save.exchange.houses[0].cash << "/"
                << save.exchange.houses[1].cash << "/"
                << save.exchange.houses[2].cash << " awards=" << total_awards
                << " imported=" << imported << " overseas=" << overseas
                << " wallet=" << save.exchange.port_wages << " winners="
                << count - std::count(awards.begin(), awards.end(), 0)
                << " most=" << *std::max_element(awards.begin(), awards.end())
                << " loan=" << save.exchange.accounts[save.home_city].financing
                << " workers=" << mouths[save.home_city]
                << " mean=" << total / count << " empty_food=" << shortages
                << " hungry=" << hungry << " low_food=" << low_food
                << " low_morale=" << low_morale << " broke_days=" << broke
                << " longest_broke="
                << *std::max_element(longest.begin(), longest.end())
                << " broke_now="
                << std::count(save.treasury.begin(), save.treasury.end(), 0)
                << " defaults="
                << count - std::count(defaults.begin(), defaults.end(), 0)
                << " home_missed=" << home_missed
                << " home_cash=" << save.treasury[save.home_city]
                << " total=" << total << " home_rank="
                << 1 + std::count_if(
                           balances.begin(), balances.end(),
                           [&](int n) { return n > balances[save.home_city]; })
                << " setbacks=" << setbacks << " upkeep=" << bills
                << " short_bills=" << missed << " leader="
                << frontier::GetContent()
                       .towns[frontier::Settlements()[leader].type]
                       .id
                << " max=" << balances[leader]
                << " share=" << 100. * balances[leader] / std::max(1, total)
                << "% at_floor=" << poor << " mills=" << mills
                << " zero_morale_turns=" << exhausted
                << " region=" << save.region_fund
                << " lead_changes=" << lead_changes
                << " T100_high/low_now=" << balances[first_leader] << "/"
                << balances[lowest] << '\n';
    }
  }
}
void Turns(frontier::World& world, const frontier::Save& initial,
           const std::filesystem::path& directory) {
  auto save = initial;
  const int npc = save.controlled_npc;
  const auto before = frontier::WriteNation(save);
  const auto move =
      frontier::QuoteResidentAt(world, save, npc, "move", {190, 90});
  Check(move.ok && frontier::WriteNation(save) == before,
        "Command quotes validate without changing orders or inventory");
  Check(frontier::OrderResidentAt(world, save, npc, "move", {190, 90}).ok,
        "Selected resident accepts autonomous movement");
  {
    auto pair = save;
    auto other = std::find_if(pair.citizens.begin(), pair.citizens.end(),
                              [&](const auto& c) {
                                return c.npc != npc && c.city == pair.home_city;
                              });
    Check(other != pair.citizens.end(), "Missing second walker");
    other->position = {290, 90};
    const int second = other->npc;
    Check(frontier::OrderResidentAt(world, pair, second, "move", {190, 90}).ok,
          "Shared walking destination refused");
    frontier::ApproveTowns(pair, true);
    Check(frontier::BeginStrategyTurn(pair, nullptr, ClearDay).ok,
          "Shared walk refused");
    frontier::Gameplay shared;
    Finish(world, pair, shared);
    const auto* walker = frontier::GetCitizen(pair, second);
    Check(walker->order.kind == "idle" &&
              frontier::GetCitizen(pair, npc)->order.kind == "idle" &&
              frontier::Length(pair.player - walker->position) >= 20 &&
              frontier::Length(pair.player - frontier::Vec{190, 90}) < 45 &&
              frontier::Length(walker->position - frontier::Vec{190, 90}) < 45,
          "Residents stacked or abandoned the shared stop");
  }
  const auto planned = frontier::WriteNation(save);
  frontier::Gameplay game;
  Check(frontier::AdvanceStrategyTurn(world, save, game) &&
            save.game_time == 0 && frontier::WriteNation(save) == planned,
        "Planning and render updates cannot advance the world");
  Check(!frontier::BeginStrategyTurn(save).ok,
        "Moving a resident cannot silently decide town policy");
  frontier::ApproveTowns(save, true);
  Check(frontier::BeginStrategyTurn(save, nullptr, ClearDay).ok &&
            !frontier::BeginStrategyTurn(save).ok,
        "A single input cannot start two turns");
  Check(!frontier::OrderResidentAt(world, save, npc, "move", {210, 90}).ok,
        "Commands are locked while resolving a turn");
  AdvanceReady(world, save, game, 17);
  Check(save.stocks[1] == initial.stocks[1],
        "Partial turns grant no foreign production or market refill");
  Check(save.turn_steps == frontier::kStrategyTurnSteps - 17 && save.turn == 0,
        "Partial turn has exact persisted remaining steps");
  const auto path = directory / "partial.json";
  frontier::WriteSave(path, save);
  auto loaded = frontier::LoadSave(path);
  Check(loaded.turn_steps == save.turn_steps && loaded.strategy_mode,
        "An interrupted turn resumes without granting another full turn");
  frontier::Gameplay resumed;
  Finish(world, loaded, resumed, 7);
  const auto neighbor =
      frontier::PlanForeignEconomy(initial, 1, frontier::MakeNpcs());
  Check(loaded.stocks[1] == neighbor.stock &&
            loaded.city_morale[1] == neighbor.morale,
        "Resuming a turn resolves even an undiscovered neighbor exactly once");
  Check(loaded.turn == 1 && std::abs(loaded.game_time - 30) < .001 &&
            std::abs(loaded.production_time - 30) < .001,
        "World and production clocks advance exactly thirty seconds per turn");
  Check(frontier::Length(loaded.player - frontier::Vec{190, 90}) < 8 &&
            frontier::Length(frontier::GetCitizen(loaded, npc)->position -
                             loaded.player) < .01f,
        "Selected resident walks automatically and updates its selected view");
  const auto ended = frontier::WriteNation(loaded);
  frontier::AdvanceStrategyTurn(world, loaded, resumed, 999);
  Check(frontier::WriteNation(loaded) == ended &&
            loaded.stocks[1] == neighbor.stock,
        "A finished turn cannot repeat food consumption or production");
  for (int version = 1; version < 20; ++version) {
    auto obsolete = nlohmann::json::parse(std::ifstream(path));
    obsolete["version"] = version;
    const auto old_path = directory / "obsolete.json";
    std::ofstream(old_path) << obsolete;
    frontier::testing::ExpectObsoleteSaveRejected(old_path);
  }
}
void TargetedWork(frontier::World& world, const frontier::Save& initial) {
  auto save = initial;
  const int npc = save.controlled_npc;
  const frontier::Resource berry{
      891234, {155, 95}, frontier::ResourceKind::kBerry, 0};
  world.chunks.at({0, 0}).resources = {berry};
  auto target = frontier::PickCommandTarget(world, save, berry.pos);
  Check(target.kind == "resource" && target.resource == berry.id,
        "Map object selection preserves the exact persistent resource ID");
  const auto stock = save.stocks[0][2];
  Check(frontier::OrderResidentAt(world, save, npc, "harvest", target.position,
                                  target.resource)
            .ok,
        "Harvest command does not require manual approach");
  int other = -1;
  for (const auto& resident : save.citizens) {
    if (resident.npc != npc) {
      other = resident.npc;
      break;
    }
  }
  Check(other >= 0 && frontier::SelectResident(save, other).ok &&
            frontier::GetCitizen(save, npc)->order.exact,
        "Changing selected residents preserves their existing commands");
  Check(frontier::SelectResident(save, npc).ok &&
            !frontier::OrderResidentAt(world, save, npc, "harvest", {155, 95},
                                       berry.id + 1)
                 .ok &&
            frontier::GetCitizen(save, npc)->order.target == berry.id,
        "Invalid replacement leaves the valid exact command intact");
  frontier::Gameplay game;
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save, nullptr, [](const auto&, int) {
    return frontier::DayConditions{frontier::Hazard::kCropFailure, true};
  });
  Finish(world, save, game);
  Check(!save.harvested.contains(berry.id) &&
            frontier::GetCitizen(save, npc)->order.target == berry.id,
        "Weather preserves the exact resource until a later turn");
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save, nullptr, ClearDay);
  Finish(world, save, game);
  const int upkeep = frontier::FoodDemand(frontier::CityPopulation(save, 0));
  Check(save.harvested.contains(berry.id) &&
            save.stocks[0][2] == stock + 2 - 2 * upkeep &&
            frontier::GetCitizen(save, npc)->cargo.berries == 0 &&
            frontier::GetCitizen(save, npc)->order.kind == "idle",
        "One harvest delivers exactly its yield then stops; food upkeep is "
        "separate");
  save.explored.clear();
  const auto selected = frontier::PickCommandTarget(world, save, save.player);
  Check(selected.npc == npc && save.explored.empty(),
        "Selecting a resident needs no survey history and grants none");
  world.chunks.at({0, 0}).resources.clear();
}
void SurfaceHarvests(frontier::World& world, frontier::Save save) {
  using namespace frontier;
  const int npc = save.controlled_npc;
  Gameplay game;
  save.skills.insert({"crafting", "tools"});
  const Vec point{155, 95};
  for (auto kind :
       {ResourceKind::kCopperOutcrop, ResourceKind::kCrystalOutcrop}) {
    const int good = ResourceGood(kind);
    const Resource site{save.next_entity++, point, kind, 0};
    world.chunks.at({0, 0}).resources = {site};
    auto issue = [&] {
      return OrderResidentAt(world, save, npc, "harvest", point, site.id).ok;
    };
    save.inventory.pickaxe = false;
    Check(!issue(), "A mineral outcrop needs a personal pickaxe");
    save.inventory.pickaxe = true;
    save.technologies.insert(good == 7 ? "shipbuilding" : "crystallurgy");
    Check(issue(), "Qualified outcrop order");
    const int before = save.stocks[0][good];
    ApproveTowns(save, true);
    Check(BeginStrategyTurn(save, nullptr, ClearDay).ok, "Outcrop turn");
    Finish(world, save, game);
    Check(save.stocks[0][good] == before + 1 &&
              save.harvested.contains(site.id) && !issue(),
          "Mineral delivery is physical and finite");
  }
  world.chunks.at({0, 0}).resources.clear();
  GetCitizen(save, npc)->practice["farming"] = 0;
  const Resource bush{save.next_entity++, point, ResourceKind::kBerry, 0};
  save.plots.push_back({0, 2, save.game_time, true, bush});
  const int berries = save.stocks[0][2];
  Check(OrderResidentAt(world, save, npc, "harvest", point, bush.id, true).ok,
        "Farmer harvest");
  ApproveTowns(save, true);
  Check(BeginStrategyTurn(save, nullptr, ClearDay).ok, "Farm turn");
  Finish(world, save, game);
  Check(
      save.stocks[0][2] == berries + 16 - FoodDemand(CityPopulation(save, 0)) &&
          save.plots.size() == 1 && !save.plots.front().ready &&
          save.plots.front().resource.id != bush.id &&
          !Harvest(save, bush).ok &&
          GetCitizen(save, npc)->practice.at("farming") == 1,
      "Farmer delivers a single crop and leaves a new unripe target");
  const auto goals = StateGoals(save, 0);
  const auto harvest = std::find_if(
      goals.begin(), goals.end(),
      [](const auto& goal) { return goal.title == "First farm harvest"; });
  Check(harvest != goals.end() && harvest->current >= harvest->target &&
            GetCitizen(save, npc)->order.kind == "idle",
        "Finishing an exact order must keep the first harvest credited");
}
void PlantAndUnload(frontier::World& world, frontier::Save save) {
  const int npc = save.controlled_npc;
  const int wood = save.stocks[0][0], berries = save.stocks[0][2];
  const auto wallet = frontier::MoneySupply(save);
  Check(frontier::OrderResidentAt(world, save, npc, "plant_tree", {310, 0}).ok,
        "Plant command accepts an explicit clear site");
  frontier::Gameplay game;
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save, nullptr, ClearDay);
  Finish(world, save, game);
  Check(save.plots.size() == 1 &&
            frontier::Length(save.plots[0].resource.pos -
                             frontier::Vec{310, 0}) < 1 &&
            save.stocks[0][0] == wood - 2 &&
            save.stocks[0][2] ==
                berries - 2 -
                    frontier::FoodDemand(frontier::CityPopulation(save, 0)) &&
            frontier::MoneySupply(save) == wallet,
        "Resident fetches real supplies, plants once at the exact site and "
        "conserves money");
  save.inventory.wood = 7;
  save.inventory.stone = 3;
  frontier::StoreControlled(save);
  Check(frontier::OrderResidentAt(world, save, npc, "unload", {55, 55}).ok,
        "Warehouse accepts return and unload order");
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save);
  Finish(world, save, game);
  Check(save.inventory.wood == 0 && save.inventory.stone == 0 &&
            save.stocks[0][0] == wood - 2 + 7,
        "Unloading moves carried goods only after the resident physically "
        "arrives");
}
void Economy(frontier::Save save) {
  std::array<int, frontier::kGoodTypes> food{};
  food[2] = 1;
  food[4] = 2;
  Check(frontier::ConsumeMeals(food, 4) == 1 && !food[2] && !food[4] &&
            frontier::FoodDemand(5) == 5,
        "Each resident consumes one unit, including odd populations");
  const auto coins = frontier::MoneySupply(save);
  save.stocks[0][2] = 0;
  save.stocks[0][4] = 0;
  save.city_morale[0] = 30;
  frontier::ResolveStrategyUpkeep(save);
  Check(save.city_morale[0] == 20 && frontier::MoneySupply(save) == coins,
        "Food shortage lowers morale without minting or spending money");
  save.stocks[0][4] = frontier::FoodDemand(frontier::CityPopulation(save, 0));
  frontier::ResolveStrategyUpkeep(save);
  Check(save.city_morale[0] == 23 && save.stocks[0][4] == 0,
        "Fish can feed the actual city population exactly once");
  save.city_products[0]["axe"] = 2;
  Check(frontier::CommissionEquipment(save, 0, "axe").ok,
        "A real commission can be posted");
  const auto commission = save.city_tasks.back().id;
  Check(frontier::AcceptCityTask(save, commission).ok &&
            frontier::FinishCityTask(save, commission).ok &&
            save.completed_commissions == 1 &&
            !frontier::FinishCityTask(save, commission).ok &&
            save.completed_commissions == 1,
        "Charter counts only an actual successful commission, once");
  const auto goals = frontier::StrategyObjectives(save);
  const int meals = frontier::FoodDemand(frontier::CityPopulation(save, 0));
  save.stocks[0][2] = meals * 5 - 1;
  save.stocks[0][4] = 0;
  auto reserve = frontier::StateGoals(save, 0).front();
  Check(reserve.current < reserve.target,
        "A partial meal cannot cover the fifth turn");
  ++save.stocks[0][4];
  reserve = frontier::StateGoals(save, 0).front();
  Check(reserve.current == reserve.target,
        "Fish and berries both count toward the town reserve");
  Check(goals.size() == 5 && !save.charter_victory,
        "Charter victory has explicit, unmet goals in a starting town");
}
void GuardTactics(frontier::World& world, frontier::Save save) {
  auto* guard = frontier::GetCitizen(save, save.controlled_npc);
  guard->trained = true;
  guard->job = "guard";
  guard->weapon = "wood_sword";
  guard->weapons[guard->weapon] = 1;
  ++save.weapon_copies[guard->weapon];
  frontier::RefreshControlled(save);
  auto& enemies = world.chunks.at({0, 0}).enemies;
  frontier::Gameplay game;
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save);
  auto interval = [&]() { AdvanceReady(world, save, game, 14); };
  interval();
  auto spawn = [&](uint64_t id, float distance) {
    const frontier::Vec p = save.player + frontier::Vec{distance, 0};
    enemies.push_back({id, p, p, p});
  };
  spawn(16001, 120);
  frontier::AdvanceStrategyTurn(world, save, game, 1);
  Check(enemies[0].hp == 60, "An idle sword guard cannot hit across a street");
  enemies.clear();
  interval();
  spawn(16002, 24);
  spawn(16003, 39);
  enemies[1].windup = .4f;
  frontier::AdvanceStrategyTurn(world, save, game, 1);
  Check(enemies[0].hp == 60 && enemies[1].hp < 60 && enemies[1].windup == 0,
        "An imminent attack takes priority over a closer idle wolf");
  enemies.clear();
  spawn(16004, 100);
  game.projectiles.push_back(
      {save.player, {650, 0}, .15f, 7, save.controlled_npc});
  game.Combat(world, save, .1f);
  Check(enemies[0].hp == 60,
        "Arrow has not reached the target on its first step");
  game.Combat(world, save, .1f);
  Check(enemies[0].hp == 53 && game.projectiles.empty(),
        "Arrow collides during the last fractional step exactly once");
  enemies.clear();
  Finish(world, save, game);
  for (const auto& node : frontier::ResearchNodes()) {
    save.technologies.insert(node.id);
  }
  spawn(16005, 39);
  spawn(16006, 24);
  save.visible_surface.insert(frontier::MapCell(enemies[0].pos));
  Check(frontier::OrderResidentAt(world, save, save.controlled_npc, "attack",
                                  enemies[0].pos, enemies[0].id)
            .ok,
        "A melee guard accepts an explicit target");
  frontier::Gameplay duel;
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save);
  AdvanceReady(world, save, duel, 14);
  enemies[0].pos = save.player + frontier::Vec{39, 0};
  enemies[1].pos = save.player + frontier::Vec{24, 0};
  enemies[1].windup = .4f;
  frontier::AdvanceStrategyTurn(world, save, duel, 1);
  Check(enemies[0].hp < 60 && enemies[1].hp == 60,
        "A commanded guard stays on target even during another enemy's windup");
}
void Voyage(frontier::World& world, frontier::Save save,
            const std::filesystem::path& directory) {
  const frontier::Vec beach{1100, -360}, lake{1100, -690};
  save.player = beach;
  save.inventory.boat = true;
  save.inventory.submarine = true;
  save.inventory.sonar = true;
  for (const auto& skill : frontier::Skills()) {
    save.skills.insert(skill.id);
  }
  save.technologies.insert("submarine");
  save.technologies.insert("crystallurgy");
  const int id = save.controlled_npc;
  Check(frontier::SelectVessel(save, 1).ok, "Rowboat can be selected ashore");
  save.skills.erase("fishing");
  Check(!frontier::QuoteResidentAt(world, save, id, "sail", lake).ok,
        "Sailing needs its complete skill branch");
  save.skills.insert("fishing");
  Check(frontier::SelectVessel(save, 3).ok &&
            frontier::OrderResidentAt(world, save, id, "sail", lake).ok &&
            frontier::Length(save.player - beach) == 0,
        "Launch is a plan until next turn");
  frontier::Gameplay game;
  save.inventory.wood = 7;
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save, nullptr, [](const auto&, int) {
    return frontier::DayConditions{frontier::Hazard::kGale, true};
  });
  Finish(world, save, game);
  Check(frontier::Length(save.player - beach) == 0 &&
            save.inventory.wood == 7 &&
            frontier::GetCitizen(save, id)->order.phase == "sail",
        "Storm holds the ship, course and cargo for the day");
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save, nullptr, ClearDay);
  AdvanceReady(world, save, game, 12);
  Check(save.player.y < beach.y && save.player.y > lake.y,
        "Submarine physically launches");
  frontier::WriteSave(directory / "voyage.json", save);
  save = frontier::LoadSave(directory / "voyage.json");
  frontier::Gameplay resumed;
  Finish(world, save, resumed);
  Check(frontier::Length(save.player - lake) < .1f &&
            !frontier::SelectVessel(save, 1).ok &&
            !frontier::OrderResidentAt(world, save, id, "move", beach).ok,
        "Resume to anchor; no walking or switching at sea");
  Check(frontier::OrderResidentAt(world, save, id, "survey", lake).ok &&
            save.explored_underwater.empty(),
        "Survey waits for turn");
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save, nullptr, ClearDay);
  Finish(world, save, resumed);
  Check(!save.explored_underwater.empty() &&
            frontier::OrderResidentAt(world, save, id, "sail", beach).ok,
        "Sonar maps contacts before return");
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save, nullptr, ClearDay);
  Finish(world, save, resumed);
  Check(frontier::Length(save.player - beach) < .1f, "Vessel returns to shore");
}
void CombatOrders(frontier::World& world, frontier::Save save,
                  const std::filesystem::path& directory) {
  for (const auto& node : frontier::ResearchNodes()) {
    save.technologies.insert(node.id);
  }
  const auto weapon =
      std::find_if(frontier::GetContent().weapons.begin(),
                   frontier::GetContent().weapons.end(),
                   [](const auto& entry) { return entry.kind == "bow"; });
  Check(weapon != frontier::GetContent().weapons.end(),
        "Content supplies a ranged weapon");
  auto* resident = frontier::GetCitizen(save, save.controlled_npc);
  resident->trained = true;
  resident->job = "guard";
  resident->weapon = weapon->id;
  resident->weapons[weapon->id] = 1;
  ++save.weapon_copies[weapon->id];
  resident->cargo.ammo = 4;
  frontier::RefreshControlled(save);
  {
    auto patrol = save;
    const int id = patrol.controlled_npc;
    Check(frontier::OrderResidentAt(world, patrol, id, "patrol", {240, 90}).ok,
          "A Militia guard can patrol between two town posts");
    frontier::Gameplay drill;
    frontier::ApproveTowns(patrol, true);
    frontier::BeginStrategyTurn(patrol);
    AdvanceReady(world, patrol, drill, 10);
    Check(patrol.player.x > 100 && patrol.player.x < 240,
          "Patrol physically moves toward its first post");
    frontier::WriteSave(directory / "patrol.json", patrol);
    patrol = frontier::LoadSave(directory / "patrol.json");
    frontier::Gameplay resumed;
    bool returning = false, looped = false;
    while (patrol.turn_steps > 0) {
      Check(frontier::AdvanceStrategyTurn(world, patrol, resumed, 4),
            "Patrol terrain stays ready");
      const auto& order = frontier::GetCitizen(patrol, id)->order;
      returning |= order.waypoint == 1;
      looped |= returning && order.waypoint == 0 && order.phase == "patrol";
    }
    Check(looped, "Patrol resumes and repeats after returning home");
  }
  const uint64_t enemy_id = 892349;
  const frontier::Vec position{210, 90};
  world.chunks.at({0, 0}).enemies.push_back(
      {enemy_id, position, position, position});
  save.visible_surface.insert(frontier::MapCell(position));
  {
    auto team = save;
    auto& enemy = world.chunks.at({0, 0}).enemies.back();
    enemy.kind = 1;
    enemy.city = 1;
    team.relations[1].treaty = frontier::Treaty::kWar;
    for (const auto& skill : frontier::Skills()) {
      team.skills.insert(skill.id);
    }
    const int leader = team.controlled_npc;
    auto siege = [&] {
      return frontier::OrderResidentAt(world, team, leader, "siege", position,
                                       enemy_id)
          .ok;
    };
    Check(!siege() && frontier::GetCitizen(team, leader)->order.kind == "idle",
          "No partial siege without another archer");
    auto support = std::find_if(
        team.citizens.begin(), team.citizens.end(), [&](const auto& c) {
          return c.npc != leader && c.city == resident->city &&
                 c.state == "active";
        });
    Check(support != team.citizens.end(), "Fixture has a second defender");
    support->position = {90, 105};
    support->job = "guard";
    support->trained = true;
    support->weapon = weapon->id;
    support->weapons[weapon->id] = 1;
    ++team.weapon_copies[weapon->id];
    support->cargo.ammo = 2;
    auto march = team;
    enemy.pos = {710, 710};
    Check(frontier::CommissionUnit(march, leader, {leader, support->npc}).ok,
          "Form a persistent company");
    auto& stock = march.stocks[resident->city];
    stock[2] = stock[4] = 0;
    Check(!frontier::MarchUnit(world, march, leader, {160, 140}, true).ok &&
              frontier::GetCitizen(march, leader)->order.kind == "idle",
          "No unfunded partial march");
    stock[2] = 2;
    const auto departure =
        frontier::MarchUnit(world, march, leader, {160, 140}, true);
    Check(departure.ok, departure.message.c_str());
    Check(stock[2] == 0 &&
              frontier::GetCitizen(march, support->npc)->order.kind == "route",
          "Company spends two rations to move together");
    enemy.pos = position;
    Check(frontier::QuoteResidentAt(world, team, leader, "volley", position,
                                    enemy_id)
                  .ok &&
              siege() && support->order.phase == "siege",
          "Both archers accept the garrison target");
    frontier::Gameplay fight;
    frontier::ApproveTowns(team, true);
    frontier::BeginStrategyTurn(team);
    AdvanceReady(world, team, fight, 20);
    Check(team.inventory.ammo == 4, "No early siege shot");
    frontier::AdvanceStrategyTurn(world, team, fight, 35);
    Check(team.inventory.ammo == 2 && support->cargo.ammo == 0,
          "Each archer spends two personal arrows");
    enemy = {enemy_id, position, position, position};
  }
  Check(frontier::OrderResidentAt(world, save, resident->npc, "attack",
                                  position, enemy_id)
            .ok,
        "A trained owned guard accepts a visible hostile target");
  auto invalid = save;
  invalid.skills.erase("gathering");
  Check(!frontier::QuoteResidentAt(world, invalid, invalid.controlled_npc,
                                   "attack", position, enemy_id)
             .ok,
        "Attack cannot bypass full Militia ancestor requirements");
  frontier::Gameplay game;
  frontier::ApproveTowns(save, true);
  frontier::BeginStrategyTurn(save);
  AdvanceReady(world, save, game, 20);
  Check(save.inventory.ammo < 4 &&
            save.inventory.ammo ==
                frontier::GetCitizen(save, save.controlled_npc)->cargo.ammo,
        "Selected ranged defender spends the same personal ammo as its "
        "selected view");
  Check(!game.projectiles.empty() ||
            world.chunks.at({0, 0}).enemies.front().hp < 60,
        "Commanded ranged combat uses physical projectiles");
  frontier::WriteSave(directory / "attack.json", save);
  auto loaded = frontier::LoadSave(directory / "attack.json");
  Check(frontier::GetCitizen(loaded, loaded.controlled_npc)->order.kind ==
                "attack" &&
            loaded.turn_steps == save.turn_steps &&
            loaded.inventory.ammo == save.inventory.ammo,
        "An attack order and spent ammo persist during turn resolution");
}
void SettlementAndVictory(frontier::Save save) {
  const auto coins = frontier::MoneySupply(save);
  save.owners[1] = 0;
  save.housing[1] = 100;
  save.player = frontier::Settlements()[1].pos + frontier::Vec{55, 55};
  const int npc = save.controlled_npc;
  Check(frontier::ResettleResident(save, npc, 1).ok &&
            frontier::GetCitizen(save, npc)->city == 1 &&
            frontier::MoneySupply(save) == coins,
        "Physical relocation changes home city without creating belongings or "
        "coins");
  save.owners[2] = 0;
  frontier::SyncCitizens(save);
  save.roads = {
      {0, 1, {frontier::Settlements()[0].pos, frontier::Settlements()[1].pos}},
      {1, 2, {frontier::Settlements()[1].pos, frontier::Settlements()[2].pos}}};
  save.technologies.insert("ironworking");
  for (int i = 0; i < 5; ++i) {
    frontier::CityTask task{};
    task.id = save.next_entity++;
    task.city = 0;
    task.kind = "project";
    task.accepted = task.completed = true;
    save.city_tasks.push_back(task);
  }
  Check(!save.charter_victory && save.completed_commissions == 0,
        "Synthetic completed/accepted rows cannot grant commission credit");
  save.completed_commissions = 5;
  frontier::ResolveStrategyUpkeep(save);
  Check(save.charter_victory,
        "Meeting all Charter objectives records a campaign victory");
  frontier::ResolveStrategyUpkeep(save);
  Check(std::count_if(
            save.history.begin(), save.history.end(),
            [](const auto& event) { return event.kind == "victory"; }) == 1,
        "Victory is recorded only once");
}
void League(frontier::Save save) {
  const int home = save.home_city;
  save.roads.clear();
  std::vector<int> allies;
  for (int i = 0;
       i < static_cast<int>(save.relations.size()) && allies.size() < 3; ++i) {
    if (i == home) {
      continue;
    }
    save.owners[i] = i + 1;
    save.relations[i] = {69, frontier::Treaty::kAlliance, true};
    const int from = allies.empty() ? home : allies.back();
    save.roads.push_back(
        {from,
         i,
         {frontier::Settlements()[from].pos, frontier::Settlements()[i].pos}});
    allies.push_back(i);
  }
  Check(allies.size() == 3, "League fixture needs three independent towns");
  save.skills.erase("gathering");
  Check(!frontier::Diplomacy(save, allies[0], 0).ok,
        "Diplomacy needs the complete skill branch");
  frontier::ResolveStrategyUpkeep(save);
  Check(save.relations[allies[0]].opinion == 69,
        "Missing root disables road influence");
  save.skills.insert("gathering");
  save.relations[allies[1]].treaty = frontier::Treaty::kWar;
  frontier::ResolveStrategyUpkeep(save);
  Check(frontier::LeaguePartners(save) == 1 &&
            save.relations[allies[2]].opinion == 69 && !save.charter_victory,
        "Hostile transit cuts off downstream influence");
  save.relations[allies[1]].treaty = frontier::Treaty::kAlliance;
  frontier::ResolveStrategyUpkeep(save);
  Check(save.charter_victory && frontier::LeaguePartners(save) == 3 &&
            save.city_opinions[home][allies[2]] == 70 &&
            save.city_opinions[allies[2]][home] == 70,
        "Peaceful alliances can win without annexation");
  save.owners[allies[2]] = 0;
  frontier::ResolveStrategyUpkeep(save);
  Check(
      frontier::LeaguePartners(save) == 2 && save.charter_victory &&
          std::count_if(save.history.begin(), save.history.end(),
                        [](const auto& e) { return e.kind == "victory"; }) == 1,
      "Annexation removes a partner without resetting victory");
}
void Biomes() {
  std::set<frontier::Biome> biomes;
  for (int y = -7000; y <= 7000; y += 225) {
    for (int x = -7000; x <= 7000; x += 225) {
      const frontier::Vec point{static_cast<float>(x), static_cast<float>(y)};
      const auto first = frontier::BiomeAt(point, 742019);
      Check(first == frontier::BiomeAt(point, 742019),
            "Climate remains deterministic across queries");
      biomes.insert(first);
    }
  }
  Check(biomes.size() == 8,
        "Seed contains six land climates, coasts and open water");
}
void Construction(frontier::World& world, frontier::Save save,
                  const std::filesystem::path& directory) {
  const int city = save.home_city;
  const auto center = frontier::Settlements()[city].pos;
  for (const auto& skill : frontier::Skills()) {
    save.skills.insert(skill.id);
  }
  save.stocks[city][0] = 200;
  save.stocks[city][1] = 200;
  const int housing = save.housing[city];
  const int gold = save.coins;
  const auto supply = frontier::MoneySupply(save);
  auto place = [&](const std::string& kind) {
    for (int y = -250; y <= 250; y += 16) {
      for (int x = -250; x <= 250; x += 16) {
        const auto point = center + frontier::Vec{static_cast<float>(x),
                                                  static_cast<float>(y)};
        if (frontier::QuoteConstruction(world, save, city, kind, point).ok) {
          return point;
        }
      }
    }
    throw std::runtime_error("No natural site for " + kind);
  };
  const auto house = place("house");
  auto short_of_wood = save;
  short_of_wood.stocks[city][0] = 19;
  const auto blocked = frontier::QuoteBuilding(short_of_wood, city, "house");
  Check(!blocked.ok &&
            blocked.message == frontier::QuoteConstruction(world, short_of_wood,
                                                           city, "house", house)
                                   .message &&
            frontier::QuoteBuilding(save, city, "house").ok,
        "Catalogue and site preview agree on local materials");
  auto housing_plan = save;
  housing_plan.housing[city] = frontier::CityPopulation(housing_plan, city);
  housing_plan.cabinets[city].rules.expand_housing = true;
  frontier::ProposeHousing(world, housing_plan);
  Check(!housing_plan.cabinets[city].rules.building.empty() &&
            housing_plan.buildings.empty() && housing_plan.coins == gold,
        "Full housing suggests a real site without paying during planning");
  auto town = save;
  auto rules = town.cabinets[city].rules;
  rules.building_allowed = true;
  rules.building = "house";
  rules.x = house.x;
  rules.y = house.y;
  Check(frontier::SetDirectives(town, city, rules).ok &&
            frontier::DecideTown(town, city, frontier::CivicPlan::kBalanced).ok,
        "Select an exact proposed site");
  town.skills.erase("gathering");
  Check(!frontier::BeginStrategyTurn(town, &world).ok && town.coins == gold &&
            town.buildings.empty() && !town.turn_steps,
        "Losing construction prerequisites rejects the entire plan");
  town.skills.insert("gathering");
  frontier::ApproveTowns(town, false);
  Check(frontier::BeginStrategyTurn(town, &world).ok &&
            town.coins == gold - 10 && town.buildings.size() == 1 &&
            frontier::MoneySupply(town) == supply,
        "Approved construction uses the same site, charge and footprint");
  world.SyncInfrastructure(save);
  auto crossing = save;
  crossing.roads.push_back(
      {city,
       1,
       {house - frontier::Vec{120, 0}, house + frontier::Vec{120, 0}}});
  Check(
      !frontier::StartConstruction(world, crossing, city, "house", house).ok &&
          crossing.coins == gold,
      "A footprint cannot occupy an existing road");
  save.skills.erase("gathering");
  Check(!frontier::QuoteBuilding(save, city, "house").ok &&
            !frontier::StartConstruction(world, save, city, "house", house).ok,
        "Construction checks ancestors");
  save.skills.insert("gathering");
  Check(!frontier::StartConstruction(world, save, city, "house", center).ok &&
            save.coins == gold && save.stocks[city][0] == 200,
        "Town hall cannot be built over or charged");
  Check(
      frontier::StartConstruction(world, save, city, "house", house).ok &&
          !frontier::StartConstruction(world, save, city, "house", house).ok &&
          !frontier::StartConstruction(world, save, city, "extension", house)
               .ok &&
          save.coins == gold - 10 && save.stocks[city][0] == 180 &&
          !world.Clear(house, save, 10),
      "Paid site reserves the footprint immediately, not the beds");
  const auto forge = place("forge");
  Check(frontier::StartConstruction(world, save, city, "forge", forge).ok &&
            !frontier::FacilityAccess(save, city, "forge"),
        "Scaffolding cannot produce items");
  frontier::Gameplay game;
  auto turn = [&] {
    frontier::ApproveTowns(save, true);
    Check(frontier::BeginStrategyTurn(save, nullptr, ClearDay).ok,
          "Begin building turn");
    Finish(world, save, game);
  };
  turn();
  Check(save.housing[city] == housing && save.buildings.front().remaining == 1,
        "Single turn does not finish buildings");
  const auto path = directory / "construction.json";
  frontier::WriteSave(path, save);
  save = frontier::LoadSave(path);
  turn();
  Check(
      save.housing[city] == housing + 4 &&
          frontier::FacilityAccess(save, city, "forge") &&
          frontier::PickCommandTarget(world, save, forge).structure == "forge",
      "Resume finishes the house and turns the worksite into a selectable "
      "forge");
  Check(frontier::PickCommandTarget(world, save, house).structure == "house",
        "Finished housing is selectable");
  Check(frontier::StartConstruction(world, save, city, "extension", house).ok,
        "Extend a completed house");
  turn();
  turn();
  turn();
  frontier::WriteSave(path, save);
  save = frontier::LoadSave(path);
  Check(save.housing[city] == housing + 6 &&
            !frontier::StartConstruction(world, save, city, "extension", house)
                 .ok &&
            frontier::MoneySupply(save) == supply,
        "Extensions and fees apply once, including after reload");
}
void NaturalOnboarding(const std::filesystem::path& directory) {
  const auto path =
      frontier::CreateSaveSlot(directory / "natural", "Starter", 742019);
  auto save = frontier::LoadSave(path);
  frontier::World world(save.seed);
  world.Request(save.player, 1);
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (world.Pending() && std::chrono::steady_clock::now() < deadline) {
    world.Integrate(32);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  Check(world.Pending() == 0,
        "Natural starting terrain loads on the generation worker");
  world.SyncInfrastructure(save);
  frontier::Gameplay game;
  game.Explore(save, 900, 650, 1, &world);
  Check(frontier::TrainSkill(save, 0).ok &&
            frontier::OrderResident(save, save.controlled_npc, "gather", 0).ok,
        "A new state learns Gathering and gives its first real work order");
  const auto money = frontier::MoneySupply(save);
  for (int turn = 0; turn < 4 && save.gathered < 5; ++turn) {
    frontier::ApproveTowns(save, true);
    frontier::BeginStrategyTurn(save, nullptr, ClearDay);
    Finish(world, save, game);
    game.Explore(save, 900, 650, 1, &world);
  }
  Check(save.gathered >= 5 && frontier::TrainSkill(save, 2).ok &&
            frontier::TrainSkill(save, 3).ok,
        "Natural town geometry supports the first five gathering sites and "
        "Tools unlock");
  int axe = -1;
  for (int i = 0; i < static_cast<int>(frontier::Recipes().size()); ++i) {
    if (frontier::Recipes()[i].result == "axe") {
      axe = i;
      break;
    }
  }
  const auto bench = std::find_if(
      save.facilities.begin(), save.facilities.end(), [&](const auto& f) {
        return f.city == save.home_city && f.kind == "workbench";
      });
  Check(bench != save.facilities.end() && axe >= 0,
        "Starter has a workbench and an axe recipe");
  const auto site = bench->id;
  Check(frontier::CancelResidentOrder(save, save.controlled_npc).ok &&
            frontier::ReportToWork(world, save, save.controlled_npc, site).ok,
        "Gatherer can walk to the bench");
  for (int turn = 0;
       turn < 3 &&
       frontier::GetCitizen(save, save.controlled_npc)->order.kind != "idle";
       ++turn) {
    frontier::ApproveTowns(save, true);
    frontier::BeginStrategyTurn(save, nullptr, ClearDay);
    Finish(world, save, game);
  }
  Check(frontier::QueueProduction(save, axe, save.home_city).ok,
        "A carpenter at the starter workbench can queue an axe");
  for (int turn = 0; turn < 3 && save.city_products[save.home_city]["axe"] == 0;
       ++turn) {
    frontier::ApproveTowns(save, true);
    frontier::BeginStrategyTurn(save, nullptr, ClearDay);
    Finish(world, save, game);
  }
  Check(save.city_products[save.home_city]["axe"] == 1 &&
            frontier::MoneySupply(save) == money,
        "Explicit turns complete the first axe and preserve the closed money "
        "ledger");
  Construction(world, save, directory);
}
void LoadLocalTerrain(frontier::World& world, const frontier::Save& s) {
  world.Request(s.player, 1);
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(10);
  while (world.Pending() && std::chrono::steady_clock::now() < deadline) {
    world.Integrate(32);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  Check(!world.Pending(), "Journey terrain timeout");
  world.SyncInfrastructure(s);
}

// Isolate geometry from moving enemies. Replay accepted orders through the
// actual walker, including the return to a workshop from each reached point.
void RouteAudit(const std::filesystem::path& directory) {
  using namespace frontier;
  std::cout << "seed,kind,distance,accepted,arrived,walked,reversals,waits,"
               "steps,straight_clear\n";
  for (int n = 0; n < 12; ++n) {
    const auto seed = OpeningSeed(n);
    auto s = LoadSave(
        CreateSaveSlot(directory / std::to_string(seed), "Routes", seed));
    World world(seed);
    LoadLocalTerrain(world, s);
    const int id = s.controlled_npc;
    auto* actor = GetCitizen(s, id);
    const auto start = s.player;
    const auto site = std::find_if(
        s.facilities.begin(), s.facilities.end(), [&](const auto& f) {
          return f.city == s.home_city && f.kind == "workbench";
        });
    Check(site != s.facilities.end(), "Missing workshop");
    const auto bench = site->id;
    const auto center = site->position;
    auto walk = [&](const std::string& kind, Vec goal, bool accepted) {
      const bool loop = kind == "roundtrip";
      const auto target = loop ? start : goal;
      const float distance = Length(goal - actor->position) * (loop ? 2 : 1);
      bool straight = true;
      for (int i = 1; i <= 180 && straight; ++i) {
        const auto point =
            actor->position + (goal - actor->position) * (i / 180.f);
        straight = world.Clear(point, s, 12, false, true);
      }
      bool visited = !loop;
      float walked = 0;
      int reversals = 0, waits = 0, steps = 0;
      Vec prev{};
      while (accepted && actor->order.kind != "idle" && steps < 300) {
        ++steps;
        const Vec old = actor->position;
        TickResidentOrder(world, s, *actor, kStrategyStep);
        s.player = actor->position;
        const auto delta = s.player - old;
        if (Length(delta) > .01f) {
          if (delta.x * prev.x + delta.y * prev.y <
              -.5f * Length(delta) * Length(prev)) {
            ++reversals;
          }
          prev = delta;
        }
        if (loop && !visited && Length(s.player - goal) < .1f) {
          visited = true;
          prev = {};
        }
        walked += Length(delta);
        waits += actor->order.retry > 0;
      }
      const bool arrived =
          accepted && visited && actor->order.kind == "idle" &&
          Length(s.player - target) <= (kind == "bench" ? 112 : 8);
      std::cout << seed << ',' << kind << ',' << distance << ',' << accepted
                << ',' << arrived << ',' << walked << ',' << reversals << ','
                << waits << ',' << steps << ',' << straight << '\n';
      Check(!accepted || arrived, "Accepted static route failed to arrive");
      return arrived;
    };
    for (float radius : {96.f, 260.f, 460.f, 720.f}) {
      for (int i = 0; i < 24; ++i) {
        const float angle = i * 3.14159265f / 12;
        const auto goal =
            start + Vec{std::cos(angle), std::sin(angle)} * radius;
        if (!world.Clear(goal, s, 12, false, true) || !world.ActiveAt(goal)) {
          continue;
        }
        s.player = actor->position = start;
        actor->order = {};
        if (walk("move", goal,
                 OrderResidentAt(world, s, id, "move", goal).ok)) {
          walk("bench", center, ReportToWork(world, s, id, bench).ok);
        }
        if (Length(goal - Settlements()[s.home_city].pos) <=
            CityRadius(s, s.home_city)) {
          s.player = actor->position = start;
          actor->order = {};
          walk("roundtrip", goal,
               OrderResidentRoute(world, s, id, {goal, start}).ok);
        }
      }
    }
  }
}

// Use ordinary short move orders. A strait or a mountain can stop the scout.
void SeekContact(frontier::World& world, frontier::Save& s, bool cautious) {
  using namespace frontier;
  const auto* resident = GetCitizen(s, s.controlled_npc);
  if (!cautious && resident->order.kind == "route" &&
      resident->order.retry == 0) {
    return;
  }
  Vec delta{};
  float distance = 1e7f;
  for (int i = 0; i < int(Settlements().size()); ++i) {
    const auto offset = Settlements()[i].pos - s.player;
    if (!s.relations[i].discovered && Length(offset) < distance) {
      delta = offset;
      distance = Length(offset);
    }
  }
  const auto angle = std::atan2(delta.y, delta.x);
  for (float step : {600.f, 300.f, 140.f, 72.f}) {
    if (cautious ? step > 300 : step < 140) {
      continue;
    }
    for (float bend : {0.f, .35f, -.35f, .7f, -.7f, 1.f, -1.f, 1.4f, -1.4f}) {
      if (!cautious && std::abs(bend) > 1) {
        continue;
      }
      const auto p =
          s.player + Vec{std::cos(angle + bend), std::sin(angle + bend)} *
                         std::min(step, distance);
      if (cautious &&
          std::any_of(
              world.chunks.begin(), world.chunks.end(), [&](const auto& entry) {
                const auto& enemies = entry.second.enemies;
                return std::any_of(
                    enemies.begin(), enemies.end(), [&](const auto& enemy) {
                      return !enemy.kind && !s.defeated.contains(enemy.id) &&
                             Length(enemy.pos - p) < 320;
                    });
              })) {
        continue;
      }
      if (OrderResidentAt(world, s, s.controlled_npc, "move", p).ok) {
        return;
      }
    }
  }
}

void PlayStyles(const std::filesystem::path& directory, bool live,
                bool cautious = false) {
  using namespace frontier;
  std::cout
      << "seed,city,people,style,weather,hits,hungry,first_hunger,min_food,min_"
         "morale,food_turns,hold_turns,gathered,crafted,expanded,contact,last_"
         "goal,final_food,final_morale,first_resident_state,farm_turn\n";
  for (int n = 0; n < (cautious ? 30 : 12); ++n) {
    const auto seed = OpeningSeed(n);
    const auto initial = LoadSave(
        CreateSaveSlot(directory / std::to_string(seed), "Styles", seed));
    for (std::string style :
         {"guide_wood", "guide_stone", "approve", "balanced", "industry",
          "rotate", "mixed", "skip_fifth", "skip_third", "early_skip",
          "keep_only", "keep_work", "keep_farm", "two_workers", "two_recover",
          "three_turn_buffer"}) {
      if (cautious && !style.starts_with("guide")) {
        continue;
      }
      Save s = initial;
      World world(seed);
      LoadLocalTerrain(world, s);
      Gameplay game;
      game.Explore(s, 900, 650, 1, &world);
      const int city = s.home_city, founder = s.controlled_npc,
                people = CityPopulation(s, city);
      const auto money = MoneySupply(s);
      const bool guide = style.starts_with("guide");
      const bool farm = style == "keep_farm";
      const auto bench = std::find_if(
          s.facilities.begin(), s.facilities.end(), [&](const auto& f) {
            return f.city == city && f.kind == "workbench";
          });
      Check(bench != s.facilities.end(), "No bench");
      const auto site = bench->id;
      const auto axe =
          std::find_if(Recipes().begin(), Recipes().end(),
                       [](const auto& r) { return r.result == "axe"; });
      Check(axe != Recipes().end(), "No axe");
      auto food = [&] { return s.stocks[city][2] + s.stocks[city][4]; };
      int low = food(), morale = s.city_morale[city], first = 0, hungry = 0,
          hits = 0, holds = 0, food_turns = 0;
      int second = -1, alternative = 0, farm_turn = 0;
      int farmer = founder;
      bool reported = false;
      for (int turn = 1; turn <= 50; ++turn) {
        if (!HasControlled(s)) {
          for (const auto& person : s.citizens) {
            if (person.city == city && person.state == "active" &&
                SelectResident(s, person.npc).ok) {
              LoadLocalTerrain(world, s);
              break;
            }
          }
        }
        Check(HasControlled(s), "No active resident");
        const auto goals = StateGoals(s, city);
        const int goal = OpeningGoalIndex(goals);
        if (guide && goal == 3 && GetCitizen(s, farmer)->state != "active") {
          for (const auto& worker : s.citizens) {
            if (worker.city == city && worker.state == "active" &&
                worker.order.kind == "idle" &&
                SelectResident(s, worker.npc).ok) {
              farmer = worker.npc;
              LoadLocalTerrain(world, s);
              break;
            }
          }
        }
        if (guide && goal >= 5 && s.controlled_npc == farmer) {
          if (!farm_turn) {
            farm_turn = turn - 1;
          }
          for (const auto& worker : s.citizens) {
            if (worker.city == city && worker.npc != farmer &&
                worker.state == "active" && Proficiency(worker, "workbench") &&
                SelectResident(s, worker.npc).ok) {
              break;
            }
          }
        }
        const int id = s.controlled_npc;
        const bool recover =
            (guide && goal == 0) ||
            ((style == "two_recover" || style == "three_turn_buffer") &&
             food() < FoodDemand(people) * 3);
        const auto& order = GetCitizen(s, id)->order;
        if (recover) {
          if (order.kind != "idle" && !(guide && id == farmer)) {
            CancelResidentOrder(s, id);
            reported = false;
          }
          if (second >= 0) {
            CancelResidentOrder(s, second);
            second = -1;
          }
        } else if (style != "keep_only" && !(guide && goal == 1)) {
          if (!HasSkill(s, "gathering")) {
            Check(UnlockProgress(s, "gathering").ok, "Learn Gathering");
          }
          if (turn == 1 && style.starts_with("two_")) {
            for (const auto& c : s.citizens) {
              if (c.npc != id && c.city == city && c.state == "active") {
                second = c.npc;
                break;
              }
            }
            Check(OrderResident(s, second, "gather", 1).ok, "Second worker");
          }
          if (guide && (goal == 2 || goal == 3)) {
            auto* pupil = GetCitizen(s, farmer);
            if (pupil->state == "active" && !pupil->lessons &&
                pupil->order.kind == "idle" &&
                !Study(s, farmer, site, "farming").ok) {
              Check(ReportToWork(world, s, farmer, site).ok,
                    "Report for farming");
            }
          } else if (guide && goal == 4) {
            if (GetCitizen(s, farmer)->order.kind == "idle") {
              Check(OrderResident(s, farmer, "gather", 2).ok,
                    "Repeat farm harvests");
            }
          } else if (guide && id == farmer) {
            // A lone Farmer keeps the food route instead of changing jobs.
          } else if (farm) {
            if (order.kind == "idle" ||
                (order.kind == "gather" && s.plots.empty())) {
              OrderResident(s, id, "plant", 2);
            } else if (order.kind == "plant" && s.plots.size() >= 2) {
              OrderResident(s, id, "gather", 2);
            }
          } else if (s.gathered < 5) {
            if (order.kind == "idle" || order.status == kNoReachableResource) {
              const int good = guide ? (style == "guide_wood" ? 0 : 1)
                               : alternative == 0 ? 2
                                                  : (alternative + 1) % 2;
              ++alternative;
              Check(OrderResident(s, id, "gather", good).ok, "Gather order");
            }
          } else if (s.crafted < 4) {
            if (!HasSkill(s, "tools")) {
              CancelResidentOrder(s, id);
              Check(UnlockProgress(s, "crafting").ok &&
                        UnlockProgress(s, "tools").ok,
                    "Tools");
            }
            if (!reported) {
              reported = ReportToWork(world, s, id, site).ok;
            } else if (cautious && order.kind == "route" &&
                       order.status == "Blocked route; waiting") {
              CancelResidentOrder(s, id);
              for (const auto& person : s.citizens) {
                if (person.npc != id && person.city == city &&
                    Proficiency(person, "workbench") &&
                    ReportToWork(world, s, person.npc, site).ok) {
                  break;
                }
              }
            }
            if (reported &&
                std::none_of(
                    s.production.begin(), s.production.end(),
                    [&](const auto& job) { return job.facility == site; })) {
              QueueProduction(s, axe - Recipes().begin(), city, site);
            }
          } else if (guide && goal == 8) {
            if (!HasSkill(s, "construction")) {
              UnlockProgress(s, "construction");
            }
            ExpandCity(s, city);
          } else if (guide && goal == 9) {
            SeekContact(world, s, cautious);
          } else if (guide && goal == 10 && s.gathered < 10 &&
                     (order.kind == "idle" ||
                      order.status == kNoReachableResource)) {
            OrderResident(s, id, "gather", alternative++ % 3);
          }
        }
        CivicPlan plan = CivicPlan::kReview;
        if (style.starts_with("keep_") ||
            (style == "early_skip" && turn <= 3) ||
            (style == "skip_fifth" && turn % 5 == 0) ||
            (style == "skip_third" && turn % 3 == 0)) {
          plan = CivicPlan::kHold;
        } else if (recover) {
          plan = CivicPlan::kFood;
        } else if (guide && goal == 1) {
          plan = s.stocks[city][0] < 5 ? CivicPlan::kTimber : CivicPlan::kReeds;
        } else if (guide || style == "balanced" ||
                   style == "three_turn_buffer") {
          plan = CivicPlan::kBalanced;
        } else if (style == "industry") {
          plan = CivicPlan::kIndustry;
        } else if (style == "rotate" || style == "mixed") {
          constexpr std::array plans{CivicPlan::kFood, CivicPlan::kReeds,
                                     CivicPlan::kTimber, CivicPlan::kIndustry,
                                     CivicPlan::kBalanced};
          plan = plans[(style == "mixed" ? Hash(seed + turn) : turn) %
                       plans.size()];
        }
        if (plan != CivicPlan::kReview) {
          Check(DecideTown(s, city, plan).ok, "Custom plan");
        }
        ApproveTowns(s, false);
        const auto previous = s.history.empty() ? 0 : s.history.back().id;
        Check(BeginStrategyTurn(s, &world, live ? RollDay : TestDay).ok,
              "Styles turn");
        const auto& office = s.cabinets[city];
        hits += office.day.hit;
        holds += office.plan == CivicPlan::kHold;
        food_turns += office.plan == CivicPlan::kFood;
        Finish(world, s, game);
        if (guide && goal >= 9) {
          LoadLocalTerrain(world, s);
        }
        game.Explore(s, 900, 650, 1, &world);
        Check(MoneySupply(s) == money, "Style ledger");
        low = std::min(low, food());
        morale = std::min(morale, s.city_morale[city]);
        if (std::any_of(s.history.rbegin(), s.history.rend(),
                        [&](const auto& e) {
                          return e.id > previous && e.city == city &&
                                 e.kind == "food_shortage";
                        })) {
          ++hungry;
          if (!first) {
            first = turn;
          }
        }
      }
      const auto goals = StateGoals(s, city);
      if (guide && !goals[8].current) {
        const auto* actor = GetCitizen(s, s.controlled_npc);
        const auto quote =
            CheckProduction(s, axe - Recipes().begin(), city, site);
        std::cerr << seed << ' ' << style << " worker=" << actor->order.kind
                  << " status=" << actor->order.status
                  << " position=" << actor->position.x << ','
                  << actor->position.y << " reported=" << reported
                  << " missing="
                  << (quote.missing.empty() ? "none" : quote.missing.front())
                  << '\n';
      }
      std::cout << seed << ',' << city << ',' << people << ',' << style << ','
                << (live ? "live" : "paired") << ',' << hits << ',' << hungry
                << ',' << first << ',' << low << ',' << morale << ','
                << food_turns << ',' << holds << ',' << s.gathered << ','
                << s.crafted << ',' << goals[8].current << ','
                << goals[9].current << ','
                << goals[OpeningGoalIndex(goals)].title << ',' << food() << ','
                << s.city_morale[city] << ',' << GetCitizen(s, founder)->state
                << ',' << farm_turn << std::endl;
    }
  }
}

// Compare the warehouse-funded Growth buttons with physical planting orders.
// No free stock, forced maturation, personal cargo credit or daily food
// override.
void HouseholdSeasons(const std::filesystem::path& directory,
                      bool farms = false, bool starter = false) {
  using namespace frontier;
  std::cout << "seed,city,people,policy,planted,harvested,first_hunger,hungry,"
               "min_food,min_morale,wood,food";
  if (farms) {
    std::cout << ",last_crop,last_delivery,ready,cargo,status,first_delivery";
  }
  std::cout << '\n';
  for (int n = 0; n < (starter ? 30 : 7); ++n) {
    const auto seed = OpeningSeed(n);
    const auto initial = LoadSave(
        CreateSaveSlot(directory / std::to_string(seed), "Household", seed));
    for (std::string style :
         {"keep_growth", "timber_growth", "keep_gardener", "balanced_gardener",
          "rotate_gardener", "keep_farmer", "balanced_farmer",
          "keep_one_farmer", "keep_two_farmer", "keep_start_farmer",
          "bridge_start_farmer"}) {
      if (starter != style.ends_with("_start_farmer")) {
        continue;
      }
      if (farms && !style.ends_with("farmer")) {
        continue;
      }
      auto s = initial;
      World world(seed);
      LoadLocalTerrain(world, s);
      Gameplay game;
      const auto money = MoneySupply(s);
      const int city = s.home_city, id = s.controlled_npc;
      const int population = CityPopulation(s, city);
      Check(s.plots.size() == (population < 7 ? 2u : 3u) &&
                std::all_of(s.plots.begin(), s.plots.end(),
                            [&](const auto& plot) {
                              return plot.ready && plot.city == city &&
                                     plot.good == 2 && plot.resource.id;
                            }),
            "Founding harvest survives reload");
      if (!starter) {
        // Isolate the original planting experiments from inherited crops.
        s.plots.clear();
      }
      int first_delivery = 0;
      int last_crop = 0, last_delivery = 0;
      Check(UnlockProgress(s, "gathering").ok, "Learn Gathering");
      const bool train = style.ends_with("farmer");
      const int beds = style == "keep_one_farmer"   ? 1
                       : style == "keep_two_farmer" ? 2
                                                    : 3;
      const auto classroom = std::find_if(
          s.facilities.begin(), s.facilities.end(), [&](const auto& f) {
            return f.city == city && TeachesCourse(f.kind, "farming");
          });
      Check(!train || classroom != s.facilities.end(), "Missing training site");
      const auto classroom_id = train ? classroom->id : 0;
      auto harvests = [&] {
        const auto& practice = GetCitizen(s, id)->practice;
        return practice.contains("farming") ? practice.at("farming") : 0;
      };
      auto food = [&] { return s.stocks[city][2] + s.stocks[city][4]; };
      int planted = s.plots.size(), harvested = 0, hungry = 0, first = 0,
          low = food(), morale = s.city_morale[city];
      for (int turn = 1; turn <= 360; ++turn) {
        const auto plots = static_cast<int>(s.plots.size());
        const auto* actor = GetCitizen(s, id);
        if (train && !Proficiency(*actor, "farming")) {
          if (!actor->lessons && !Study(s, id, classroom_id, "farming").ok &&
              actor->order.kind == "idle") {
            Check(ReportToWork(world, s, id, classroom_id).ok,
                  "Reach training site");
          }
        } else if (starter) {
          if (actor->order.kind == "idle") {
            Check(OrderResident(s, id, "gather", 2).ok,
                  "Gather founding crops");
          }
        } else if (beds < 3 && actor->order.kind == "idle") {
          if (plots == beds) {
            Check(OrderResident(s, id, "gather", 2).ok, "Gather planted fruit");
          } else {
            bool ordered = false;
            for (int i = 0; i < 64 && !ordered; ++i) {
              const float angle = i * .09817477f;
              const auto point = Settlements()[city].pos +
                                 Vec{std::cos(angle), std::sin(angle)} * 326.f;
              ordered =
                  OrderResidentAt(world, s, id, "plant_berries", point).ok;
            }
            Check(ordered, "Choose an exact planting site");
          }
        } else if (style.ends_with("growth")) {
          for (int i = plots - 1; i >= 0; --i) {
            if (s.plots[i].ready && HarvestPlot(s, i).ok) {
              ++harvested;
            }
          }
          while (s.plots.size() < 3 && PlantResource(s, city, 2).ok) {
            ++planted;
          }
        } else if (beds == 3) {
          const auto& order = GetCitizen(s, id)->order;
          if (order.kind == "idle" || (order.kind == "gather" && !plots)) {
            Check(OrderResident(s, id, "plant", 2).ok, "Plant berries");
          } else if (order.kind == "plant" && plots == 3) {
            Check(OrderResident(s, id, "gather", 2).ok, "Gather fruit");
          }
        }
        auto plan = CivicPlan::kBalanced;
        if (style.starts_with("keep_") || (starter && first_delivery)) {
          plan = CivicPlan::kHold;
        } else if (style == "timber_growth") {
          plan = CivicPlan::kTimber;
        } else if (style == "rotate_gardener") {
          plan = turn % 2 ? CivicPlan::kTimber : CivicPlan::kReeds;
        }
        const auto previous = s.history.empty() ? 0 : s.history.back().id;
        Check(DecideTown(s, city, plan).ok &&
                  BeginStrategyTurn(s, &world, TestDay).ok,
              "Household turn");
        const auto initial_xp = harvests();
        const int before = GetCitizen(s, id)->cargo.berries;
        Finish(world, s, game);
        if (train && harvests() > initial_xp) {
          last_crop = turn;
        }
        if (train && (before > 0 || harvests() > initial_xp) &&
            GetCitizen(s, id)->cargo.berries == 0 &&
            GetCitizen(s, id)->order.kind == "gather") {
          last_delivery = turn;
          if (!first_delivery) {
            first_delivery = turn;
          }
        }
        if (train || style.ends_with("gardener")) {
          const int change = static_cast<int>(s.plots.size()) - plots;
          planted += std::max(0, change);
          harvested = train ? harvests() : harvested + std::max(0, -change);
        }
        Check(MoneySupply(s) == money, "Household ledger");
        low = std::min(low, food());
        morale = std::min(morale, s.city_morale[city]);
        if (std::any_of(s.history.rbegin(), s.history.rend(),
                        [&](const auto& event) {
                          return event.id > previous && event.city == city &&
                                 event.kind == "food_shortage";
                        })) {
          ++hungry;
          if (!first) {
            first = turn;
          }
        }
      }
      std::cout << seed << ',' << city << ',' << population << ',' << style
                << ',' << planted << ',' << harvested << ',' << first << ','
                << hungry << ',' << low << ',' << morale << ','
                << s.stocks[city][0] << ',' << food();
      if (farms) {
        const auto* worker = GetCitizen(s, id);
        std::cout << ',' << last_crop << ',' << last_delivery << ','
                  << std::count_if(s.plots.begin(), s.plots.end(),
                                   [](const auto& plot) { return plot.ready; })
                  << ',' << worker->cargo.berries << ',' << worker->order.status
                  << ',' << first_delivery;
      }
      std::cout << std::endl;
    }
  }
}

// Exercise the real order and turn loops without fixture terrain, free
// technology, extra materials or the synthetic labor used by OpeningAudit.
void OpeningJourneys(const std::filesystem::path& directory) {
  using namespace frontier;
  std::cout << "seed,scenario,people,first_delivery,berries,tools,first_axe,"
               "axes,low_food,minimum_morale,hungry_turns,food_plan_turns,no_"
               "sites_turns,gathered,workshop_zero_crew,wild_bushes,"
               "seen_bushes,harvested_bushes,local_sites,seen_sites,bushes_"
               "unblocked_by_map\n";
  for (int seed : {742019, 42, 503, 814013, 12233, 90321}) {
    auto initial = LoadSave(
        CreateSaveSlot(directory / std::to_string(seed), "Journey", seed));
    for (std::string mode :
         {"berries", "rush", "adaptive", "paced", "reserve", "orchard"}) {
      const bool rush = mode == "rush";
      auto s = initial;
      World world(s.seed);
      LoadLocalTerrain(world, s);
      Gameplay game;
      const int city = s.home_city;
      const int people = CityPopulation(s, city);
      const auto money = MoneySupply(s);
      const int id = s.controlled_npc;
      const auto bench = std::find_if(
          s.facilities.begin(), s.facilities.end(), [&](const auto& f) {
            return f.city == city && f.kind == "workbench";
          });
      Check(bench != s.facilities.end(), "Missing starter workbench");
      const auto site = bench->id;
      const auto axe = std::find_if(
          Recipes().begin(), Recipes().end(),
          [](const auto& recipe) { return recipe.result == "axe"; });
      Check(axe != Recipes().end(), "Missing axe");
      const int recipe = axe - Recipes().begin();
      auto food = [&] { return s.stocks[city][2] + s.stocks[city][4]; };
      auto axes = [&] {
        const auto& products = s.city_products[city];
        const auto it = products.find("axe");
        return it == products.end() ? 0 : it->second;
      };
      auto busy = [&] {
        return std::any_of(
            s.production.begin(), s.production.end(),
            [&](const auto& job) { return job.facility == site; });
      };
      const int reserve = mode == "reserve" ? 5 : mode == "paced" ? 4 : 0;
      int blocked = 0;
      int low = food(), morale = s.city_morale[city], hungry = 0,
          recoveries = 0, waiting = 0;
      int delivered = 0, first_delivery = 0, tools = 0, first_axe = 0,
          queued = 0;
      bool reported = false;
      game.Explore(s, 900, 650, 1, &world);
      Check(UnlockProgress(s, "gathering").ok, "Learn Gathering");
      Check(OrderResident(s, id, "gather", 2).ok, "Gather berries");
      std::vector<int> others;
      for (const auto& c : s.citizens) {
        if (rush && c.city == city && c.npc != id && c.state == "active") {
          others.push_back(c.npc);
        }
      }
      for (int npc : others) {
        Check(OrderResident(s, npc, "gather", 0).ok, "Gather timber");
      }
      int idle_turns = 0;
      int alternative = 0;
      for (int turn = 1; turn <= 50; ++turn) {
        if (mode == "orchard" && alternative >= 3 && s.gathered < 5) {
          // Once wood, stone and reeds have been tried, grow the missing sites.
          const auto& order = GetCitizen(s, id)->order;
          const int plots = static_cast<int>(s.plots.size());
          if (order.kind == "plant" && plots >= 5 - s.gathered) {
            Check(OrderResident(s, id, "gather", 2).ok,
                  "Wait for the berry crop");
          } else if (order.kind == "gather" && idle_turns &&
                     plots < 5 - s.gathered) {
            Check(OrderResident(s, id, "plant", 2).ok,
                  "Plant berries from the warehouse");
          }
        } else if (!rush && mode != "berries" && !tools && idle_turns >= 1 &&
                   s.gathered < 5) {
          CancelResidentOrder(s, id);
          Check(OrderResident(s, id, "gather",
                              std::array{0, 1, 3, 2}[alternative++ % 4])
                    .ok,
                "Change gathering target");
          idle_turns = 0;
        }
        const bool recover = food() < FoodDemand(people) * (rush ? 2 : 5);
        if (recover) {
          ++recoveries;
          for (int npc : others) {
            CancelResidentOrder(s, npc);
          }
          others.clear();
        }
        if (!tools && s.gathered >= 5) {
          UnlockProgress(s, "crafting");
          if (UnlockProgress(s, "tools").ok) {
            tools = turn;
            CancelResidentOrder(s, id);
          }
        }
        if (tools && !reported) {
          reported = ReportToWork(world, s, id, site).ok;
        }
        if (reported && queued < 4 && food() >= FoodDemand(people) * reserve &&
            !busy()) {
          const auto result = QueueProduction(s, recipe, city, site);
          if (result.ok) {
            ++queued;
          }
        }
        if (recover) {
          Check(DecideTown(s, city, CivicPlan::kFood).ok, "Choose food");
        }
        ApproveTowns(s, false);
        blocked += busy() &&
                   PreviewTown(s, city, s.cabinets[city].plan).available == 0;
        const auto previous = s.history.empty() ? 0 : s.history.back().id;
        Check(BeginStrategyTurn(s, &world, TestDay).ok, "Journey turn");
        const auto gathered = s.gathered;
        while (s.turn_steps > 0) {
          const auto before = GetCitizen(s, id)->cargo.berries;
          AdvanceReady(world, s, game, 1);
          const auto after = GetCitizen(s, id)->cargo.berries;
          if (before > after && !tools &&
              GetCitizen(s, id)->order.kind == "gather") {
            delivered += before - after;
            if (!first_delivery) {
              first_delivery = turn;
            }
          }
        }
        game.Explore(s, 900, 650, 1, &world);
        Check(MoneySupply(s) == money, "Journey money");
        if (axes() && !first_axe) {
          first_axe = turn;
        }
        const auto& order = GetCitizen(s, id)->order;
        idle_turns = gathered == s.gathered && order.kind == "gather"
                         ? idle_turns + 1
                         : 0;
        waiting += order.status == kNoReachableResource;
        low = std::min(low, food());
        morale = std::min(morale, s.city_morale[city]);
        hungry += std::any_of(
            s.history.rbegin(), s.history.rend(), [&](const auto& event) {
              return event.id > previous && event.city == city &&
                     event.kind == "food_shortage";
            });
      }
      // Count the whole town, including unexplored sites. Natural resources
      // stay in the chunk after picking; harvested IDs mark depleted sites.
      const auto center = Settlements()[city].pos;
      const float radius = CityRadius(s, city);
      const auto lo = ChunkAt(center - Vec{radius + 10, radius + 10});
      const auto hi = ChunkAt(center + Vec{radius + 10, radius + 10});
      int bushes = 0, seen = 0, picked = 0, sites = 0, known = 0, unblocked = 0;
      for (int y = lo.y; y <= hi.y; ++y) {
        for (int x = lo.x; x <= hi.x; ++x) {
          const auto& chunk = world.chunks.at({x, y});
          for (const auto& r : chunk.resources) {
            if (Length(r.pos - center) > radius || ResourceGood(r.kind) > 3) {
              continue;
            }
            ++sites;
            const bool explored = ExploredAt(s.explored, r.pos);
            known += explored;
            if (r.kind == ResourceKind::kBerry) {
              ++bushes;
              seen += explored;
              picked += s.harvested.contains(r.id);
              // Probe an identical position with only the fog of war removed.
              if (explored && !s.harvested.contains(r.id) &&
                  !QuoteResidentAt(world, s, id, "harvest", r.pos, r.id).ok) {
                auto mapped = s;
                const auto first = MapCell(center - Vec{radius, radius});
                const auto last = MapCell(center + Vec{radius, radius});
                for (int row = first.y; row <= last.y; ++row) {
                  for (int col = first.x; col <= last.x; ++col) {
                    mapped.explored.insert({col, row});
                  }
                }
                unblocked +=
                    QuoteResidentAt(world, mapped, id, "harvest", r.pos, r.id)
                        .ok;
              }
            }
          }
        }
      }
      std::cout << seed << ',' << mode << ',' << people << ',' << first_delivery
                << ',' << delivered << ',' << tools << ',' << first_axe << ','
                << axes() << ',' << low << ',' << morale << ',' << hungry << ','
                << recoveries << ',' << waiting << ',' << s.gathered << ','
                << blocked << ',' << bushes << ',' << seen << ',' << picked
                << ',' << sites << ',' << known << ',' << unblocked
                << std::endl;
    }
  }
}
void Benchmark(frontier::World& world, const frontier::Save& initial) {
  using Clock = std::chrono::steady_clock;
  std::vector<double> samples;
  const auto deadline = Clock::now() + std::chrono::seconds(5);
  auto save = initial;
  frontier::Gameplay game;
  while (Clock::now() < deadline) {
    if (save.turn_steps == 0) {
      save = initial;
      game = frontier::Gameplay{};
      frontier::OrderResident(save, save.controlled_npc, "gather", 0);
      frontier::ApproveTowns(save, true);
      frontier::BeginStrategyTurn(save);
    }
    const auto start = Clock::now();
    frontier::AdvanceStrategyTurn(world, save, game, 8);
    samples.push_back(
        std::chrono::duration<double, std::milli>(Clock::now() - start)
            .count());
  }
  std::sort(samples.begin(), samples.end());
  std::cout << "CPU-only strategy resolution: samples=" << samples.size()
            << " p95_ms=" << samples[samples.size() * 95 / 100]
            << " max_ms=" << samples.back()
            << " (8 steps, excludes rendering)\n";
}
}  // namespace
int main(int argc, char** argv) {
  const auto directory =
      std::filesystem::temp_directory_path() /
      ("forest-strategy-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    if (argc == 2 && std::string(argv[1]) == "--routes") {
      RouteAudit(directory);
      std::filesystem::remove_all(directory);
      return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--minerals") {
      MineralAudit();
      return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--sites") {
      SiteAudit();
      return 0;
    }
    if (argc == 2 && (std::string(argv[1]) == "--opening" ||
                      std::string(argv[1]) == "--policies" ||
                      std::string(argv[1]) == "--seasons" ||
                      std::string(argv[1]) == "--resilience")) {
      OpeningAudit(argv[1]);
      return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--balance-stress") {
      Balance(TestDay, 40000);
      return 0;
    }
    if (argc == 2 && (std::string(argv[1]) == "--balance-paired" ||
                      std::string(argv[1]) == "--balance-holdout")) {
      Balance(TestDay, 10000, std::string(argv[1]) == "--balance-holdout");
      return 0;
    }
    if (argc == 2 && (std::string(argv[1]) == "--balance-long" ||
                      std::string(argv[1]) == "--balance-calm")) {
      Balance(std::string(argv[1]) == "--balance-long" ? frontier::RollDay
                                                       : ClearDay,
              10000);
      return 0;
    }
    if (argc == 2 && (std::string(argv[1]) == "--balance" ||
                      std::string(argv[1]) == "--balance-live")) {
      Balance(std::string(argv[1]) == "--balance-live" ? frontier::RollDay
                                                       : TestDay);
      return 0;
    }
    std::filesystem::create_directories(directory);
    if (argc == 2 && std::string(argv[1]) == "--starter-farms") {
      HouseholdSeasons(directory, true, true);
      std::filesystem::remove_all(directory);
      return 0;
    }
    if (argc == 2 && (std::string(argv[1]) == "--households" ||
                      std::string(argv[1]) == "--farms")) {
      HouseholdSeasons(directory, std::string(argv[1]) == "--farms");
      std::filesystem::remove_all(directory);
      return 0;
    }
    if (argc == 2 && (std::string(argv[1]) == "--styles" ||
                      std::string(argv[1]) == "--styles-live" ||
                      std::string(argv[1]) == "--guide")) {
      PlayStyles(directory, std::string(argv[1]) == "--styles-live",
                 std::string(argv[1]) == "--guide");
      std::filesystem::remove_all(directory);
      return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--journeys") {
      OpeningJourneys(directory);
      std::filesystem::remove_all(directory);
      return 0;
    }
    const auto save = Initial();
    TownDecisions(save, directory);
    Conditions(save, directory);
    MunicipalProjects(save, directory);
    RegionalCraft(save, directory);
    IndependentCraft(save, directory);
    CouncilDecisions(save);
    ForeignEconomy(save);
    frontier::World world(save.seed);
    Letters(save, directory);
    Terrain(world);
    Chronicle(world, save, directory);
    Terrain(world);
    Turns(world, save, directory);
    Terrain(world);
    TargetedWork(world, save);
    SurfaceHarvests(world, save);
    Terrain(world);
    PlantAndUnload(world, save);
    Economy(save);
    Terrain(world);
    Voyage(world, save, directory);
    Terrain(world);
    CombatOrders(world, save, directory);
    Terrain(world);
    GuardTactics(world, save);
    SettlementAndVictory(save);
    League(save);
    Biomes();
    NaturalOnboarding(directory);
    if (argc == 2 && std::string(argv[1]) == "--benchmark") {
      Terrain(world);
      Benchmark(world, save);
    }
    std::filesystem::remove_all(directory);
    std::cout << "Strategy turns, exact orders, cargo, upkeep, climate and "
                 "clean schema passed\n";
  } catch (const std::exception& error) {
    std::filesystem::remove_all(directory);
    std::cerr << error.what() << '\n';
    return 1;
  }
}
