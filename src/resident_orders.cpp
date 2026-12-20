#include "resident_orders.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

#include "adventure.hpp"
#include "conditions.hpp"
#include "exchange.hpp"
#include "localization.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "progress.hpp"
#include "settlement_system.hpp"
#include "vessels.hpp"

namespace frontier {
namespace {
constexpr float kWorkReach = 58;
constexpr int kCarryBatch = 10;

Action WorkRequirements(const Save& save, const Citizen& c, int good) {
  std::string skill = good == 4 ? "fishing" : good >= 6 ? "tools" : "gathering";
  if (!HasSkill(save, skill) ||
      !MissingSkillPrerequisites(save, skill).empty()) {
    return {false, "Learn the full " + SkillName(skill) + " branch first"};
  }
  if (good == 4 && !c.cargo.rod) {
    return {false, "This resident needs their own fishing rod"};
  }
  if (good == 6 &&
      (!c.cargo.pickaxe || !save.technologies.contains("ironworking"))) {
    return {false, "Ore mining needs this resident's pickaxe and Ironworking"};
  }
  if (good == 7 &&
      (!c.cargo.pickaxe || !save.technologies.contains("shipbuilding"))) {
    return {false, "Copper needs this resident's pickaxe and Shipbuilding"};
  }
  if (good == 8 &&
      (!c.cargo.pickaxe || !save.technologies.contains("crystallurgy"))) {
    return {false, "Crystal needs this resident's pickaxe and Crystallurgy"};
  }
  return {true, "Ready"};
}
bool Renewable(int good) {
  return good == 0 || good == 2 || good == 3;
}
Vec WarehousePosition(int city) {
  // Match the hall entrance used by direct-control interactions.
  return Settlements()[city].pos + Vec{55, 55};
}
bool InTown(const Save& save, int city, Vec position) {
  return Length(position - Settlements()[city].pos) <= CityRadius(save, city);
}
bool Safe(const World& world, const Save& save, Vec position) {
  for (const auto& [coord, chunk] : world.chunks) {
    for (const auto& enemy : chunk.enemies) {
      if (world.ActiveAt(enemy.pos) && !save.defeated.contains(enemy.id) &&
          (!enemy.kind ||
           save.relations.at(enemy.city).treaty == Treaty::kWar) &&
          Length(enemy.pos - position) < kWorkDangerRadius) {
        return false;
      }
    }
  }
  return true;
}
bool Land(const Save& save, Vec point) {
  const auto terrain = TerrainAt(point, save.seed);
  return terrain == Terrain::kForest || terrain == Terrain::kSand ||
         BridgeAt(save, point);
}
// Use the existing local planner, explicitly independent of the selected
// resident's vessel and underwater layer. Work remains home-town;
// explicit strategic movement may scout active-area land outside that town.
bool FreeMovement(const Save& save, const Citizen& resident) {
  return save.strategy_mode &&
         ((resident.order.kind == "route" && resident.order.phase != "patrol" &&
           resident.order.waypoints.size() <= 1) ||
          resident.order.kind == "attack");
}
bool PlanWalk(const World& world, const Save& save, Citizen& c,
              Vec destination) {
  const bool free = FreeMovement(save, c);
  if (Length(destination - c.position) > 900 ||
      !Safe(world, save, destination) ||
      (!free && !InTown(save, c.city, destination))) {
    return false;
  }
  auto nodes =
      world.Path(c.position, destination, save, true, free ? -1 : c.city, true);
  if (Length((nodes.empty() ? c.position : nodes.back()) - destination) > 35) {
    return false;
  }
  for (const auto point : nodes) {
    if ((free && !world.ActiveAt(point)) || !Safe(world, save, point)) {
      return false;
    }
  }
  nodes.push_back(destination);
  std::vector<Vec> route;
  Vec from = c.position;
  for (size_t first = 0; first < nodes.size();) {
    // Bound the lookahead even for a winding path. Don't snap to the far
    // side of an obstacle just because the goal shares its grid cell.
    size_t end = std::min(nodes.size(), first + 8);
    while (end > first && !world.WalkableSegment(from, nodes[end - 1], save)) {
      --end;
    }
    if (end == first) {
      return false;
    }
    from = nodes[end - 1];
    route.push_back(from);
    first = end;
  }
  c.order.destination = destination;
  c.order.route = std::move(route);
  return true;
}
bool Plan(const World& world, const Save& save, Citizen& c, Vec destination,
          bool retry = false) {
  if (c.order.kind == "route") {
    return PlanWalk(world, save, c, destination);
  }
  // The coarse grid can snap a valid approach outside the town or across
  // a tree. Use the bounded, town-aware planner for short work trips.
  const bool local_work =
      (c.order.kind == "gather" || c.order.kind == "plant") &&
      Length(destination - c.position) <= 480;
  std::vector<Vec> route;
  if (retry && local_work) {
    // Shift the fine grid's origin to the depot or site on retries. The
    // first step back onto that grid must be physically reachable.
    auto reverse = world.Path(destination, c.position, save, true, c.city);
    if (!reverse.empty() && Length(reverse.back() - c.position) <= 16 &&
        Length(world.Move(c.position, reverse.back() - c.position, save, 12,
                          false, true) -
               reverse.back()) < 1) {
      route.assign(reverse.rbegin(), reverse.rend());
    }
  }
  if (route.empty()) {
    route = world.Path(c.position, destination, save, true,
                       local_work ? c.city : -1);
  }
  if (Length(c.position - destination) > 16 &&
      (route.empty() || Length(route.back() - destination) > 35)) {
    return false;
  }
  // A snapped end cell can lie on the other side of a rock. Reject that
  // approach while we can still choose another side of the same target.
  if (local_work) {
    const Vec last = route.empty() ? c.position : route.back();
    if (Length(world.Move(last, destination - last, save, 12, false, true) -
               destination) > 1) {
      return false;
    }
  }
  for (auto point : route) {
    if ((!FreeMovement(save, c) && !InTown(save, c.city, point)) ||
        !Land(save, point) ||
        (FreeMovement(save, c) && !world.ActiveAt(point)) ||
        (c.order.kind != "attack" && !Safe(world, save, point))) {
      return false;
    }
  }
  // Finish at the actual destination rather than a nearby tile centre.
  route.push_back(destination);
  c.order.destination = destination;
  c.order.route = std::move(route);
  return true;
}
// Reserve standing room, not a lane. A passer-by never blocks movement.
bool Taken(const Save& save, int npc, Vec point) {
  for (const auto& other : save.citizens) {
    if (other.npc == npc || other.state != "active" || other.underwater) {
      continue;
    }
    Vec end = other.position;
    if (other.order.kind == "route" && other.order.phase == "travel" &&
        !other.order.waypoints.empty()) {
      end = other.order.waypoints.back();
    } else if (!other.order.route.empty()) {
      end = other.order.destination;
    }
    if (Length(end - point) < 30) {
      return true;
    }
  }
  return false;
}

void SpreadArrival(const World& world, const Save& save, Citizen& c) {
  auto& order = c.order;
  const Vec target = order.waypoints.back();
  if (!save.strategy_mode || !Taken(save, c.npc, target) ||
      !std::any_of(
          save.citizens.begin(), save.citizens.end(),
          [&](const Citizen& other) {
            return other.npc != c.npc && other.state == "active" &&
                   !other.underwater &&
                   ((other.order.phase == "travel" &&
                     !other.order.waypoints.empty() &&
                     Length(other.order.waypoints.back() - target) < 30) ||
                    (other.order.kind == "idle" &&
                     Length(other.position - target) < 8 &&
                     Length(other.order.site - target) < 1));
          })) {
    return;
  }
  // Only adjust the last walking stop. Keep the requested point reachable
  // on foot, on the same side of any wall, and within workshop attendance.
  const auto approach = c.position - target;
  const float angle = std::atan2(approach.y, approach.x);
  for (int i = 0; i < 12; ++i) {
    const float a = angle + (i % 2 ? 1 : -1) * ((i + 1) / 2) * .52359878f;
    const Vec point = target + Vec{std::cos(a), std::sin(a)} * 36;
    if (!world.ActiveAt(point) || Taken(save, c.npc, point) ||
        !world.WalkableSegment(target, point, save) ||
        std::any_of(save.facilities.begin(), save.facilities.end(),
                    [&](const auto& site) {
                      return site.city == c.city &&
                             Length(site.position - target) <= 90 &&
                             Length(site.position - point) > 104;
                    })) {
      continue;
    }
    if (PlanWalk(world, save, c, point)) {
      order.waypoints.back() = point;
      return;
    }
  }
}
bool Approach(const World& world, const Save& save, Citizen& c, Vec target,
              bool retry = false) {
  static const std::array<Vec, 8> kOffsets = {
      Vec{36, 0},  Vec{-36, 0},  Vec{0, 36},   Vec{0, -36},
      Vec{26, 26}, Vec{-26, 26}, Vec{26, -26}, Vec{-26, -26}};
  // Retry a blocked trip from the next side of the same bush or depot.
  // Changing the approach never changes the resource reservation.
  size_t first = 0;
  if (retry) {
    for (size_t i = 0; i < kOffsets.size(); ++i) {
      if (Length(target + kOffsets[i] - c.order.destination) < 1) {
        first = i + 1;
        break;
      }
    }
  }
  const bool depot =
      save.strategy_mode && Length(target - WarehousePosition(c.city)) < 1;
  // Prefer an unused side of the depot, but never block a delivery for it.
  for (size_t i = 0; i < kOffsets.size() * (depot ? 2 : 1); ++i) {
    const auto offset = kOffsets[(first + i) % kOffsets.size()];
    Vec point = target + offset;
    if (depot && Taken(save, c.npc, point) != (i >= kOffsets.size())) {
      continue;
    }
    if ((FreeMovement(save, c) || InTown(save, c.city, point)) &&
        Land(save, point) &&
        (c.order.kind == "attack" || Safe(world, save, point)) &&
        world.Clear(point, save, 12, false, true) &&
        Plan(world, save, c, point, retry)) {
      return true;
    }
  }
  return false;
}
void Wait(Citizen& c, const std::string& reason) {
  c.order.status = reason;
  c.order.route.clear();
  c.order.retry = 2;
}
bool SurveyReady(const Save& save, const Citizen& c) {
  return c.vehicle == 3 && c.cargo.sonar &&
         ResearchBranchKnown(save, "crystallurgy") && c.hull > 15 &&
         c.air >= 15 && c.sonar_ready <= save.game_time &&
         OpenWater(save, c.position);
}
void Sail(World& world, Save& save, Citizen& c, float dt) {
  auto& order = c.order;
  if (order.phase == "sail" && Interrupted(save, c.city, Hazard::kGale)) {
    order.status = "Gale · voyage delayed, cargo retained";
    return;
  }
  const int type = static_cast<int>(order.target);
  if (c.vehicle != type || !OwnsVessel(c, type) ||
      !world.ActiveAt(c.position) || !world.ActiveAt(order.destination)) {
    Wait(c, "Course paused: check vessel and active waters");
    return;
  }
  if (order.route.empty()) {
    const auto missing = VesselRequirement(save, c, type);
    if (!missing.empty()) {
      Wait(c, missing);
      return;
    }
    if (order.phase == "survey") {
      if (!SurveyReady(save, c)) {
        Wait(c, "Survey needs a ready submarine and sonar on open water");
        return;
      }
      MapSonarContacts(save, &world, c.position);
      c.sonar_ready = save.game_time + 10;
      order = {};
      order.status = "Sonar survey complete";
      return;
    }
    if (!ClearCourse(world, save, order.site, order.destination, type)) {
      Wait(c, "Course blocked; choose a new heading");
      return;
    }
    order.route.push_back(order.destination);
  }
  const auto& vessel = Vessel(type);
  const Vec delta = order.destination - c.position;
  const float distance = Length(delta);
  const float speed = OpenWater(save, c.position) ? vessel.speed : 1.f;
  const float travel = std::min(distance, dt * 72 * speed);
  const Vec next = travel >= distance ? order.destination
                                      : c.position + Normalized(delta) * travel;
  const float radius = std::clamp(vessel.width * .6f, 12.f, 25.f);
  if (!world.ActiveAt(next) || BridgeAt(save, next) ||
      Length(
          world.Move(c.position, next - c.position, save, radius, true, true) -
          next) > .02f) {
    Wait(c, "Passage obstructed");
    return;
  }
  c.position = next;
  order.status = "Sailing · " + vessel.name;
  if (travel >= distance) {
    order = {};
    order.status = OpenWater(save, c.position) ? "At anchor" : "Landed";
  }
}
bool Walk(World& world, const Save& save, Citizen& c, float dt,
          const Vec* work_site = nullptr) {
  const bool precise = c.order.kind == "route" &&
                       (c.order.waypoint + 1 < c.order.waypoints.size() ||
                        (c.order.phase == "travel" &&
                         Length(c.order.destination - c.order.site) > 1));
  if (Length(c.position - c.order.destination) < (precise ? .1f : 8.f)) {
    c.order.route.clear();
    return true;
  }
  if (c.order.route.empty() &&
      !(work_site ? Approach(world, save, c, *work_site, true)
                  : Plan(world, save, c, c.order.destination))) {
    Wait(c, "Blocked route; waiting");
    return false;
  }
  // Cutting even a few units off an intermediate corner can put the next
  // segment through the obstacle the planner just avoided.
  const float tolerance = c.order.kind == "route" ? .1f : 8.f;
  while (!c.order.route.empty() &&
         Length(c.order.route.front() - c.position) < tolerance) {
    c.order.route.erase(c.order.route.begin());
  }
  if (c.order.route.empty()) {
    return false;
  }
  Vec goal = c.order.route.front();
  if ((c.order.kind != "attack" && !Safe(world, save, goal)) ||
      (!FreeMovement(save, c) && !InTown(save, c.city, goal)) ||
      (FreeMovement(save, c) && !world.ActiveAt(goal)) || !Land(save, goal)) {
    Wait(c, "Unsafe route; waiting");
    return false;
  }
  Vec old = c.position;
  float speed = 72 * PlayerCharacter(save).speed *
                (c.outfit.empty() ? 1 : Outfit(c.outfit).speed);
  c.position = world.Move(
      old, Normalized(goal - old) * std::min(Length(goal - old), dt * speed),
      save, 12, false, true);
  if (Length(c.position - old) < .01f) {
    Wait(c, "Blocked route; waiting");
  }
  return false;
}
bool Reserved(const Save& save, const Citizen& c, uint64_t target,
              bool planted) {
  return std::any_of(
      save.citizens.begin(), save.citizens.end(), [&](const auto& other) {
        return other.npc != c.npc && other.state == "active" &&
               other.order.kind == "gather" && other.order.target == target &&
               other.order.planted == planted && other.order.phase != "seek";
      });
}
const Resource* Target(const World& world, const Save& save, const Citizen& c) {
  if (c.order.planted) {
    for (const auto& plot : save.plots) {
      if (plot.resource.id == c.order.target && plot.ready &&
          plot.city == c.city &&
          world.chunks.contains(ChunkAt(plot.resource.pos))) {
        return &plot.resource;
      }
    }
  } else {
    for (const auto& [coord, chunk] : world.chunks) {
      for (const auto& resource : chunk.resources) {
        if (resource.id == c.order.target &&
            !save.harvested.contains(resource.id)) {
          return &resource;
        }
      }
    }
  }
  return nullptr;
}
bool FindResource(World& world, const Save& save, Citizen& c) {
  struct Candidate {
    const Resource* resource;
    bool planted;
  };
  std::vector<Candidate> candidates;
  auto add = [&](const Resource& r, bool planted) {
    if (ResourceGood(r.kind) == c.order.good && InTown(save, c.city, r.pos) &&
        Safe(world, save, r.pos) && world.chunks.contains(ChunkAt(r.pos)) &&
        !Reserved(save, c, r.id, planted)) {
      candidates.push_back({&r, planted});
    }
  };
  for (const auto& [coord, chunk] : world.chunks) {
    for (const auto& resource : chunk.resources) {
      if (!save.harvested.contains(resource.id)) {
        add(resource, false);
      }
    }
  }
  for (const auto& plot : save.plots) {
    if (plot.city == c.city && plot.resource.id && plot.ready) {
      add(plot.resource, true);
    }
  }
  std::sort(candidates.begin(), candidates.end(), [&](auto a, auto b) {
    float da = Length(a.resource->pos - c.position);
    float db = Length(b.resource->pos - c.position);
    return da == db ? a.resource->id < b.resource->id : da < db;
  });
  // Bound expensive route attempts; inaccessible sites never yield resources.
  int attempts = 0;
  for (auto candidate : candidates) {
    if (++attempts > 8) {
      break;
    }
    if (Approach(world, save, c, candidate.resource->pos)) {
      c.order.target = candidate.resource->id;
      c.order.planted = candidate.planted;
      c.order.phase = "travel";
      c.order.progress = 0;
      return true;
    }
  }
  return false;
}
bool PlantSite(const World& world, const Save& save, int city, Vec point) {
  if (!InTown(save, city, point) || !Land(save, point) ||
      RoadAt(save, point, 36) || PathAt(point) ||
      !world.Clear(point, save, 30, false, true)) {
    return false;
  }
  for (const auto& p : save.plots) {
    if (p.resource.id && Length(p.resource.pos - point) < 72) {
      return false;
    }
  }
  return true;
}
bool FindPlantSite(World& world, const Save& save, Citizen& c) {
  Vec centre = Settlements()[c.city].pos;
  // A stable lattice keeps placement deterministic, without a random search.
  for (int ring = 2; ring <= 14; ++ring) {
    for (int y = -ring; y <= ring; ++y) {
      for (int x = -ring; x <= ring; ++x) {
        if (std::abs(x) != ring && std::abs(y) != ring) {
          continue;
        }
        Vec point = centre + Vec{x * 72.f, y * 72.f};
        if (PlantSite(world, save, c.city, point) && Safe(world, save, point) &&
            Plan(world, save, c, point)) {
          // A planting target is a location, not a generated world resource.
          c.order.target = 0;
          c.order.phase = "travel";
          c.order.progress = 0;
          return true;
        }
      }
    }
  }
  return false;
}
void DeliverCargo(World& world, Save& save, Citizen& c, float dt) {
  auto& order = c.order;
  if (order.phase != "deliver") {
    order.route.clear();
    order.phase = "deliver";
    if (!Approach(world, save, c, WarehousePosition(c.city))) {
      Wait(c, "Warehouse route blocked");
      return;
    }
  }
  if (Length(order.destination - WarehousePosition(c.city)) > kWorkReach &&
      !Approach(world, save, c, WarehousePosition(c.city))) {
    Wait(c, "Warehouse route blocked");
    return;
  }
  order.status = "Carrying goods to warehouse";
  const auto depot = WarehousePosition(c.city);
  if (!Walk(world, save, c, dt, &depot)) {
    return;
  }
  int& amount = GoodCount(c.cargo, order.good);
  int moved = std::min(amount, 1000000 - save.stocks[c.city][order.good]);
  save.stocks[c.city][order.good] += moved;
  amount -= moved;
  if (amount > 0) {
    Wait(c, "Warehouse full; cargo retained");
  } else {
    if (order.exact) {
      order = {};
      return;
    }
    order.phase = "seek";
    order.target = 0;
    order.progress = 0;
  }
}
void GatherResource(World& world, Save& save, Citizen& c, float dt) {
  auto& order = c.order;
  const auto* target = order.phase == "seek" ? nullptr : Target(world, save, c);
  if (!target || ResourceGood(target->kind) != order.good ||
      !InTown(save, c.city, target->pos)) {
    if (order.exact) {
      order = {};
      order.status = "Selected resource is no longer available";
      return;
    }
    order.phase = "seek";
    order.target = 0;
    order.route.clear();
    if (!FindResource(world, save, c)) {
      if (GoodCount(c.cargo, order.good) > 0) {
        order.phase = "deliver";
        if (!Approach(world, save, c, WarehousePosition(c.city))) {
          Wait(c, "Warehouse route blocked");
        }
      } else {
        const bool ripening =
            order.good == 2 &&
            std::any_of(save.plots.begin(), save.plots.end(),
                        [&](const auto& plot) {
                          return plot.city == c.city && plot.good == 2 &&
                                 plot.resource.id && !plot.ready;
                        });
        Wait(c, ripening ? "Waiting for planted berries to ripen"
                         : kNoReachableResource);
      }
    }
    return;
  }
  if (!Safe(world, save, target->pos)) {
    Wait(c, "Danger near work site; paused");
    return;
  }
  order.status = "Walking to resource";
  if (order.phase == "travel" && Walk(world, save, c, dt, &target->pos)) {
    order.phase = "work";
  }
  if (order.phase == "work") {
    if (Length(c.position - target->pos) > kWorkReach) {
      order.phase = "seek";
      return;
    }
    if (world.SightBlocked(c.position, target->pos, save, true)) {
      order.phase = "seek";
      Wait(c, "Work site blocked; waiting");
      return;
    }
    order.status = "Gathering";
    order.site = target->pos;
    order.progress += dt;
    float duration = HarvestDuration(*target, c.cargo) *
                     PlayerCharacter(save).gather *
                     (c.outfit.empty() ? 1 : Outfit(c.outfit).gather);
    if (save.strategy_mode) {
      const int morale = c.city < static_cast<int>(save.city_morale.size())
                             ? save.city_morale[c.city]
                             : 70;
      duration *= morale < 30 ? 1.5f : 1.f;
      const auto biome = BiomeAt(target->pos, save.seed);
      if ((biome == Biome::kWoodland && order.good == 0) ||
          (biome == Biome::kHighlands &&
           (order.good == 1 || order.good == 6)) ||
          (biome == Biome::kMeadow && order.good == 2) ||
          (biome == Biome::kMarsh && order.good == 3)) {
        duration *= .8f;
      }
    }
    if (order.progress >= duration) {
      auto result = HarvestInto(save, c.cargo, false, *target, c.npc);
      order.phase = "seek";
      order.target = 0;
      order.progress = 0;
      if (!result.ok) {
        Wait(c, result.message);
      } else if (order.exact) {
        order.phase = "deliver";
        if (!Approach(world, save, c, WarehousePosition(c.city))) {
          Wait(c, "Warehouse route blocked; cargo retained");
        }
      }
    }
  }
}
void PlantResources(World& world, Save& save, Citizen& c, float dt) {
  auto& order = c.order;
  auto quote = CheckPlantResource(save, c.city, order.good);
  if (!quote.ok) {
    Wait(c, quote.message);
    return;
  }
  if (c.cargo.wood < 2 || c.cargo.berries < 2) {
    if (order.phase != "supply") {
      order.phase = "supply";
      order.route.clear();
      if (!Approach(world, save, c, WarehousePosition(c.city))) {
        Wait(c, "Supply route blocked");
        return;
      }
    }
    if (Length(order.destination - WarehousePosition(c.city)) > kWorkReach &&
        !Approach(world, save, c, WarehousePosition(c.city))) {
      Wait(c, "Supply route blocked");
      return;
    }
    order.status = "Fetching planting supplies";
    if (!Walk(world, save, c, dt)) {
      return;
    }
    const int wood = std::max(0, 2 - c.cargo.wood);
    const int berries = std::max(0, 2 - c.cargo.berries);
    if (save.stocks[c.city][0] < wood || save.stocks[c.city][2] < berries) {
      Wait(c, "Warehouse needs planting wood and berries");
      return;
    }
    save.stocks[c.city][0] -= wood;
    save.stocks[c.city][2] -= berries;
    c.cargo.wood += wood;
    c.cargo.berries += berries;
    order.phase = "seek";
    order.route.clear();
    order.progress = 0;
    return;
  }
  if (order.phase == "supply") {
    order.phase = "seek";
    order.route.clear();
  }
  if (order.phase == "seek") {
    if (order.exact) {
      if (!PlantSite(world, save, c.city, order.site) ||
          !Safe(world, save, order.site) || !Plan(world, save, c, order.site)) {
        Wait(c, "Selected planting site blocked; waiting");
      } else {
        order.phase = "travel";
        order.progress = 0;
      }
    } else if (!FindPlantSite(world, save, c)) {
      Wait(c, "No clear planting site; waiting");
    }
    return;
  }
  order.status = "Walking to planting site";
  if (order.phase == "travel" && Walk(world, save, c, dt)) {
    order.phase = "work";
  }
  if (order.phase == "work") {
    if (Length(c.position - order.destination) > 8) {
      order.phase = "travel";
      order.progress = 0;
      order.route.clear();
      return;
    }
    order.status = "Planting";
    order.progress += dt;
    if (order.progress >= 3) {
      // Plant exactly where the resident stood; revalidate and charge once.
      auto result = PlantResourceAt(world, save, c.city, order.good,
                                    order.destination, c.cargo);
      order.phase = "seek";
      order.progress = 0;
      order.route.clear();
      if (!result.ok) {
        Wait(c, result.message);
      } else if (order.exact) {
        order = {};
      }
    }
  }
}
void UnloadCargo(World& world, Save& save, Citizen& resident, float dt) {
  auto& order = resident.order;
  if (order.route.empty() &&
      Length(resident.position - order.destination) >= 8 &&
      !Approach(world, save, resident, WarehousePosition(resident.city))) {
    Wait(resident, "Warehouse route blocked; cargo retained");
    return;
  }
  order.status = "Returning cargo to warehouse";
  if (!Walk(world, save, resident, dt)) {
    return;
  }
  bool remaining = false;
  for (int good = 0; good < kGoodTypes; ++good) {
    auto& carried = GoodCount(resident.cargo, good);
    auto& stored = save.stocks[resident.city][good];
    const int moved = std::min(carried, 1000000 - stored);
    stored += moved;
    carried -= moved;
    remaining = remaining || carried > 0;
  }
  if (remaining) {
    Wait(resident, "Warehouse full; remaining cargo retained");
  } else {
    order = {};
  }
}
}  // namespace

const std::vector<WorkOrderDef>& WorkOrders() {
  static const std::vector<WorkOrderDef> kOrders = {
      {"Gather wood", "gather", 0},    {"Gather stone", "gather", 1},
      {"Gather berries", "gather", 2}, {"Gather reeds", "gather", 3},
      {"Plant trees", "plant", 0},     {"Plant berries", "plant", 2},
      {"Plant reeds", "plant", 3},     {"Go fishing", "gather", 4},
      {"Mine iron ore", "gather", 6},  {"Mine copper", "gather", 7},
      {"Mine crystal", "gather", 8}};
  return kOrders;
}
namespace {
Action CheckResidentOrder(const Save& save, const Citizen* resident,
                          const std::string& kind, int good) {
  if (resident && FieldWorker(save, resident->city, resident->npc)) {
    return {false, "Recall the field worker first"};
  }
  if (!save.nation || save.turn_steps > 0 || !resident ||
      resident->state != "active" || !OwnsCity(save, resident->city) ||
      resident->underwater ||
      (save.strategy_mode && OpenWater(save, resident->position)) ||
      !InTown(save, resident->city, resident->position)) {
    return {false, "Choose a free surface resident on home-town territory"};
  }
  const auto& orders = WorkOrders();
  if (std::none_of(orders.begin(), orders.end(), [&](const auto& order) {
        return order.kind == kind && order.good == good;
      })) {
    return {false, "Choose a supported gathering or planting order"};
  }
  return WorkRequirements(save, *resident, kind == "plant" ? 0 : good);
}
void SetResidentOrder(const Save& save, Citizen& resident,
                      const std::string& kind, int good) {
  resident.order = {};
  resident.order.kind = kind;
  resident.order.good = good;
  resident.order.status =
      resident.npc == save.controlled_npc && !save.strategy_mode
          ? "Manual control; switch resident to start"
          : "Looking for a work site";
}
}  // namespace
Action OrderResident(Save& save, int npc, const std::string& kind, int good) {
  StoreControlled(save);
  auto* resident = GetCitizen(save, npc);
  const auto quote = CheckResidentOrder(save, resident, kind, good);
  if (!quote.ok) {
    return quote;
  }
  SetResidentOrder(save, *resident, kind, good);
  MarkTownOrder(save, resident->city);
  RecordHistory(save, "resident_order", kind + " " + GoodName(good),
                resident->city);
  return {true, resident->order.status};
}
Action OrderResidents(Save& save, const std::vector<int>& residents,
                      const std::string& kind, int good) {
  if (residents.empty() || residents.size() > 512) {
    return {false, "Choose 1-512 residents for a group order"};
  }
  StoreControlled(save);
  std::set<int> ordered;
  for (int npc : residents) {
    if (!ordered.insert(npc).second) {
      return {false, "A resident can appear only once in a group order"};
    }
    const auto quote =
        CheckResidentOrder(save, GetCitizen(save, npc), kind, good);
    if (!quote.ok) {
      return {false, ResidentName(save, npc) + ": " + quote.message};
    }
  }
  // Commit only after every resident's tools, ownership and prerequisites pass.
  // Stable ID order also keeps group history/assignment deterministic.
  for (int npc : ordered) {
    SetResidentOrder(save, *GetCitizen(save, npc), kind, good);
    MarkTownOrder(save, GetCitizen(save, npc)->city);
  }
  RecordHistory(save, "resident_order",
                "Group order: " + kind + " " + GoodName(good) + " for " +
                    std::to_string(ordered.size()) + " residents");
  return {true,
          "Assigned work to " + std::to_string(ordered.size()) + " residents"};
}
Action CancelResidentOrders(Save& save, const std::vector<int>& residents) {
  if (!save.nation || residents.empty() || residents.size() > 512) {
    return {false, "Choose 1-512 residents to cancel work"};
  }
  std::set<int> ordered;
  for (int npc : residents) {
    const auto* resident = GetCitizen(save, npc);
    if (resident && FieldWorker(save, resident->city, npc)) {
      return {false, "Recall field workers individually first"};
    }
    if (!ordered.insert(npc).second || !resident ||
        resident->state != "active" || !OwnsCity(save, resident->city)) {
      return {false,
              "Every group member must be a distinct active owned resident"};
    }
  }
  for (int npc : ordered) {
    GetCitizen(save, npc)->order = {};
    MarkTownOrder(save, GetCitizen(save, npc)->city);
  }
  return {
      true,
      "Group orders cancelled; all carried goods stay with their residents"};
}
Action OrderResidentRoute(const World& world, Save& save, int npc,
                          const std::vector<Vec>& waypoints) {
  StoreControlled(save);
  auto* resident = GetCitizen(save, npc);
  if (resident && FieldWorker(save, resident->city, npc)) {
    return {false, "Recall the field worker first"};
  }
  if (!save.nation || save.turn_steps > 0 || !resident ||
      resident->state != "active" || !OwnsCity(save, resident->city) ||
      resident->underwater ||
      (save.strategy_mode && OpenWater(save, resident->position)) ||
      !InTown(save, resident->city, resident->position) ||
      !world.ActiveAt(resident->position) || waypoints.empty() ||
      waypoints.size() > 16) {
    return {false, "Choose an active local resident and 1-16 route points"};
  }
  Citizen candidate = *resident;
  candidate.order = {};
  candidate.order.kind = "route";
  candidate.order.phase = "travel";
  candidate.order.waypoints = waypoints;
  for (Vec point : waypoints) {
    if (!std::isfinite(point.x) || !std::isfinite(point.y) ||
        !InTown(save, resident->city, point) || !Land(save, point) ||
        !world.ActiveAt(point) || !world.Clear(point, save, 12, false, true) ||
        !Plan(world, save, candidate, point) ||
        std::any_of(candidate.order.route.begin(), candidate.order.route.end(),
                    [&](Vec step) { return !world.ActiveAt(step); })) {
      return {false, "Every point must have a clear local land route"};
    }
    candidate.position = point;
  }
  resident->order = {};
  resident->order.kind = "route";
  resident->order.phase = "travel";
  resident->order.waypoints = std::move(candidate.order.waypoints);
  resident->order.site = waypoints.back();
  resident->order.destination = resident->order.waypoints.front();
  resident->order.status = npc == save.controlled_npc && !save.strategy_mode
                               ? "Switch resident to start this route"
                               : "Following planned route";
  RecordHistory(save, "resident_route", "Assigned a local resident route",
                resident->city);
  MarkTownOrder(save, resident->city);
  return {true, resident->order.status};
}
Action CancelResidentOrder(Save& save, int npc) {
  auto* c = GetCitizen(save, npc);
  if (!save.nation || save.turn_steps > 0 || !c || !OwnsCity(save, c->city)) {
    return {false, "Resident is unavailable"};
  }
  if (SeaDuty(save, npc)) {
    return {false, "Finish the yard shift or voyage first"};
  }
  if (FieldWorker(save, c->city, npc)) {
    return ExchangeOrder(save, c->city, "stop");
  }
  c->order = {};
  MarkTownOrder(save, c->city);
  return {true, "Order cancelled; carried goods stay with the resident"};
}
std::string ResidentOrderTitle(const Citizen& c, int language) {
  for (const auto& work : WorkOrders()) {
    if (work.kind == c.order.kind && work.good == c.order.good) {
      return Translate(work.name, language);
    }
  }
  return Translate(c.order.kind == "attack"   ? "Attack"
                   : c.order.kind == "unload" ? "Unload"
                   : c.order.kind == "route"  ? "Route"
                                              : "Idle",
                   language);
}
std::string ResidentOrderLabel(const Citizen& c, int language) {
  const auto status = TranslateFeedback(c.order.status, language);
  return c.order.kind == "idle"
             ? status
             : ResidentOrderTitle(c, language) + " · " + status;
}
Action SetWorkPriority(Save& save, const std::vector<int>& residents,
                       int priority) {
  if (!save.nation || residents.empty() || residents.size() > 512 ||
      priority < 0 || priority > 2) {
    return {false, "Select residents and a work priority from Low to High"};
  }
  std::set<int> unique;
  for (int npc : residents) {
    const auto* c = GetCitizen(save, npc);
    if (!unique.insert(npc).second || !c || c->state != "active" ||
        !OwnsCity(save, c->city)) {
      return {false,
              "Every selected resident must be distinct, active and owned"};
    }
  }
  for (int npc : unique) {
    GetCitizen(save, npc)->work_priority = priority;
  }
  return {true, "Work priority changed; overdue events still run first"};
}
Action PlantSelectedAt(const World& world, Save& save, int good, Vec position) {
  if (!save.nation || !HasControlled(save) || save.health <= 0 ||
      save.submerged || !std::isfinite(position.x) ||
      !std::isfinite(position.y) ||
      Length(position - save.player) > kWorkReach ||
      !world.ActiveAt(position) ||
      world.SightBlocked(save.player, position, save, true) ||
      !MissingSkillPrerequisites(save, "gathering").empty()) {
    return {false,
            "Choose clear surface land within 58 units of your resident"};
  }
  const auto* c = GetCitizen(save, save.controlled_npc);
  auto result =
      PlantResourceAt(world, save, c->city, good, position, save.inventory);
  if (result.ok) {
    StoreControlled(save);
  }
  return result;
}
Action PlantResourceAt(const World& world, Save& save, int city, int good,
                       Vec position, Inventory& supplies) {
  if (!save.nation || !OwnsCity(save, city) || !HasSkill(save, "gathering") ||
      !Renewable(good) || !PlantSite(world, save, city, position) ||
      !Safe(world, save, position)) {
    return {false, "Planting needs a safe, clear land site in your town"};
  }
  auto quote = CheckPlantResource(save, city, good);
  if (!quote.ok) {
    return quote;
  }
  if (supplies.wood < 2 || supplies.berries < 2) {
    return {false, "Carry 2 wood and 2 berries to the planting site"};
  }
  GrowingPlot plot{city, good, save.game_time + (good == 0 ? 600 : 180), false};
  plot.resource = {save.next_entity, position,
                   good == 0   ? ResourceKind::kTree
                   : good == 2 ? ResourceKind::kBerry
                               : ResourceKind::kReed,
                   0};
  save.plots.push_back(plot);
  ++save.next_entity;
  supplies.wood -= 2;
  supplies.berries -= 2;
  RecordHistory(save, "planting",
                "Resident planted " + std::string(GoodName(good)), city);
  return {true, "Planted from carried supplies"};
}
void TickResidentOrder(World& world, Save& save, Citizen& c, float dt) {
  if (!save.nation || !std::isfinite(dt) || dt <= 0) {
    return;
  }
  dt = std::min(dt, .25f);
  auto& order = c.order;
  if (order.kind == "idle" ||
      (c.npc == save.controlled_npc && !save.strategy_mode)) {
    return;
  }
  if (c.state != "active" || !OwnsCity(save, c.city)) {
    order = {};
    return;
  }
  if (c.underwater ||
      (!FreeMovement(save, c) && !InTown(save, c.city, c.position)) ||
      !world.chunks.contains(ChunkAt(c.position))) {
    order.status = "Waiting for local surface terrain";
    order.route.clear();
    return;
  }
  if (world.talking_npc == c.npc) {
    Wait(c, "In conversation; work paused");
    return;
  }
  if (save.strategy_mode && order.kind == "route" &&
      (order.phase == "sail" || order.phase == "survey")) {
    Sail(world, save, c, dt);
    return;
  }
  if (save.strategy_mode && OpenWater(save, c.position)) {
    Wait(c, "Land before starting this order");
    return;
  }
  if ((order.kind != "attack" && !Safe(world, save, c.position)) ||
      save.relations[c.city].treaty == Treaty::kWar) {
    Wait(c, "Danger nearby; work paused");
    return;
  }
  order.retry = std::max(0.f, order.retry - dt);
  if (order.retry > 0) {
    return;
  }
  if (order.kind == "route") {
    const bool patrol = order.phase == "patrol";
    if (patrol && (!c.trained || c.job != "guard" || c.weapon.empty() ||
                   !ResearchBranchKnown(save, "militia"))) {
      order = {};
      order.status = "Patrol ended: guard requirements changed";
      return;
    }
    if (order.waypoint >= order.waypoints.size()) {
      order = {};
      return;
    }
    Vec target = order.waypoints[order.waypoint];
    if (!world.ActiveAt(c.position) || !world.ActiveAt(target)) {
      Wait(c, "Movement paused outside the active area");
      return;
    }
    order.destination = target;
    order.status = patrol ? "Patrolling" : "Following planned route";
    // Let walkers swap places. Only look for standing room on the final
    // approach, after passers-by have had a chance to move on. Keep site
    // as the original point so a crowded stop cannot drift on later ticks.
    if (!patrol && order.waypoint + 1 == order.waypoints.size() &&
        Length(target - order.site) < .1f && Length(target - c.position) < 48) {
      SpreadArrival(world, save, c);
    }
    if (Walk(world, save, c, dt)) {
      ++order.waypoint;
      order.route.clear();
      if (patrol) {
        order.waypoint %= order.waypoints.size();
        order.destination = order.waypoints[order.waypoint];
      } else if (order.waypoint == order.waypoints.size()) {
        const Vec stop = order.site;
        order = {};
        order.site = stop;
      } else {
        order.destination = order.waypoints[order.waypoint];
      }
    }
    return;
  }
  if (order.kind == "attack") {
    if (!world.ActiveAt(c.position)) {
      Wait(c, "Combat paused outside the active area");
      return;
    }
    Enemy* target = nullptr;
    for (auto& [coord, chunk] : world.chunks) {
      for (auto& enemy : chunk.enemies) {
        if (enemy.id == order.target && !save.defeated.contains(enemy.id) &&
            (!enemy.kind ||
             save.relations[enemy.city].treaty == Treaty::kWar)) {
          target = &enemy;
        }
      }
    }
    if (!target) {
      order = {};
      order.status = "Target defeated or unavailable";
      return;
    }
    if (!c.trained || c.job != "guard" || c.weapon.empty() ||
        !ResearchBranchKnown(save, "militia") || !world.ActiveAt(target->pos)) {
      Wait(c, "Combat requirements unavailable");
      return;
    }
    const auto& weapon = Weapon(c.weapon);
    const float reach = GuardReach(weapon);
    const bool siege = order.phase == "siege";
    if (siege && (!target->kind || weapon.kind != "bow" ||
                  !ResearchBranchKnown(save, "engineering"))) {
      Wait(c, "Siege needs an archer, Engineering and a hostile garrison");
      return;
    }
    if (weapon.kind == "bow" && c.cargo.ammo < (siege ? 2 : 1)) {
      Wait(c, "Out of ammunition; resupply this resident");
      return;
    }
    if (Length(c.position - target->pos) <= reach &&
        !world.SightBlocked(c.position, target->pos, save, true)) {
      if (siege) {
        order.progress = std::min(3.f, order.progress + dt);
      }
      order.status =
          siege ? "Preparing siege volley" : "Engaging selected target";
      order.route.clear();
      return;
    }
    if (order.phase == "volley" || siege) {
      order.progress = 0;
      Wait(c, "Holding position · target out of reach or obstructed");
      return;
    }
    if (order.route.empty() || Length(order.destination - target->pos) > 70) {
      if (!Approach(world, save, c, target->pos)) {
        Wait(c, "No local approach to the target");
        return;
      }
    }
    order.status = "Approaching selected target";
    Walk(world, save, c, dt);
    return;
  }
  if (order.kind == "unload") {
    UnloadCargo(world, save, c, dt);
    return;
  }
  auto requirements =
      WorkRequirements(save, c, order.kind == "plant" ? 0 : order.good);
  if (!requirements.ok) {
    Wait(c, requirements.message);
    return;
  }
  if (order.kind == "gather" &&
      (order.phase == "deliver" ||
       (!order.exact && GoodCount(c.cargo, order.good) >= kCarryBatch))) {
    DeliverCargo(world, save, c, dt);
  } else if (order.kind == "gather") {
    if (Interrupted(save, c.city, Hazard::kBreakdown) ||
        (order.good == 2 && Interrupted(save, c.city, Hazard::kCropFailure)) ||
        (order.good == 4 && Interrupted(save, c.city, Hazard::kGale))) {
      order.status = "Harvest interrupted · same target next turn";
      return;
    }
    GatherResource(world, save, c, dt);
  } else {
    if (Interrupted(save, c.city, Hazard::kFlood)) {
      order.status = "Flood · planting delayed, supplies retained";
      return;
    }
    PlantResources(world, save, c, dt);
  }
}
void TickResidentOrders(World& world, Save& save, float dt) {
  if (!save.nation || !std::isfinite(dt) || dt <= 0) {
    return;
  }
  dt = std::min(dt, .25f);  // Work never catches up while a world is closed.
  std::vector<Citizen*> residents;
  for (auto& c : save.citizens) {
    residents.push_back(&c);
  }
  std::sort(residents.begin(), residents.end(),
            [](auto a, auto b) { return a->npc < b->npc; });
  for (auto* resident : residents) {
    TickResidentOrder(world, save, *resident, dt);
  }
}
}  // namespace frontier

namespace frontier {
namespace {
Action BuildPointOrder(const World& world, const Save& save, int npc,
                       const std::string& command, Vec position,
                       uint64_t target, bool planted, Citizen& candidate) {
  const auto* resident = GetCitizen(save, npc);
  if (resident && FieldWorker(save, resident->city, npc)) {
    return {false, "Recall the field worker first"};
  }
  const bool voyage =
      save.strategy_mode && (command == "sail" || command == "survey");
  const bool group = command == "volley" || command == "siege";
  const bool movement =
      voyage || (save.strategy_mode &&
                 (command == "move" || command == "attack" || group));
  if (!save.nation || save.turn_steps > 0 || !resident ||
      resident->state != "active" || !OwnsCity(save, resident->city) ||
      resident->underwater || !std::isfinite(position.x) ||
      !std::isfinite(position.y) ||
      (!movement && (!InTown(save, resident->city, position) ||
                     !InTown(save, resident->city, resident->position)))) {
    return {false, "Choose a site in this free resident's home town"};
  }
  candidate = *resident;
  candidate.order = {};
  auto& order = candidate.order;
  order.site = position;
  if (voyage) {
    const int type = resident->vehicle;
    const auto missing = VesselRequirement(save, *resident, type);
    if (!missing.empty()) {
      return {false, missing};
    }
    if (command == "survey") {
      if (!world.ActiveAt(resident->position) ||
          !SurveyReady(save, *resident)) {
        return {false,
                "Survey needs open water, Crystallurgy, sonar and a sound "
                "submarine"};
      }
      position = resident->position;
    } else if (!ClearCourse(world, save, resident->position, position, type)) {
      return {
          false,
          "Clear straight course up to 900; launch or land within 96 of shore"};
    }
    order.kind = "route";
    order.phase = command;
    order.target = type;
    order.site = resident->position;
    order.waypoints = {position};
    order.destination = position;
  } else if (save.strategy_mode && OpenWater(save, resident->position)) {
    return {false, "Land the vessel first"};
  } else if (command == "move" || command == "patrol") {
    if (command == "patrol" &&
        (!save.strategy_mode || !resident->trained ||
         resident->job != "guard" || resident->weapon.empty() ||
         !ResearchBranchKnown(save, "militia") ||
         Length(position - resident->position) < 40)) {
      return {false,
              "Patrol needs an armed Militia guard and two town posts at least "
              "40 apart"};
    }
    order.kind = "route";
    order.phase = command == "patrol" ? "patrol" : "travel";
    if (!Land(save, position) || !world.ActiveAt(position) ||
        !world.ActiveAt(resident->position) ||
        !world.Clear(position, save, 12, false, true) ||
        !Plan(world, save, candidate, position)) {
      return {false, "Movement needs a clear, safe local land route"};
    }
    order.waypoints = {position};
    if (command == "patrol") {
      order.waypoints.push_back(resident->position);
    }
  } else if (command == "attack" || group) {
    order.kind = "attack";
    if (!candidate.trained || candidate.job != "guard" ||
        candidate.weapon.empty() || !ResearchBranchKnown(save, "militia")) {
      return {false,
              "Train and equip a guard with the complete Militia branch"};
    }
    if (Weapon(candidate.weapon).kind == "bow" && candidate.cargo.ammo < 1) {
      return {false, "This guard needs personal ammunition before attacking"};
    }
    const Enemy* enemy = nullptr;
    for (const auto& [coord, chunk] : world.chunks) {
      for (const auto& entry : chunk.enemies) {
        if (entry.id == target && !save.defeated.contains(target) &&
            world.ActiveAt(entry.pos) &&
            (!entry.kind ||
             save.relations[entry.city].treaty == Treaty::kWar)) {
          enemy = &entry;
        }
      }
    }
    if (!enemy || Length(enemy->pos - position) > 1) {
      return {false,
              "Choose a visible hostile guard or wolf in the active area"};
    }
    if (group) {
      if (!save.strategy_mode || resident->order.kind != "idle" ||
          !world.ActiveAt(resident->position)) {
        return {false, "Select an idle guard in the active area"};
      }
      const auto& weapon = Weapon(candidate.weapon);
      if (Length(resident->position - enemy->pos) > GuardReach(weapon) ||
          world.SightBlocked(resident->position, enemy->pos, save, true)) {
        return {false, "Move into range with a clear line of fire first"};
      }
      if (command == "siege" &&
          (!enemy->kind || !ResearchBranchKnown(save, "engineering") ||
           weapon.kind != "bow" || candidate.cargo.ammo < 2)) {
        return {false,
                "Siege needs Engineering and archers with 2 ammo each against "
                "a hostile garrison"};
      }
    }
    order.target = target;
    order.destination = enemy->pos;
    order.phase = group ? command : "travel";
  } else if (command == "harvest") {
    order.kind = "gather";
    order.exact = true;
    order.target = target;
    order.planted = planted;
    const auto* resource = Target(world, save, candidate);
    if (!resource || Length(resource->pos - position) > 1 ||
        Reserved(save, candidate, target, planted)) {
      return {false, "Resource is unavailable or reserved by another resident"};
    }
    order.good = ResourceGood(resource->kind);
    if (order.good < 0 || order.good == 5 || order.good > 8) {
      return {false, "This surface work order cannot harvest this deposit"};
    }
    const auto requirement = WorkRequirements(save, candidate, order.good);
    if (!requirement.ok) {
      return requirement;
    }
    if (!Approach(world, save, candidate, position)) {
      return {false, "No safe approach to this resource"};
    }
    order.phase = "travel";
  } else if (command == "plant_tree" || command == "plant_berries" ||
             command == "plant_reeds") {
    order.kind = "plant";
    order.exact = true;
    order.good = command == "plant_tree"      ? 0
                 : command == "plant_berries" ? 2
                                              : 3;
    auto requirement = WorkRequirements(save, candidate, 0);
    if (!requirement.ok) {
      return requirement;
    }
    requirement = CheckPlantResource(save, candidate.city, order.good);
    if (!requirement.ok) {
      return requirement;
    }
    if (!PlantSite(world, save, candidate.city, position) ||
        !Safe(world, save, position) ||
        !Plan(world, save, candidate, position)) {
      return {false, "Choose a clear, safe and reachable planting site"};
    }
    // Supply pickup is resolved by the same worker, without remote transfers.
    order.phase = "seek";
    order.route.clear();
  } else if (command == "unload") {
    order.kind = "unload";
    if (Length(position - WarehousePosition(candidate.city)) > 90 ||
        !Approach(world, save, candidate, WarehousePosition(candidate.city))) {
      return {false, "Choose this resident's reachable home warehouse"};
    }
  } else {
    return {false, "Unsupported resident command"};
  }
  order.status = "Order ready for next turn";
  return {true, order.status};
}
// A fire team shares a target, never a route or an inventory. Build every
// order before committing any of them, including the selected leader's.
using Team = std::vector<std::pair<int, Citizen::Order>>;
Action PlanTeam(const World& world, const Save& save, int leader,
                const std::string& command, Vec position, uint64_t target,
                Team& team) {
  Citizen first;
  const auto status = BuildPointOrder(world, save, leader, command, position,
                                      target, false, first);
  if (!status.ok) {
    return status;
  }
  team.emplace_back(leader, std::move(first.order));
  std::vector<std::pair<float, int>> nearby;
  for (const auto& guard : save.citizens) {
    const float distance = Length(guard.position - first.position);
    if (guard.npc != leader && guard.job == "guard" &&
        guard.order.kind == "idle" && guard.city == first.city &&
        distance <= 240) {
      nearby.emplace_back(distance, guard.npc);
    }
  }
  std::sort(nearby.begin(), nearby.end());
  for (const auto& entry : nearby) {
    Citizen member;
    if (BuildPointOrder(world, save, entry.second, command, position, target,
                        false, member)
            .ok) {
      team.emplace_back(entry.second, std::move(member.order));
      if (team.size() == 4) {
        break;
      }
    }
  }
  if (team.size() < 2) {
    return {false,
            "Need another idle guard from this town within 240 and in weapon "
            "range"};
  }
  std::string names;
  for (const auto& member : team) {
    if (!names.empty()) {
      names += ", ";
    }
    names += ResidentName(save, member.first);
  }
  return {true, (command == "siege" ? "Siege · 2 ammo per shot · "
                                    : "Hold and fire · ") +
                    names};
}
}  // namespace
Action SelectVessel(Save& save, int number) {
  if (!save.strategy_mode || save.turn_steps || !HasControlled(save) ||
      save.submerged || OpenWater(save, save.player)) {
    return {false, "Choose a vessel on shore while planning"};
  }
  StoreControlled(save);
  auto* c = GetCitizen(save, save.controlled_npc);
  if (c->order.phase == "sail" || c->order.phase == "survey") {
    return {false, "Stop the current voyage first"};
  }
  const auto missing = VesselRequirement(save, *c, number);
  if (!missing.empty()) {
    return {false, missing};
  }
  c->vehicle = number;
  save.vehicle = number;
  return {true, Vessel(number).name + " selected · choose a water destination"};
}
Action QuoteResidentAt(const World& world, const Save& save, int npc,
                       const std::string& command, Vec position,
                       uint64_t target, bool planted) {
  if (command == "volley" || command == "siege") {
    Team team;
    return PlanTeam(world, save, npc, command, position, target, team);
  }
  Citizen candidate;
  return BuildPointOrder(world, save, npc, command, position, target, planted,
                         candidate);
}
Action OrderResidentAt(const World& world, Save& save, int npc,
                       const std::string& command, Vec position,
                       uint64_t target, bool planted) {
  StoreControlled(save);
  if (command == "volley" || command == "siege") {
    Team team;
    const auto quote =
        PlanTeam(world, save, npc, command, position, target, team);
    if (!quote.ok) {
      return quote;
    }
    for (auto& [id, order] : team) {
      GetCitizen(save, id)->order = std::move(order);
      MarkTownOrder(save, GetCitizen(save, id)->city);
    }
    RecordHistory(save, "resident_command", quote.message,
                  GetCitizen(save, npc)->city, npc);
    return quote;
  }
  Citizen candidate;
  const auto quote = BuildPointOrder(world, save, npc, command, position,
                                     target, planted, candidate);
  if (!quote.ok) {
    return quote;
  }
  auto* resident = GetCitizen(save, npc);
  resident->order = std::move(candidate.order);
  MarkTownOrder(save, resident->city);
  RecordHistory(save, "resident_command",
                command + ": " + ResidentName(save, npc), resident->city, npc);
  return quote;
}
}  // namespace frontier
