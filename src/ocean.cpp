#include "ocean.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <unordered_set>

#include "adventure.hpp"
#include "alpine.hpp"
#include "careers.hpp"
#include "discoveries.hpp"
#include "freight.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "progress.hpp"
#include "settlement_system.hpp"
#include "strategy.hpp"
#include "vessels.hpp"

namespace frontier {
namespace {
bool ValidName(const std::string& text) {
  return !text.empty() && text.size() <= 64 &&
         text.find_first_not_of(' ') != std::string::npos &&
         std::none_of(text.begin(), text.end(),
                      [](unsigned char ch) { return ch < 32 || ch == 127; });
}
bool ValidTrack(const std::vector<Vec>& track) {
  return track.size() <= 512 &&
         std::all_of(track.begin(), track.end(), [](Vec v) {
           return std::isfinite(Length(v)) && Length(v) <= 100000;
         });
}
}  // namespace
std::string MissionName(Mission mission) {
  static constexpr std::array<const char*, static_cast<int>(Mission::kCount)>
      kNames = {"Chart coast",      "Prospect",      "Natural history",
                "First contact",    "Rescue",        "Sea fishing",
                "Overseas trade",   "Supply colony", "World circuit",
                "Chart treaty",     "Evacuate",      "Buy sailing manual",
                "Summit expedition"};
  return kNames.at(static_cast<int>(mission));
}
Vec GlobeAngles(const Save& save, Vec point) {
  const float radius = save.Meridian() / std::numbers::pi_v<float>;
  return {point.x / radius, std::atan((kWorldLane - point.y) / radius)};
}
Vec AtlasPoint(const Save& save, Vec angles) {
  const float radius = save.Meridian() / std::numbers::pi_v<float>;
  return {angles.x * radius, kWorldLane - radius * std::tan(angles.y)};
}
bool WrapSurvey(const Save& s, Vec a, Vec b) {
  if (a.x * b.x >= 0 || std::abs(a.x - b.x) <= s.Meridian()) {
    return false;
  }
  const Vec exit{std::copysign(s.Meridian(), a.x), kWorldLane};
  return Length(exit - a) + Length(b - Vec{-exit.x, kWorldLane}) <
         Length(b - a);
}
bool MeridianPair(const Save& save, Vec a, Vec b) {
  return a.y == kWorldLane && b.y == kWorldLane &&
         std::abs(a.x) == save.Meridian() && a.x == -b.x;
}
double OrbitDegrees(const Save& save, const Port& port) {
  if (port.log.mission != Mission::kCircumnavigate) {
    return 0;
  }
  // Integrate the actual track, not the ordered waypoints. The two
  // representations of the date line contribute zero distance.
  double dx = 0;
  for (size_t i = 1; i < port.log.track.size(); ++i) {
    const auto a = port.log.track[i - 1], b = port.log.track[i];
    if (a.y == kWorldLane && b.y == kWorldLane) {
      dx += std::remainder(double(b.x) - a.x, 2. * save.Meridian());
    }
  }
  return dx * 180. / save.Meridian();
}
Vec PodPosition(const Save& save, int pod, int64_t turn) {
  // The deep channel between the outer islands and northern shores
  // stays open across seeds. The two species migrate in opposite directions.
  const auto key = ObjectId(pod, 17, save.seed);
  const int period = pod % 2 ? 960 : 480;
  const int offset = pod / 2 * period / (kOceanPods / 2) + int(key % 13);
  const int phase = (int(turn % period) + offset) % period;
  const float longitude =
      2 * save.Meridian() * phase / period - save.Meridian();
  const float season = float(turn % 480) * .01308997f;
  return {pod % 2 ? longitude : -longitude,
          kWorldLane + 800 * std::sin(season + float((key >> 8) % 10))};
}
SeaConditions OceanConditions(Vec pos, uint64_t seed, int64_t turn) {
  const auto front =
      ObjectId(int(std::floor(pos.x / 1500)) - int(turn % 6000) / 4,
               int(std::floor(pos.y / 1500)), seed + turn / 60);
  const bool winter = (turn / 120) % 4 == 3;
  return {pos.y < -22500 && front % 11 == 0,
          pos.y < -22500 && (front >> 8) % (winter ? 5 : 22) == 0,
          turn % 48 >= 32,
          pos.y < -22500 ? float(.10 * std::sin((turn % 480) * .01309)) : 0.f};
}
namespace {
uint64_t FishingGround(const Save& s, Vec pos) {
  return ObjectId(int(std::floor(pos.x / 500)), int(std::floor(pos.y / 500)),
                  s.seed);
}
}  // namespace
int SchoolSize(const Save& s, Vec pos) {
  // Schools drift east one cell every twelve turns. Harvest pressure
  // remains local so two boats cannot both take the entire shoal.
  const int abundance =
      12 + int(ObjectId(int(std::floor(pos.x / 500)) - int(s.turn % 12000) / 12,
                        int(std::floor(pos.y / 500)), s.seed) %
               18);
  auto found = s.fishing_pressure.find(FishingGround(s, pos));
  return found == s.fishing_pressure.end()
             ? abundance
             : std::max(0, abundance - found->second);
}
int HaulNets(Save& s, Vec pos, int capacity) {
  if (!s.turn_steps || capacity <= 0) {
    return 0;
  }
  const int caught = std::min(capacity, SchoolSize(s, pos));
  if (caught) {
    s.fishing_pressure[FishingGround(s, pos)] += caught;
  }
  return caught;
}
bool ClimbingStorm(const Save& s, int region, int proficiency) {
  const auto weather = ObjectId(region, int(s.turn / 3), s.seed);
  return weather % 10 < static_cast<unsigned>(4 - proficiency);
}
int SummitHeight(const Save& s, Vec summit) {
  return 1800 + int(3000 * ElevationAt(summit, s.seed));
}
Vec SurveySummit(const Save& s, int region) {
  const auto camp = s.survey_camps.at(region);
  if (!camp.y) {
    return {};
  }
  Vec best{};
  float highest = -1;
  // Select the highest accessible ridge, not just the highest sample
  // beyond a river. Check the same 12-unit steps as the walking party.
  for (int ray = -12; ray <= 12; ++ray) {
    const auto direction = Normalized(Vec{ray * .075f, -1});
    for (int step = 1; step <= 220; ++step) {
      const auto point = camp + direction * (step * 12.f);
      const auto terrain = TerrainAt(point, s.seed);
      if (terrain == Terrain::kDeep || terrain == Terrain::kShallow) {
        break;
      }
      if (step < 115 || terrain != Terrain::kForest) {
        continue;
      }
      const float elevation = ElevationAt(point, s.seed);
      if (elevation > highest) {
        highest = elevation;
        best = point;
      }
    }
  }
  return best;
}
std::string CoastManual(int region) {
  return std::array<const char*, 3>{"Ice channels", "Storm rigging",
                                    "Fog signals"}
      .at(region);
}
namespace {
bool CanCopyCharts(const Coast& coast) {
  return coast.trust >= 2 && !coast.manual && !coast.manuscripts &&
         coast.fleet.provisions >= 50 && coast.fleet.timber >= 8 &&
         coast.fleet.reeds >= 4;
}
}  // namespace
std::string CoastPolicy(const Coast& coast) {
  if (coast.fleet.provisions < 50) {
    return "Food reserve";
  }
  if (coast.fleet.timber < 8 || coast.fleet.reeds < 4) {
    return "Yard reserve";
  }
  return CanCopyCharts(coast) ? "Copy charts" : "Trade";
}
std::string CoastNation(int region) {
  static const std::array<std::string, 3> kNames = {
      "Nivar · Amber guild", "Sola · Caldera league", "Iri · Silk court"};
  return kNames.at(region);
}
std::string CoastName(int region, CoastRole role) {
  static constexpr std::array<std::array<const char*, 8>, 3> kNames = {
      {{"Siv", "Einar", "Asta", "Haldor", "Runa", "Liv", "Tore", "Kari"},
       {"Ivo", "Luz", "Maris", "Teo", "Celia", "Ines", "Paz", "Sol"},
       {"Ren", "Nori", "Mei", "Haru", "Sora", "Aki", "Kei", "Nao"}}};
  return kNames.at(region).at(static_cast<size_t>(role));
}
std::string CoastJob(CoastRole role) {
  static constexpr std::array<const char*, 8> kJobs = {
      "Pilot", "Shipwright", "Artisan", "Factor",
      "Ruler", "Pilot",      "Fisher",  "Forester"};
  return kJobs.at(static_cast<size_t>(role));
}
std::string OceanGood(int lot) {
  static const std::array<std::string, 9> kGoods = {
      "Furs",    "Amber", "Walrus ivory", "Sulfur",   "Obsidian",
      "Incense", "Tea",   "Silk",         "Porcelain"};
  return kGoods.at(lot);
}
std::string FeatureName(const Save& s, int region, int feature) {
  const auto& text = s.coasts.at(region).names.at(feature);
  static const std::array<std::string, 6> kNames = {
      "Coast", "River", "Peak", "Strait", "Settlement", "Navigation school"};
  return text.empty() ? kNames.at(feature) + " " + std::to_string(region + 1)
                      : text;
}
Action NameFeature(Save& s, int region, int feature, const std::string& name) {
  if (!s.strategy_mode || s.turn_steps || region < 0 || region >= 3 ||
      feature < 0 || feature >= 6 || !ValidName(name) ||
      s.discoverers[region] < 0 ||
      (feature == 4 && s.coasts[region].stage < 1) ||
      (feature == 5 && s.coasts[region].stage < 3) ||
      (feature == 1 && !s.freshwater[region].y) ||
      (feature == 2 && !s.coasts[region].surveyed) ||
      (feature == 3 && s.circuits[region] < 0)) {
    return {false, "Survey the feature before naming it"};
  }
  auto& previous = s.coasts[region].names[feature];
  if (previous == name) {
    return {false, "Already named"};
  }
  RecordHistory(s, "exploration",
                FeatureName(s, region, feature) + " named " + name, s.home_city,
                s.discoverers[region]);
  previous = name;
  return {true, name};
}
Action ChooseGovernor(Save& s, int region, int npc) {
  if (!s.strategy_mode || s.turn_steps || region < 0 || region >= 3) {
    return {false, "Select an established settlement"};
  }
  auto& settlers = s.coasts[region].settlers;
  auto it = std::find(settlers.begin(), settlers.end(), npc);
  if (it == settlers.end() || it == settlers.begin()) {
    return {false, "Choose another settler"};
  }
  std::iter_swap(settlers.begin(), it);
  RecordHistory(
      s, "exploration",
      FeatureName(s, region, 4) + " · Governor " + ResidentName(s, npc),
      GetCitizen(s, npc)->city, npc);
  return {true, ResidentName(s, npc)};
}
int ImportPrice(const Save& s, int city, int lot) {
  const auto it = s.imports.find(city);
  const int sold = it == s.imports.end() ? 0 : it->second.sales.at(lot);
  return std::max(1, 7 + lot % 3 * 6 +
                         int(ObjectId(city, lot, s.seed + s.turn / 120) % 5) -
                         sold * 2);
}
Action SellImport(Save& s, int city, int lot) {
  const auto it = s.imports.find(city);
  if (!s.strategy_mode || s.turn_steps || !OwnsCity(s, city) || lot < 0 ||
      lot >= 9 || it == s.imports.end() || !it->second.stock[lot]) {
    return {false, "No delivered lot in this town"};
  }
  const int price = ImportPrice(s, city, lot);
  if (s.region_fund < price || s.coins > 10000000 - price) {
    return {false, "Regional buyer cannot settle"};
  }
  --it->second.stock[lot];
  it->second.sales[lot] = std::min(20, it->second.sales[lot] + 1);
  s.region_fund -= price;
  s.coins += price;
  RecordHistory(s, "trade", OceanGood(lot) + " sold to regional buyer", city,
                -1, -1, 0, price);
  return {true, OceanGood(lot) + " · " + std::to_string(price) + " gold"};
}
bool SettledAbroad(const Save& s, int npc) {
  for (const auto& p : s.ports) {
    if (p.ReturningGroup() && p.log.Carries(npc)) {
      return true;
    }
  }
  for (const auto& coast : s.coasts) {
    if (std::find(coast.settlers.begin(), coast.settlers.end(), npc) !=
        coast.settlers.end()) {
      return true;
    }
  }
  return false;
}
std::string ColonyStage(const Coast& coast) {
  static const std::array<std::string, 4> kStages = {"Camp", "Trading post",
                                                     "Settlement", "Port town"};
  return kStages.at(coast.stage);
}
namespace {
bool AtQuay(const CoastResident& person) {
  return person.posting == Posting::kQuay && person.level > 0;
}
void WorkShift(CoastResident& person) {
  person.shifts = std::min(1000000, person.shifts + 1);
}
int OpenLots(const Coast& coast, int64_t turn) {
  return std::max(0, coast.market[0] - (turn < coast.treaty_until ? 2 : 0));
}
void WorkCoastalTown(Save& s, int index) {
  auto& coast = s.coasts[index];
  auto& f = coast.fleet;
  auto& pilot = coast.Person(CoastRole::kPilot);
  auto& artisan = coast.Person(CoastRole::kArtisan);
  auto& factor = coast.Person(CoastRole::kFactor);
  // Imported iron can bring forward the launch. Otherwise each capital
  // opens its yard on its own schedule, even without player contact.
  if (!coast.iron && !pilot.lessons && s.turn < 180 + 30 * index) {
    return;
  }
  if ((s.turn + 1) % 6 == 0) {
    auto& fisher = coast.Person(CoastRole::kFisher);
    if (f.provisions < 100 && AtQuay(fisher)) {
      WorkShift(fisher);
      ++f.provisions;
    }
    if (f.imports) {
      --f.imports;
    }
  }
  auto& forester = coast.Person(CoastRole::kForester);
  if ((s.turn + 1) % 40 == 0 && AtQuay(forester) &&
      (f.timber < 60 || f.reeds < 40)) {
    WorkShift(forester);
    f.timber = std::min(60, f.timber + 1);
    f.reeds = std::min(40, f.reeds + 1);
  }
  // The council allocates the same workshop shift to charts or exports.
  if ((s.turn + 1) % 24 == 0 && AtQuay(coast.Person(CoastRole::kRuler)) &&
      AtQuay(artisan) && artisan.level >= 2 && CanCopyCharts(coast)) {
    WorkShift(artisan);
    --f.provisions;
    --f.reeds;
    ++coast.manuscripts;
  } else if ((s.turn + 1) % 120 == 0 && f.provisions && AtQuay(artisan) &&
             coast.market[0] < 6) {
    WorkShift(artisan);
    --f.provisions;
    ++coast.market[0];
  } else if ((s.turn + 1) % 24 == 0 && f.provisions && coast.iron &&
             AtQuay(artisan)) {
    // One workshop shift handles one lot, rarest first.
    for (int grade = 2; grade >= 0; --grade) {
      if (artisan.level > grade && coast.market[grade] < 8 &&
          (s.turn + 1) % (24 * (grade + 1)) == 0) {
        WorkShift(artisan);
        --coast.iron;
        --f.provisions;
        coast.market[grade] += 2;
        break;
      }
    }
  }
  if (f.factor_post >= 0 && factor.posting == Posting::kPost && factor.level) {
    if ((s.turn + 1) % 6 == 0 && f.factor_food < 10) {
      ++f.factor_food;
    }
    if ((s.turn + 1) % 120 == 0 && f.post_level < 3 && f.factor_food >= 4 &&
        f.factor_stores >= 5) {
      f.factor_food -= 4;
      f.factor_stores -= 5;
      ++f.post_level;
      WorkShift(factor);
      if (coast.contact && s.coasts[f.factor_post].contact) {
        RecordHistory(s, "exploration",
                      CoastName(index, CoastRole::kFactor) +
                          (f.post_level == 2 ? " founded a settlement in "
                                             : " opened a port in ") +
                          CoastNation(f.factor_post),
                      s.home_city);
      }
    } else if ((s.turn + 1) % (9 - f.post_level) == 0 && f.factor_food &&
               f.factor_stores < 8) {
      --f.factor_food;
      WorkShift(factor);
      ++f.factor_stores;
    }
  }
}
void PrepareCoastalShip(Save& s, int index, CoastalShip& f, CoastRole role,
                        bool yard_free) {
  auto& coast = s.coasts[index];
  auto& yard = coast.fleet;
  auto& pilot = coast.Person(role);
  auto& builder = coast.Person(CoastRole::kShipwright);
  auto& ruler = coast.Person(CoastRole::kRuler);
  auto& factor = coast.Person(CoastRole::kFactor);
  const bool second = role == CoastRole::kSecondPilot;
  if ((!coast.iron && !pilot.lessons && s.turn < 180 + 30 * index) ||
      (second && !yard.deliveries) || f.lost || f.arrived == s.turn) {
    return;
  }
  if (!pilot.level) {
    if (yard_free && yard.provisions && pilot.posting == Posting::kQuay &&
        AtQuay(builder)) {
      --yard.provisions;
      WorkShift(builder);
      if (++pilot.lessons == 6) {
        pilot.level = 1;
      }
    }
    return;
  }
  if (!f.hull) {
    if (!yard_free || !AtQuay(builder)) {
      return;
    }
    if (!f.construction) {
      if (yard.timber < 18 || yard.reeds < 8) {
        return;
      }
      yard.timber -= 18;
      yard.reeds -= 8;
      f.construction = 4;
    }
    WorkShift(builder);
    if (!--f.construction) {
      f.hull = 100;
    }
    return;
  }
  if (f.destination < 0) {
    if (f.hull < 80) {
      if (yard_free && yard.timber && AtQuay(builder)) {
        WorkShift(builder);
        --yard.timber;
        f.hull += 10;
      }
      return;
    }
    if ((s.turn + index + (second ? 15 : 0)) % 30 || yard.provisions < 50 ||
        !AtQuay(pilot) || !AtQuay(ruler)) {
      return;
    }
    int next = 1;
    if (!second && yard.factor_post >= 0) {
      next = yard.factor_post;
    } else if (index == 1) {
      // Only a visited coast can quote local demand. Prefer uncharted
      // harbours, then avoid sending both holds after the same stock.
      auto priority = [&](int target) {
        if (!yard.visits[target]) {
          return 100;
        }
        const auto& buyer = s.coasts[target];
        return OpenLots(buyer, s.turn) * 2 - buyer.fleet.imports +
               (yard.pilotage[target] > s.turn ? 3 : 0) -
               (second && yard.destination == target && !yard.returning ? 6
                                                                        : 0);
      };
      next = priority(0) >= priority(2) ? 0 : 2;
    }
    const bool found = !second && f.deliveries > 0 && yard.factor_post < 0 &&
                       yard.timber >= 4 && yard.reeds >= 4 && AtQuay(factor);
    if (!found &&
        (OpenLots(coast, s.turn) < 2 ||
         (yard.visits[next] && OpenLots(s.coasts[next], s.turn) < 2))) {
      return;
    }
    if (f.course.empty() || f.course.back().x != (next - 1) * 18000.f) {
      f.course = CoastalRoute(s, index, next);
    }
    if (f.course.size() < 2) {
      return;
    }
    f.destination = next;
    WorkShift(ruler);
    pilot.posting = Posting::kShip;
    f.arrived = s.turn;
    f.position = f.course.front();
    f.leg = 1;
    f.rations = 40;
    yard.provisions -= 40;
    if (found) {
      factor.posting = Posting::kShip;
      f.founding = true;
      yard.timber -= 4;
      yard.reeds -= 4;
      yard.provisions -= 2;
      f.cargo = 10;
    } else {
      f.cargo = 2;
      coast.market[0] -= 2;
    }
    return;
  }
}
void SailCoastalShip(Save& s, int index, CoastalShip& f, CoastRole role) {
  auto& coast = s.coasts[index];
  auto& yard = coast.fleet;
  if (f.destination < 0 || f.lost || f.arrived == s.turn) {
    return;
  }
  if (f.sail_turn != s.turn) {
    auto& pilot = coast.Person(role);
    WorkShift(pilot);
    if (pilot.shifts % 180 == 0 && pilot.level < 3) {
      ++pilot.level;
    }
    f.sail_turn = s.turn;
    f.sailed = f.allowance = 0;
    const auto weather =
        ObjectId(int(std::floor(f.position.x / 3000)) - int(s.turn % 12000) / 3,
                 int(std::floor(f.position.y / 3000)), s.seed + s.turn / 12);
    if (weather % 23 == 0) {
      f.hull -= 10 - pilot.level - (coast.treaty_until > s.turn ? 2 : 0);
    }
    if (!f.rations) {
      f.hull -= 5;
    } else if (s.turn % 6 == 0) {
      --f.rations;
    }
    if (f.hull <= 0) {
      f.hull = 0;
      f.lost = true;
      for (auto id : {role, CoastRole::kFactor}) {
        if (id == CoastRole::kFactor && !f.founding) {
          continue;
        }
        auto& person = coast.Person(id);
        if (person.posting == Posting::kShip) {
          person.posting = Posting::kLost;
          person.lost_turn = s.turn + 1;
        }
      }
      f.cargo = f.rations = 0;
      if (coast.contact) {
        RecordHistory(
            s, "shipwreck",
            CoastNation(index) + " · lost at sea: " + CoastName(index, role) +
                (f.founding ? ", " + CoastName(index, CoastRole::kFactor) : ""),
            s.home_city);
      }
      return;
    }
    const auto sea = OceanConditions(f.position, s.seed, s.turn);
    f.allowance = (weather % 23 == 0 ? 96.f : 255.f) *
                  (1 - .1f * f.cargo / HoldSize(1)) *
                  (sea.ice   ? .6f
                   : sea.fog ? .8f
                             : 1.f);
    if (sea.night && coast.trust < 3 &&
        yard.pilotage[f.destination] <= s.turn) {
      f.allowance *= .9f;
    }
  }
  const float budget = f.allowance *
                       float(kStrategyTurnSteps + 1 - s.turn_steps) /
                       kStrategyTurnSteps;
  float left = budget - f.sailed;
  if (left <= 0) {
    return;
  }
  f.sailed = budget;
  while (left > 0) {
    const auto point = f.course.at(f.leg);
    const float distance = Length(point - f.position);
    if (distance > left) {
      f.position = f.position + Normalized(point - f.position) * left;
      return;
    }
    f.position = point;
    left -= distance;
    if (!f.returning && f.leg + 1 == int(f.course.size())) {
      auto& buyer = s.coasts[f.destination];
      auto& visits = yard.visits[f.destination];
      visits = std::min(1000000, visits + 1);
      // A landing, two staffed councils and actual chart materials are
      // required. A pact is bilateral; neither side debits the player.
      auto& ruler = coast.Person(CoastRole::kRuler);
      auto& host = buyer.Person(CoastRole::kRuler);
      if (visits >= 2 && yard.pilotage[f.destination] <= s.turn &&
          AtQuay(ruler) && AtQuay(host) && yard.reeds > 4 &&
          buyer.fleet.reeds > 4 && yard.provisions >= 12 &&
          buyer.fleet.provisions >= 12) {
        --yard.reeds;
        --buyer.fleet.reeds;
        --yard.provisions;
        --buyer.fleet.provisions;
        WorkShift(ruler);
        WorkShift(host);
        yard.pilotage[f.destination] = buyer.fleet.pilotage[index] =
            s.turn + 481;
        if (coast.contact && buyer.contact) {
          RecordHistory(s, "exploration",
                        CoastNation(index) + " and " +
                            CoastNation(f.destination) +
                            " agreed to 480 turns of night pilotage",
                        s.home_city);
        }
      }
      if (f.founding) {
        f.founding = false;
        yard.factor_post = f.destination;
        yard.post_level = 1;
        coast.Person(CoastRole::kFactor).posting = Posting::kPost;
        yard.factor_food = 2;
        f.cargo = 0;
        if (coast.contact && buyer.contact) {
          RecordHistory(s, "exploration",
                        CoastNation(index) + " established a trading post in " +
                            CoastNation(f.destination),
                        s.home_city);
        }
      } else if (OpenLots(buyer, s.turn) >= f.cargo) {
        buyer.market[0] -= f.cargo;
        buyer.fleet.imports += f.cargo;
        ++f.deliveries;
        f.exchanged = true;
        const int pickup =
            yard.factor_post == f.destination
                ? std::min(HoldSize(1) - f.cargo, yard.factor_stores)
                : 0;
        f.cargo += pickup;
        yard.factor_stores -= pickup;
      }
      f.returning = true;
      f.arrived = s.turn;
      --f.leg;
      return;
    }
    if (f.returning && f.leg == 0) {
      if (!f.exchanged) {
        coast.market[0] += f.cargo;
      } else {
        yard.imports += f.cargo;
      }
      f.exchanged = false;
      f.cargo = 0;
      yard.provisions += f.rations;
      f.rations = 0;
      f.returning = false;
      f.destination = -1;
      coast.Person(role).posting = Posting::kQuay;
      f.arrived = s.turn;
      f.hull = std::max(1, f.hull - 5);
      return;
    }
    f.leg += f.returning ? -1 : 1;
  }
}
}  // namespace
void SailCoastalFleets(Save& s) {
  if (s.turn_steps <= 0) {
    return;
  }
  for (int i = 0; i < 3; ++i) {
    auto& yard = s.coasts[i].fleet;
    SailCoastalShip(s, i, yard, CoastRole::kPilot);
    SailCoastalShip(s, i, yard.second, CoastRole::kSecondPilot);
  }
}
void AdvanceOcean(Save& s) {
  if (s.turn_steps != 1) {
    return;
  }
  SailCoastalFleets(s);
  // Feeding competes for the same stocks as nets. Sightings are recorded
  // once per species and voyage, independent of camera or frame rate.
  for (int pod = 0; pod < kOceanPods; ++pod) {
    auto& group = s.pods[pod];
    if (!group.animals) {
      continue;
    }
    const auto point = PodPosition(s, pod, s.turn);
    if (s.turn % 12 == 0) {
      const int demand = pod % 2 ? group.animals : (group.animals + 2) / 3;
      const bool fed = HaulNets(s, point, demand) == demand;
      group.condition = std::min(10, group.condition + (fed ? 1 : -4));
      if (group.condition <= -10) {
        --group.animals;
        group.condition = 0;
      } else if (s.turn > 0 && s.turn % 120 == 0) {
        const auto season = ObjectId(pod, int(s.turn / 120), s.seed);
        if (group.condition == 10 && group.animals >= 2 && group.animals < 9 &&
            season % 3 == 0) {
          ++group.animals;
          group.condition = 0;
        } else if (season % 17 == 1) {
          --group.animals;
          group.condition = 0;
        }
      }
      if (!group.animals) {
        continue;
      }
    }
    for (auto& ship : s.ports) {
      const unsigned species = 1u << (pod % 2);
      if ((ship.phase != "outbound" && ship.phase != "return") ||
          (ship.log.mission != Mission::kNature && ship.model != 15 &&
           ship.log.mission != Mission::kCircumnavigate) ||
          (ship.log.sightings & species) ||
          Length(ship.position - point) > 900 ||
          OceanConditions(ship.position, s.seed, s.turn).fog) {
        continue;
      }
      ship.log.sightings |= species;
      ++ship.log.observations;
      const int observer = ship.model == 15 ? ship.specialist : ship.captain;
      RecordHistory(s, "exploration",
                    ShipName(s, ship) +
                        (pod % 2 ? " · migrating whales" : " · dolphin pod") +
                        " · " + std::to_string(group.animals) + " at " +
                        std::to_string(int(point.x)) + ", " +
                        std::to_string(int(point.y)),
                    ship.city, observer);
    }
  }
  if ((s.turn + 1) % 4 == 0) {
    for (auto it = s.fishing_pressure.begin();
         it != s.fishing_pressure.end();) {
      if (!--it->second) {
        it = s.fishing_pressure.erase(it);
      } else {
        ++it;
      }
    }
  }
  if ((s.turn + 1) % 30 == 0) {
    for (auto& [city, house] : s.imports) {
      for (auto& sales : house.sales) {
        sales = std::max(0, sales - 1);
      }
    }
  }
  for (int i = 0; i < 3; ++i) {
    auto& coast = s.coasts[i];
    WorkCoastalTown(s, i);
    const auto& builder = coast.Person(CoastRole::kShipwright);
    const int shifts = builder.shifts;
    PrepareCoastalShip(s, i, coast.fleet, CoastRole::kPilot, true);
    PrepareCoastalShip(s, i, coast.fleet.second, CoastRole::kSecondPilot,
                       shifts == builder.shifts);
    if (coast.settlers.empty()) {
      // Unattended food spoils, so a full abandoned store cannot block
      // a later landing with its mandatory ten fish.
      if (coast.food && (s.turn + 1) % 6 == 0) {
        --coast.food;
      }
      continue;
    }
    const int governor = coast.settlers.front();
    const int population = coast.settlers.size();
    // Each household fishes locally. Storm days draw down real reserves.
    const auto weather = ObjectId(i, 0, s.seed + s.turn);
    if (weather % 10 != 0) {
      if (coast.food < 500) {
        coast.food =
            std::min(500, coast.food + population + (coast.stage >= 2));
      }
    }
    const bool fed = coast.food >= population;
    coast.food = std::max(0, coast.food - population);
    coast.morale =
        std::clamp(coast.morale + (fed ? (coast.food ? 1 : 0) : -3), 0, 100);
    if (!fed && !coast.morale) {
      RecordHistory(s, "exploration",
                    FeatureName(s, i, 4) + " lost to famine · Governor " +
                        ResidentName(s, governor),
                    GetCitizen(s, governor)->city, governor);
      for (int id : coast.settlers) {
        LoseResident(s, id, false);
      }
      coast.settlers.clear();
      coast.stage = coast.building = coast.food = coast.exports = 0;
      continue;
    }
    if (!fed) {
      continue;
    }
    if (coast.building && !--coast.building) {
      ++coast.stage;
      RecordHistory(s, "exploration",
                    ColonyStage(coast) + " established · " +
                        FeatureName(s, i, 0) + " · Governor " +
                        ResidentName(s, governor),
                    GetCitizen(s, governor)->city, governor);
    }
    if (coast.stage && coast.morale >= 50 && (s.turn + 1) % 30 == 0) {
      coast.exports = std::min(40, coast.exports + coast.stage);
    }
    if (coast.stage == 3 && (s.turn + 1) % 120 == 0 && HasSkill(s, "sailing") &&
        MissingSkillPrerequisites(s, "sailing").empty() &&
        ResearchBranchKnown(s, "navigation_school")) {
      auto* teacher = GetCitizen(s, governor);
      if (Proficiency(*teacher, "navigator")) {
        for (int id : coast.settlers) {
          auto* student = GetCitizen(s, id);
          if (!Proficiency(*student, "navigator")) {
            student->practice["navigator"] = 0;
            student->navigation_mentor = governor;
            RecordHistory(s, "graduation",
                          FeatureName(s, i, 5) + " · " + ResidentName(s, id) +
                              " trained by " + ResidentName(s, governor),
                          student->city, id);
            break;
          }
        }
      }
    }
  }
}
int AccordLimit(const Coast& coast) {
  if (!AtQuay(coast.Person(CoastRole::kRuler)) || !coast.surveyed ||
      coast.trust < 2) {
    return 0;
  }
  return coast.trust >= 4 ? 480 : 240;
}
void VisitCoast(Save& s, Port& p) {
  const int region = -p.destination - 7;
  auto& coast = s.coasts.at(region);
  auto& log = p.log;
  std::string event;
  switch (log.mission) {
    case Mission::kEvacuate: {
      // Only the named party may board. A famine can leave a smaller group
      // than the manifest signed at departure.
      std::array<int, 3> party{log.pickup, log.companions[0],
                               log.companions[1]};
      log.companions = {-1, -1};
      int count = 0;
      for (int id : party) {
        if (id < 0 || std::find(coast.settlers.begin(), coast.settlers.end(),
                                id) == coast.settlers.end()) {
          continue;
        }
        if (!count) {
          log.pickup = id;
        } else {
          log.companions[count - 1] = id;
          std::erase(coast.settlers, id);
          RecordHistory(s, "exploration",
                        ResidentName(s, id) + " evacuated from " +
                            FeatureName(s, region, 0),
                        p.city, id);
        }
        ++count;
      }
      auto it =
          std::find(coast.settlers.begin(), coast.settlers.end(), log.pickup);
      if (it == coast.settlers.end()) {
        RecordHistory(s, "exploration", "Evacuation arrived too late", p.city,
                      log.pickup);
        return;
      }
      log.settler = *it;
      log.settler_home = FreightDepot(p.city);
      coast.settlers.erase(it);
      // Each completed stage requires a resident. Abandon unfinished
      // construction first; no spent building materials are recovered.
      coast.building = 0;
      coast.stage = int(coast.settlers.size());
      event = ResidentName(s, log.settler) + " leaving " +
              FeatureName(s, region, 0);
      if (coast.settlers.empty()) {
        event += " · last settler evacuated";
      }
      RecordHistory(s, "exploration", event, p.city, log.settler);
      return;
    }
    case Mission::kAccord: {
      auto& ruler = coast.Person(CoastRole::kRuler);
      if (log.treaty_turns > AccordLimit(coast) ||
          coast.treaty_until > s.turn ||
          !ResearchBranchKnown(s, "meteorology")) {
        event = "Chart treaty declined · " + CoastNation(region);
        RecordHistory(s, "exploration", event, p.city, p.captain);
        return;
      }
      WorkShift(ruler);
      coast.treaty_until = s.turn + 1 + log.treaty_turns;
      event = CoastName(region, CoastRole::kRuler) +
              " signed a chart treaty · " + std::to_string(log.treaty_turns) +
              " turns · weather charts for pilotage and priority trade";
      break;
    }
    case Mission::kColony: {
      if (!log.kit) {
        return;
      }
      if (log.settler >= 0) {
        if (coast.settlers.empty()) {
          coast.morale = 70;
        }
        coast.settlers.push_back(log.settler);
        auto* person = GetCitizen(s, log.settler);
        person->workplace = 0;
        person->position = s.survey_camps[region];
        if (log.settler == s.controlled_npc) {
          s.player = person->position;
        }
        event = ResidentName(s, log.settler) + " settled at " +
                FeatureName(s, region, 0);
        log.settler = -1;
        coast.building = 6;
      } else {
        event = "Provisions landed · " + FeatureName(s, region, 0);
      }
      coast.food = std::min(510, coast.food + 10);
      log.kit = false;
      log.quantity = std::min(ShipCapacity(p), coast.exports);
      coast.exports -= log.quantity;
      log.lot = region * 3;
      break;
    }
    case Mission::kProspect:
      if (coast.surveyed) {
        return;
      }
      coast.surveyed = true;
      coast.summit = SurveySummit(s, region);
      if (coast.summit.y) {
        Discover(s, "Summit route", coast.summit, p.city, p.captain);
      }
      event = "Resources: " + OceanGood(3 * region) + ", " +
              OceanGood(3 * region + 1) + ", " + OceanGood(3 * region + 2);
      break;
    case Mission::kAscent: {
      const auto* leader = GetCitizen(s, p.specialist);
      if (log.summit_reached || !coast.summit.y || !leader ||
          !Proficiency(*leader, "climber") || !leader->cargo.pickaxe ||
          p.phase != "inland" ||
          Length(leader->position - ClimbTarget(s, p)) > 1) {
        return;
      }
      log.summit_reached = true;
      ++log.observations;
      if (log.ridge_target.y) {
        const auto peak = MountainAt(s, log.ridge_target);
        auto& ridge = s.alpine.records[peak.seed];
        if (!ridge.peak.height) {
          ridge.peak = peak;
          ridge.remaining = 6 + int(peak.seed % 13);
        }
        const bool first = ridge.ascents++ == 0;
        if (first) {
          ridge.first = p.specialist;
          ridge.state = 0;
          ridge.date = s.turn + 1;
        }
        ridge.surveyed = PitchCount(peak);
        Discover(s, "Summit route", peak.summit, p.city, p.specialist);
        CreditDeed(s, p.specialist,
                   "Atlas ridge · " + std::to_string(peak.height) + " m",
                   first ? 10 : 2);
        RecordHistory(s, first ? "legend" : "exploration",
                      "Atlas ridge · " + std::to_string(peak.height) + " m",
                      p.city, p.specialist);
        return;
      }
      ++coast.ascents;
      const bool first = coast.first_climber < 0;
      if (first) {
        coast.first_climber = p.specialist;
        coast.summit_turn = s.turn + 1;
      }
      event = std::string(first ? "First ascent · " : "Summit · ") +
              FeatureName(s, region, 2) + " · " +
              std::to_string(SummitHeight(s, coast.summit)) + " m · " +
              ResidentName(s, p.specialist);
      CreditDeed(s, p.specialist, event, first ? 10 : 2);
      RecordHistory(s, first ? "legend" : "exploration", event, p.city,
                    p.specialist);
      return;
    }
    case Mission::kNature:
      if (coast.catalogued) {
        return;
      }
      coast.catalogued = true;
      Discover(s, "Nature: " + FeatureName(s, region, 0),
               GetCitizen(s, p.captain)->position, p.city, p.captain);
      event = "Field notes: " +
              std::string(BiomeName(BiomeAt(s.survey_camps[region], s.seed))) +
              " · " +
              std::array<std::string, 3>{"Seal nurseries", "Sulfur springs",
                                         "Wild tea terraces"}[region];
      break;
    case Mission::kContact:
      event = (coast.contact ? "Embassy visit · " : "First contact · ") +
              CoastNation(region);
      coast.contact = true;
      coast.trust = std::min(10, coast.trust + 1);
      if (coast.trust == 2) {
        event += " · exchanged local sailing directions";
      } else if (coast.trust == 3) {
        event += " · exchanged star charts for night pilotage";
      }
      break;
    case Mission::kManual: {
      auto& ruler = coast.Person(CoastRole::kRuler);
      if (!AtQuay(ruler) || coast.manual || !coast.manuscripts ||
          coast.iron > 999996 || log.iron != 4 || coast.trust < 2) {
        RecordHistory(s, "trade", "Manual unavailable · iron returning", p.city,
                      p.captain);
        return;
      }
      WorkShift(ruler);
      --coast.manuscripts;
      coast.iron += log.iron;
      log.iron = 0;
      log.quantity = 1;
      event = CoastManual(region) + " loaded";
      break;
    }
    case Mission::kTrade: {
      auto& stock = coast.market.at(log.lot % 3);
      if (!stock || !log.iron || coast.iron > 999996) {
        return;
      }
      log.quantity = std::min(stock, log.iron / (1 + log.lot % 3));
      const int paid = log.quantity * (1 + log.lot % 3);
      stock -= log.quantity;
      log.iron -= paid;
      coast.iron += paid;
      event = CoastNation(region) + " · " + OceanGood(log.lot) + " ×" +
              std::to_string(log.quantity) + " loaded";
      break;
    }
    default:
      return;
  }
  ++log.observations;
  if (log.mission != Mission::kTrade &&
      (log.mission != Mission::kContact || coast.trust == 1)) {
    CreditDeed(s, p.captain, event, 2);
  }
  RecordHistory(s, "exploration", event, p.city, p.captain);
}
std::string ShipName(const Save& s, const Port& p) {
  auto it = s.ship_names.find(p.ship_id);
  return it == s.ship_names.end()
             ? Vessel(p.model).name + " #" + std::to_string(p.ship_id)
             : it->second;
}
Action NameHull(Save& s, int city, int berth, const std::string& name) {
  const auto* p = Harbor(s, city, berth);
  if (!s.strategy_mode || s.turn_steps || !OwnsCity(s, city) || !p ||
      !p->ship_id || p->phase != "berth" || p->construction ||
      !ValidName(name)) {
    return {false, "Choose an idle ship and a name"};
  }
  if (ShipName(s, *p) == name) {
    return {false, "Already named"};
  }
  RecordHistory(s, "shipyard", ShipName(s, *p) + " renamed " + name, city);
  s.ship_names[p->ship_id] = name;
  return {true, name};
}
void LogPosition(Port& p) {
  auto& track = p.log.track;
  if (track.size() < 512 &&
      (track.empty() || Length(track.back() - p.position) >= 800)) {
    track.push_back(p.position);
  }
}
void RecordCircuit(Save& s, Port& p) {
  // Only award a loop after sailing the closing station. The return
  // retraces the route and would cancel the winding number.
  if (p.stations.size() < 4 ||
      Length(p.course[p.stations.front()] - p.position) > 900) {
    return;
  }
  for (int i = 0; i < 3; ++i) {
    if (s.circuits[i] >= 0) {
      continue;
    }
    const Vec centre{(i - 1) * 18000.f, -35000};
    double angle = 0;
    auto a = p.position - centre;
    for (size_t j = p.stations.front(); j < p.course.size(); ++j) {
      const auto b = p.course[j] - centre;
      angle += std::atan2(a.x * b.y - a.y * b.x, a.x * b.x + a.y * b.y);
      a = b;
    }
    if (std::abs(angle) > 6) {
      s.circuits[i] = p.captain;
      Discover(s, "Sea route: " + FeatureName(s, i, 0), p.position, p.city,
               p.captain);
      CreditDeed(s, p.captain, "First circumnavigation", 10);
      RecordHistory(s, "exploration",
                    ShipName(s, p) + " · " + ResidentName(s, p.captain) +
                        " circumnavigated northern continent " +
                        std::to_string(i + 1),
                    p.city, p.captain);
    }
  }
}
void FinishLog(Save& s, Port& p, bool lost) {
  if (!p.IsSurvey() && p.log.mission == Mission::kChart) {
    return;
  }
  auto& log = p.log;
  if (!lost && log.mission == Mission::kCircumnavigate && p.soundings == 3 &&
      std::abs(OrbitDegrees(s, p) - 360) < .01) {
    ++log.observations;
    if (s.circumnavigator < 0) {
      s.circumnavigator = p.captain;
      s.circumnavigation_turn = s.turn + 1;
      s.circumnavigation_ship = ShipName(s, p);
      CreditDeed(s, p.captain, "First world circumnavigation", 20);
      RecordHistory(s, "legend",
                    ResidentName(s, p.captain) +
                        " completed the first world circuit aboard " +
                        s.circumnavigation_ship,
                    p.city, p.captain);
    }
  }
  std::string crew = ResidentName(s, p.captain);
  for (int id : {p.sailor, p.specialist, p.log.settler, p.log.survivor,
                 p.ReturningGroup() ? log.companions[0] : -1,
                 p.ReturningGroup() ? log.companions[1] : -1}) {
    if (id >= 0) {
      crew += ", " + ResidentName(s, id);
    }
  }
  const std::string result =
      MissionName(log.mission) + (lost ? " · lost" : " · returned") + " · " +
      std::to_string(s.turn + 1 - log.departure) + " turns · " +
      std::to_string(log.storms) + " storms · " + std::to_string(p.soundings) +
      " soundings · " + std::to_string(log.observations) + " findings · " +
      std::to_string(lost ? 0 : p.hull) + "% hull" +
      (log.mission == Mission::kAscent
           ? (log.summit_reached ? " · summit reached" : " · turned back")
           : "") +
      (log.sightings & 1 ? " · dolphins" : "") +
      (log.sightings & 2 ? " · whales" : "");
  RecordHistory(s, "exploration",
                ShipName(s, p) + " · " + crew + " · " + result, p.city,
                p.captain);
  auto* skipper = GetCitizen(s, p.captain);
  if (!lost && p.IsSurvey() && log.observations && skipper) {
    skipper->discoveries = std::min(1000000, skipper->discoveries + 1);
  }
  if (!lost && p.IsSurvey() && log.observations && skipper &&
      skipper->navigation_mentor >= 0) {
    const auto* founder = GetCitizen(s, skipper->navigation_mentor);
    // Adoption into a navigator's house requires an independent return.
    // Only the first successful expedition can establish this link.
    if (skipper->discoveries == 1 && founder && founder->discoveries) {
      skipper->explorer_parent = founder->npc;
      RecordHistory(s, "legend",
                    ResidentName(s, p.captain) +
                        " adopted into the explorer house of " +
                        ResidentName(s, founder->npc),
                    p.city, p.captain);
    }
    RecordHistory(s, "legend",
                  ResidentName(s, p.captain) + " continued the voyages of " +
                      ResidentName(s, skipper->navigation_mentor),
                  p.city, p.captain);
  }
  if (s.reports.size() == kVoyageArchive) {
    s.reports.erase(s.reports.begin());
  }
  s.reports.push_back(
      {ShipName(s, p), crew, result, s.turn + 1, std::move(log.track), {}});
  // Store only sampled cells known on the return date. Later discoveries
  // must not leak into an earlier edition of the chart.
  auto& chart = s.reports.back().chart;
  for (int row = 0; row < 120; ++row) {
    for (int col = 0; col < kChartColumns; ++col) {
      const Vec point{(col - kChartColumns / 2) * 500.f, (row - 98) * 500.f};
      if (std::abs(point.x) > s.Meridian()) {
        continue;
      }
      if (ExploredAt(s.explored, point)) {
        const auto terrain = TerrainAt(point, s.seed);
        const bool land =
            terrain != Terrain::kDeep && terrain != Terrain::kShallow;
        chart.push_back((row * kChartColumns + col) * 2 + int(land));
      }
    }
  }
  log = {};
}
void ValidateOcean(const Save& s) {
  for (const auto& person : s.citizens) {
    if (person.explorer_parent < 0) {
      continue;
    }
    const auto* member = &person;
    size_t depth = 0;
    while (member->explorer_parent >= 0) {
      member = GetCitizen(s, member->explorer_parent);
      if (!member || !member->discoveries || ++depth >= s.citizens.size()) {
        throw std::runtime_error("Invalid explorer house");
      }
    }
  }
  for (const auto& pod : s.pods) {
    if (pod.animals < 0 || pod.animals > 9 || pod.condition < -9 ||
        pod.condition > 10 || (!pod.animals && pod.condition)) {
      throw std::runtime_error("Invalid marine population");
    }
  }
  if (s.circumnavigator < -1 ||
      (s.circumnavigator < 0
           ? (s.circumnavigation_turn != 0 || !s.circumnavigation_ship.empty())
           : (!GetCitizen(s, s.circumnavigator) ||
              s.circumnavigation_turn < 1 ||
              s.circumnavigation_turn > s.turn + 1 ||
              !ValidName(s.circumnavigation_ship)))) {
    throw std::runtime_error("Invalid world circuit");
  }
  for (const auto& entry : s.fishing_pressure) {
    if (entry.second < 1 || entry.second > 29) {
      throw std::runtime_error("Invalid fishing pressure");
    }
  }
  std::unordered_set<int> colonists;
  for (int i = 0; i < 3; ++i) {
    const auto& c = s.coasts[i];
    if (!std::isfinite(Length(c.summit)) || c.ascents < 0 ||
        c.ascents > 1000000 || c.first_climber < -1 ||
        (c.summit.y && (!c.surveyed || !s.survey_camps[i].y ||
                        Length(c.summit - s.survey_camps[i]) < 1379 ||
                        Length(c.summit - s.survey_camps[i]) > 2641 ||
                        TerrainAt(c.summit, s.seed) != Terrain::kForest)) ||
        (c.ascents ? (!c.summit.y || !GetCitizen(s, c.first_climber) ||
                      c.summit_turn < 1 || c.summit_turn > s.turn + 1)
                   : (c.first_climber != -1 || c.summit_turn))) {
      throw std::runtime_error("Invalid summit record");
    }
    if (c.stage < 0 || c.stage > 3 || c.food < 0 || c.food > 510 ||
        c.morale < 0 || c.morale > 100 || c.exports < 0 || c.exports > 40 ||
        c.building < 0 || c.building > 6 ||
        c.settlers.size() != size_t(c.stage + (c.building > 0)) ||
        (!c.settlers.empty() && !s.freshwater[i].y)) {
      throw std::runtime_error("Invalid settlement");
    }
    for (int id : c.settlers) {
      const auto* resident = GetCitizen(s, id);
      if (!resident || resident->state != "active" ||
          Length(resident->position - s.survey_camps[i]) > 1 ||
          !colonists.insert(id).second) {
        throw std::runtime_error("Invalid settler");
      }
    }
  }
  for (const auto& coast : s.coasts) {
    const auto& f = coast.fleet;
    const int home = int(&coast - s.coasts.data());
    if (f.post_level < 0 || f.post_level > 3 ||
        (f.factor_post >= 0) != (f.post_level > 0) || f.factor_post == home) {
      throw std::runtime_error("Invalid trading post");
    }
    for (int other = 0; other < 3; ++other) {
      if (f.visits[other] < 0 || f.visits[other] > 1000000 ||
          f.pilotage[other] < 0 || f.pilotage[other] > s.turn + 481 ||
          (home == other && (f.visits[other] || f.pilotage[other])) ||
          f.pilotage[other] != s.coasts[other].fleet.pilotage[home]) {
        throw std::runtime_error("Invalid northern pact");
      }
    }
    for (size_t slot = 0; slot < coast.residents.size(); ++slot) {
      const auto role = static_cast<CoastRole>(slot);
      const auto& person = coast.residents[slot];
      const auto& boat = role == CoastRole::kSecondPilot
                             ? f.second
                             : static_cast<const CoastalShip&>(f);
      const bool navigator =
          role == CoastRole::kPilot || role == CoastRole::kSecondPilot;
      const bool embarked = (navigator && boat.destination >= 0) ||
                            (role == CoastRole::kFactor && f.founding);
      const auto expected =
          embarked ? (boat.lost ? Posting::kLost : Posting::kShip)
          : role == CoastRole::kFactor && f.factor_post >= 0 ? Posting::kPost
                                                             : Posting::kQuay;
      if (person.level < 0 || person.level > 3 || person.posting != expected ||
          person.shifts < 0 || person.shifts > 1000000 || person.lessons < 0 ||
          person.lessons > 6 ||
          (navigator ? (person.level > 0) != (person.lessons == 6)
                     : person.lessons != 0) ||
          person.lost_turn < 0 || person.lost_turn > s.turn + 1 ||
          (person.lost_turn > 0) != (expected == Posting::kLost)) {
        throw std::runtime_error("Invalid coastal resident");
      }
    }
    if (f.timber < 0 || f.timber > 60 || f.reeds < 0 || f.reeds > 40 ||
        f.provisions < 0 || f.provisions > 180 || f.imports < 0 ||
        f.imports > 1000000 || f.factor_post < -1 || f.factor_post >= 3 ||
        f.factor_food < 0 || f.factor_food > 10 || f.factor_stores < 0 ||
        f.factor_stores > 8 || f.second.founding) {
      throw std::runtime_error("Invalid coastal stores");
    }
    for (const auto* ship : coast.fleet.Ships()) {
      const auto& f = *ship;
      const auto& pilot =
          coast.Person(ship == &coast.fleet.second ? CoastRole::kSecondPilot
                                                   : CoastRole::kPilot);
      if (f.sail_turn < -1 || f.sail_turn > s.turn || f.arrived < -1 ||
          f.arrived > s.turn || !std::isfinite(f.allowance) ||
          !std::isfinite(f.sailed) || f.allowance < 0 || f.allowance > 256 ||
          f.sailed < 0 || f.sailed > f.allowance + .01f ||
          (f.destination >= 0 && !f.lost &&
           (!f.hull || !pilot.level || (!f.returning && !f.leg) ||
            (f.returning && f.leg >= int(f.course.size()) - 1)))) {
        throw std::runtime_error("Invalid coastal voyage");
      }
      if ((f.lost && (f.hull || f.destination < 0 || f.cargo || f.rations)) ||
          ((f.hull || f.construction) && !pilot.level) ||
          (f.construction && (f.hull || f.destination >= 0)) ||
          f.construction < 0 || f.construction > 4 || f.hull < 0 ||
          f.hull > 100 ||
          (f.founding && (f.destination < 0 || coast.fleet.factor_post >= 0 ||
                          f.returning)) ||
          f.destination < -1 || f.destination >= 3 || f.cargo < 0 ||
          f.cargo > HoldSize(1) || f.rations < 0 || f.rations > 40 ||
          f.leg < 0 || f.deliveries < 0 || f.deliveries > 1000000000 ||
          !ValidTrack(f.course) || !std::isfinite(Length(f.position)) ||
          Length(f.position) > 100000 ||
          (f.destination >= 0 &&
           (f.course.size() < 2 || f.leg >= int(f.course.size()))) ||
          (f.destination < 0 &&
           (f.cargo || f.returning || f.rations || f.leg))) {
        throw std::runtime_error("Invalid coastal fleet");
      }
    }
    if (coast.manuscripts < 0 || coast.manuscripts > 1 ||
        ((coast.manual || coast.manuscripts) && coast.trust < 2) ||
        coast.treaty_until < 0 || coast.treaty_until > s.turn + 481 ||
        (coast.treaty_until && !AccordLimit(coast)) || coast.trust < 0 ||
        coast.trust > 10 || coast.contact != (coast.trust > 0) ||
        coast.iron < 0 || coast.iron > 1000000 ||
        std::any_of(coast.market.begin(), coast.market.end(),
                    [](int n) { return n < 0 || n > 100; }) ||
        std::any_of(coast.names.begin(), coast.names.end(),
                    [](const auto& text) {
                      return !text.empty() && !ValidName(text);
                    })) {
      throw std::runtime_error("Invalid coast");
    }
  }
  for (const auto& [city, house] : s.imports) {
    if (city < 0 || city >= int(s.stocks.size()) ||
        std::any_of(
            house.stock.begin(), house.stock.end(),
            [](int n) { return n < 0 || n > 1000000; }) ||
        std::any_of(
            house.sales.begin(), house.sales.end(),
            [](int n) { return n < 0 || n > 20; })) {
      throw std::runtime_error("Invalid imports");
    }
  }
  for (int id : s.circuits) {
    if (id < -1 || (id >= 0 && !GetCitizen(s, id))) {
      throw std::runtime_error("Invalid circumnavigator");
    }
  }
  if (s.reports.size() > kVoyageArchive) {
    throw std::runtime_error("Invalid expedition archive");
  }
  for (const auto& report : s.reports) {
    if (report.chart.size() > kChartColumns * 120 ||
        std::any_of(report.chart.begin(), report.chart.end(),
                    [](int cell) {
                      return cell < 0 || cell >= kChartColumns * 120 * 2;
                    }) ||
        !ValidName(report.ship) || report.crew.size() > 512 ||
        report.result.size() > 512 || report.turn < 0 ||
        report.turn > s.turn + 1 || !ValidTrack(report.track)) {
      throw std::runtime_error("Invalid voyage report");
    }
  }
  for (const auto& [id, name] : s.ship_names) {
    if (!id || id >= s.next_entity || !ValidName(name)) {
      throw std::runtime_error("Invalid ship name");
    }
  }
  for (const auto& p : s.ports) {
    const auto& log = p.log;
    if (!std::isfinite(Length(log.ridge_target)) ||
        ((log.ridge_target.x || log.ridge_target.y) &&
         (log.mission != Mission::kAscent || p.destination < -9 ||
          p.destination > -7 ||
          Length(log.ridge_target - s.survey_camps.at(-p.destination - 7)) >
              2641 ||
          Length(log.ridge_target - s.survey_camps.at(-p.destination - 7)) <
              180 ||
          !RockyPeak(log.ridge_target, s.seed)))) {
      throw std::runtime_error("Invalid atlas target");
    }
    if (log.mission == Mission::kAscent) {
      const auto* leader = GetCitizen(s, p.specialist);
      if (p.model != 11 || p.destination < -9 || p.destination > -7 ||
          !leader || !leader->cargo.pickaxe ||
          !s.coasts.at(-p.destination - 7).summit.y || log.field_turns < 0 ||
          log.field_turns > 62 || log.acclimatization < 0 ||
          log.acclimatization > 3 ||
          (log.acclimatization &&
           (p.phase != "inland" || !log.field_turns || log.summit_reached)) ||
          log.field_food != std::max(0, 10 - (log.field_turns + 5) / 6) ||
          (log.summit_reached &&
           (!log.field_turns ||
            (log.ridge_target.y ? !s.alpine.records.contains(
                                      MountainAt(s, log.ridge_target).seed)
                                : !s.coasts.at(-p.destination - 7).ascents)))) {
        throw std::runtime_error("Invalid climbing party");
      }
    } else if (log.field_food || log.field_turns || log.acclimatization ||
               log.summit_reached) {
      throw std::runtime_error("Unexpected climbing kit");
    }
    if (log.companions[0] < -1 || log.companions[1] < -1 ||
        (log.companions[0] < 0 && log.companions[1] >= 0) ||
        (log.companions[0] >= 0 && (log.mission != Mission::kEvacuate ||
                                    log.companions[0] == log.companions[1] ||
                                    log.companions[0] == log.pickup ||
                                    log.companions[1] == log.pickup))) {
      throw std::runtime_error("Invalid evacuation group");
    }
    if (log.supply_trips < 0 || log.supply_trips > 10 ||
        (log.supply_trips &&
         (log.mission != Mission::kColony || log.settler >= 0))) {
      throw std::runtime_error("Invalid colony supply line");
    }
    if (log.mission == Mission::kCircumnavigate) {
      if (p.model != 13 || p.destination != -6 || p.stations.size() != 3 ||
          p.stations[1] + 1 >= int(p.course.size()) ||
          !MeridianPair(s, p.course.at(p.stations[1]),
                        p.course.at(p.stations[1] + 1)) ||
          p.course.at(p.stations[1]).x != s.Meridian() ||
          p.course.front().y == kWorldLane || p.course.back().y != kWorldLane ||
          p.course.back().x != 0 ||
          Length(p.course.at(p.stations[0]) - p.course.back()) > 1) {
        throw std::runtime_error("Invalid world route");
      }
    }
    if (log.raft_turns || log.survivor < -1) {
      throw std::runtime_error("Invalid rescue manifest");
    }
    if (log.survivor >= 0) {
      const auto* passenger = GetCitizen(s, log.survivor);
      if (log.mission != Mission::kRescue || !passenger ||
          passenger->state != "active" ||
          (p.phase != "return" && p.phase != "ashore" &&
           p.phase != "unloading") ||
          Length(passenger->position -
                 (p.phase == "ashore" ? p.consignment : p.position)) > 1 ||
          std::none_of(s.wrecks.begin(), s.wrecks.end(), [&](const Port& w) {
            return w.ship_id == log.rescue && w.captain == log.survivor &&
                   !w.log.raft_turns;
          })) {
        throw std::runtime_error("Invalid rescued passenger");
      }
    }
    if (log.mission == Mission::kAccord
            ? (log.treaty_turns != 240 && log.treaty_turns != 480)
            : log.treaty_turns != 0) {
      throw std::runtime_error("Invalid chart treaty");
    }
    const bool field =
        log.mission == Mission::kAccord || log.mission == Mission::kProspect ||
        log.mission == Mission::kNature || log.mission == Mission::kContact;
    if (log.catch_count < 0 || log.catch_count > ShipCapacity(p) ||
        (log.catch_count && (log.mission != Mission::kFish ||
                             (p.phase != "return" && p.phase != "ashore" &&
                              p.phase != "unloading"))) ||
        (log.mission == Mission::kFish &&
         (p.destination != -6 || p.IsSurvey() || p.merchant)) ||
        (field && (!p.IsSurvey() || p.destination < -9 || p.destination > -7 ||
                   !s.survey_camps[-p.destination - 7].y)) ||
        (log.mission == Mission::kRescue &&
         (!log.rescue || log.rescue == p.ship_id || p.destination != -6 ||
          !p.IsSurvey())) ||
        ((p.phase == "inland" || p.phase == "back to camp") && !p.IsSurvey())) {
      throw std::runtime_error("Invalid mission or catch");
    }
    for (int id : {p.captain, p.sailor, p.specialist, p.builder, p.works.worker,
                   p.works.repairer, log.settler, log.survivor}) {
      if (colonists.contains(id)) {
        throw std::runtime_error("Settler already ashore");
      }
    }
    if (log.mission != Mission::kEvacuate && log.pickup != -1) {
      throw std::runtime_error("Unexpected evacuation order");
    }
    if (log.mission == Mission::kEvacuate) {
      if (p.destination < -9 || p.destination > -7) {
        throw std::runtime_error("Invalid evacuation destination");
      }
      const auto* person = GetCitizen(s, log.pickup);
      const bool outward = p.phase == "loading" || p.phase == "outbound" ||
                           p.phase == "shore party";
      const auto& settlers = s.coasts.at(-p.destination - 7).settlers;
      for (int id : log.companions) {
        if (id < 0) {
          continue;
        }
        const auto* mate = GetCitizen(s, id);
        if (!mate || mate->city != p.city ||
            (outward ? (mate->state != "dead" &&
                        std::find(settlers.begin(), settlers.end(), id) ==
                            settlers.end())
                     : (!p.ReturningGroup() || colonists.contains(id) ||
                        mate->state != "active"))) {
          throw std::runtime_error("Invalid evacuation companion");
        }
      }
      if (p.IsSurvey() || !person || person->city != p.city || log.kit ||
          log.iron || log.quantity || log.lot != -1 ||
          (outward && person->state != "dead" &&
           std::find(settlers.begin(), settlers.end(), log.pickup) ==
               settlers.end()) ||
          (log.settler != -1 &&
           (outward || log.settler != log.pickup || person->state != "active" ||
            !std::isfinite(Length(log.settler_home)) ||
            Length(log.settler_home - FreightDepot(p.city)) > 1)) ||
          (!outward && log.settler == -1 && person->state != "dead")) {
        throw std::runtime_error("Invalid evacuation");
      }
    } else if (log.mission == Mission::kManual) {
      if (p.IsSurvey() || p.destination < -9 || p.destination > -7 || log.kit ||
          log.settler != -1 || log.lot != -1 || ShipLoad(p) > ShipCapacity(p) ||
          !((log.iron == 4 && !log.quantity) ||
            (!log.iron && log.quantity == 1 &&
             (p.phase == "embarking" || p.phase == "return" ||
              p.phase == "ashore")))) {
        throw std::runtime_error("Invalid sailing manual");
      }
    } else if (log.mission == Mission::kColony) {
      const auto* passenger = GetCitizen(s, log.settler);
      const bool outward = p.phase == "loading" || p.phase == "outbound" ||
                           p.phase == "shore party";
      if (p.IsSurvey() || p.destination < -9 || p.destination > -7 ||
          log.iron || log.settler < -1 || log.quantity < 0 ||
          log.quantity > 40 || ShipLoad(p) > ShipCapacity(p) ||
          log.kit != outward ||
          (log.settler >= 0 &&
           (!passenger || passenger->state != "active" ||
            passenger->city != p.city || !Proficiency(*passenger, "docker") ||
            !passenger->cargo.axe)) ||
          !std::isfinite(Length(log.settler_home)) ||
          (log.kit
               ? (log.quantity || log.lot != -1)
               : (log.settler != -1 || log.lot != 3 * (-p.destination - 7)))) {
        throw std::runtime_error("Invalid settlement voyage");
      }
    } else if (log.settler != -1 || log.kit || log.iron < 0 || log.iron > 4 ||
               log.quantity < 0 || log.quantity > 4 || log.lot < -1 ||
               log.lot >= 9 ||
               (log.mission == Mission::kTrade
                    ? (log.lot < 0 || p.destination != -7 - log.lot / 3 ||
                       p.IsSurvey() ||
                       log.iron + log.quantity * (1 + log.lot % 3) != 4)
                    : (log.lot != -1 || log.quantity || log.iron)) ||
               ShipLoad(p) > ShipCapacity(p)) {
      throw std::runtime_error("Invalid overseas cargo");
    }
    if (log.sightings > 3 || log.mission < Mission::kChart ||
        log.mission >= Mission::kCount || !ValidTrack(log.track) ||
        log.departure < 0 || log.departure > s.turn + 1 || log.storms < 0 ||
        log.storms > 1000000 || log.observations < 0 ||
        log.observations > 1000000 || log.distress < 0 || log.distress > 240 ||
        bool(log.distress) != (p.phase == "distress") ||
        (log.distress && (!p.IsSurvey() || p.leg >= int(p.course.size()))) ||
        (log.rescue && (log.mission != Mission::kRescue || !p.IsSurvey())) ||
        (p.phase == "berth" && log.mission != Mission::kChart)) {
      throw std::runtime_error("Invalid expedition log");
    }
  }
}
}  // namespace frontier
