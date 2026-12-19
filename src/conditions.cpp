#include "conditions.hpp"

#include <algorithm>
#include <array>
#include <random>

#include "progress.hpp"

namespace frontier {
DayConditions ResolveExposure(int exposure, bool heads) {
  // Four exposed outcomes out of sixteen. A fair toss decides whether
  // the warning becomes a real interruption or blows over.
  constexpr std::array risks{Hazard::kCropFailure, Hazard::kFlood,
                             Hazard::kGale, Hazard::kBreakdown};
  if (exposure < 0 || exposure >= static_cast<int>(risks.size())) {
    return {};
  }
  return {risks[exposure], !heads};
}
DayConditions RollDay(const Save&, int) {
  // On macOS and Linux random_device draws from the OS. Never draw from
  // previews, the frame loop, retry callbacks or save deserialization.
  static std::random_device device;
  const int exposure = std::uniform_int_distribution<int>(0, 15)(device);
  return ResolveExposure(
      exposure, exposure >= 4 || std::bernoulli_distribution(.5)(device));
}
bool Interrupted(const Save& save, int city, Hazard hazard) {
  if (!save.strategy_mode || !save.turn_steps || city < 0 ||
      city >= static_cast<int>(save.cabinets.size())) {
    return false;
  }
  const auto& day = save.cabinets[city].day;
  return day.hit && day.hazard == hazard;
}
std::string DaySummary(const DayConditions& day) {
  if (day.hazard == Hazard::kNone) {
    return "Clear";
  }
  const char* risk = "";
  const char* effect = "";
  switch (day.hazard) {
    case Hazard::kCropFailure:
      risk = "Crop failure";
      effect = "No berry harvest";
      break;
    case Hazard::kFlood:
      risk = "Flood";
      effect = "Road freight and planting halted; half material yield";
      break;
    case Hazard::kGale:
      risk = "Gale";
      effect = "Sailing and fishing halted";
      break;
    case Hazard::kBreakdown:
      risk = "Equipment failure";
      effect = "Gathering, construction and workshops halted";
      break;
    case Hazard::kNone:
      break;
  }
  return std::string(risk) +
         (day.hit ? " · tails · " + std::string(effect) : " · heads · averted");
}
LocalClimate TownClimate(const Save& save, int city) {
  const auto& location = Settlements().at(city);
  const auto& type = GetContent().towns[location.type].id;
  const auto biome = BiomeAt(location.pos, save.seed);
  static constexpr std::array seasons{"Spring", "Summer", "Autumn", "Winter"};
  const int season = (save.turn / 90) % 4;
  LocalClimate climate{biome, seasons[season]};
  climate.fishing = type == "port" || type == "divers";
  climate.wood = biome == Biome::kWoodland                            ? 1
                 : biome == Biome::kSteppe || biome == Biome::kTundra ? -1
                                                                      : 0;
  climate.reeds = biome == Biome::kMarsh || biome == Biome::kCoast ? 1
                  : biome == Biome::kHighlands                     ? -1
                                                                   : 0;
  if (climate.fishing) {
    climate.food =
        (biome == Biome::kCoast || season == 1 ? 1 : 0) - (season == 3);
  } else {
    climate.food = (biome == Biome::kMeadow || season == 2 ? 1 : 0) -
                   (biome == Biome::kTundra || biome == Biome::kHighlands) -
                   (season == 3) - (season == 1 && biome == Biome::kSteppe);
  }
  return climate;
}
bool WorkshopBilled(const Save& save, const Facility& site) {
  return site.placed &&
         (!site.mothballed ||
          site.active_turn >= save.turn - save.turn % kMaintenancePeriod);
}
int BuildingCost(const Save& save, int city) {
  // The founding district shares a service bill regardless of its mix of
  // schools and workshops. Later construction always adds its full cost.
  constexpr int kDistrictUpkeep = 3;
  const int homes_and_public_buildings = 6 + Settlements().at(city).rarity;
  int count = homes_and_public_buildings + kDistrictUpkeep +
              save.cabinets[city].sawmill;
  for (const auto& f : save.facilities) {
    // Strategy construction sets placed on completion, even after annexation.
    count += f.city == city && WorkshopBilled(save, f);
  }
  for (const auto& b : save.buildings) {
    count += b.city == city && !b.remaining;
  }
  // One imported kit replaces eight coins of work on the next bill only.
  if (save.exchange.accounts.at(city).maintenance_kit >= 0) {
    count -= kKitCredit;
  }
  return count;
}
int MaintenanceDue(const Save& save, int city) {
  return (save.turn + 1) % kMaintenancePeriod == 0 ? BuildingCost(save, city)
                                                   : 0;
}
std::string ClimateSummary(const Save& save, int city) {
  const auto climate = TownClimate(save, city);
  auto amount = [](int n) { return (n > 0 ? "+" : "") + std::to_string(n); };
  return climate.season + " · " + BiomeName(climate.biome) +
         (climate.fishing ? " · Modifiers: fishing "
                          : " · Modifiers: foraging ") +
         amount(climate.food) + " · Wood " + amount(climate.wood) +
         " · Reeds " + amount(climate.reeds) + " · Upkeep " +
         std::to_string(BuildingCost(save, city)) + " coins in " +
         std::to_string(kMaintenancePeriod - save.turn % kMaintenancePeriod) +
         " turns";
}
void SettleConditions(Save& save) {
  if (save.turn_steps != 1) {
    return;
  }
  for (int city = 0; city < static_cast<int>(save.cabinets.size()); ++city) {
    auto& office = save.cabinets[city];
    if (office.day.hit) {
      RecordHistory(save, "conditions", DaySummary(office.day), city);
    }
    office.paid = std::min(save.treasury[city], office.maintenance);
    if (!office.maintenance) {
      continue;
    }
    auto& account = save.exchange.accounts[city];
    const bool used_kit = account.maintenance_kit >= 0;
    if (used_kit) {
      account.maintenance_kit = -1;
      ++account.kits_used;
    }
    save.treasury[city] -= office.paid;
    save.region_fund += office.paid;
    const bool shortfall = office.paid < office.maintenance;
    if (shortfall) {
      save.city_morale[city] = std::max(0, save.city_morale[city] - 5);
    }
    RecordHistory(save, "maintenance",
                  "Building upkeep " + std::to_string(office.paid) + "/" +
                      std::to_string(office.maintenance) +
                      (used_kit ? " · imported kit used" : "") +
                      (shortfall ? " · deferred repairs, morale -5" : ""),
                  city, -1, -1, 0, -office.paid);
  }
}
}  // namespace frontier
