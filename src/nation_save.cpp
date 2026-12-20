#include <cmath>
#include <map>
#include <stdexcept>
#include <unordered_set>
#include <utility>

#include "adventure.hpp"
#include "alpine.hpp"
#include "careers.hpp"
#include "conditions.hpp"
#include "construction.hpp"
#include "discoveries.hpp"
#include "exchange.hpp"
#include "freight.hpp"
#include "management_actions.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "settlement_system.hpp"
#include "vessels.hpp"

namespace frontier {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Vec, x, y)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Mountain, summit, height, seed)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(RidgeRecord, peak, surveyed, surveyed_by,
                                   provisions, pioneers, winter, first, state,
                                   date, ascents, remaining, anchors, hoist,
                                   partner, partner_state, contract_end,
                                   proceeds, camps, events)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(RopeTeam, city, state, peak, members, start,
                                   lane, stage, progress, food, gear, fatigue,
                                   rest, exposure, cargo, extraction, departure,
                                   returning, sheltered, rescued, cache_order,
                                   used_lanes, direct_pitches, equipment,
                                   status)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(BaseCamp, peak, position, state, founded,
                                   founders, coastal)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(AlpineState, bases, records, teams, samples,
                                   kits, orders, tools)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Edition, publisher, writer, turn,
                                   coordinates)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Finding, subject, site, city, author, state,
                                   date, access, readers, released, reporter,
                                   log, exclusive, until, ridge, editions,
                                   counters)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Registry, entries, trust, prestige, policies,
                                   queue)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MarinePod, animals, condition)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(
    Logbook, mission, departure, storms, observations, sightings, treaty_turns,
    distress, rescue, raft_turns, survivor, catch_count, iron, lot, quantity,
    track, settler, settler_home, pickup, kit, supply_trips, companions,
    field_food, field_turns, acclimatization, summit_reached, ridge_target)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(CoastResident, level, posting, lessons,
                                   shifts, lost_turn)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(CoastalShip, sail_turn, allowance, sailed,
                                   arrived, construction, hull, destination,
                                   cargo, rations, leg, deliveries, exchanged,
                                   returning, lost, founding, position, course)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(CoastalFleet, visits, pilotage, post_level,
                                   second, sail_turn, allowance, sailed,
                                   arrived, timber, reeds, provisions,
                                   construction, hull, destination, cargo,
                                   rations, leg, deliveries, imports, exchanged,
                                   returning, lost, factor_post, founding,
                                   factor_food, factor_stores, position, course)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Coast, summit, first_climber, summit_turn,
                                   ascents, manual, manuscripts, residents,
                                   names, contact, surveyed, catalogued, trust,
                                   treaty_until, iron, market, settlers, food,
                                   morale, stage, building, exports, fleet)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ImportHouse, stock, sales)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(VoyageReport, ship, crew, result, turn,
                                   track, chart)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FreightLot, good, quantity, price, fee,
                                   transit_turns)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FreightNotice, source, buyer, source_owner,
                                   buyer_owner, outward, back, expires)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FreightJob, terms, pickup, rounds, due,
                                   returning, escrow, advance_percent, departed)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SeaContract, client, owner, berth, pickup,
                                   quantity, escrow, preparation, fee, goods,
                                   advance_percent, departed)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(DockedHull, model, ship_id,
                                                hull, launched, voyages,
                                                merchant)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MerchantLine, good, amount, back_good,
                                   back_amount, trips)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PortWorks, level, upgrading, exchanging,
                                   reserve, good, stored, load, worker, home,
                                   cart, trip, from_store, to_store)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Port, city, dock, construction, builder,
                                   model, ship_id, hull, launched, voyages,
                                   captain, sailor, captain_home, sailor_home,
                                   position, destination, good, cargo, rations,
                                   phase, course, leg, consignment, storm)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(CivicOrder, recipe, facility, artisan,
                                   supplier, good, quantity, price, building, x,
                                   y)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Directives, targets, until, product_target,
                                   purchases, building_allowed, expand_housing,
                                   building, x, y, rest, recipe)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Officer, npc, since, vacant)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(DayConditions, hazard, hit)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(TownQuote, turn, available, workers, wood,
                                   berries, reeds, fish, morale, overhead,
                                   export_good, proceeds, build_sawmill, order,
                                   crew, opening, projected, harvest, material,
                                   repairs)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(
    Cabinet, governor, appointed, allowance, reserve, fulfilled, broken,
    next_contact, treaty_until, last_event, memorial, sawmill, mandate_until,
    review_turn, forecast, plan, preference, spending_limit, allow_exports,
    workforce, allow_mill, protected_good, approved_terms, rules, advisers,
    report, objective, horizon, supplier, vacant, day, maintenance, paid)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Dispatch, id, city, kind, task, expires,
                                   quantity, price, rounds, event)
namespace {
using Json = nlohmann::json;
Json PackInventory(const Inventory& inv) {
  Json goods = Json::array();
  for (int g = 0; g < kGoodTypes; ++g) {
    goods.push_back(GoodCount(inv, g));
  }
  return {{"goods", goods},
          {"potions", inv.potions},
          {"campfires", inv.campfires},
          {"axe", inv.axe},
          {"pickaxe", inv.pickaxe},
          {"rod", inv.rod},
          {"boat", inv.boat},
          {"ship", inv.ship},
          {"submarine", inv.submarine},
          {"sonar", inv.sonar},
          {"oxygen", inv.oxygen},
          {"ammo", inv.ammo},
          {"repairs", inv.repairs}};
}
void Require(bool condition, const char* message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}
Inventory UnpackInventory(const Json& j) {
  Inventory inv;
  auto goods = j.at("goods").get<std::array<int, kGoodTypes>>();
  for (int g = 0; g < kGoodTypes; ++g) {
    Require(goods[g] >= 0 && goods[g] <= 1000000, "Invalid resident cargo");
    GoodCount(inv, g) = goods[g];
  }
  inv.potions = j.at("potions");
  inv.campfires = j.at("campfires");
  inv.axe = j.at("axe");
  inv.pickaxe = j.at("pickaxe");
  inv.rod = j.at("rod");
  inv.boat = j.at("boat");
  inv.ship = j.at("ship");
  inv.submarine = j.at("submarine");
  inv.sonar = j.at("sonar");
  inv.oxygen = j.at("oxygen");
  inv.ammo = j.at("ammo");
  inv.repairs = j.at("repairs");
  Require(inv.potions >= 0 && inv.potions <= 1000000 && inv.campfires >= 0 &&
              inv.campfires <= 1000 && inv.ammo >= 0 && inv.ammo <= 1000000 &&
              inv.repairs >= 0 && inv.repairs <= 1000000,
          "Invalid resident supplies");
  return inv;
}
Vec Position(const Json& j) {
  Vec p{j.at(0).get<float>(), j.at(1).get<float>()};
  Require(std::isfinite(p.x) && std::isfinite(p.y) && Length(p) <= 2e6,
          "Invalid resident position");
  return p;
}
bool KnownRecipe(const std::string& id) {
  for (const auto& r : Recipes()) {
    if (r.id == id) {
      return true;
    }
  }
  return false;
}
void ValidateProduct(const std::string& product, int count) {
  if (ScrapGood(product) >= 0) {
    Require(count >= 0 && count <= 1000000, "Invalid recycling stock");
    return;
  }
  if (product.starts_with("issue:")) {
    Require(Specialty(product.substr(6)) && count >= 0 && count <= 1,
            "Invalid household allocation");
    return;
  }
  if (product.starts_with("exhibit:")) {
    Require(Specialty(product.substr(8)) && count >= 0 && count <= 1,
            "Invalid town exhibit");
    return;
  }
  bool known = product == "outfit:traveler";
  for (const auto& r : Recipes()) {
    known = known || product == r.result ||
            (r.result == "armor" && product == "outfit:leather_armor");
  }
  Require(known && count >= 0 && count <= 1000000, "Invalid warehouse product");
}
}  // namespace
nlohmann::json WriteNation(const Save& save) {
  Json j{{"enabled", save.nation}};
  if (!save.nation) {
    return j;
  }
  j["state_trait"] = save.state_trait;
  j["planet_turns"] = kPlanets.at(save.planet).turns;
  j["controlled"] = save.controlled_npc;
  j["strategy_mode"] = save.strategy_mode;
  j["turn"] = save.turn;
  j["turn_steps"] = save.turn_steps;
  j["city_morale"] = save.city_morale;
  j["charter_victory"] = save.charter_victory;
  j["completed_commissions"] = save.completed_commissions;
  j["region_fund"] = save.region_fund;
  j["money_supply"] = save.money_supply;
  j["exchange"] = WriteExchange(save.exchange);
  j["ports"] = save.ports;
  j["ship_names"] = save.ship_names;
  j["coasts"] = save.coasts;
  j["registry"] = save.registry;
  j["alpine"] = save.alpine;
  j["pods"] = save.pods;
  // Integer keys serialize as an array of pairs. Keep its order stable
  // even when a mid-turn reload changes the hash table's bucket layout.
  j["fishing_pressure"] = std::map<uint64_t, int>(save.fishing_pressure.begin(),
                                                  save.fishing_pressure.end());
  j["imports"] = save.imports;
  j["reports"] = save.reports;
  j["circuits"] = save.circuits;
  j["world_circuit"] = {save.circumnavigator, save.circumnavigation_turn,
                        save.circumnavigation_ship};
  j["discoverers"] = save.discoverers;
  j["survey_camps"] = save.survey_camps;
  j["freshwater"] = save.freshwater;
  j["freight_board"] = save.freight_board;
  j["freight_rating"] = save.freight_rating;
  j["next_freight_board"] = save.next_freight_board;
  for (size_t i = 0; i < save.ports.size(); ++i) {
    j["ports"][i]["works"] = save.ports[i].works;
    const auto& yard = save.ports[i].works;
    j["ports"][i]["annexes"] = {
        {"mask", yard.annexes},      {"building", yard.building},
        {"inner", yard.inner},       {"rotating", yard.rotating},
        {"repairer", yard.repairer}, {"turns", yard.repair_turns},
        {"charts", yard.charts},     {"soundings", save.ports[i].soundings}};
    const auto& ship = save.ports[i];
    j["ports"][i]["log"] = ship.log;
    j["ports"][i]["sailing"] = {ship.sail_turn, ship.allowance, ship.sailed,
                                ship.stopped};
    if (save.ports[i].freight.rounds) {
      j["ports"][i]["freight"] = save.ports[i].freight;
    }
    j["ports"][i]["merchant"] = save.ports[i].merchant;
    j["ports"][i]["stations"] = ship.stations;
    j["ports"][i]["spares"] = ship.spares;
    j["ports"][i]["water_turns"] = ship.water_turns;
    j["ports"][i]["specialist"] = ship.specialist;
    j["ports"][i]["specialist_home"] = ship.specialist_home;
    j["ports"][i]["fitting"] = save.ports[i].fitting;
    if (save.ports[i].line.trips) {
      j["ports"][i]["line"] = save.ports[i].line;
    }
    if (save.ports[i].contract.client >= 0) {
      j["ports"][i]["contract"] = save.ports[i].contract;
    }
  }
  j["wrecks"] = save.wrecks;
  for (size_t i = 0; i < save.wrecks.size(); ++i) {
    j["wrecks"][i]["merchant"] = save.wrecks[i].merchant;
    j["wrecks"][i]["log"] = save.wrecks[i].log;
    j["wrecks"][i]["spares"] = save.wrecks[i].spares;
    j["wrecks"][i]["specialist"] = save.wrecks[i].specialist;
  }
  j["next_entity"] = save.next_entity;
  j["economy_cycle"] = save.economy_cycle;
  j["production_time"] = save.production_time;
  j["city_products"] = save.city_products;
  j["housing"] = save.housing;
  j["cabinets"] = save.cabinets;
  for (size_t city = 0; city < save.cabinets.size(); ++city) {
    if (save.cabinets[city].greenhouse) {
      j["cabinets"][city]["greenhouse"] = true;
    }
  }
  j["research_topic"] = save.research_topic;
  j["research_left"] = save.research_left;
  j["dispatches"] = save.dispatches;
  if (!save.local_artisans.empty()) {
    auto& masters = j["local_artisans"] = Json::array();
    for (const auto& worker : save.local_artisans) {
      masters.push_back({{"npc", worker.npc},
                         {"city", worker.city},
                         {"site", worker.workplace},
                         {"health", worker.health},
                         {"position", {worker.position.x, worker.position.y}},
                         {"practice", worker.practice}});
    }
  }
  if (!save.buildings.empty()) {
    auto& projects = j["construction"];
    for (const auto& site : save.buildings) {
      projects.push_back({{"city", site.city},
                          {"kind", site.kind},
                          {"position", {site.position.x, site.position.y}},
                          {"remaining", site.remaining}});
    }
  }
  j["residents"] = Json::array();
  for (const auto& c : save.citizens) {
    Json waypoints = Json::array();
    for (Vec point : c.order.waypoints) {
      waypoints.push_back({point.x, point.y});
    }
    j["residents"].push_back(
        {{"npc", c.npc},
         {"position", {c.position.x, c.position.y}},
         {"cargo", PackInventory(c.cargo)},
         {"background", c.background},
         {"weapons", c.weapons},
         {"clothes", c.clothes},
         {"vessels", c.vessels},
         {"underwater", c.underwater},
         {"air", c.air},
         {"sonar_ready", c.sonar_ready},
         {"work_priority", c.work_priority},
         {"origin", c.origin},
         {"practice", c.practice},
         {"skin", c.skin},
         {"workplace", c.workplace},
         {"studying", c.studying},
         {"lessons", c.lessons},
         {"teacher", c.teacher},
         {"navigation_mentor", c.navigation_mentor},
         {"explorer_parent", c.explorer_parent},
         {"discoveries", c.discoveries},
         {"commander", c.commander},
         {"renown", c.renown},
         {"reputation", c.reputation},
         {"hull", c.hull},
         {"vehicle", c.vehicle},
         {"order",
          {{"kind", c.order.kind},
           {"good", c.order.good},
           {"phase", c.order.phase},
           {"status", c.order.status},
           {"target", c.order.target},
           {"planted", c.order.planted},
           {"exact", c.order.exact},
           {"site", {c.order.site.x, c.order.site.y}},
           {"destination", {c.order.destination.x, c.order.destination.y}},
           {"progress", c.order.progress},
           {"next_update", c.order.next_update},
           {"waypoints", waypoints},
           {"waypoint", c.order.waypoint}}}});
  }
  j["production"] = Json::array();
  for (const auto& job : save.production) {
    j["production"].push_back({{"id", job.id},
                               {"facility", job.facility},
                               {"source", job.source},
                               {"destination", job.destination},
                               {"recipe", job.recipe},
                               {"due", job.due},
                               {"materials", job.materials},
                               {"artisan", job.artisan},
                               {"fee", job.fee}});
  }
  j["plots"] = Json::array();
  for (const auto& p : save.plots) {
    j["plots"].push_back({{"city", p.city},
                          {"good", p.good},
                          {"due", p.due},
                          {"ready", p.ready},
                          {"resource_id", p.resource.id},
                          {"position", {p.resource.pos.x, p.resource.pos.y}}});
  }
  j["tasks"] = Json::array();
  for (const auto& t : save.city_tasks) {
    j["tasks"].push_back({{"id", t.id},
                          {"city", t.city},
                          {"kind", t.kind},
                          {"good", t.good},
                          {"quantity", t.quantity},
                          {"price", t.price},
                          {"escrow", t.escrow},
                          {"accepted", t.accepted},
                          {"completed", t.completed},
                          {"reward", t.reward},
                          {"baseline", t.baseline},
                          {"commitment", t.commitment},
                          {"expires", t.expires},
                          {"product", t.product}});
  }
  j["shipments"] = Json::array();
  for (const auto& s : save.shipments) {
    j["shipments"].push_back({{"id", s.id},
                              {"from", s.from},
                              {"to", s.to},
                              {"good", s.good},
                              {"quantity", s.quantity},
                              {"due", s.due}});
  }
  j["freight_carts"] = Json::array();
  for (const auto& cart : save.freight_carts) {
    Json route = Json::array();
    for (const auto& point : cart.route) {
      route.push_back({{"position", {point.position.x, point.position.y}},
                       {"road", point.road},
                       {"city", point.city}});
    }
    j["freight_carts"].push_back(
        {{"id", cart.id},
         {"city", cart.city},
         {"position", {cart.position.x, cart.position.y}},
         {"facing", {cart.facing.x, cart.facing.y}},
         {"from", cart.from},
         {"to", cart.to},
         {"good", cart.good},
         {"product", cart.product},
         {"quantity", cart.quantity},
         {"returning", cart.returning},
         {"charter", cart.charter},
         {"payment", cart.payment},
         {"passenger", cart.passenger},
         {"status", cart.status},
         {"route", route},
         {"waypoint", cart.waypoint},
         {"next_update", cart.next_update}});
  }
  j["travelers"] = Json::array();
  for (const auto& t : save.travelers) {
    j["travelers"].push_back({{"npc", t.npc},
                              {"name", t.name},
                              {"city", t.city},
                              {"accepted", t.accepted},
                              {"declined", t.declined}});
  }
  return j;
}
void ReadNation(const nlohmann::json& j, Save& save) {
  save.nation = j.at("enabled");
  if (!save.nation) {
    return;
  }
  Require(save.campaign && save.urban && save.adventure,
          "Nation lacks campaign metadata");
  // The slot browser may be displaying another seed. Validate against this
  // save's own geography without touching the live generation worker.
  const auto locations = GenerateSettlements(save.seed);
  Require(locations.size() == save.stocks.size(), "Invalid town count");
  save.controlled_npc = j.at("controlled");
  save.strategy_mode = j.at("strategy_mode").get<bool>();
  save.turn = j.at("turn").get<int64_t>();
  save.turn_steps = j.at("turn_steps");
  save.city_morale = j.at("city_morale").get<std::vector<int>>();
  save.charter_victory = j.at("charter_victory");
  save.completed_commissions = j.at("completed_commissions");
  Require(save.completed_commissions >= 0 &&
              save.completed_commissions <= 1000000000,
          "Invalid completed commission count");
  Require(
      save.city_morale.size() == save.stocks.size() &&
          std::all_of(save.city_morale.begin(), save.city_morale.end(),
                      [](int morale) { return morale >= 0 && morale <= 100; }),
      "Invalid town morale");
  Require(save.turn >= 0 && save.turn <= 1000000000 && save.turn_steps >= 0 &&
              save.turn_steps <= 300 &&
              (save.strategy_mode || save.turn_steps == 0),
          "Invalid strategy turn state");
  save.region_fund = j.at("region_fund");
  save.money_supply = j.at("money_supply");
  save.next_entity = j.at("next_entity");
  save.economy_cycle = j.at("economy_cycle");
  save.production_time = j.at("production_time").get<double>();
  save.city_products =
      j.at("city_products").get<decltype(save.city_products)>();
  save.housing = j.at("housing").get<decltype(save.housing)>();
  Require(
      std::isfinite(save.production_time) && save.production_time >= 0 &&
          save.production_time <= 1e12 && save.region_fund >= 0 &&
          save.money_supply > 0 && save.next_entity > 0 &&
          save.next_entity < (1ULL << 60) && save.economy_cycle >= -1 &&
          save.economy_cycle <= static_cast<int64_t>(save.game_time / 120) &&
          save.city_products.size() == save.stocks.size() &&
          save.housing.size() == save.stocks.size(),
      "Invalid nation accounts");
  auto city_ok = [&](int city) {
    return city >= 0 && city < static_cast<int>(save.stocks.size());
  };
  auto deadline = [&](double time) {
    return std::isfinite(time) && time >= 0 && time <= save.game_time + 1e8;
  };
  for (size_t city = 0; city < save.city_products.size(); ++city) {
    Require(save.housing[city] >= 1 && save.housing[city] <= 104 &&
                save.city_products[city].size() <= 256,
            "Invalid warehouse or housing");
    int allocations = 0;
    for (const auto& [product, count] : save.city_products[city]) {
      ValidateProduct(product, count);
      if (product.starts_with("issue:")) {
        allocations += count;
      }
    }
    Require(allocations <= 1, "Multiple household allocations");
  }
  std::unordered_set<uint64_t> ids;
  auto entity = [&](uint64_t id) {
    Require(id > 0 && id < save.next_entity && ids.insert(id).second,
            "Duplicate nation entity");
  };
  for (const auto& f : save.facilities) {
    entity(f.id);
    Require(
        f.active_turn >= -1 && f.active_turn <= save.turn && f.shifts >= 0 &&
            f.shifts <= save.turn + 1 && f.completed >= 0 &&
            f.completed <= 8 * f.shifts && f.charges >= 0 &&
            f.charges <=
                (save.turn + (save.turn_steps > 0)) / kMaintenancePeriod &&
            (!f.mothballed ||
             (f.placed && f.kind != "school" && !Profession(f.kind).empty())),
        "Invalid facility accounts");
  }
  if (j.contains("construction")) {
    const auto& projects = j.at("construction");
    Require(projects.is_array() && projects.size() <= save.stocks.size() * 72,
            "Invalid construction count");
    auto capacity = save.housing;
    for (const auto& row : projects) {
      BuildingProject site{row.at("city"), row.at("kind"),
                           Position(row.at("position")), row.at("remaining")};
      Require(ValidProjectSite(save, site), "Invalid construction site");
      if (site.remaining &&
          (site.kind == "house" || site.kind == "extension")) {
        capacity[site.city] += site.kind == "house" ? 4 : 2;
        Require(capacity[site.city] <= 100, "Invalid reserved housing");
      }
      save.buildings.push_back(site);
    }
  }
  const auto& residents = j.at("residents");
  Require(residents.is_array() && residents.size() == save.citizens.size(),
          "Missing resident inventories");
  std::unordered_set<int> residents_seen;
  for (const auto& row : residents) {
    int npc = row.at("npc");
    auto* c = GetCitizen(save, npc);
    Require(c && residents_seen.insert(npc).second,
            "Duplicate resident inventory");
    c->position = Position(row.at("position"));
    c->cargo = UnpackInventory(row.at("cargo"));
    c->background = row.at("background");
    (void)Character(c->background);
    c->weapons = row.at("weapons").get<decltype(c->weapons)>();
    c->clothes = row.at("clothes").get<decltype(c->clothes)>();
    c->vessels = row.at("vessels").get<decltype(c->vessels)>();
    for (const auto& [id, count] : c->weapons) {
      (void)Weapon(id);
      Require(count >= 0 && count <= 1000000, "Invalid resident weapon count");
      if (count > 0) {
        c->cargo.weapons.insert(id);
      }
    }
    c->cargo.weapon_id = c->weapon;
    c->cargo.sword = !c->weapon.empty();
    for (const auto& [id, count] : c->clothes) {
      (void)Outfit(id);
      Require(count >= 0 && count <= 1000000,
              "Invalid resident clothing count");
    }
    for (const auto& id : c->vessels) {
      Require(!SurveyHull(Vessel(id).number),
              "Research hull issued as personal gear");
    }
    c->underwater = row.at("underwater");
    c->air = row.at("air");
    c->work_priority = row.value("work_priority", 1);
    c->origin = row.value("origin", c->city);
    c->practice = row.value("practice", decltype(c->practice){});
    c->skin = row.value("skin", std::string{});
    if (!c->skin.empty()) {
      const auto choices = UnlockedSkins(*c);
      Require(
          std::find(choices.begin(), choices.end(), c->skin) != choices.end(),
          "Appearance requires a personal qualification");
    }
    c->workplace = row.value("workplace", uint64_t{0});
    c->studying = row.value("studying", std::string{});
    c->lessons = row.value("lessons", 0);
    c->teacher = row.value("teacher", -1);
    c->navigation_mentor = row.value("navigation_mentor", -1);
    c->explorer_parent = row.at("explorer_parent");
    c->discoveries = row.at("discoveries");
    Require(
        c->discoveries >= 0 && c->discoveries <= 1000000 &&
            (c->explorer_parent == -1 ||
             (c->discoveries && c->explorer_parent == c->navigation_mentor)),
        "Invalid explorer succession");
    Require(
        c->navigation_mentor == -1 || (c->navigation_mentor != npc &&
                                       GetCitizen(save, c->navigation_mentor)),
        "Invalid navigation mentor");
    c->commander = row.value("commander", -1);
    c->renown = row.value("renown", 0);
    c->reputation = row.at("reputation");
    Require((c->origin == -1 || city_ok(c->origin)) && c->lessons >= 0 &&
                c->lessons <= 4 && (c->studying.empty() == (c->lessons == 0)) &&
                c->renown >= 0 && c->renown <= 1000000 &&
                c->reputation >= -100 && c->reputation <= 100 &&
                (c->teacher == -1 || (c->lessons && c->teacher != npc &&
                                      GetCitizen(save, c->teacher))) &&
                (c->commander == -1 || GetCitizen(save, c->commander)),
            "Invalid career");
    for (const auto& [kind, xp] : c->practice) {
      Require(!Profession(kind).empty() && xp >= 0 && xp <= 1000000,
              "Invalid qualification");
    }
    if (c->workplace || c->lessons) {
      Require(std::any_of(save.facilities.begin(), save.facilities.end(),
                          [&](const auto& f) {
                            return f.id == c->workplace &&
                                   (!c->lessons || c->studying == f.kind ||
                                    TeachesCourse(f.kind, c->studying));
                          }),
              "Invalid work site");
    }
    Require(c->work_priority >= 0 && c->work_priority <= 2,
            "Invalid work priority");
    c->sonar_ready = row.value("sonar_ready", 0.0);
    Require(std::isfinite(c->sonar_ready) && c->sonar_ready >= 0 &&
                c->sonar_ready <= save.game_time + 10.001,
            "Invalid resident sonar deadline");
    c->hull = row.at("hull");
    c->vehicle = row.at("vehicle");
    if (row.contains("order")) {
      const auto& order = row.at("order");
      c->order.kind = order.at("kind");
      c->order.good = order.at("good");
      c->order.phase = order.at("phase");
      c->order.status = order.at("status");
      c->order.target = order.at("target");
      c->order.planted = order.at("planted");
      c->order.exact = order.at("exact").get<bool>();
      c->order.site = Position(order.at("site"));
      Require(!c->order.exact ||
                  ((c->order.kind == "gather" || c->order.kind == "plant") &&
                   Length(c->order.site - locations[c->city].pos) <=
                       CityRadius(save, c->city)),
              "Invalid precise order site");
      c->order.destination = Position(order.at("destination"));
      c->order.progress = order.at("progress");
      c->order.next_update = order.value("next_update", -1.0);
      Require(std::isfinite(c->order.next_update) &&
                  (c->order.next_update == -1 ||
                   (c->order.next_update >= 0 &&
                    c->order.next_update <= save.game_time + 60)),
              "Invalid worker update deadline");
      if (order.contains("waypoints")) {
        Require(order.at("waypoints").is_array() &&
                    order.at("waypoints").size() <= 16,
                "Invalid resident route length");
        for (const auto& point : order.at("waypoints")) {
          Vec target = Position(point);
          Require(
              save.strategy_mode || Length(target - locations[c->city].pos) <=
                                        CityRadius(save, c->city),
              "Resident waypoint outside home town");
          c->order.waypoints.push_back(target);
        }
      }
      c->order.waypoint = order.value("waypoint", size_t{0});
      const bool voyage =
          c->order.phase == "sail" || c->order.phase == "survey";
      const bool patrol =
          c->order.phase == "patrol" && save.strategy_mode &&
          c->order.kind == "route" && c->order.waypoints.size() == 2 &&
          Length(c->order.waypoints[0] - locations[c->city].pos) <=
              CityRadius(save, c->city) &&
          Length(c->order.waypoints[1] - locations[c->city].pos) <=
              CityRadius(save, c->city);
      if (voyage) {
        Require(save.strategy_mode && c->order.kind == "route" &&
                    c->order.target >= 1 && c->order.target <= 9 &&
                    c->order.target == static_cast<uint64_t>(c->vehicle) &&
                    c->order.waypoints.size() == 1 && c->order.waypoint == 0 &&
                    Length(c->order.waypoints.front() - c->order.destination) <
                        .01f &&
                    Length(c->order.site - c->order.destination) <= 900 &&
                    Length(c->position - c->order.site) +
                            Length(c->position - c->order.destination) <=
                        Length(c->order.site - c->order.destination) + .1f &&
                    (c->order.phase != "survey" || c->order.target == 3),
                "Invalid local vessel order");
      }
      Require(c->order.kind != "route" ||
                  (!c->order.waypoints.empty() &&
                   c->order.waypoint < c->order.waypoints.size() &&
                   (voyage || patrol || c->order.phase == "travel")),
              "Invalid resident route progress");
      Require(
          (c->order.kind == "idle" || c->order.kind == "gather" ||
           c->order.kind == "plant" || c->order.kind == "route" ||
           c->order.kind == "unload" || c->order.kind == "attack") &&
              ((c->order.good >= 0 && c->order.good <= 4) ||
               c->order.good == 6 ||
               (c->order.kind == "gather" &&
                (c->order.good == 7 || c->order.good == 8))) &&
              (c->order.kind != "plant" || c->order.good == 0 ||
               c->order.good == 2 || c->order.good == 3) &&
              (voyage || patrol ||
               (save.strategy_mode && c->order.kind == "attack" &&
                (c->order.phase == "volley" || c->order.phase == "siege")) ||
               c->order.phase == "seek" || c->order.phase == "travel" ||
               c->order.phase == "work" || c->order.phase == "deliver" ||
               c->order.phase == "supply") &&
              (c->order.kind == "gather" || c->order.phase != "deliver") &&
              (c->order.kind == "plant" || c->order.phase != "supply") &&
              c->order.status.size() <= 160 &&
              std::isfinite(c->order.progress) && c->order.progress >= 0 &&
              c->order.progress <= 10 &&
              (c->order.kind == "idle" || c->state == "active"),
          "Invalid resident order");
      // Cached routes are deliberately absent; current geometry is
      // authoritative.
    }

    Require(std::isfinite(c->air) && c->air >= 0 && c->air <= 200 &&
                c->hull >= 0 && c->hull <= 100 && c->vehicle >= 0 &&
                c->vehicle <= 9,
            "Invalid resident vessel state");
    if (c->state != "dead" && c->state != "dismissed") {
      Require((c->weapon.empty() || c->weapons[c->weapon] > 0) &&
                  (!c->outfit.empty() && c->clothes[c->outfit] > 0),
              "Equipped gear absent from resident cargo");
    } else {
      Require(c->weapons.empty() && c->clothes.empty(),
              "Dead resident retained equipment");
    }
  }
  const auto masters = j.value("local_artisans", Json::array());
  Require(masters.is_array() && masters.size() <= save.stocks.size(),
          "Invalid local artisans");
  const auto locals = MakeNpcs(locations, save.seed);
  std::unordered_set<int> represented;
  save.local_artisans.clear();
  for (const auto& row : masters) {
    Citizen worker;
    worker.npc = row.at("npc");
    worker.origin = worker.city = row.at("city").get<int>();
    worker.position = Position(row.at("position"));
    worker.workplace = row.at("site");
    worker.health = row.at("health");
    Require(worker.health > 0 && worker.health <= 100, "Invalid local health");
    worker.practice = row.at("practice").get<decltype(worker.practice)>();
    Require(
        city_ok(worker.city) && represented.insert(worker.city).second &&
            worker.npc >= 0 && worker.npc < static_cast<int>(locals.size()) &&
            locals[worker.npc].settlement == worker.city &&
            !locals[worker.npc].ruler && locals[worker.npc].origin_city < 0 &&
            !GetCitizen(save, worker.npc),
        "Invalid independent artisan");
    const auto& type = GetContent().towns[locations[worker.city].type];
    const auto& kind = Specialty("specialty:" + type.id)->workshop;
    Require(worker.practice.contains(kind) &&
                std::all_of(worker.practice.begin(), worker.practice.end(),
                            [&](const auto& entry) {
                              return (entry.first == kind ||
                                      FieldCourse(entry.first)) &&
                                     entry.second >= 0 &&
                                     entry.second <= 1000000;
                            }) &&
                std::any_of(save.facilities.begin(), save.facilities.end(),
                            [&](const auto& f) {
                              return f.city == worker.city &&
                                     f.id == worker.workplace && f.kind == kind;
                            }),
            "Invalid local workshop");
    save.local_artisans.push_back(std::move(worker));
  }
  SeedWorkshopTeachers(save, locations, locals, false);
  Require(j.at("production").is_array() && j.at("production").size() <= 2048,
          "Too many production jobs");
  save.state_trait = j.at("state_trait");
  const int horizon = j.value("planet_turns", kPlanets[kDefaultPlanet].turns);
  save.planet = 0;
  while (save.planet < int(kPlanets.size()) &&
         kPlanets[save.planet].turns != horizon) {
    ++save.planet;
  }
  Require(save.planet < int(kPlanets.size()), "Invalid planet size");
  (void)Character(save.state_trait);
  for (const auto& row : j.at("production")) {
    WorkshopJob job{row.at("id"),
                    row.at("facility"),
                    row.at("source"),
                    row.at("destination"),
                    row.at("recipe"),
                    row.at("due"),
                    row.at("materials").get<std::array<int, kGoodTypes>>(),
                    row.at("fee")};
    entity(job.id);
    job.artisan = row.value("artisan", -1);
    Require(
        job.artisan == -1 || GetCitizen(save, job.artisan) ||
            std::any_of(save.local_artisans.begin(), save.local_artisans.end(),
                        [&](const auto& c) {
                          return c.npc == job.artisan && c.city == job.source &&
                                 c.workplace == job.facility;
                        }),
        "Invalid artisan");
    Require(city_ok(job.source) && city_ok(job.destination) &&
                KnownRecipe(job.recipe) && std::isfinite(job.due) &&
                job.due >= 0 && job.due <= save.production_time + 1e8 &&
                job.fee >= 0 && job.fee <= 10000,
            "Invalid production job");
    bool found = false;
    for (const auto& f : save.facilities) {
      found = found || (f.id == job.facility && !f.mothballed);
    }
    Require(found, "Production references a missing workshop");
    for (const auto& recipe : Recipes()) {
      if (recipe.id == job.recipe && !recipe.origin.empty()) {
        Require(save.strategy_mode && job.source == job.destination &&
                    locations[job.source].type == TownType(recipe.origin) &&
                    job.materials == recipe.cost && job.fee == 0,
                "Invalid regional workshop order");
      }
    }
    for (int amount : job.materials) {
      Require(amount >= 0 && amount <= 10000, "Invalid reserved materials");
    }
    save.production.push_back(job);
  }
  Require(j.at("plots").is_array() &&
              j.at("plots").size() <= save.stocks.size() * 16,
          "Too many growing plots");
  for (const auto& row : j.at("plots")) {
    GrowingPlot p{row.at("city"), row.at("good"), row.at("due"),
                  row.at("ready")};
    Require(city_ok(p.city) && (p.good == 0 || p.good == 2 || p.good == 3) &&
                deadline(p.due),
            "Invalid growing plot");
    p.resource.id = row.value("resource_id", uint64_t{0});
    if (p.resource.id) {
      entity(p.resource.id);
      p.resource.pos = Position(row.at("position"));
      p.resource.kind = p.good == 0   ? ResourceKind::kTree
                        : p.good == 2 ? ResourceKind::kBerry
                                      : ResourceKind::kReed;
      Require(Length(p.resource.pos - locations[p.city].pos) <=
                  CityRadius(save, p.city),
              "Planted resource outside town");
    }
    save.plots.push_back(p);
  }
  Require(j.at("tasks").is_array() && j.at("tasks").size() <= 2048,
          "Too many city tasks");
  for (const auto& row : j.at("tasks")) {
    CityTask t{row.at("id"),     row.at("city"),     row.at("kind"),
               row.at("good"),   row.at("quantity"), row.at("price"),
               row.at("escrow"), row.at("accepted"), row.at("completed"),
               row.at("reward"), row.at("baseline"), row.at("expires")};
    t.product = row.value("product", std::string{});
    t.commitment = row.value("commitment", uint64_t{0});
    entity(t.id);
    Require(city_ok(t.city) && t.good >= 0 && t.good < kGoodTypes &&
                t.quantity > 0 && t.quantity <= 1000000 && t.price >= 0 &&
                t.price <= 10000000 && t.escrow >= 0 && t.escrow <= t.price &&
                deadline(t.expires) &&
                (t.kind == "project" || t.kind == "survey" ||
                 t.kind == "trade" || t.kind == "equipment") &&
                (t.kind == "trade" || (t.price == 0 && t.escrow == 0)) &&
                (!t.completed || t.escrow == 0),
            "Invalid city task");
    Require(t.kind == "equipment"
                ? (IsCommissionProduct(t.product) && t.quantity == 2 &&
                   t.reward == "trust" && t.expires == 0)
                : t.product.empty(),
            "Invalid commission product");
    Require(t.reward.size() <= 128, "Invalid city reward");
    save.city_tasks.push_back(t);
  }
  Require(j.at("shipments").is_array() && j.at("shipments").size() <= 256,
          "Too many shipments");
  for (const auto& row : j.at("shipments")) {
    Shipment s{row.at("id"),   row.at("from"),     row.at("to"),
               row.at("good"), row.at("quantity"), row.at("due")};
    entity(s.id);
    Require(city_ok(s.from) && city_ok(s.to) && s.from != s.to && s.good >= 0 &&
                s.good < kGoodTypes && s.quantity > 0 &&
                s.quantity <= 1000000 && deadline(s.due),
            "Invalid shipment");
    save.shipments.push_back(s);
  }
  if (j.contains("freight_carts")) {
    std::unordered_set<int> passengers;
    const auto& carts = j.at("freight_carts");
    Require(carts.is_array() && carts.size() <= 64, "Too many freight carts");
    for (const auto& row : carts) {
      FreightCart cart;
      cart.id = row.at("id");
      entity(cart.id);
      cart.city = row.at("city");
      cart.position = cart.previous = Position(row.at("position"));
      cart.facing = Position(row.at("facing"));
      cart.from = row.at("from");
      cart.to = row.at("to");
      cart.good = row.at("good");
      cart.product = row.value("product", std::string{});
      Require(cart.product.empty() || IsFreightProduct(cart.product),
              "Invalid freight product");
      cart.quantity = row.at("quantity");
      cart.returning = row.at("returning");
      cart.charter = row.value("charter", false);
      cart.payment = row.value("payment", 0);
      Require(row.contains("passenger"),
              "World predates passenger charters; start a new world");
      cart.passenger = row.at("passenger");
      Require(cart.passenger == -1 ||
                  (cart.passenger >= 0 &&
                   cart.passenger < static_cast<int>(locals.size()) &&
                   cart.charter && !cart.payment && !cart.quantity &&
                   cart.product.empty() && cart.city == cart.from &&
                   cart.to == save.home_city && city_ok(cart.from) &&
                   locals[cart.passenger].settlement == cart.from &&
                   !locals[cart.passenger].ruler &&
                   locals[cart.passenger].origin_city < 0 &&
                   !GetCitizen(save, cart.passenger) &&
                   passengers.insert(cart.passenger).second &&
                   std::none_of(
                       save.local_artisans.begin(), save.local_artisans.end(),
                       [&](const auto& worker) {
                         return worker.npc == cart.passenger;
                       })),
              "Invalid passenger");
      Require(cart.charter
                  ? (!cart.returning &&
                     (cart.product.empty() ||
                      (ScrapGood(cart.product) >= 0 &&
                       ScrapGood(cart.product) == cart.good) ||
                      (Specialty(cart.product) && cart.quantity == 1)) &&
                     cart.quantity <= 10 && cart.payment >= 0 &&
                     cart.payment <= 1000000 &&
                     ((cart.payment == 0) == (cart.quantity == 0)))
                  : cart.payment == 0,
              "Invalid charter balance");
      cart.status = row.at("status");
      cart.waypoint = row.at("waypoint");
      cart.next_update = row.value("next_update", -1.0);
      Require(std::isfinite(cart.next_update) &&
                  (cart.next_update == -1 ||
                   (cart.next_update >= 0 &&
                    cart.next_update <= save.game_time + 60)),
              "Invalid freight update deadline");
      Require(city_ok(cart.city) && city_ok(cart.from) && city_ok(cart.to) &&
                  cart.good >= 0 && cart.good < kGoodTypes &&
                  cart.quantity >= 0 && cart.quantity <= kFreightCapacity &&
                  cart.status.size() <= 160 && Length(cart.facing) <= 1.01f &&
                  row.at("route").is_array() &&
                  row.at("route").size() <= kMaxFreightWaypoints,
              "Invalid freight cart");
      for (const auto& point : row.at("route")) {
        cart.route.push_back({Position(point.at("position")), point.at("road"),
                              point.at("city")});
        Require(cart.route.back().road >= -1 && cart.route.back().city >= -1,
                "Invalid freight access mode");
      }
      if (cart.route.empty()) {
        Require(cart.passenger < 0 && cart.quantity == 0 &&
                    cart.product.empty() && cart.waypoint == 0 &&
                    !cart.returning &&
                    Length(cart.position - FreightDepot(cart.city)) <= 8,
                "Parked cart has cargo or is away from its depot");
      } else {
        Require(
            cart.route.size() >= 2 &&
                (cart.quantity > 0 || cart.passenger >= 0) &&
                cart.waypoint >= 1 && cart.waypoint <= cart.route.size() &&
                Length(cart.route.back().position - FreightDepot(cart.to)) <= 8,
            "Invalid freight trip");
        Require(cart.returning ? cart.to == cart.from
                               : cart.from != cart.to &&
                                     Length(cart.route.front().position -
                                            FreightDepot(cart.from)) <= 8,
                "Freight origin does not match its trip");
        for (size_t i = 1; i < cart.route.size(); ++i) {
          Require(FreightSegmentValid(save, cart.route[i - 1].position,
                                      cart.route[i], true),
                  "Freight route leaves built roads or its town connector");
        }
        if (cart.waypoint < cart.route.size()) {
          Require(FreightSegmentValid(save, cart.position,
                                      cart.route[cart.waypoint], true),
                  "Freight cart is outside its current route segment");
        } else {
          Require(Length(cart.position - cart.route.back().position) <= 8,
                  "Unloading cart is away from its destination");
        }
      }
      save.freight_carts.push_back(std::move(cart));
    }
  }
  Require(j.at("travelers").is_array() && j.at("travelers").size() <= 128,
          "Too many travelers");
  for (const auto& row : j.at("travelers")) {
    Traveler t{row.at("npc"), row.at("name"), row.at("city"),
               row.at("accepted"), row.at("declined")};
    Require(t.npc >= 0 && t.name.size() > 0 && t.name.size() < 80 &&
                city_ok(t.city) && !(t.accepted && t.declined),
            "Invalid traveler");
    save.travelers.push_back(t);
  }
  save.cabinets = j.value("cabinets", std::vector<Cabinet>{});
  save.research_topic = j.value("research_topic", std::string{});
  save.research_left = j.value("research_left", 0);
  Require(save.research_topic.empty()
              ? save.research_left == 0
              : (save.research_left > 0 && save.research_left <= 6 &&
                 std::any_of(ResearchNodes().begin(), ResearchNodes().end(),
                             [&](const auto& n) {
                               return n.id == save.research_topic;
                             })),
          "Invalid research project");
  Require(save.cabinets.size() == save.stocks.size(), "Invalid state registry");
  for (size_t city = 0; city < save.cabinets.size(); ++city) {
    save.cabinets[city].greenhouse =
        j.at("cabinets").at(city).value("greenhouse", false);
  }
  const int native_count = static_cast<int>(locals.size());
  for (int city = 0; city < static_cast<int>(save.cabinets.size()); ++city) {
    const auto& c = save.cabinets[city];
    Require(c.day.hazard >= Hazard::kNone &&
                c.day.hazard <= Hazard::kBreakdown &&
                (!c.day.hit || c.day.hazard != Hazard::kNone) &&
                c.maintenance >= 0 && c.maintenance <= 10000 && c.paid >= 0 &&
                c.paid <= c.maintenance && (!save.turn_steps || !c.paid),
            "Invalid daily conditions");
    const int locals_here =
        std::count_if(locals.begin(), locals.end(), [city](const auto& npc) {
          return npc.settlement == city && !npc.ruler && npc.origin_city < 0;
        });
    Require(
        c.plan >= CivicPlan::kReview && c.plan <= CivicPlan::kIndustry &&
            c.preference >= CivicPlan::kBalanced &&
            c.preference <= CivicPlan::kIndustry &&
            (c.protected_good == -1 || c.protected_good == 0 ||
             c.protected_good == 3) &&
            (c.plan <= CivicPlan::kHold ||
             (c.approved_terms.turn == save.turn &&
              c.approved_terms.overhead >= 0 &&
              c.approved_terms.overhead <= c.spending_limit &&
              (!c.approved_terms.build_sawmill ||
               (c.allow_mill && c.spending_limit >= 20)))) &&
            c.spending_limit >= 0 && c.spending_limit <= 100 &&
            c.workforce >= 0 &&
            c.workforce <= static_cast<int>(save.citizens.size()) + locals_here,
        "Invalid municipal plan");
    const auto& rules = c.rules;
    auto valid_site = [&](const std::string& kind, float x, float y) {
      return std::isfinite(x) && std::isfinite(y) &&
             (kind.empty() ||
              (BuildingPlan(kind) && Length(Vec{x, y} - locations[city].pos) <=
                                         CityRadius(save, city)));
    };
    const auto& order = c.approved_terms.order;
    const auto& terms = c.approved_terms;
    Require(terms.available >= 0 && terms.repairs >= 0 &&
                terms.repairs <= terms.available &&
                terms.available == static_cast<int>(terms.crew.size()) &&
                terms.proceeds >= 0 && terms.proceeds <= 6 &&
                terms.harvest >= 0 &&
                terms.harvest <= 2 * terms.available + 1 &&
                (terms.export_good == -1 || terms.export_good == 0 ||
                 terms.export_good == 3) &&
                (terms.material == -1 || terms.material == 0 ||
                 terms.material == 3) &&
                (order.recipe.empty() ||
                 (KnownRecipe(order.recipe) &&
                  GetCitizen(save, order.artisan) && order.facility)) &&
                (order.supplier < 0 ||
                 (order.quantity > 0 && order.price > 0 && order.good >= 0)) &&
                std::all_of(terms.opening.begin(), terms.opening.end(),
                            [](int n) { return n >= 0 && n <= 1000000; }) &&
                std::all_of(terms.projected.begin(), terms.projected.end(),
                            [](int n) { return n >= 0 && n <= 1000000; }) &&
                (c.plan <= CivicPlan::kHold ||
                 static_cast<int64_t>(order.price) + terms.overhead +
                         (terms.build_sawmill ? 20 : 0) <=
                     c.spending_limit),
            "Invalid approved forecast");
    Require(std::all_of(rules.targets.begin(), rules.targets.end(),
                        [](int n) { return n >= 0 && n <= 100; }) &&
                std::all_of(
                    rules.until.begin(), rules.until.end(),
                    [&](auto n) { return n >= 0 && n <= save.turn + 20; }) &&
                rules.product_target >= 0 && rules.product_target <= 8 &&
                valid_site(rules.building, rules.x, rules.y) &&
                valid_site(order.building, order.x, order.y) &&
                (rules.rest == -1 || GetCitizen(save, rules.rest)) &&
                (rules.recipe.empty() ||
                 std::any_of(
                     Recipes().begin(), Recipes().end(),
                     [&](const auto& r) { return r.id == rules.recipe; })) &&
                c.report.size() <= 4096 &&
                (c.objective.empty() || c.objective == "Food security" ||
                 c.objective == "Timber investment" ||
                 c.objective == "Workshop supply" ||
                 c.objective == "Trade surplus") &&
                c.horizon >= 0 && c.horizon <= save.turn + 16 &&
                c.supplier >= -1 &&
                c.supplier < static_cast<int>(locations.size()) &&
                order.good >= -1 && order.good < kGoodTypes &&
                order.supplier >= -1 &&
                order.supplier < static_cast<int>(locations.size()) &&
                order.quantity >= 0 && order.quantity <= 10 &&
                order.price >= 0 && order.price <= 100 &&
                c.approved_terms.crew.size() <= save.citizens.size() &&
                std::all_of(
                    c.approved_terms.crew.begin(), c.approved_terms.crew.end(),
                    [&](int id) { return GetCitizen(save, id) != nullptr; }),
            "Invalid civic directives");
    for (const auto& officer : c.advisers) {
      Require((officer.npc == -1 || GetCitizen(save, officer.npc)) &&
                  officer.since >= 0 && officer.since <= save.turn,
              "Invalid adviser");
    }
    Require(c.governor >= -1 &&
                (c.governor < native_count || GetCitizen(save, c.governor)) &&
                c.appointed >= 0 && c.appointed <= save.turn &&
                c.allowance >= 0 && c.allowance <= 100 && c.reserve >= 1 &&
                c.reserve <= 10 && c.fulfilled >= 0 &&
                c.fulfilled <= 1000000000 && c.broken >= 0 &&
                c.broken <= 1000000000 && c.next_contact >= 0 &&
                c.treaty_until >= 0 &&
                (c.memorial == -1 || GetCitizen(save, c.memorial)) &&
                c.mandate_until >= 0 && c.review_turn >= 0 && c.forecast >= 0 &&
                c.forecast <= 12,
            "Invalid cabinet");
  }
  save.dispatches = j.value("dispatches", std::vector<Dispatch>{});
  std::unordered_set<int> senders;
  for (const auto& d : save.dispatches) {
    entity(d.id);
    Require(
        city_ok(d.city) && d.city < static_cast<int>(save.cabinets.size()) &&
            senders.insert(d.city).second && d.expires >= 0 &&
            d.expires <= save.turn + 4 && d.rounds >= 0 && d.rounds <= 2 &&
            d.price >= 0 && d.price <= 1000000 && d.quantity >= 0 &&
            d.quantity <= 12 &&
            (d.kind == "repairs" || d.kind == "aid" || d.kind == "supplies" ||
             (d.kind == "road" && !d.price && !d.task && !d.quantity &&
              !d.rounds) ||
             (d.kind == "migration" && d.task > 0 && d.task <= locals.size() &&
              locals[d.task - 1].settlement == d.city && d.price == 5 &&
              !d.quantity && !d.rounds) ||
             (d.kind == "grant" && d.price > 0 && !d.task && !d.quantity &&
              !d.rounds) ||
             d.kind == "alliance" || d.kind == "truce" ||
             (d.kind == "trade" && d.task && d.quantity && d.price)),
        "Invalid dispatch");
  }
  // Compare physical allocations with state totals; active view is not a copy.
  std::unordered_map<std::string, int64_t> weapons, clothes;
  for (const auto& c : save.citizens) {
    for (const auto& [id, count] : c.weapons) {
      weapons[id] += count;
    }
    for (const auto& [id, count] : c.clothes) {
      clothes[id] += count;
    }
  }
  for (const auto& store : save.city_products) {
    for (const auto& [id, count] : store) {
      if (id.starts_with("weapon:")) {
        weapons[id.substr(7)] += count;
      } else if (id.starts_with("outfit:")) {
        clothes[id.substr(7)] += count;
      }
    }
  }
  for (const auto& cart : save.freight_carts) {
    if (cart.product.starts_with("weapon:")) {
      weapons[cart.product.substr(7)] += cart.quantity;
    } else if (cart.product.starts_with("outfit:")) {
      clothes[cart.product.substr(7)] += cart.quantity;
    }
  }
  for (const auto& [id, count] : save.weapon_copies) {
    Require(weapons[id] == count, "Weapon ledger mismatch");
    weapons.erase(id);
  }
  for (const auto& [id, count] : save.outfit_copies) {
    Require(clothes[id] == count, "Clothing ledger mismatch");
    clothes.erase(id);
  }
  for (const auto& [id, count] : weapons) {
    Require(count == 0, "Uncounted resident weapon");
  }
  for (const auto& [id, count] : clothes) {
    Require(count == 0, "Uncounted resident outfit");
  }
  Require(save.controlled_npc == -1 || GetCitizen(save, save.controlled_npc),
          "Controlled resident missing");
  if (const auto* c = GetCitizen(save, save.controlled_npc)) {
    Require(c->state == "active" &&
                PackInventory(c->cargo) == PackInventory(save.inventory) &&
                c->position.x == save.player.x &&
                c->position.y == save.player.y && c->health == save.health &&
                c->weapon == save.inventory.weapon_id &&
                c->outfit == save.outfit_id && c->vessels == save.vessels,
            "Controlled resident view differs from saved cargo");
  }
  Require(j.contains("exchange") && j.at("exchange").contains("tender"),
          "World predates staged tenders; start a new world");
  ReadExchange(j.at("exchange"), save);
  save.ports = j.value("ports", std::vector<Port>{});
  save.ship_names = j.value("ship_names", decltype(save.ship_names){});
  save.coasts = j.value("coasts", decltype(save.coasts){});
  save.registry = j.at("registry").get<Registry>();
  save.alpine = j.at("alpine").get<AlpineState>();
  ValidateRegistry(save);
  save.pods = j.at("pods").get<decltype(save.pods)>();
  save.fishing_pressure =
      j.value("fishing_pressure", decltype(save.fishing_pressure){});
  save.imports = j.value("imports", decltype(save.imports){});
  save.reports = j.value("reports", decltype(save.reports){});
  save.circuits = j.value("circuits", std::array<int, 3>{-1, -1, -1});
  if (j.contains("world_circuit")) {
    const auto& record = j.at("world_circuit");
    save.circumnavigator = record.at(0);
    save.circumnavigation_turn = record.at(1);
    save.circumnavigation_ship = record.at(2);
  }
  save.freight_board = j.value("freight_board", std::vector<FreightNotice>{});
  save.freight_rating = j.value("freight_rating", 0);
  save.next_freight_board = j.value("next_freight_board", int64_t{});
  save.wrecks = j.value("wrecks", std::vector<Port>{});
  save.discoverers = j.value("discoverers", std::array<int, 3>{-1, -1, -1});
  save.survey_camps = j.value("survey_camps", std::array<Vec, 3>{});
  save.freshwater = j.value("freshwater", std::array<Vec, 3>{});
  for (size_t i = 0; i < save.ports.size(); ++i) {
    auto& port = save.ports[i];
    port.works = j.at("ports").at(i).value("works", PortWorks{});
    port.contract = j.at("ports").at(i).value("contract", SeaContract{});
    const auto& row = j.at("ports").at(i);
    port.log = row.value("log", Logbook{});
    if (row.contains("annexes")) {
      const auto& extra = row.at("annexes");
      auto& yard = port.works;
      yard.annexes = extra.at("mask");
      yard.building = extra.at("building");
      yard.inner = extra.at("inner").get<DockedHull>();
      yard.rotating = extra.at("rotating");
      yard.repairer = extra.at("repairer");
      yard.repair_turns = extra.at("turns");
      yard.charts = extra.at("charts").get<std::vector<Vec>>();
      port.soundings = extra.at("soundings");
      if (yard.inner.ship_id) {
        entity(yard.inner.ship_id);
      }
    }
    if (row.contains("sailing")) {
      const auto& sailing = row.at("sailing");
      port.sail_turn = sailing.at(0);
      port.allowance = sailing.at(1);
      port.sailed = sailing.at(2);
      port.stopped = sailing.at(3);
    }
    port.merchant = row.value("merchant", false);
    Require(!row.value("outfitting", false) && !row.value("survey", false),
            "Obsolete survey conversion");
    port.stations = row.value("stations", std::vector<int>{});
    port.spares = row.value("spares", 0);
    port.water_turns = row.value("water_turns", 0);
    port.specialist = row.value("specialist", -1);
    port.specialist_home = row.value("specialist_home", Vec{});
    port.fitting = row.value("fitting", false);
    port.line = row.value("line", MerchantLine{});
    port.freight = row.value("freight", FreightJob{});
    if (port.works.reserve.ship_id) {
      entity(port.works.reserve.ship_id);
    }
    if (port.model) {
      entity(port.ship_id);
    }
  }
  for (size_t i = 0; i < save.wrecks.size(); ++i) {
    auto& wreck = save.wrecks[i];
    wreck.merchant = j.at("wrecks").at(i).value("merchant", false);
    wreck.log = j.at("wrecks").at(i).value("log", Logbook{});
    wreck.spares = j.at("wrecks").at(i).value("spares", 0);
    wreck.specialist = j.at("wrecks").at(i).value("specialist", -1);
    entity(wreck.ship_id);
  }
  ValidatePorts(save);
  ValidateAlpine(save);
  Require(MoneySupply(save) == save.money_supply, "Money ledger mismatch");
}
}  // namespace frontier
