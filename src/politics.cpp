#include "politics.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include "adventure.hpp"
#include "careers.hpp"
#include "conditions.hpp"
#include "freight.hpp"
#include "nation.hpp"
#include "progress.hpp"
#include "resident_orders.hpp"
#include "settlement_system.hpp"

namespace frontier {
namespace {
int Food(const Save& save, int city) {
  return save.stocks[city][2] + save.stocks[city][4];
}
bool Known(const Save& save, int city) {
  return city >= 0 && city < static_cast<int>(save.cabinets.size()) &&
         (OwnsCity(save, city) || save.relations[city].discovered);
}
int Outlook(const Save& save, int city) {
  const int governor = save.cabinets[city].governor;
  const int bias = static_cast<int>(Hash(save.seed + governor) % 3) - 1;
  return std::clamp(
      Food(save, city) / std::max(1, FoodDemand(CityPopulation(save, city))) +
          bias,
      0, 12);
}
const CityTask* OpenOrder(const Save& save, const Dispatch& letter) {
  for (const auto& task : save.city_tasks) {
    if (task.id == letter.task && task.city == letter.city &&
        task.kind == "trade" && !task.accepted && !task.completed &&
        !task.escrow && (!task.expires || task.expires > save.game_time)) {
      return &task;
    }
  }
  return nullptr;
}
bool CanSupplyCapital(const Save& save, int city) {
  const int home = save.home_city;
  return !OwnsCity(save, city) && OwnsCity(save, home) &&
         save.relations[city].opinion >= 20 && FreightCityAccess(save, city) &&
         Food(save, city) >= 30 &&
         Food(save, home) < save.cabinets[home].reserve *
                                FoodDemand(CityPopulation(save, home)) &&
         ConnectedCities(save, city, home) &&
         std::none_of(
             save.freight_carts.begin(), save.freight_carts.end(),
             [home](const auto& cart) {
               return cart.to == home && cart.quantity > 0 &&
                      (cart.good == 2 || cart.good == 4) &&
                      cart.product.empty();
             });
}
int FundingGap(const Save& save, int city) {
  return std::max(0, BuildingCost(save, city) - save.treasury[city]);
}
bool NeedsRoad(const Save& save, int city) {
  return FundingGap(save, city) > 0 &&
         !MerchantRouteOpen(save, save.home_city, city) &&
         std::none_of(
             save.roads.begin(), save.roads.end(), [&](const auto& road) {
               return (road.from == save.home_city && road.to == city) ||
                      (road.to == save.home_city && road.from == city);
             });
}
void Contact(Save& save, int city, const std::string& kind,
             const CityTask* task = nullptr) {
  auto& cabinet = save.cabinets[city];
  if (cabinet.next_contact > save.turn ||
      std::any_of(save.dispatches.begin(), save.dispatches.end(),
                  [city](const auto& d) { return d.city == city; })) {
    return;
  }
  Dispatch letter{
      save.next_entity++,    city,          kind,
      task ? task->id : 0,   save.turn + 4, task ? task->quantity : 0,
      task ? task->price : 0};
  if (kind == "grant") {
    letter.price = FundingGap(save, city);
    // The bill supersedes this quote. Leave the following day available
    // for a road request or a named resettlement application.
    letter.expires = save.turn + 3;
  }
  if (kind == "migration") {
    const int npc = MigrationCandidate(save, city);
    if (npc < 0) {
      return;
    }
    letter.task = static_cast<uint64_t>(npc) + 1;
    letter.price = 5;
  }
  if (kind == "supplies") {
    letter.quantity = 8;
    letter.price = save.relations[city].treaty == Treaty::kAlliance ? 8 : 16;
  }
  letter.event =
      RecordHistory(save, "proposal", DispatchTerms(save, letter), city,
                    cabinet.governor, 0, cabinet.last_event, letter.price);
  cabinet.last_event = letter.event;
  if (kind == "aid") {
    cabinet.forecast = Outlook(save, city);
    cabinet.review_turn = save.turn + 1;
  }
  cabinet.next_contact = kind == "grant" ? letter.expires : save.turn + 6;
  save.dispatches.push_back(letter);
}
bool Active(const Save& save, const Dispatch& d) {
  if (!Known(save, d.city) || save.turn >= d.expires) {
    return false;
  }
  const auto& relation = save.relations[d.city];
  if (d.kind == "supplies") {
    return CanSupplyCapital(save, d.city) && d.quantity == 8 &&
           d.price == (relation.treaty == Treaty::kAlliance ? 8 : 16);
  }
  if (d.kind == "aid") {
    return OwnsCity(save, d.city) &&
           Food(save, d.city) < save.cabinets[d.city].reserve *
                                    FoodDemand(CityPopulation(save, d.city));
  }
  if (d.kind == "repairs") {
    return OwnsCity(save, d.city) && save.city_morale[d.city] < 70;
  }
  if (OwnsCity(save, d.city)) {
    return false;
  }
  if (d.kind == "truce") {
    return relation.treaty == Treaty::kWar;
  }
  if (relation.treaty == Treaty::kWar || relation.opinion < 0) {
    return false;
  }
  if (d.kind == "road") {
    return NeedsRoad(save, d.city);
  }
  if (d.kind == "migration") {
    return d.task && d.task == static_cast<uint64_t>(
                                   MigrationCandidate(save, d.city) + 1);
  }
  if (d.kind == "grant") {
    return d.price > 0 && d.price == FundingGap(save, d.city) &&
           relation.opinion >= 20 &&
           save.turn % kMaintenancePeriod >= kMaintenancePeriod - 3;
  }
  if (d.kind == "alliance") {
    return relation.treaty != Treaty::kAlliance && relation.opinion >= 30;
  }
  const auto* task = OpenOrder(save, d);
  return task && save.treasury[d.city] >= 40 + d.price && d.quantity > 0 &&
         d.quantity == task->quantity &&
         d.price == task->price + d.rounds * std::max(1, d.quantity / 2);
}
Action Relief(Save& save, int city) {
  const auto& cabinet = save.cabinets[city];
  if (save.treasury[city] < 50 ||
      Food(save, city) <
          cabinet.reserve * FoodDemand(CityPopulation(save, city)) ||
      save.stocks[city][0] < 3 || save.city_morale[city] >= 70) {
    return {false,
            "Need 3 wood, 50 town coins, food reserves and morale below 70"};
  }
  save.treasury[city] -= 10;
  save.region_fund += 10;
  save.stocks[city][0] -= 3;
  save.city_morale[city] += 8;
  RecordHistory(save, "public_works",
                "Repaired homes: 3 wood, 10 town coins, +8 morale", city,
                cabinet.governor, -1, 0, -10);
  return {true, "Repairs complete · morale +8"};
}
void Govern(Save& save, int city) {
  auto& cabinet = save.cabinets[city];
  if (cabinet.rules.rest >= 0) {
    const auto* resident = GetCitizen(save, cabinet.rules.rest);
    if (!resident || resident->city != city || resident->state != "active") {
      cabinet.rules.rest = -1;
    }
  }
  for (auto& expiry : cabinet.rules.until) {
    if (expiry && expiry <= save.turn) {
      expiry = 0;
    }
  }
  if (cabinet.allowance && save.turn >= cabinet.mandate_until) {
    cabinet.allowance = 0;
    RecordHistory(save, "mandate", "Spending authority expired", city,
                  cabinet.governor);
  }
  if (cabinet.review_turn && save.turn >= cabinet.review_turn) {
    const int actual =
        Food(save, city) / std::max(1, FoodDemand(CityPopulation(save, city)));
    RecordHistory(save, "forecast",
                  "Food remaining: forecast " +
                      std::to_string(std::max(0, cabinet.forecast - 1)) +
                      " turns, actual " + std::to_string(actual) +
                      " after deliveries and consumption",
                  city, cabinet.governor, -1, cabinet.last_event, actual);
    cabinet.review_turn = 0;
  }
  if (cabinet.governor >= 0) {
    const auto* c = GetCitizen(save, cabinet.governor);
    if (!c || c->city != city || c->state != "active") {
      RecordHistory(save, "office",
                    "Governor left office; spending authority revoked", city,
                    cabinet.governor);
      cabinet.governor = -1;
      cabinet.allowance = 0;
      cabinet.rules.until.fill(0);
    }
  }
  if (cabinet.governor < 0 && !cabinet.vacant) {
    const Citizen* successor = nullptr;
    auto score = [&](const Citizen& candidate) {
      const int ambition = Hash(save.seed + candidate.npc + 73) % 10;
      return candidate.reputation + ambition +
             (candidate.origin == city ? 5 : 0);
    };
    for (const auto& c : save.citizens) {
      if (c.city == city && c.state == "active" &&
          (!successor || score(c) > score(*successor))) {
        successor = &c;
      }
    }
    if (successor) {
      AppointGovernor(save, city, successor->npc);
    }
  }
  for (int role = 0; role < 2; ++role) {
    auto& officer = cabinet.advisers[role];
    if (officer.vacant) {
      continue;
    }
    const auto* incumbent = GetCitizen(save, officer.npc);
    if (incumbent && incumbent->city == city && incumbent->state == "active" &&
        officer.npc != cabinet.governor) {
      continue;
    }
    if (officer.npc >= 0) {
      RecordHistory(save, "office",
                    role ? "Marshal left office" : "Treasurer left office",
                    city, officer.npc);
      officer.npc = -1;
    }
    for (const auto& candidate : save.citizens) {
      if (candidate.city == city && candidate.state == "active" &&
          candidate.npc != cabinet.governor &&
          candidate.npc != cabinet.advisers[1 - role].npc) {
        StaffOffice(save, city, role, candidate.npc);
        break;
      }
    }
  }
  if (cabinet.governor < 0) {
    return;
  }
  if (Food(save, city) <
      cabinet.reserve * FoodDemand(CityPopulation(save, city))) {
    Contact(save, city, "aid");
  } else if (save.city_morale[city] < 70) {
    if (cabinet.allowance >= 10 && Relief(save, city).ok) {
      cabinet.allowance -= 10;
    } else {
      Contact(save, city, "repairs");
    }
  }
}
void ForeignPolicy(Save& save, int city) {
  UpdateObjective(save, city);
  auto& c = save.cabinets[city];
  auto& r = save.relations[city];
  if (c.governor < 0) {
    for (const auto& npc : MakeNpcs()) {
      if (npc.settlement == city && npc.ruler) {
        c.governor = npc.id;
        c.appointed = save.turn;
        RecordHistory(save, "succession",
                      npc.name + " resumed rule of " + HouseName(save, city),
                      city, npc.id);
        break;
      }
    }
  }
  if (r.treaty == Treaty::kTruce && c.treaty_until &&
      save.turn >= c.treaty_until) {
    r.treaty = Treaty::kPeace;
    c.treaty_until = 0;
    c.last_event = RecordHistory(save, "treaty",
                                 "Truce expired; peaceful relations resumed",
                                 city, c.governor, 0, c.last_event);
  }
  if (!r.discovered) {
    return;
  }
  if (r.treaty == Treaty::kWar) {
    if (Food(save, city) < 12 || !RemainingTownGuards(save, city) ||
        (c.maintenance > c.paid) || save.city_morale[city] < 35) {
      Contact(save, city, "truce");
    }
    return;
  }
  if (c.broken >= 3 && c.broken > c.fulfilled && r.treaty != Treaty::kTruce &&
      r.opinion < 5 && save.city_morale[city] >= 60 &&
      RemainingTownGuards(save, city)) {
    r.treaty = Treaty::kWar;
    r.opinion = -60;
    save.city_opinions[city][save.home_city] =
        save.city_opinions[save.home_city][city] = r.opinion;
    c.last_event = RecordHistory(save, "war",
                                 "War declared after repeated broken contracts",
                                 city, c.governor, 0, c.last_event);
    return;
  }
  if (r.opinion < 0) {
    return;
  }
  if (save.strategy_mode && save.turn >= kMaintenancePeriod) {
    if (save.turn % kMaintenancePeriod == 1 &&
        MigrationCandidate(save, city) >= 0) {
      Contact(save, city, "migration");
    }
    if (c.maintenance > c.paid && NeedsRoad(save, city)) {
      Contact(save, city, "road");
    } else if (save.turn % kMaintenancePeriod == kMaintenancePeriod - 3 &&
               r.opinion >= 20 && FundingGap(save, city)) {
      Contact(save, city, "grant");
    }
  }
  if (r.treaty == Treaty::kPeace && r.opinion >= 40 && c.fulfilled > c.broken) {
    Contact(save, city, "alliance");
  }
  if (CanSupplyCapital(save, city)) {
    Contact(save, city, "supplies");
  }
  const CityTask* best = nullptr;
  for (const auto& task : save.city_tasks) {
    if (task.city != city || task.kind != "trade" || task.completed ||
        task.accepted || task.price + 40 > save.treasury[city] ||
        task.expires <= save.game_time) {
      continue;
    }
    if (!best || task.good == 2) {
      best = &task;
    }
  }
  if (best) {
    Contact(save, city, "trade", best);
  }
}
bool ReadyGuard(const Save& save, const Citizen& c) {
  return OwnsCity(save, c.city) && c.state == "active" && c.trained &&
         c.job == "guard" && !c.weapon.empty() && !c.underwater &&
         c.health > 0 && ResearchBranchKnown(save, "militia");
}
}  // namespace

std::string HouseName(const Save& save, int city) {
  static constexpr std::array names{"Alder", "Northwind", "Ash",   "Vale",
                                    "Thorn", "Reed",      "Iron",  "Pine",
                                    "Salt",  "Ember",     "Rowan", "Flint"};
  return "House " + std::string(names[Hash(save.seed + city) % names.size()]) +
         " of " + Settlements().at(city).name;
}
std::string StateName(const Save& save, int state) {
  if (state < 0) {
    return "World";
  }
  const int origin = state == 0 ? save.home_city : state - 1;
  return origin >= 0 && origin < static_cast<int>(Settlements().size())
             ? Settlements()[origin].name +
                   (state == 0 ? " Commonwealth" : " Crown")
             : "World";
}
void InitializeRealms(Save& save) {
  if (!save.cabinets.empty()) {
    return;
  }
  save.cabinets.resize(save.stocks.size());
  const auto natives = MakeNpcs();
  std::vector<std::pair<int, int>> founders;
  for (const auto& npc : natives) {
    if (npc.ruler) {
      founders.emplace_back(
          -static_cast<int>(
              2 + Hash(save.seed ^ static_cast<uint64_t>(npc.settlement)) % 9),
          npc.id);
    }
  }
  std::sort(founders.begin(), founders.end());
  std::vector<uint64_t> origins(save.stocks.size());
  for (const auto& [year, id] : founders) {
    const auto& npc = natives.at(id);
    const int city = npc.settlement;
    auto& cabinet = save.cabinets[city];
    if (!OwnsCity(save, city)) {
      cabinet.governor = npc.id;
    }
    const auto& town = Settlements()[city];
    const auto& type = GetContent().towns[town.type];
    const auto house = HouseName(save, city);
    origins[city] =
        RecordHistory(save, "foundation",
                      house + " founded a " + type.name + " settlement", city);
    save.history.back().turn = year * kDaysPerYear;
  }
  for (const auto& npc : natives) {
    if (!npc.ruler) {
      continue;
    }
    const int city = npc.settlement;
    const auto& type = GetContent().towns[Settlements()[city].type];
    RecordHistory(save, "legend",
                  npc.name + " inherited the " + type.teacher +
                      " tradition of " + HouseName(save, city),
                  city, npc.id, -1, origins[city]);
    save.history.back().turn = -kDaysPerYear;
  }
  for (const auto& c : save.citizens) {
    if (OwnsCity(save, c.city) && save.cabinets[c.city].governor < 0 &&
        c.state == "active") {
      AppointGovernor(save, c.city, c.npc);
    } else if (OwnsCity(save, c.city) && c.state == "active") {
      const auto& seats = save.cabinets[c.city].advisers;
      if (seats[0].npc < 0) {
        StaffOffice(save, c.city, 0, c.npc);
      } else if (seats[1].npc < 0) {
        StaffOffice(save, c.city, 1, c.npc);
      }
    }
  }
}
Action AppointGovernor(Save& save, int city, int npc) {
  const auto* c = GetCitizen(save, npc);
  if (!Known(save, city) || !OwnsCity(save, city) || save.turn_steps || !c ||
      c->city != city || c->state != "active") {
    return {false, "Select an active local resident"};
  }
  auto& office = save.cabinets[city];
  if (office.governor == npc) {
    return {false, "Already governor"};
  }
  office.governor = npc;
  office.vacant = false;
  for (auto& officer : office.advisers) {
    if (officer.npc == npc) {
      officer = {};
    }
  }
  office.rules.until.fill(0);
  if (office.plan > CivicPlan::kHold) {
    office.plan = CivicPlan::kReview;
  }
  office.appointed = save.turn;
  office.allowance = 0;
  office.review_turn = 0;
  std::erase_if(save.dispatches,
                [city](const auto& d) { return d.city == city; });
  RecordHistory(save, "office", ResidentName(save, npc) + " appointed governor",
                city, npc);
  return {true, "Governor appointed · advice only"};
}
Action StaffOffice(Save& save, int city, int role, int npc) {
  if (save.turn_steps || !Known(save, city) || !OwnsCity(save, city) ||
      role < 0 || role > 2 || npc < -1) {
    return {false, "Office unavailable"};
  }
  auto& cabinet = save.cabinets[city];
  if (role == 2) {
    if (npc >= 0) {
      return AppointGovernor(save, city, npc);
    }
    if (cabinet.governor < 0) {
      return {false, "Already vacant"};
    }
    RecordHistory(save, "office", "Governor dismissed", city, cabinet.governor);
    cabinet.governor = -1;
    cabinet.vacant = true;
    cabinet.allowance = 0;
    cabinet.review_turn = 0;
    cabinet.rules.until.fill(0);
    cabinet.plan = CivicPlan::kReview;
    std::erase_if(save.dispatches,
                  [city](const auto& d) { return d.city == city; });
    return {true, "Governor dismissed · mandates revoked"};
  }
  const auto* c = GetCitizen(save, npc);
  auto& seat = cabinet.advisers[role];
  if (seat.npc == npc && (npc >= 0 || seat.vacant)) {
    return {false, "Office unchanged"};
  }
  if (npc >= 0 &&
      (!c || c->city != city || c->state != "active" ||
       npc == cabinet.governor || npc == cabinet.advisers[1 - role].npc)) {
    return {false, "Choose another active local resident"};
  }
  const std::string title = role ? "Marshal" : "Treasurer";
  const auto text = title + (npc < 0 ? " dismissed" : " appointed");
  RecordHistory(save, "office", text, city, npc < 0 ? seat.npc : npc);
  seat = {npc, save.turn, npc < 0};
  return {true, text};
}
std::string AdviserOpinion(const Save& save, int city, int role) {
  const auto& cabinet = save.cabinets.at(city);
  const auto& officer = cabinet.advisers.at(role);
  const auto* c = GetCitizen(save, officer.npc);
  if (!c || c->city != city || c->state != "active") {
    return "Vacant · appoint a local resident";
  }
  const int ambition = Hash(save.seed + c->npc + 73) % 10;
  const bool local = c->origin == city;
  const bool cautious = ambition < 5;
  const std::string motive = std::string(local ? "Town first" : "State first") +
                             (cautious ? " · cautious. " : " · ambitious. ");
  const auto plan = PreviewTown(save, city, GovernorChoice(save, city));
  const int expense =
      plan.overhead + plan.order.price + (plan.build_sawmill ? 20 : 0);
  const bool short_food =
      Food(save, city) <
      (cabinet.reserve + (cautious ? 2 : 0) + local) * FoodDemand(plan.workers);
  if (role) {
    if (short_food) {
      return motive +
             "Protect rations · favor food over sales. The garrison needs a "
             "reserve.";
    }
    return motive +
           (cautious || save.stocks[city][0] < 24
                ? "Keep timber for repairs · block wood sales."
                : "Favor industry · surplus timber can fund expansion.");
  }
  if (save.treasury[city] < (local ? 70 : 50) ||
      expense > plan.proceeds + (cautious ? 0 : 10)) {
    return motive + "Protect cash · defer investment. Forecast expenses: " +
           std::to_string(expense) + " coins.";
  }
  return motive + (cautious
                       ? "Build cash reserves · sell surplus before expanding."
                       : "Invest spare funds · prioritize industry over "
                         "immediate returns.");
}
Action SetMandate(Save& save, int city, int allowance, int reserve) {
  if (save.turn_steps || !Known(save, city) || !OwnsCity(save, city) ||
      allowance < 0 || allowance > 100 || reserve < 1 || reserve > 10 ||
      save.cabinets[city].governor < 0) {
    return {false, "Choose a governor and valid limits"};
  }
  auto& c = save.cabinets[city];
  c.allowance = allowance;
  c.mandate_until = allowance ? save.turn + 12 : 0;
  if (c.reserve != reserve) {
    c.plan = CivicPlan::kReview;
  }
  c.reserve = reserve;
  RecordHistory(save, "mandate",
                "Repairs budget " + std::to_string(allowance) +
                    " coins; food floor " + std::to_string(reserve) + " turns",
                city, c.governor);
  return {true, "Governor limits updated"};
}
void ChangeOwner(Save& save, int city, int owner, const std::string& reason) {
  const int previous = save.owners.at(city);
  if (previous == owner) {
    return;
  }
  save.owners[city] = owner;
  if (city < static_cast<int>(save.cabinets.size())) {
    auto& cabinet = save.cabinets[city];
    cabinet.governor = -1;
    cabinet.vacant = false;
    cabinet.rules = {};
    cabinet.advisers = {};
    cabinet.objective.clear();
    cabinet.supplier = -1;
    cabinet.horizon = 0;
    cabinet.report.clear();
    cabinet.allowance = 0;
    cabinet.plan = CivicPlan::kReview;
    cabinet.preference = CivicPlan::kBalanced;
    cabinet.spending_limit = 20;
    cabinet.allow_exports = true;
    cabinet.allow_mill = true;
    cabinet.protected_good = -1;
    cabinet.approved_terms = {};
    cabinet.reserve = 3;
    cabinet.review_turn = 0;
    cabinet.treaty_until = 0;
    std::erase_if(save.dispatches,
                  [city](const auto& d) { return d.city == city; });
  }
  const auto link = RecordHistory(save, "sovereignty",
                                  reason + ": " + StateName(save, previous) +
                                      " to " + StateName(save, owner),
                                  city, -1, previous);
  if (std::find(save.owners.begin(), save.owners.end(), previous) ==
      save.owners.end()) {
    RecordHistory(save, "dissolution",
                  StateName(save, previous) + " lost its last town", city, -1,
                  previous, link);
  }
}
void RememberDeal(Save& save, CityTask& task, const std::string& outcome) {
  if (task.kind != "trade" || !Known(save, task.city)) {
    return;
  }
  auto& c = save.cabinets[task.city];
  if (outcome == "Delivered") {
    ++c.fulfilled;
  }
  if (outcome == "Defaulted") {
    ++c.broken;
    auto& opinion = save.relations[task.city].opinion;
    opinion = std::max(-100, opinion - 2);
    save.city_opinions[task.city][save.home_city] =
        save.city_opinions[save.home_city][task.city] = opinion;
  }
  c.last_event = RecordHistory(
      save, "contract",
      outcome + " #" + std::to_string(task.id) + ": " +
          std::to_string(task.quantity) + " " + GoodName(task.good) + " for " +
          std::to_string(task.price) + " coins",
      task.city, c.governor, 0,
      task.commitment ? task.commitment : c.last_event, task.price);
  if (outcome == "Accepted") {
    task.commitment = c.last_event;
  }
}
std::string DispatchTerms(const Save& save, const Dispatch& d) {
  const auto& office = save.cabinets.at(d.city);
  if (d.kind == "migration") {
    return ResidentName(save, static_cast<int>(d.task - 1)) +
           " seeks a new home after two unpaid bills. Sponsor a wagon to " +
           Settlements()[save.home_city].name +
           " for 5 state coins. Arrival requires housing and 5 berries.";
  }
  if (d.kind == "road") {
    return "We missed upkeep and have no open route to your capital. Review a "
           "road to our market. You choose the route and approve construction "
           "costs separately.";
  }
  if (d.kind == "grant") {
    return "Treasury: " + std::to_string(save.treasury[d.city]) +
           " coins. Upkeep: " + std::to_string(BuildingCost(save, d.city)) +
           ". Request: " + std::to_string(d.price) +
           " state coins as a grant. No repayment.";
  }
  if (d.kind == "supplies") {
    return ResidentName(save, office.governor) + " offers 8 food for " +
           std::to_string(d.price) + " coins. Payment held until arrival at " +
           Settlements()[save.home_city].name + ". War can block the road.";
  }
  if (d.kind == "aid") {
    return ResidentName(save, office.governor) + " estimates " +
           std::to_string(Outlook(save, d.city)) +
           " turns of food. Verified: " + std::to_string(Food(save, d.city)) +
           " for " + std::to_string(CityPopulation(save, d.city)) +
           " people. Send up to 12 by road or risk hunger; carts may be "
           "delayed.";
  }
  if (d.kind == "repairs") {
    return "Repair homes for 10 town coins and 3 wood. Gain 8 morale; less "
           "timber for industry.";
  }
  if (d.kind == "alliance") {
    return "Reliable deliveries earned an alliance offer. Pay 10 state coins "
           "for closer ties.";
  }
  if (d.kind == "truce") {
    return "The garrison seeks peace. Pay 25 state coins for a 12-turn truce.";
  }
  const auto* task = OpenOrder(save, d);
  if (!task) {
    return "Order no longer available";
  }
  return "Shortage: " + std::to_string(d.quantity) + " " +
         GoodName(task->good) + " for " + std::to_string(d.price) +
         " coins. Deliver within 30 turns. Past deals: " +
         std::to_string(office.fulfilled) + " kept / " +
         std::to_string(office.broken) + " broken.";
}
Action AnswerDispatch(Save& save, uint64_t id, const std::string& answer) {
  auto it = std::find_if(save.dispatches.begin(), save.dispatches.end(),
                         [id](const auto& d) { return d.id == id; });
  if (save.turn_steps || it == save.dispatches.end() || !Active(save, *it)) {
    return {false, "Offer expired or conditions changed"};
  }
  const int city = it->city;
  auto& c = save.cabinets[city];
  if (answer == "counter" && it->kind == "trade" && it->rounds < 2) {
    const int increase = std::max(1, it->quantity / 2);
    if (c.broken > c.fulfilled ||
        save.treasury[city] - it->price - increase < 40) {
      return {false, "Buyer refuses: trust or treasury reserve too low"};
    }
    it->price += increase;
    ++it->rounds;
    it->event = RecordHistory(save, "counteroffer", DispatchTerms(save, *it),
                              city, c.governor, 0, it->event, it->price);
    c.last_event = it->event;
    return {true, "Counteroffer received; review the new price"};
  }
  Action result{true, "Declined without payment"};
  if (answer == "accept") {
    if (it->kind == "migration") {
      result = SponsorMigration(save, city, static_cast<int>(it->task - 1));
    } else if (it->kind == "road") {
      result = {true, "Review the proposed route; construction is optional"};
    } else if (it->kind == "grant") {
      if (save.coins < it->price) {
        return {false, "Not enough state coins"};
      }
      save.coins -= it->price;
      save.treasury[city] += it->price;
      result = {true, "Granted " + std::to_string(it->price) + " state coins"};
    } else if (it->kind == "trade") {
      auto& task =
          *std::find_if(save.city_tasks.begin(), save.city_tasks.end(),
                        [&](const auto& t) { return t.id == it->task; });
      const auto original = task.price;
      task.price = it->price;
      result = AcceptCityTask(save, task.id);
      if (!result.ok) {
        task.price = original;
      }
    } else if (it->kind == "supplies") {
      const int good = save.stocks[city][2] >= save.stocks[city][4] ? 2 : 4;
      result = HireMerchant(save, city, save.home_city, good, it->quantity,
                            it->price);
    } else if (it->kind == "repairs") {
      result = Relief(save, city);
    } else if (it->kind == "aid") {
      result = {false, "Need a connected donor with surplus food and a cart"};
      for (int from = 0; from < static_cast<int>(save.stocks.size()); ++from) {
        if (!OwnsCity(save, from) || from == city) {
          continue;
        }
        const int spare =
            Food(save, from) - save.cabinets[from].reserve *
                                   FoodDemand(CityPopulation(save, from));
        const int good = save.stocks[from][2] >= save.stocks[from][4] ? 2 : 4;
        const int count = std::min({spare, save.stocks[from][good], 12});
        if (count > 0 && DispatchFreight(save, from, city, good, count).ok) {
          result = {true, "Relief cart dispatched"};
          break;
        }
      }
    } else {
      result = Diplomacy(save, city, it->kind == "alliance" ? 3 : 1);
      if (result.ok && it->kind == "truce") {
        c.treaty_until = save.turn + 12;
      }
    }
  } else if (answer != "decline") {
    return {false, "Unknown response"};
  }
  if (result.ok) {
    c.last_event = RecordHistory(save, "response", answer + ": " + it->kind,
                                 city, c.governor, 0, it->event);
    save.dispatches.erase(it);
  }
  return result;
}
void FinishPolitics(Save& save) {
  InitializeRealms(save);
  ReceiveMigrants(save);
  for (auto& c : save.citizens) {
    if (c.commander < 0) {
      continue;
    }
    const auto* leader = GetCitizen(save, c.commander);
    if (!leader || leader->commander != leader->npc || leader->city != c.city ||
        !ReadyGuard(save, *leader) || !ReadyGuard(save, c)) {
      c.commander = -1;
    }
  }
  std::erase_if(save.freight_carts, [](const auto& cart) {
    return cart.charter && cart.route.empty();
  });
  std::erase_if(save.dispatches, [&](const auto& d) {
    if (Active(save, d)) {
      return false;
    }
    RecordHistory(save, "withdrawn", "Closed " + d.kind + " proposal", d.city,
                  -1, 0, d.event);
    return true;
  });
  for (int city = 0; city < static_cast<int>(save.cabinets.size()); ++city) {
    if (OwnsCity(save, city)) {
      Govern(save, city);
    } else {
      ForeignPolicy(save, city);
    }
  }
  MatchRoadMarket(save);
}
Action CommissionUnit(Save& save, int commander,
                      const std::vector<int>& members) {
  const auto* leader = GetCitizen(save, commander);
  if (save.turn_steps || !leader || !ReadyGuard(save, *leader)) {
    return {false, "Select an armed Militia guard"};
  }
  if (members.size() > 8 ||
      (members.size() == 8 &&
       std::find(members.begin(), members.end(), commander) == members.end())) {
    return {false, "Up to eight guards including the commander"};
  }
  for (int id : members) {
    const auto* c = GetCitizen(save, id);
    if (!c || c->city != leader->city || !ReadyGuard(save, *c) ||
        (c->commander >= 0 && c->commander != commander)) {
      return {false, "Use unassigned armed guards from the same town"};
    }
  }
  if (leader->commander >= 0 && leader->commander != commander) {
    return {false, "Already in another unit"};
  }
  for (auto& c : save.citizens) {
    if (c.commander == commander) {
      c.commander = -1;
    }
  }
  if (!members.empty()) {
    GetCitizen(save, commander)->commander = commander;
    for (int id : members) {
      GetCitizen(save, id)->commander = commander;
    }
  }
  RecordHistory(save, "muster",
                members.empty() ? "Unit disbanded" : "Guard unit formed",
                leader->city, commander);
  return {true, members.empty() ? "Unit disbanded" : "Unit ready"};
}
Action MarchUnit(const World& world, Save& save, int commander, Vec goal,
                 bool commit) {
  const auto* leader = GetCitizen(save, commander);
  if (!leader || leader->commander != commander || save.turn_steps ||
      !ReadyGuard(save, *leader)) {
    return {false, "Form a unit first"};
  }
  std::vector<std::pair<int, Vec>> moves;
  for (const auto& c : save.citizens) {
    if (c.commander != commander || c.state != "active") {
      continue;
    }
    if (!ReadyGuard(save, c) || c.city != leader->city ||
        CityAt(save, c.position) != leader->city ||
        (Weapon(c.weapon).kind == "bow" && c.cargo.ammo < 1)) {
      return {false, "Unit needs local trained guards and ammunition"};
    }
    const int n = static_cast<int>(moves.size());
    const Vec target = goal + Vec{36.f * (n % 3), 36.f * (n / 3)};
    const auto quote = QuoteResidentAt(world, save, c.npc, "move", target);
    if (!quote.ok) {
      return quote;
    }
    moves.emplace_back(c.npc, target);
  }
  const int food = static_cast<int>(moves.size());
  if (food < 2 || Food(save, leader->city) < food) {
    return {false, "Need two guards and one ration per guard"};
  }
  if (commit) {
    Save staged = save;
    for (const auto& [id, point] : moves) {
      const auto order = OrderResidentAt(world, staged, id, "move", point);
      if (!order.ok) {
        return order;
      }
    }
    auto& stock = staged.stocks[leader->city];
    const int berries = std::min(food, stock[2]);
    stock[2] -= berries;
    stock[4] -= food - berries;
    RecordHistory(staged, "march",
                  "Column departed with " + std::to_string(food) + " rations",
                  leader->city, commander, -1, 0, food);
    for (const auto& [id, point] : moves) {
      GetCitizen(save, id)->order = std::move(GetCitizen(staged, id)->order);
    }
    save.stocks[leader->city] = stock;
    MarkTownOrder(save, leader->city);
    save.history = std::move(staged.history);
    save.history_archive = std::move(staged.history_archive);
  }
  return {true, "March in formation · " + std::to_string(food) + " food"};
}
}  // namespace frontier
