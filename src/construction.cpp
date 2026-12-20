#include "construction.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "adventure.hpp"
#include "conditions.hpp"
#include "exchange.hpp"
#include "geometry.hpp"
#include "nation.hpp"
#include "progress.hpp"

namespace frontier {
namespace {
int Beds(const std::string& kind) {
  return kind == "house" ? 4 : kind == "extension" ? 2 : 0;
}
bool SameSite(Vec a, Vec b) {
  return Length(a - b) < .1f;
}
}  // namespace
const FacilityDef* BuildingPlan(const std::string& kind) {
  static const FacilityDef kHouse{"house", "House", 20, 10, 10};
  static const FacilityDef kExtension{"extension", "House extension", 10, 5, 5};
  if (kind == "house") {
    return &kHouse;
  }
  if (kind == "extension") {
    return &kExtension;
  }
  for (const auto& type : FacilityTypes()) {
    if (type.id == kind) {
      return &type;
    }
  }
  return nullptr;
}
int BuildTurns(const std::string& kind) {
  const auto* plan = BuildingPlan(kind);
  return plan && plan->wood >= 35 ? 3 : 2;
}
const BuildingProject* ProjectAt(const Save& save, Vec point) {
  for (auto it = save.buildings.rbegin(); it != save.buildings.rend(); ++it) {
    if (SameSite(it->position, point)) {
      return &*it;
    }
  }
  return nullptr;
}
bool ValidProjectSite(const Save& save, const BuildingProject& project) {
  const auto& [city, kind, point, remaining] = project;
  if (!save.strategy_mode || city < 0 ||
      city >= static_cast<int>(Settlements().size()) || !BuildingPlan(kind) ||
      remaining < 0 || remaining > BuildTurns(kind) ||
      (!remaining && !Beds(kind)) || !std::isfinite(point.x) ||
      !std::isfinite(point.y) ||
      Length(point - Settlements()[city].pos) > CityRadius(save, city)) {
    return false;
  }
  const bool extension = kind == "extension";
  bool house = false;
  for (const auto& site : save.buildings) {
    if (Length(site.position - point) < 90) {
      if (!extension || site.city != city || site.kind != "house" ||
          site.remaining || !SameSite(site.position, point)) {
        return false;
      }
      house = true;
    }
  }
  for (const auto& b : MakeBuildings()) {
    if (Length(b.pos - point) < 90) {
      if (!extension || b.warehouse || b.hall || !SameSite(b.pos, point)) {
        return false;
      }
      house = true;
    }
  }
  if (extension) {
    return house;
  }
  for (const auto& f : save.facilities) {
    if (Length(f.position - point) < 90) {
      return false;
    }
  }
  // The sprite anchor is the front doorstep, not the footprint centre.
  const Vec center = point + Unproject({0, -21});
  const float distance = Length(center - Settlements()[city].pos);
  if (MineOccupied(save, center, 92) ||
      distance + 55 > CityRadius(save, city) ||
      Length(center - (Settlements()[city].pos + Vec{55, 55})) < 74 ||
      (distance > 275 && distance < 420)) {
    return false;
  }
  for (const auto& wall : save.walls) {
    if (SegmentDistance(center, wall.a, wall.b) < 65) {
      return false;
    }
  }
  for (const auto& road : save.roads) {
    for (size_t i = 1; i < road.points.size(); ++i) {
      if (SegmentDistance(center, road.points[i - 1], road.points[i]) < 76) {
        return false;
      }
    }
  }
  for (int y = -48; y <= 48; y += 16) {
    for (int x = -48; x <= 48; x += 16) {
      const Vec p = center + Vec{static_cast<float>(x), static_cast<float>(y)};
      const auto terrain = TerrainAt(p, save.seed);
      if (terrain == Terrain::kShallow || terrain == Terrain::kDeep) {
        return false;
      }
    }
  }
  return true;
}
Action QuoteBuilding(const Save& save, int city, const std::string& kind) {
  const auto* plan = BuildingPlan(kind);
  if (!plan || !save.nation || !save.strategy_mode || save.turn_steps ||
      !OwnsCity(save, city)) {
    return {false, "Choose a site in your town while planning"};
  }
  if (!HasSkill(save, "construction") ||
      !MissingSkillPrerequisites(save, "construction").empty()) {
    return {false, "Learn the full Construction branch"};
  }
  if (kind == "hospital" && (!ResearchBranchKnown(save, "hospitals") ||
                             !ResearchBranchKnown(save, "medical_care"))) {
    return {false, "Research Medical care and Hospitals"};
  }
  int beds = save.housing[city] + Beds(kind);
  int count = 0;
  for (const auto& site : save.buildings) {
    if (site.city == city && site.remaining) {
      beds += Beds(site.kind);
      count += site.kind == kind;
    }
  }
  if (Beds(kind) && beds > 100) {
    return {false, "Housing limit: 100 places"};
  }
  count += std::count_if(
      save.facilities.begin(), save.facilities.end(),
      [&](const auto& f) { return f.city == city && f.kind == kind; });
  if (!Beds(kind) && count >= FacilityLimit(save, city, kind)) {
    return {false, "Building limit reached, including work in progress"};
  }
  if (save.stocks[city][0] < plan->wood || save.stocks[city][1] < plan->stone ||
      save.coins < plan->coins) {
    return {false, "Not enough town materials or state gold"};
  }
  return {true, "Ready"};
}
Action QuoteConstruction(const World& world, const Save& save, int city,
                         const std::string& kind, Vec point) {
  const auto quote = QuoteBuilding(save, city, kind);
  if (!quote.ok) {
    return quote;
  }
  if (!std::isfinite(point.x) || !std::isfinite(point.y) ||
      Length(point - Settlements()[city].pos) > CityRadius(save, city)) {
    return {false, "Choose a site in your town while planning"};
  }
  if (!world.ActiveAt(point) || SurfaceCityAt(save, point) != city) {
    return {false, "Choose active land in this town"};
  }
  if (!ValidProjectSite(save, {city, kind, point, BuildTurns(kind)})) {
    return {false,
            kind == "extension"
                ? "Choose a house without an extension"
                : "Keep clear of buildings, water, roads and the wall ring"};
  }
  if (kind != "extension") {
    const Vec center = point + Unproject({0, -21});
    for (Vec corner : BuildingOutline({point, 0})) {
      if (!world.ActiveAt(corner)) {
        return {false, "Keep the full building footprint in the active area"};
      }
    }
    if (!world.Clear(center, save, 51, false, true)) {
      return {false, "Building footprint is obstructed"};
    }
    auto near = [&](Vec p) { return Length(center - p) < 68; };
    for (const auto& resident : save.citizens) {
      if (resident.state == "active" &&
          (near(resident.npc == save.controlled_npc ? save.player
                                                    : resident.position) ||
           (resident.order.exact && near(resident.order.site)))) {
        return {false, "Clear residents and reserved work sites first"};
      }
    }
    for (const auto& npc : world.npcs) {
      if (!GetCitizen(save, npc.id) && near(npc.pos)) {
        return {false, "Someone is standing here"};
      }
    }
    for (const auto& cart : save.freight_carts) {
      if (Length(cart.position - center) < 85) {
        return {false, "Keep the cart loading area clear"};
      }
    }
    for (const auto& plot : save.plots) {
      if (plot.resource.id && near(plot.resource.pos)) {
        return {false, "This plot is already planted"};
      }
    }
    for (const auto& [coord, chunk] : world.chunks) {
      for (const auto& r : chunk.resources) {
        if (near(r.pos) && !save.harvested.contains(r.id)) {
          return {false, "Harvest this site first"};
        }
      }
      for (const auto& e : chunk.enemies) {
        if (!save.defeated.contains(e.id) && near(e.pos)) {
          return {false, "Clear the site first"};
        }
      }
    }
  }
  return {true, "Site clear"};
}
Action ProposeSite(const World& world, Save& save, int city,
                   const std::string& kind) {
  if (save.turn_steps || !OwnsCity(save, city) || !BuildingPlan(kind)) {
    return {false, "Choose a local building"};
  }
  const auto center = Settlements()[city].pos;
  Action last{false, "No eligible site in this town"};
  auto propose = [&](Vec p) {
    last = QuoteConstruction(world, save, city, kind, p);
    if (!last.ok) {
      return false;
    }
    auto rules = save.cabinets[city].rules;
    rules.building_allowed = true;
    rules.building = kind;
    rules.x = p.x;
    rules.y = p.y;
    last = SetDirectives(save, city, rules);
    return last.ok;
  };
  if (kind == "extension") {
    for (const auto& house : MakeBuildings()) {
      if (!house.hall && !house.warehouse &&
          Length(house.pos - center) <= CityRadius(save, city) &&
          propose(house.pos)) {
        return last;
      }
    }
    for (const auto& b : save.buildings) {
      if (b.city == city && b.kind == "house" && !b.remaining &&
          propose(b.position)) {
        return last;
      }
    }
  } else {
    for (float radius = 130; radius < CityRadius(save, city); radius += 60) {
      for (int i = 0; i < 24; ++i) {
        const float angle = i * 6.2831853f / 24;
        if (propose(center + Vec{std::cos(angle), std::sin(angle)} * radius)) {
          return last;
        }
      }
    }
  }
  return last;
}
void ProposeHousing(const World& world, Save& save) {
  for (int city = 0; city < static_cast<int>(save.cabinets.size()); ++city) {
    const auto& office = save.cabinets[city];
    if (!OwnsCity(save, city) || office.plan != CivicPlan::kReview ||
        !office.rules.expand_housing || !office.rules.building.empty() ||
        save.housing[city] > CityPopulation(save, city) + 1 ||
        !world.ActiveAt(Settlements()[city].pos) ||
        std::any_of(save.buildings.begin(), save.buildings.end(),
                    [city](const auto& b) {
                      return b.city == city && b.remaining && Beds(b.kind);
                    })) {
      continue;
    }
    if (!ProposeSite(world, save, city, "extension").ok) {
      ProposeSite(world, save, city, "house");
    }
  }
}
Action ReserveConstruction(const World& world, Save& save, int city,
                           const std::string& kind, Vec point) {
  const auto quote = QuoteConstruction(world, save, city, kind, point);
  if (!quote.ok) {
    return quote;
  }
  const auto& plan = *BuildingPlan(kind);
  save.buildings.push_back({city, kind, point, BuildTurns(kind)});
  save.stocks[city][0] -= plan.wood;
  save.stocks[city][1] -= plan.stone;
  save.coins -= plan.coins;
  save.region_fund += plan.coins;
  MarkTownOrder(save, city);
  RecordHistory(save, "building", "Started " + plan.name, city);
  return {true, plan.name + " started"};
}
Action StartConstruction(World& world, Save& save, int city,
                         const std::string& kind, Vec point) {
  const auto result = ReserveConstruction(world, save, city, kind, point);
  if (result.ok) {
    world.SyncInfrastructure(save);
  }
  return result;
}
void FinishConstructionTurn(World& world, Save& save) {
  for (auto& site : save.buildings) {
    if (!site.remaining || !OwnsCity(save, site.city) ||
        Interrupted(save, site.city, Hazard::kBreakdown)) {
      continue;
    }
    --site.remaining;
    if (site.remaining) {
      continue;
    }
    if (Beds(site.kind)) {
      save.housing[site.city] += Beds(site.kind);
    } else {
      save.facilities.push_back(
          {site.city, site.kind, site.position, save.next_entity++, true});
    }
    RecordHistory(save, "building",
                  "Completed " + BuildingPlan(site.kind)->name, site.city);
  }
  std::erase_if(save.buildings, [](const auto& site) {
    return !site.remaining && !Beds(site.kind);
  });
  world.SyncInfrastructure(save);
}
}  // namespace frontier
