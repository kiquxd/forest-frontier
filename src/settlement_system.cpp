#include "settlement_system.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <utility>

#include "adventure.hpp"
#include "careers.hpp"
#include "exchange.hpp"
#include "geometry.hpp"
#include "nation.hpp"
#include "politics.hpp"
#include "progress.hpp"
#include "vessels.hpp"

namespace frontier {
namespace {
bool ValidCity(int city) {
  return city >= 0 && city < static_cast<int>(Settlements().size());
}
bool Peaceful(const Save& save, int city) {
  return ValidCity(city) && city < static_cast<int>(save.relations.size()) &&
         save.relations[city].treaty != Treaty::kWar &&
         (OwnsCity(save, city) || save.relations[city].opinion >= 0);
}
bool HasFacility(const Save& save, int city, const std::string& kind) {
  return std::any_of(
      save.facilities.begin(), save.facilities.end(),
      [&](const auto& f) { return f.city == city && f.kind == kind; });
}
Vec FacilitySite(const Save& save, int city) {
  auto buildings = MakeBuildings();
  for (int ring = 0; ring < 8; ++ring) {
    float radius = 125 + ring * 110;
    if (radius + 65 > CityRadius(save, city)) {
      break;
    }
    for (int slot = 0; slot < 16; ++slot) {
      float angle = (slot + .35f) * 6.2831853f / 16;
      Vec point = Settlements()[city].pos +
                  Vec{std::cos(angle), std::sin(angle)} * radius;
      if (MineOccupied(save, point, 92)) {
        continue;
      }
      bool dry = true;
      for (Vec offset :
           {Vec{}, Vec{50, 0}, Vec{-50, 0}, Vec{0, 50}, Vec{0, -50}}) {
        auto t = TerrainAt(point + offset, save.seed);
        dry = dry && t != Terrain::kDeep && t != Terrain::kShallow;
      }
      bool occupied = std::any_of(
          buildings.begin(), buildings.end(),
          [&](const auto& b) { return Length(b.pos - point) < 100; });
      occupied =
          occupied || std::any_of(save.facilities.begin(),
                                  save.facilities.end(), [&](const auto& f) {
                                    return Length(f.position - point) < 100;
                                  });
      occupied =
          occupied ||
          std::any_of(save.walls.begin(), save.walls.end(), [&](const auto& w) {
            return WallSolid(w) && SegmentDistance(point, w.a, w.b) < 70;
          });
      if (dry && !occupied) {
        return point;
      }
    }
  }
  return {std::numeric_limits<float>::quiet_NaN(), 0};
}
void RemoveWeapon(Save& save, const std::string& id) {
  if (id.empty()) {
    return;
  }
  auto& count = save.weapon_copies[id];
  count = std::max(0, count - 1);
  if (count == 0) {
    save.inventory.weapons.erase(id);
    if (save.inventory.weapons.empty()) {
      save.inventory.sword = false;
    }
  }
}
}  // namespace
const std::vector<FacilityDef>& FacilityTypes() {
  static const std::vector<FacilityDef> kTypes = {
      {"workbench", "Workbench", 12, 4, 5},
      {"forge", "Forge", 25, 25, 30},
      {"tailor", "Tailor workshop", 20, 8, 20},
      {"school", "School", 35, 20, 40},
      {"shipyard", "Shipyard", 50, 15, 60},
      {"alchemy", "Alchemy workshop", 20, 15, 25},
      {"infirmary", "Infirmary", 20, 10, 20},
      {"hospital", "Hospital", 50, 40, 60}};
  return kTypes;
}
void InitializeTowns(Save& save) {
  if (!save.campaign || save.urban) {
    return;
  }
  save.city_radii.assign(Settlements().size(), 350);
  save.previous_owners = save.owners;
  for (int city = 0; city < static_cast<int>(save.previous_owners.size());
       ++city) {
    if (save.previous_owners[city] == 0 && city != save.home_city) {
      save.previous_owners[city] = city + 1;
    }
  }
  for (int city = 0; city < static_cast<int>(Settlements().size()); ++city) {
    auto add = [&](const std::string& kind) {
      Vec point = FacilitySite(save, city);
      if (std::isfinite(point.x)) {
        save.facilities.push_back({city, kind, point});
      }
    };
    add("workbench");
    if (!OwnsCity(save, city)) {
      add("school");
      const auto& tech =
          GetContent().towns[Settlements()[city].type].technology;
      add(tech == "shipbuilding" || tech == "diving"        ? "shipyard"
          : tech == "ironworking" || tech == "steelworking" ? "forge"
          : tech == "crystallurgy"                          ? "alchemy"
                                                            : "tailor");
      const auto& type = GetContent().towns[Settlements()[city].type];
      const auto* local = Specialty("specialty:" + type.id);
      if (local && !HasFacility(save, city, local->workshop)) {
        add(local->workshop);
      }
    }
  }
  save.urban = true;
}
float CityRadius(const Save& save, int city) {
  return city >= 0 && city < static_cast<int>(save.city_radii.size())
             ? save.city_radii[city]
             : 350;
}
int CityAt(const Save& save, Vec point) {
  return save.submerged ? -1 : SurfaceCityAt(save, point);
}
int SurfaceCityAt(const Save& save, Vec point) {
  int found = -1;
  float best = std::numeric_limits<float>::max();
  for (int i = 0; i < static_cast<int>(Settlements().size()); ++i) {
    float distance = Length(point - Settlements()[i].pos);
    if (distance <= CityRadius(save, i) && distance < best) {
      best = distance;
      found = i;
    }
  }
  return found;
}
bool ResidentActive(const Save& save, int npc) {
  auto resident = GetCitizen(save, npc);
  if (resident) {
    return resident->state == "active";
  }
  return std::none_of(save.freight_carts.begin(), save.freight_carts.end(),
                      [npc](const auto& cart) {
                        return cart.passenger >= 0 && cart.passenger == npc;
                      });
}
int ActiveResidents(const Save& save) {
  return static_cast<int>(std::count_if(
      save.citizens.begin(), save.citizens.end(), [&](const auto& c) {
        return c.state == "active" && OwnsCity(save, c.city);
      }));
}
bool RoadAt(const Save& save, Vec point, float radius) {
  for (const auto& road : save.roads) {
    for (size_t i = 1; i < road.points.size(); ++i) {
      if (SegmentDistance(point, road.points[i - 1], road.points[i]) <=
          22 - radius) {
        return true;
      }
    }
  }
  return false;
}
bool BridgeAt(const Save& save, Vec point, float radius) {
  auto t = TerrainAt(point, save.seed);
  return (t == Terrain::kDeep || t == Terrain::kShallow) &&
         RoadAt(save, point, radius);
}
bool FacilityAccess(const Save& save, int city, const std::string& kind) {
  if (!save.campaign) {
    return true;  // Compatibility for pre-campaign test/sandbox state.
  }
  if (!Peaceful(save, city)) {
    return false;
  }
  std::vector<bool> seen(Settlements().size());
  std::queue<int> todo;
  todo.push(city);
  seen[city] = true;
  while (!todo.empty()) {
    int current = todo.front();
    todo.pop();
    if (HasFacility(save, current, kind)) {
      return true;
    }
    for (const auto& road : save.roads) {
      int next = road.from == current ? road.to
                 : road.to == current ? road.from
                                      : -1;
      if (next >= 0 && !seen[next] && Peaceful(save, next)) {
        seen[next] = true;
        todo.push(next);
      }
    }
  }
  return false;
}
std::string RecipeFacility(const Recipe& recipe) {
  if (!recipe.origin.empty()) {
    return recipe.workshop;
  }
  const auto& result = recipe.result;
  if (result.starts_with("outfit:") || result == "armor") {
    return "tailor";
  }
  if (result.starts_with("vessel:") || result == "boat" || result == "ship" ||
      result == "submarine") {
    return "shipyard";
  }
  if (result == "potion") {
    return "alchemy";
  }
  if (result == "steel" || result == "pickaxe" || result == "sonar" ||
      result == "oxygen" ||
      (result.starts_with("weapon:") && Weapon(result.substr(7)).rarity > 0)) {
    return "forge";
  }
  return "workbench";
}
int RecipeRarity(const Recipe& recipe) {
  if (!recipe.origin.empty()) {
    return GetContent().towns[TownType(recipe.origin)].rarity;
  }
  if (recipe.result.starts_with("weapon:")) {
    return Weapon(recipe.result.substr(7)).rarity;
  }
  if (recipe.result.starts_with("outfit:")) {
    const auto outfit = Outfit(recipe.result.substr(7));
    return outfit.quest_only ? 2 : outfit.technology.empty() ? 0 : 1;
  }
  if (recipe.result.starts_with("vessel:")) {
    return std::clamp(Vessel(recipe.result.substr(7)).prestige / 2, 0, 4);
  }
  if (recipe.result == "submarine" || recipe.result == "oxygen" ||
      recipe.result == "sonar") {
    return 3;
  }
  if (recipe.result == "ship" || recipe.result == "steel" ||
      recipe.quest_only) {
    return 2;
  }
  return recipe.technology.empty() ? 0 : 1;
}
double CraftDelay(const Recipe& recipe) {
  static constexpr double kSeconds[] = {60, 300, 1800, 3600, kMaxCraftCooldown};
  return kSeconds[std::clamp(RecipeRarity(recipe), 0, 4)];
}
double CraftWait(const Save& save) {
  return std::max(0.0, save.craft_ready_at - save.game_time);
}
Action BuildFacility(Save& save, int city, const std::string& kind) {
  if (save.strategy_mode) {
    return {false, "Choose a building site in State / Growth"};
  }
  InitializeTowns(save);
  if (!ValidCity(city)) {
    return {false, "Invalid town"};
  }
  int& wood = save.nation ? save.stocks[city][0] : save.inventory.wood;
  int& stone = save.nation ? save.stocks[city][1] : save.inventory.stone;
  auto it = std::find_if(FacilityTypes().begin(), FacilityTypes().end(),
                         [&](const auto& f) { return f.id == kind; });
  if (!ValidCity(city) || !OwnsCity(save, city) ||
      it == FacilityTypes().end()) {
    return {false, "Choose a building in your own town"};
  }
  if (!HasSkill(save, "construction")) {
    return {false, "Learn Construction first"};
  }
  int count = std::count_if(
      save.facilities.begin(), save.facilities.end(),
      [&](const auto& f) { return f.city == city && f.kind == kind; });
  if (count >= (save.nation ? FacilityLimit(save, city, kind) : 1)) {
    return {false, "This town already has that building"};
  }
  if (kind == "hospital" && !save.technologies.contains("hospitals")) {
    return {false, "Research Hospitals first"};
  }
  Vec point = FacilitySite(save, city);
  if (!std::isfinite(point.x)) {
    return {false, "No safe building site; expand the town first"};
  }
  if (wood < it->wood || stone < it->stone || save.coins < it->coins) {
    return {false, "Requires wood " + std::to_string(it->wood) + ", stone " +
                       std::to_string(it->stone) + ", coins " +
                       std::to_string(it->coins)};
  }
  wood -= it->wood;
  stone -= it->stone;
  save.coins -= it->coins;
  if (save.nation) {
    save.region_fund += it->coins;
  }
  save.facilities.push_back(
      {city, kind, point, save.nation ? save.next_entity++ : 0});
  RecordHistory(save, "building", "Built " + it->name, city);
  return {true, "Built: " + it->name};
}
Action ExpandCity(Save& save, int city) {
  InitializeTowns(save);
  if (!ValidCity(city)) {
    return {false, "Invalid town"};
  }
  int& wood = save.nation ? save.stocks[city][0] : save.inventory.wood;
  int& stone = save.nation ? save.stocks[city][1] : save.inventory.stone;
  if (!ValidCity(city) || !OwnsCity(save, city) ||
      !HasSkill(save, "construction")) {
    return {false, "Expansion requires your own town and Construction"};
  }
  float radius = CityRadius(save, city);
  int level = static_cast<int>((radius - 350) / 150) + 1;
  if (radius >= 1100) {
    return {false, "Town territory is fully expanded"};
  }
  for (int other = 0; other < static_cast<int>(Settlements().size()); ++other) {
    if (other != city &&
        Length(Settlements()[city].pos - Settlements()[other].pos) <
            radius + 150 + CityRadius(save, other)) {
      return {false, "Expansion would overlap another town"};
    }
  }
  if (wood < level * 15 || stone < level * 10 || save.coins < level * 25) {
    return {false, "Expansion requires wood " + std::to_string(level * 15) +
                       ", stone " + std::to_string(level * 10) + ", coins " +
                       std::to_string(level * 25)};
  }
  wood -= level * 15;
  stone -= level * 10;
  save.coins -= level * 25;
  if (save.nation) {
    save.region_fund += level * 25;
  }
  save.city_radii[city] += 150;
  RecordHistory(save, "territory", "Expanded town territory", city);
  return {true, "Town radius increased to " +
                    std::to_string(static_cast<int>(save.city_radii[city]))};
}
RoadQuote QuoteRoad(const Save& save, int from, int to,
                    const std::vector<Vec>& points, int replacing) {
  RoadQuote out;
  auto fail = [&](const std::string& message) {
    out.message = message;
    return out;
  };
  if (!ValidCity(from) || !ValidCity(to) || from == to ||
      !OwnsCity(save, from) || !Peaceful(save, to) ||
      !save.relations[to].discovered) {
    return fail("Start at your town and finish at a discovered peaceful town");
  }
  if (!HasSkill(save, "construction")) {
    return fail("Learn Construction first");
  }
  if (replacing < -1 || replacing >= static_cast<int>(save.roads.size()) ||
      points.size() < 2 || points.size() > 64 ||
      (replacing < 0 && save.roads.size() >= 128)) {
    return fail("A road needs 2–64 points; maximum 128 roads");
  }
  for (Vec p : points) {
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || std::abs(p.x) > 2e6 ||
        std::abs(p.y) > 2e6) {
      return fail("Invalid route point");
    }
  }
  if (Length(points.front() - Settlements()[from].pos) > 1 ||
      Length(points.back() - Settlements()[to].pos) > 1) {
    return fail("The full road must connect both town centres");
  }
  for (size_t index = 0; index < save.roads.size(); ++index) {
    if (static_cast<int>(index) == replacing) {
      continue;
    }
    const auto& r = save.roads[index];
    if ((r.from == from && r.to == to) || (r.from == to && r.to == from)) {
      return fail("These towns already have a road");
    }
  }
  double total_length = 0;
  for (size_t i = 1; i < points.size(); ++i) {
    float length = Length(points[i] - points[i - 1]);
    total_length += length;
    if (length < 1 || total_length > 50000) {
      return fail("Route segments must be nonzero; maximum length 50000");
    }
    for (const auto& site : save.buildings) {
      if (site.kind != "extension" &&
          SegmentDistance(site.position + Unproject({0, -21}), points[i - 1],
                          points[i]) < 76) {
        return fail("Route around homes and construction sites");
      }
    }
    for (const auto& facility : save.facilities) {
      if (facility.placed &&
          SegmentDistance(facility.position + Unproject({0, -21}),
                          points[i - 1], points[i]) < 76) {
        return fail("Route around constructed workshops");
      }
    }
    for (const auto& account : save.exchange.accounts) {
      for (const auto& site : account.deposit.sites) {
        if (site.serviced >= 0 &&
            SegmentDistance({site.x, site.y}, points[i - 1], points[i]) < 60) {
          return fail("Route around the mine claim");
        }
      }
    }
    int steps = static_cast<int>(std::ceil(length / 24));
    double land = 0, bridge = 0;
    for (int j = 0; j <= steps; ++j) {
      Vec p = points[i - 1] +
              (points[i] - points[i - 1]) * (static_cast<float>(j) / steps);
      if (!ExploredAt(save.explored, p)) {
        return fail("Explore the entire route before building");
      }
      if (j == steps) {
        continue;
      }
      auto t = TerrainAt(p, save.seed);
      if (t == Terrain::kDeep || t == Terrain::kShallow) {
        bridge += length / steps;
      } else {
        land += length / steps;
      }
    }
    out.land_tiles += static_cast<int>(std::ceil(land / kTileSize));
    out.bridge_tiles += static_cast<int>(std::ceil(bridge / kTileSize));
  }
  out.wood = out.land_tiles + out.bridge_tiles * 4;
  out.stone = out.land_tiles + out.bridge_tiles * 3;
  out.ok = true;
  out.message = "Wood " + std::to_string(out.wood) + " · Stone " +
                std::to_string(out.stone) + " · Bridge tiles " +
                std::to_string(out.bridge_tiles);
  return out;
}
Action BuildRoad(Save& save, int from, int to, const std::vector<Vec>& points) {
  auto quote = QuoteRoad(save, from, to, points);
  if (!quote.ok) {
    return {false, quote.message};
  }
  int& wood = save.nation ? save.stocks[from][0] : save.inventory.wood;
  int& stone = save.nation ? save.stocks[from][1] : save.inventory.stone;
  if (wood < quote.wood || stone < quote.stone) {
    return {false, "Not enough materials: " + quote.message};
  }
  // Commit the entire route only after every condition and cost has passed.
  wood -= quote.wood;
  stone -= quote.stone;
  save.roads.push_back({from, to, points});
  RecordHistory(
      save, "road",
      "Connected " + Settlements()[from].name + " to " + Settlements()[to].name,
      from);
  return {true, "Complete road built; connected buildings are available"};
}
Action ReplaceRoad(Save& save, size_t index, const std::vector<Vec>& points) {
  if (!save.nation || index >= save.roads.size() ||
      !MissingSkillPrerequisites(save, "construction").empty()) {
    return {false, "Choose a road and learn the complete Construction branch"};
  }
  const auto road = save.roads[index];
  const auto quote =
      QuoteRoad(save, road.from, road.to, points, static_cast<int>(index));
  if (!quote.ok) {
    return {false, quote.message};
  }
  Save staged = save;
  const auto allowed = RemoveRoad(staged, index);
  if (!allowed.ok) {
    return allowed;
  }
  // The probe enforces active-trip and supporting-bridge safety. Commit at the
  // original index so unrelated carts retain every saved road reference.
  staged = save;
  if (staged.stocks[road.from][0] < quote.wood ||
      staged.stocks[road.from][1] < quote.stone) {
    return {false, "Rebuild pays the full construction cost, without refund: " +
                       quote.message};
  }
  staged.stocks[road.from][0] -= quote.wood;
  staged.stocks[road.from][1] -= quote.stone;
  staged.roads[index].points = points;
  RecordHistory(staged, "road_rebuilt",
                "Rebuilt an existing road without refund", road.from);
  save = std::move(staged);
  return {
      true,
      "Road rebuilt in place; full cost paid, freight references preserved"};
}
Action RemoveWall(Save& save, size_t index) {
  if (!save.nation || index >= save.walls.size() ||
      !OwnsCity(save, save.walls[index].city)) {
    return {false, "Choose a wall belonging to your town"};
  }
  const int city = save.walls[index].city;
  const bool salvage = save.walls[index].hp >= 200;
  if (salvage) {
    auto& stock = save.stocks[city];
    if (stock[0] > 999996 || stock[1] >= 1000000) {
      return {false, "Make room for 4 wood and 1 stone first"};
    }
    stock[0] += 4;
    ++stock[1];
  }
  save.walls.erase(save.walls.begin() + index);
  const std::string message = salvage
                                  ? "Dismantled · recovered 4 wood and 1 stone"
                                  : "Dismantled · too damaged for salvage";
  RecordHistory(save, "wall_removed", message, city);
  return {true, message};
}
Action RemoveRoad(Save& save, size_t index) {
  if (!save.nation || index >= save.roads.size()) {
    return {false, "Choose an existing state road"};
  }
  const auto& road = save.roads[index];
  if (!OwnsCity(save, road.from) && !OwnsCity(save, road.to)) {
    return {false, "You must own at least one road endpoint"};
  }
  for (const auto& cart : save.freight_carts) {
    if (std::any_of(cart.route.begin(), cart.route.end(),
                    [&](const auto& point) {
                      return point.road == static_cast<int>(index);
                    })) {
      return {
          false,
          "Active freight uses this road; finish or return its cargo first"};
    }
  }
  auto loses_bridge = [&](Vec point) {
    if (!BridgeAt(save, point, 12)) {
      return false;
    }
    for (size_t other = 0; other < save.roads.size(); ++other) {
      if (other == index) {
        continue;
      }
      const auto& points = save.roads[other].points;
      for (size_t step = 1; step < points.size(); ++step) {
        if (SegmentDistance(point, points[step - 1], points[step]) <= 10) {
          return false;
        }
      }
    }
    return true;
  };
  for (const auto& resident : save.citizens) {
    const bool selected = resident.npc == save.controlled_npc;
    if (resident.state == "active" &&
        !(selected ? save.submerged : resident.underwater) &&
        loses_bridge(selected ? save.player : resident.position)) {
      return {false,
              "Move surface residents off this bridge before dismantling"};
    }
  }
  for (const auto& cart : save.freight_carts) {
    if (loses_bridge(cart.position)) {
      return {false, "Move the cart off this bridge before dismantling"};
    }
  }
  const int from = road.from, to = road.to;
  save.roads.erase(save.roads.begin() + index);
  // Road references in persisted cart routes are vector indices. Rebase all
  // surviving references together, without moving carts or touching cargo.
  for (auto& cart : save.freight_carts) {
    for (auto& point : cart.route) {
      if (point.road > static_cast<int>(index)) {
        --point.road;
      }
    }
  }
  RecordHistory(save, "road_removed",
                "Dismantled road: " + Settlements()[from].name + " to " +
                    Settlements()[to].name,
                from);
  return {true,
          "Road dismantled without material refund; connected access updates "
          "immediately"};
}
Action LoseResident(Save& save, int npc, bool captured, int captor) {
  StoreControlled(save);
  auto c = GetCitizen(save, npc);
  if (!c || c->state != "active" || !OwnsCity(save, c->city)) {
    return {false, "Resident is unavailable"};
  }
  if (captured && (!ValidCity(captor) || OwnsCity(save, captor))) {
    return {false, "Invalid captor"};
  }
  c->health = 0;
  c->order = {};
  if (FieldWorker(save, c->city, npc) &&
      save.exchange.accounts[c->city].deposit.worker == npc) {
    auto& d = save.exchange.accounts[c->city].deposit;
    if (!d.scrap) {
      if (d.load) {
        RecordHistory(save, "geology",
                      "Lost ore cart: " + std::to_string(d.load) + " " +
                          GoodName(d.target),
                      c->city, npc);
      }
      d.load = d.steps = 0;
      d.returning = false;
      d.worker = d.target = -1;
    }
  }
  if (captured) {
    c->state = "captive";
    c->captor = captor;
    c->ransom =
        30 + (c->weapon.empty() ? 0 : 20 * (Weapon(c->weapon).rarity + 1));
  } else {
    if (save.nation) {
      for (const auto& [id, count] : c->weapons) {
        save.weapon_copies[id] -= count;
      }
      for (const auto& [id, count] : c->clothes) {
        save.outfit_copies[id] -= count;
      }
      c->weapons.clear();
      c->clothes.clear();
      c->cargo = {};
      c->vessels.clear();
    } else {
      RemoveWeapon(save, c->weapon);
      if (!c->outfit.empty()) {
        save.outfit_copies[c->outfit] =
            std::max(0, save.outfit_copies[c->outfit] - 1);
      }
    }
    c->weapon.clear();
    c->outfit.clear();
    c->state = "dead";
    c->trained = false;
    c->job = "idle";
  }
  if (save.nation && npc == save.controlled_npc) {
    save.controlled_npc = -1;
    save.inventory = {};
    save.health = 100;
    save.submerged = false;
  }
  RecordHistory(save, captured ? "capture" : "loss",
                captured ? "Resident taken captive; equipment held"
                         : "Resident died; assigned equipment lost",
                c->city, npc);
  return {true, captured ? "Resident captured; pay ransom in the town roster"
                         : "Resident died; assigned gear was destroyed"};
}
Action RansomResident(Save& save, int npc) {
  auto c = GetCitizen(save, npc);
  if (!c || c->state != "captive" || !OwnsCity(save, c->city)) {
    return {false, "No captive resident to ransom"};
  }
  if (save.coins < c->ransom ||
      save.treasury[c->captor] > 10000000 - c->ransom) {
    return {false, "Ransom requires " + std::to_string(c->ransom) + " coins"};
  }
  save.coins -= c->ransom;
  save.treasury[c->captor] += c->ransom;
  c->state = "active";
  c->health = 100;
  c->captor = -1;
  c->ransom = 0;
  if (save.nation) {
    c->position = Settlements()[c->city].pos + Vec{120, 140};
    c->underwater = false;
  }
  RecordHistory(save, "ransom", "Resident returned with equipment", c->city,
                npc);
  return {true, "Resident returned with their weapon and clothes"};
}
void DestroyPlayerWeapon(Save& save) {
  RemoveWeapon(save, save.inventory.weapon_id);
  save.inventory.weapon_id.clear();
  save.inventory.sword = false;
}
Action SurrenderTown(Save& save, int city, int patron) {
  InitializeTowns(save);
  if (!ValidCity(city) || !ValidCity(patron) || !OwnsCity(save, city) ||
      OwnsCity(save, patron) || save.relations[patron].treaty != Treaty::kWar) {
    return {false, "Surrender requires your town and a hostile foreign ruler"};
  }
  if (std::any_of(save.tributes.begin(), save.tributes.end(),
                  [&](const auto& t) { return t.city == city; })) {
    return {false, "This town already pays tribute"};
  }
  if (save.coins < 30 || save.treasury[patron] > 10000000 - 30) {
    return {false,
            "Surrender requires 30 coins now, then 10 every 120 game seconds"};
  }
  save.coins -= 30;
  save.treasury[patron] += 30;
  save.tributes.push_back({city, patron, save.previous_owners[city], 10, 300,
                           save.game_time + 120});
  save.relations[patron].treaty = Treaty::kTruce;
  save.relations[patron].opinion = std::max(0, save.relations[patron].opinion);
  if (save.home_city >= 0) {
    save.city_opinions[save.home_city][patron] =
        save.city_opinions[patron][save.home_city] =
            save.relations[patron].opinion;
  }
  RecordHistory(save, "tribute",
                "Surrendered under tribute to " + Settlements()[patron].name,
                city);
  return {true, "Local rule retained; tribute 10 coins per 120 game seconds"};
}
Action BuyIndependence(Save& save, int city, bool restore_previous) {
  auto it = std::find_if(save.tributes.begin(), save.tributes.end(),
                         [&](const auto& t) { return t.city == city; });
  if (it == save.tributes.end() || !OwnsCity(save, city)) {
    return {false, "This town has no tribute obligation"};
  }
  if (save.coins < it->buyout ||
      save.treasury[it->patron] > 10000000 - it->buyout) {
    return {false, "Freedom costs " + std::to_string(it->buyout) + " coins"};
  }
  save.coins -= it->buyout;
  save.treasury[it->patron] += it->buyout;
  ChangeOwner(save, city, restore_previous ? it->previous_owner : 0,
              "Independence");
  save.tributes.erase(it);
  RecordHistory(save, "independence",
                restore_previous ? "Returned to the previous ruler"
                                 : "Bought independence",
                city);
  return {true, restore_previous ? "Previous allegiance restored; tribute ended"
                                 : "Independent again; tribute ended"};
}
uint64_t TownGuardId(int city, int guard, uint64_t seed) {
  // Preserve the existing generated IDs: defeated guards stay dead in old
  // saves.
  return ObjectId(city, guard, seed ^ 0xbcbcULL);
}
int RemainingTownGuards(const Save& save, int city) {
  int remaining = 0;
  for (int guard = 0; guard < kTownGuards; ++guard) {
    if (!save.defeated.contains(TownGuardId(city, guard, save.seed))) {
      ++remaining;
    }
  }
  return remaining;
}
Action CaptureTown(Save& save, int city) {
  if (!save.nation || !ValidCity(city) || !HasControlled(save) ||
      OwnsCity(save, city) || save.submerged ||
      !save.relations[city].discovered ||
      save.relations[city].treaty != Treaty::kWar) {
    return {false,
            "Capture requires a hostile foreign town and a free resident"};
  }
  if (Length(save.player - (Settlements()[city].pos + Vec{55, 55})) > 90) {
    return {false, "Reach the hostile town hall entrance to claim the town"};
  }
  if (RemainingTownGuards(save, city) != 0) {
    return {false, "Defeat both town guards before claiming the town hall"};
  }
  StoreControlled(save);
  save.previous_owners[city] = save.owners[city];
  ChangeOwner(save, city, 0, "Conquest");
  save.relations[city].treaty = Treaty::kTruce;
  save.relations[city].opinion = -20;
  std::erase_if(save.tributes,
                [&](const auto& tribute) { return tribute.city == city; });
  SyncCitizens(save);
  RecordHistory(save, "conquest", "Captured " + Settlements()[city].name, city,
                save.controlled_npc, save.previous_owners[city]);
  CreditDeed(save, save.controlled_npc, "Captured " + Settlements()[city].name,
             5);
  return {true,
          "Town captured; warehouses and living residents join your state"};
}
void TickTowns(Save& save, float dt) {
  if (!std::isfinite(dt) || dt <= 0) {
    return;
  }
  save.game_time += dt;
  for (auto it = save.tributes.begin(); it != save.tributes.end();) {
    if (save.game_time < it->next_due) {
      ++it;
      continue;
    }
    if (save.coins >= it->amount) {
      save.coins -= it->amount;
      save.treasury[it->patron] += it->amount;
      it->next_due += 120;
      RecordHistory(save, "tribute",
                    "Paid tribute: " + std::to_string(it->amount) + " coins",
                    it->city);
      ++it;
    } else {
      save.relations[it->patron].treaty = Treaty::kWar;
      save.relations[it->patron].opinion = -50;
      if (save.home_city >= 0) {
        save.city_opinions[save.home_city][it->patron] =
            save.city_opinions[it->patron][save.home_city] = -50;
      }
      RecordHistory(save, "tribute",
                    "Tribute unpaid; local hostilities resumed", it->city);
      it = save.tributes.erase(it);
    }
  }
}
std::string TownInfrastructure(const Save& save, int city) {
  std::string out = "Radius " +
                    std::to_string(static_cast<int>(CityRadius(save, city))) +
                    " · Buildings: ";
  for (const auto& f : save.facilities) {
    if (f.city == city) {
      out += f.kind + " ";
    }
  }
  for (const auto& t : save.tributes) {
    if (t.city == city) {
      out += "· Tribute to " + Settlements()[t.patron].name + ": " +
             std::to_string(t.amount) + "/120s; freedom " +
             std::to_string(t.buyout);
    }
  }
  return out;
}
}  // namespace frontier
