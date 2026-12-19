#include "vessels.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#include <utility>

#include "adventure.hpp"
#include "gameplay.hpp"
#include "json.hpp"
#include "settlement_system.hpp"
namespace frontier {
const std::vector<VesselDef>& Vessels() {
  static const std::vector<VesselDef> definitions = [] {
    std::vector<VesselDef> result;
    std::set<int> numbers;
    std::set<std::string> ids;
    for (const auto& entry : std::filesystem::directory_iterator(
             std::string(FRONTIER_ROOT) + "/content/vessels")) {
      if (entry.path().extension() != ".json") {
        continue;
      }
      std::ifstream in(entry.path());
      nlohmann::json j;
      in >> j;
      VesselDef v{j.at("number"), j.at("id"),       j.at("name"),
                  j.at("speed"),  j.at("view"),     j.at("length"),
                  j.at("width"),  j.at("prestige"), j.at("coins")};
      if (v.number < 1 || v.number > kLastHull ||
          !numbers.insert(v.number).second || !ids.insert(v.id).second ||
          !std::isfinite(v.speed) || !std::isfinite(v.view) ||
          !std::isfinite(v.length) || !std::isfinite(v.width) || v.speed <= 0 ||
          v.view < 400 || v.length < 20 || v.width < 10 || v.prestige < 0 ||
          v.coins < 0) {
        throw std::runtime_error("Invalid vessel definition");
      }
      result.push_back(std::move(v));
    }
    std::sort(result.begin(), result.end(),
              [](const auto& a, const auto& b) { return a.number < b.number; });
    if (result.size() != kLastHull) {
      throw std::runtime_error("Incomplete vessel catalog");
    }
    return result;
  }();
  return definitions;
}
const VesselDef& Vessel(int number) {
  for (const auto& v : Vessels()) {
    if (v.number == number) {
      return v;
    }
  }
  throw std::runtime_error("Unknown vessel");
}
const VesselDef& Vessel(const std::string& id) {
  for (const auto& v : Vessels()) {
    if (v.id == id) {
      return v;
    }
  }
  throw std::runtime_error("Unknown vessel ID");
}
bool OwnsVessel(const Save& save, int number) {
  if (SurveyHull(number)) {
    return false;
  }
  if (number == 1) {
    return save.inventory.boat;
  }
  if (number == 2) {
    return save.inventory.ship;
  }
  if (number == 3) {
    return save.inventory.submarine;
  }
  return save.vessels.contains(Vessel(number).id);
}
bool OwnsVessel(const Citizen& resident, int number) {
  if (number < 1 || number > 9) {
    return false;
  }
  if (number <= 3) {
    return number == 1   ? resident.cargo.boat
           : number == 2 ? resident.cargo.ship
                         : resident.cargo.submarine;
  }
  return resident.vessels.contains(Vessel(number).id);
}
bool OpenWater(const Save& save, Vec position) {
  const auto terrain = TerrainAt(position, save.seed);
  return (terrain == Terrain::kShallow || terrain == Terrain::kDeep) &&
         !BridgeAt(save, position);
}
std::string VesselRequirement(const Save& save, const Citizen& resident,
                              int number) {
  if (!OwnsVessel(resident, number)) {
    return "Issue this vessel to the resident from the warehouse";
  }
  return VesselDesignRequirement(save, number);
}
std::string VesselDesignRequirement(const Save& save, int number) {
  const auto& vessel = Vessel(number);
  const auto product = number <= 3 ? vessel.id : "vessel:" + vessel.id;
  for (const auto& recipe : Recipes()) {
    if (recipe.result != product) {
      continue;
    }
    const auto skill = RecipeSkill(recipe);
    if (!HasSkill(save, skill) ||
        !MissingSkillPrerequisites(save, skill).empty()) {
      return "Learn the full " + SkillName(skill) + " branch";
    }
    if (!ResearchBranchKnown(save, recipe.technology) ||
        (vessel.prestige >= 6 && !ResearchBranchKnown(save, "shipbuilding")) ||
        (number == 9 && !ResearchBranchKnown(save, "navigation_school"))) {
      return "Complete the vessel's technology branch";
    }
    return {};
  }
  return "Missing vessel design";
}
bool ClearCourse(const World& world, const Save& save, Vec from, Vec to,
                 int number) {
  const float distance = Length(to - from);
  if (!std::isfinite(distance) || distance > 900 || distance < 1 ||
      !world.ActiveAt(from) || !world.ActiveAt(to)) {
    return false;
  }
  const bool launch = !OpenWater(save, from);
  const bool landing = !OpenWater(save, to);
  if (launch && landing) {
    return false;
  }
  const float radius = std::clamp(Vessel(number).width * .6f, 12.f, 25.f);
  const int steps = static_cast<int>(std::ceil(distance / 5));
  bool wet = false, beached = false;
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    const Vec point = from + (to - from) * t;
    if (!world.ActiveAt(point) || BridgeAt(save, point) ||
        !world.Clear(point, save, radius, true, true)) {
      return false;
    }
    if (OpenWater(save, point)) {
      if (beached) {
        return false;
      }
      wet = true;
    } else if (!wet) {
      if (!launch || distance * t > 96) {
        return false;
      }
    } else {
      if (!landing || distance * (1 - t) > 96) {
        return false;
      }
      beached = true;
    }
  }
  return wet && (!landing || world.Clear(to, save, 12, false, true));
}
}  // namespace frontier
