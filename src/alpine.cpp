#include "alpine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

#include "adventure.hpp"
#include "careers.hpp"
#include "conditions.hpp"
#include "discoveries.hpp"
#include "exchange.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "ocean.hpp"
#include "politics.hpp"
#include "progress.hpp"
#include "settlement_system.hpp"

namespace frontier {
namespace {
// Rows are successively higher terrain bands. The two lanes rejoin on
// each ledge; their lengths measure climbing effort, not planar distance.
constexpr std::array kSlopes{
    "Alpine meadow",    "Birch forest",   "Moss terrace",    "Wildflower pass",
    "Pine shoulder",    "River gorge",    "Basalt steps",    "Waterfall",
    "Granite slabs",    "Talus fan",      "Slate ravine",    "Hanging valley",
    "Lava field",       "Limestone arch", "Scree chute",     "Quartz spur",
    "Sandstone tower",  "Broken chimney", "Knife edge",      "Wind saddle",
    "Cracked buttress", "Obsidian wall",  "Boulder field",   "Rock couloir",
    "Firn basin",       "Snow bridge",    "Blue glacier",    "Ice cave",
    "Frozen cascade",   "Icefall",        "Glacial moraine", "Crevasse maze",
    "Cornice",          "Snow flute",     "Hanging glacier", "Serac field",
    "Avalanche bowl",   "White traverse", "Rime towers",     "Ice gully",
    "Summit cornice",   "Exposed arete",  "Ice pinnacle",    "Summit plateau",
    "North face",       "Wind lip",       "Final chimney",   "Summit ridge"};
constexpr std::array kDangers{"Loose footing", "Rockfall",  "Gusts",
                              "Thin ice",      "Avalanche", "Whiteout"};
constexpr std::array kMinerals{"Granite",  "Marble",  "Copper",   "Tin",
                               "Silver",   "Gold",    "Tungsten", "Quartz",
                               "Sapphire", "Emerald", "Diamond",  "Platinum"};
struct Supply {
  const char* name;
  const char* shop;
  std::array<int, kGoodTypes> inputs;
};
constexpr std::array<Supply, kAlpineTools + 1> kSupplies{
    {{"Rope, tent and crampons",
      "workbench",
      {0, 0, 0, 4, 0, 2, 0, 0, 0, 0, 2}},
     {"Down coats and bedrolls", "tailor", {0, 0, 0, 3, 0, 4}},
     {"Ice axes and pitons", "forge", {1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 2}},
     {"Snowshoes", "workbench", {2, 0, 0, 2, 0, 1}},
     {"Field medicine", "alchemy", {0, 0, 4, 2}},
     {"Survey telescope", "forge", {0, 0, 0, 0, 0, 0, 0, 2, 2}},
     {"Stove and fuel", "workbench", {3, 0, 0, 0, 0, 0, 2}},
     {"Oxygen cylinders", "alchemy", {0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 3}},
     {"Portable ore hoist", "forge", {4, 0, 0, 3, 0, 0, 2, 0, 0, 0, 2}}}};
enum ToolSlot {
  kCoats,
  kIceAxes,
  kSnowshoes,
  kMedicine,
  kScope,
  kStove,
  kOxygen,
  kHoist
};
bool Dry(Vec p, uint64_t seed) {
  const auto t = TerrainAt(p, seed);
  return t == Terrain::kForest || t == Terrain::kSand;
}
bool Traverse(Vec from, Vec to, uint64_t seed) {
  const int count = std::max(1, int(std::ceil(Length(to - from) / 12)));
  for (int i = 0; i <= count; ++i) {
    if (!Dry(from + (to - from) * (float(i) / count), seed)) {
      return false;
    }
  }
  return true;
}
Citizen* Member(Save& s, int npc) {
  if (auto* c = GetCitizen(s, npc)) {
    return c;
  }
  for (auto& c : s.local_artisans) {
    if (c.npc == npc) {
      return &c;
    }
  }
  return nullptr;
}
bool Free(const Save& s, const Citizen& c) {
  return c.state == "active" && c.health >= 40 && c.order.kind == "idle" &&
         !c.underwater && !c.vehicle && !c.lessons &&
         !FieldWorker(s, c.city, c.npc) &&
         std::none_of(s.production.begin(), s.production.end(),
                      [&](const auto& job) { return job.artisan == c.npc; }) &&
         std::none_of(s.citizens.begin(), s.citizens.end(),
                      [&](const auto& pupil) {
                        return pupil.lessons && pupil.teacher == c.npc;
                      });
}
int TeamSkill(Save& s, const RopeTeam& team, const std::string& skill) {
  int level = 0;
  for (int npc : team.members) {
    if (auto* c = Member(s, npc)) {
      level = std::max(level, Proficiency(*c, skill));
    }
  }
  return level;
}
// Only trained participants gain practice, at the action's completion.
void PracticeTeam(Save& s, const RopeTeam& team, const std::string& skill) {
  for (int npc : team.members) {
    if (auto* member = Member(s, npc)) {
      CreditPractice(*member, skill);
    }
  }
}
Vec RoutePosition(const RopeTeam& team, size_t index, uint64_t seed) {
  const auto start = team.start[index];
  const Vec delta = team.peak.summit - start;
  const int count = PitchCount(team.peak);
  if (team.stage == count) {
    return team.peak.summit;
  }
  const Vec a = start + delta * (float(team.stage) / count);
  const Vec b = start + delta * (float(team.stage + 1) / count);
  const float t = float(team.progress) /
                  MountainPitch(team.peak, team.stage, team.lane).distance;
  if (!team.lane && team.progress) {
    // Both branches rejoin at the ledge. Narrow traverses hug the direct
    // line where a wider switchback would take a climber into water.
    const Vec side =
        Vec{-delta.y, delta.x} * ((team.stage % 2 ? 1.f : -1.f) / count);
    for (float width : {.45f, .22f, .1f}) {
      const Vec fork = (a + b) * .5f + side * width;
      if (Traverse(a, fork, seed) && Traverse(fork, b, seed)) {
        return t < .5f ? a + (fork - a) * (2 * t)
                       : fork + (b - fork) * (2 * t - 1);
      }
    }
  }
  return a + (b - a) * t;
}
void MoveTeam(Save& s, const RopeTeam& team) {
  for (size_t i = 0; i < team.members.size(); ++i) {
    auto* c = Member(s, team.members[i]);
    if (!c) {
      continue;
    }
    c->position = RoutePosition(team, i, s.seed);
    if (c->npc == s.controlled_npc) {
      s.player = c->position;
    }
    if (!team.state) {
      s.explored.insert(MapCell(c->position));
    }
  }
}
void Log(Save& s, const RopeTeam& team, const std::string& text) {
  auto& log = s.alpine.records.at(team.peak.seed).events;
  if (log.size() == 64) {
    log.erase(log.begin());
  }
  log.push_back(std::to_string(s.turn + 1) + " · " + text);
  RecordHistory(s, "exploration", text, team.city, team.members.front());
}
void Register(Save& s, RopeTeam team) {
  auto [it, added] = s.alpine.records.try_emplace(team.peak.seed);
  if (added) {
    it->second.peak = team.peak;
    it->second.remaining = 6 + int(team.peak.seed % 13);
  }
  team.departure = s.turn;
  team.status = "Approach";
  s.alpine.teams.push_back(std::move(team));
}
}  // namespace
int PitchCount(const Mountain& peak) {
  return std::clamp(8 + peak.height / 300 + int(peak.seed % 9), 8, 40);
}
Pitch MountainPitch(const Mountain& peak, int stage, int lane) {
  const auto key = ObjectId(stage, lane, peak.seed);
  const int altitude = peak.height * (stage + 1) / PitchCount(peak);
  const int band = std::min(5, altitude / 1150);
  const int surface = band * 8 + int(key % 8);
  return {kSlopes.at(surface), kDangers[band], surface,
          1 + band + int((key >> 8) % 3) + lane,
          36 + int((key >> 16) % 70) + (1 - lane) * 42};
}
Mountain MountainAt(const Save& s, Vec p) {
  const auto key = ObjectId(int(std::round(p.x)), int(std::round(p.y)), s.seed);
  for (const auto& coast : s.coasts) {
    if (coast.summit.y && Length(p - coast.summit) < .01f) {
      return {p, SummitHeight(s, p), key};
    }
  }
  return {p, 700 + int(4200 * ElevationAt(p, s.seed)) + int(key % 3100), key};
}
bool RockyPeak(Vec p, uint64_t seed) {
  if (TerrainAt(p, seed) != Terrain::kForest || PathAt(p)) {
    return false;
  }
  const auto biome = BiomeAt(p, seed);
  if (biome == Biome::kOcean || biome == Biome::kCoast ||
      (biome != Biome::kHighlands && ElevationAt(p, seed) <= .72f)) {
    return false;
  }
  const float fold =
      ElevationAt(p * 2.8f, seed ^ 0x915a) + .24f * ElevationAt(p * 7.5f, seed);
  return 1 - 2.6f * std::abs(fold - .62f) > .54f &&
         std::none_of(
             Settlements().begin(), Settlements().end(),
             [&](const auto& town) { return Length(p - town.pos) < 510; });
}
bool KnownBase(const Save& s, const BaseCamp& base) {
  return !base.state || (KnownState(s, base.state));
}
const BaseCamp* AtlasBase(const Save& s, Vec cursor) {
  const BaseCamp* nearest = nullptr;
  float radius = 65;
  for (const auto& [id, base] : s.alpine.bases) {
    const float distance = Length(cursor - base.position);
    if (distance < radius && KnownBase(s, base)) {
      radius = distance;
      nearest = &base;
    }
  }
  return nearest;
}
Mountain AtlasMountain(const Save& s, Vec cursor) {
  Mountain best{};
  float distance = 360;
  for (auto& coast : s.coasts) {
    if (coast.summit.y && Length(cursor - coast.summit) < distance) {
      best = MountainAt(s, coast.summit);
      distance = Length(cursor - coast.summit);
    }
  }
  for (int stride : {4, 6}) {
    const float spacing = stride * kTileSize;
    for (int row = -2; row <= 2; ++row) {
      for (int col = -2; col <= 2; ++col) {
        const int x = int(std::floor(cursor.x / spacing)) + col;
        const int y = int(std::floor(cursor.y / spacing)) + row;
        const auto key = ObjectId(x, y, s.seed);
        const Vec at{(x + .2f + .006f * (key % 100)) * spacing,
                     (y + .2f + .006f * ((key >> 8) % 100)) * spacing};
        if (Length(at - cursor) < distance && RockyPeak(at, s.seed)) {
          best = MountainAt(s, at);
          distance = Length(at - cursor);
        }
      }
    }
  }
  return best;
}
Mountain LocalMountain(const Save& s, int city, int direction) {
  const Vec base = Settlements().at(city).pos;
  const float angle = direction * .78539816f +
                      (ObjectId(city, direction, s.seed) % 400) * .001f;
  const Vec axis{std::cos(angle), std::sin(angle)};
  Mountain best{};
  for (int i = 1; i <= 200; ++i) {
    const Vec point = base + axis * (i * 12.f);
    if (!Dry(point, s.seed)) {
      break;
    }
    if (i < 45 || TerrainAt(point, s.seed) != Terrain::kForest) {
      continue;
    }
    if (!best.height ||
        ElevationAt(point, s.seed) > ElevationAt(best.summit, s.seed)) {
      best = MountainAt(s, point);
    }
  }
  return best;
}
int Mineral(const Mountain& peak) {
  const int roll = Hash(peak.seed) % 100;
  return (roll < 60   ? 0
          : roll < 87 ? 4
          : roll < 98 ? 8
                      : 10) +
         int((peak.seed >> 10) % (roll < 87 ? 4 : 2));
}
std::string MineralName(int index) {
  return kMinerals.at(index);
}
float TeamProgress(const RopeTeam& team) {
  const int count = PitchCount(team.peak);
  if (team.stage >= count) {
    return 1;
  }
  return (team.stage +
          float(team.progress) /
              MountainPitch(team.peak, team.stage, team.lane).distance) /
         count;
}
Vec ClimbTarget(const Save& s, const Port& p) {
  return p.log.ridge_target.y ? p.log.ridge_target
                              : s.coasts.at(-p.destination - 7).summit;
}
Action SailToRidge(Save& s, int city, const Mountain& peak) {
  if (!s.strategy_mode || s.turn_steps || !OwnsCity(s, city) ||
      !std::isfinite(Length(peak.summit)) || Length(peak.summit) > 150000) {
    return {false, "Select a mountain"};
  }
  for (int i = 0; i < 3; ++i) {
    const auto camp = s.survey_camps[i];
    if (!camp.y || !s.coasts[i].summit.y ||
        Length(peak.summit - camp) > 2640.5f ||
        Length(peak.summit - camp) < 180 ||
        !Traverse(camp, peak.summit, s.seed)) {
      continue;
    }
    const bool primary = Length(peak.summit - s.coasts[i].summit) < .01f;
    if (!primary && !RockyPeak(peak.summit, s.seed)) {
      continue;
    }
    int berth = 0;
    for (auto& port : s.ports) {
      if (port.city != city) {
        continue;
      }
      if (port.model == 11 && port.phase == "berth" && !port.construction &&
          port.hull >= 30) {
        auto action = SendMission(s, city, berth, i, Mission::kAscent);
        if (action.ok && !primary) {
          port.log.ridge_target = peak.summit;
        }
        return action;
      }
      ++berth;
    }
    return {false, "No ready Caravel in this town"};
  }
  return {false, "Need a dry approach from a prospected northern camp"};
}
RopeTeam ShoreTeam(const Save& s, const Port& p) {
  const int region = -p.destination - 7;
  const auto base = s.survey_camps.at(region);
  const auto peak = MountainAt(s, ClimbTarget(s, p));
  const auto* leader = GetCitizen(s, p.specialist);
  const int count = PitchCount(peak);
  const float stage =
      std::clamp(Length(leader->position - base) / Length(peak.summit - base),
                 0.f, 1.f) *
      count;
  RopeTeam team{.city = p.city,
                .peak = peak,
                .members = {p.specialist, p.captain},
                .start = {base, base},
                .stage = int(stage),
                .food = p.log.field_food,
                .rest = p.log.acclimatization,
                .returning = p.phase == "back to camp"};
  const auto pitch = MountainPitch(peak, std::min(count - 1, team.stage), 0);
  team.progress = int((stage - team.stage) * pitch.distance);
  team.status = team.returning ? "Descent"
                : team.rest    ? "Acclimatization"
                               : pitch.type;
  return team;
}
bool Climbing(const Save& s, int npc) {
  for (const auto& team : s.alpine.teams) {
    if (std::find(team.members.begin(), team.members.end(), npc) !=
        team.members.end()) {
      return true;
    }
  }
  return false;
}
Vec TeamOffset(const Save& s, int npc) {
  for (const auto& team : s.alpine.teams) {
    const auto member =
        std::find(team.members.begin(), team.members.end(), npc);
    if (member == team.members.end()) {
      continue;
    }
    const auto i = member - team.members.begin();
    const float lift =
        std::max(0.f, 1 - (1 - TeamProgress(team)) *
                              Length(team.peak.summit - team.start[i]) / 180);
    const float spacing = std::min(32.f, 76.f / team.members.size());
    return {(float(i) - (team.members.size() - 1) * .5f) * spacing * lift,
            -218 * lift};
  }
  return {};
}
std::string AlpineTool(int tool) {
  return kSupplies.at(tool).name;
}
std::string ToolCost(int tool) {
  const auto& item = kSupplies.at(tool);
  std::string text = Profession(item.shop);
  for (int g = 0; g < kGoodTypes; ++g) {
    if (item.inputs[g]) {
      text += " · " + std::to_string(item.inputs[g]) + " " + GoodName(g);
    }
  }
  return text;
}
namespace {
Action KitOrder(Save& s, int npc, int tool, bool resolve) {
  if (tool < 0 || tool > kAlpineTools) {
    return {false, "Unknown kit"};
  }
  const auto& item = kSupplies[tool];
  auto* c = GetCitizen(s, npc);
  if (!s.strategy_mode || !c || !OwnsCity(s, c->city) || !Free(s, *c)) {
    return {false, "Select an idle workshop artisan"};
  }
  if ((tool == kOxygen + 1 || tool == kHoist + 1) &&
      (!HasSkill(s, "engineering") ||
       !MissingSkillPrerequisites(s, "engineering").empty())) {
    return {false, "Learn Engineering first"};
  }
  for (auto& f : s.facilities) {
    if (f.kind != item.shop || f.id != c->workplace || f.city != c->city ||
        f.mothballed || !Proficiency(*c, f.kind) ||
        Length(f.position -
               (npc == s.controlled_npc ? s.player : c->position)) > 112 ||
        f.active_turn == s.turn) {
      continue;
    }
    auto& stock = s.stocks[c->city];
    for (int g = 0; g < kGoodTypes; ++g) {
      if (stock[g] < item.inputs[g]) {
        return {false, ToolCost(tool)};
      }
    }
    if (!resolve) {
      if (s.alpine.orders.contains(c->city)) {
        return {false, "One equipment order per town per turn"};
      }
      s.alpine.orders[c->city] = {npc, tool};
      return {true, "Kit ordered · keep the artisan at the bench"};
    }
    for (int g = 0; g < kGoodTypes; ++g) {
      stock[g] -= item.inputs[g];
    }
    f.active_turn = s.turn;
    ++f.shifts;
    ++f.completed;
    if (!tool) {
      ++s.alpine.kits[c->city];
    } else {
      ++s.alpine.tools[c->city][tool - 1];
    }
    RecordHistory(s, "exploration", "Packed " + AlpineTool(tool), c->city, npc);
    return {true, "Packed"};
  }
  return {false, "Approach the workshop · " + ToolCost(tool)};
}
}  // namespace
Action AssembleKit(Save& s, int npc, int tool) {
  if (s.turn_steps) {
    return {false, "Planning only"};
  }
  return KitOrder(s, npc, tool, false);
}
Action StartClimb(Save& s, const Mountain& peak,
                  const std::vector<int>& members, int lane) {
  if (!s.strategy_mode || s.turn_steps || members.empty() ||
      members.size() > 6 || lane < 0 || lane > 1 || !HasSkill(s, "geology") ||
      !MissingSkillPrerequisites(s, "geology").empty() ||
      !std::isfinite(Length(peak.summit)) || Length(peak.summit) > 150000 ||
      peak.seed != MountainAt(s, peak.summit).seed ||
      peak.height != MountainAt(s, peak.summit).height) {
    return {false, "Learn Geology and select a valid peak"};
  }
  StoreControlled(s);
  auto* guide = GetCitizen(s, members.front());
  if (!guide || !OwnsCity(s, guide->city) || !Proficiency(*guide, "climber") ||
      !guide->cargo.pickaxe) {
    return {false, "Leader needs Mountaineer training and a pickaxe"};
  }
  const int city = guide->city;
  bool accessible =
      KnowsRoute(s, peak.summit, 0) || RockyPeak(peak.summit, s.seed);
  for (int i = 0; i < 8 && !accessible; ++i) {
    const auto local = LocalMountain(s, city, i);
    accessible = local.height && Length(local.summit - peak.summit) < .01f;
  }
  if (!accessible) {
    return {false, "Select a ridge or a local survey route"};
  }
  RopeTeam team{.city = city, .peak = peak, .members = members, .lane = lane};
  for (int id : members) {
    const auto* c = GetCitizen(s, id);
    if (!c || c->city != city || !Free(s, *c) ||
        std::count(members.begin(), members.end(), id) != 1 ||
        Length(c->position - Settlements()[city].pos) > 160) {
      return {false, "Gather distinct idle residents at the town depot"};
    }
    if (Length(c->position - peak.summit) > 3000 ||
        !Traverse(c->position, peak.summit, s.seed)) {
      return {false, "Approach blocked by water or outside base range"};
    }
    team.start.push_back(c->position);
  }
  team.food = (TeamSkill(s, team, "porter") ? 36 : 24) * int(members.size());
  team.gear = 1 + (int(members.size()) - 1) / 3;
  if (!s.alpine.kits.contains(city) || s.alpine.kits.at(city) < team.gear ||
      s.stocks[city][4] < team.food) {
    return {false, "Need " + std::to_string(team.gear) + " kits and " +
                       std::to_string(team.food) + " fish"};
  }
  s.alpine.kits[city] -= team.gear;
  s.stocks[city][4] -= team.food;
  auto& shelf = s.alpine.tools[city];
  for (int i = 0; i < kAlpineTools; ++i) {
    if (shelf[i]) {
      --shelf[i];
      ++team.equipment[i];
    }
  }
  Register(s, std::move(team));
  return {true, "Expedition assembled"};
}
Action DirectTeam(Save& s, int leader, const std::string& command) {
  if (!s.strategy_mode || s.turn_steps) {
    return {false, "Planning only"};
  }
  for (auto& team : s.alpine.teams) {
    if (team.state || team.members.front() != leader || team.returning ||
        team.exposure) {
      continue;
    }
    if (command == "Return") {
      team.returning = true;
      team.extraction = 0;
      team.rest = 0;
      team.cache_order = false;
    } else if (command == "Work outcrop") {
      const auto& ridge = s.alpine.records.at(team.peak.seed);
      if (team.stage != PitchCount(team.peak) / 2 || team.progress ||
          team.extraction || !TeamSkill(s, team, "mining") ||
          !TeamSkill(s, team, "geology") || !ridge.remaining ||
          (!ridge.hoist && !team.equipment[kHoist]) ||
          team.food < int(team.members.size()) * 8) {
        return {false,
                "Need a miner, geologist, hoist and food at the halfway ledge"};
      }
      team.extraction = ridge.hoist ? 1 : 2;
    } else if (command == "Leave supplies") {
      const auto& camps = s.alpine.records.at(team.peak.seed).camps;
      if (team.stage == 1 && s.alpine.bases.contains(team.peak.seed) &&
          Length(Member(s, leader)->position -
                 s.alpine.bases.at(team.peak.seed).position) > 120) {
        return {false, "Base camp is on a different approach"};
      }
      if (!camps.contains(team.stage) && team.gear == 1) {
        return {false, "Need a spare tent or an existing camp"};
      }
      if (team.progress || team.food < 12 || team.rest || team.stage == 0 ||
          team.cache_order) {
        return {false, "Stop on a ledge with at least 12 fish"};
      }
      if (camps.contains(team.stage) && camps.at(team.stage) != team.state) {
        return {false, "Foreign camp"};
      }
      team.cache_order = true;
    } else if (command == "Switch route") {
      if (team.progress) {
        return {false, "Change routes on a ledge"};
      }
      team.lane = 1 - team.lane;
    } else if (command == "Camp") {
      if (team.progress || team.rest) {
        return {false, "Pitch tents on a free ledge"};
      }
      team.rest = 2;
    } else {
      return {false, "Unknown instruction"};
    }
    return {true, command};
  }
  return {false, "Party unavailable"};
}
Action SellSample(Save& s, int city, int index) {
  if (!s.strategy_mode || s.turn_steps || index < 0 || index >= 12 ||
      !OwnsCity(s, city) || !s.alpine.samples.contains(city) ||
      !s.alpine.samples.at(city)[index]) {
    return {false, "No delivered sample"};
  }
  const int price = 3 + index * 2;
  if (s.region_fund < price || s.coins > 1000000 - price) {
    return {false, "Regional buyer unavailable"};
  }
  --s.alpine.samples[city][index];
  s.region_fund -= price;
  s.coins += price;
  return {true, MineralName(index) + " · " + std::to_string(price) + " gold"};
}
Action JointMine(Save& s, const std::string& key, int partner) {
  auto entry = s.registry.entries.find(key);
  if (!s.strategy_mode || s.turn_steps || entry == s.registry.entries.end() ||
      entry->second.state || !entry->second.ridge || partner < 0 ||
      partner >= int(s.owners.size()) || s.owners[partner] <= 0 ||
      !s.relations[partner].discovered ||
      !KnowsFinding(entry->second, s.owners[partner])) {
    return {false, "Share the survey with a partner first"};
  }
  auto& ridge = s.alpine.records.at(entry->second.ridge);
  if (ridge.contract_end > s.turn || !ridge.remaining || ridge.hoist ||
      s.treasury[partner] < 68) {
    return {false, "No investment available"};
  }
  ridge.partner = partner;
  ridge.partner_state = s.owners[partner];
  ridge.contract_end = s.turn + 120;
  RecordHistory(s, "exploration", "Joint hoist · " + entry->second.subject,
                entry->second.city, entry->second.author, ridge.partner_state,
                0, 0, partner);
  return {true,
          "120 turns · 8 gold on installation, half of delivered sale revenue"};
}
namespace {
void MakeKits(Save& s) {
  for (auto [city, order] : s.alpine.orders) {
    const auto* c = GetCitizen(s, order[0]);
    if (!c || c->city != city) {
      continue;
    }
    const auto result = KitOrder(s, order[0], order[1], true);
    if (!result.ok) {
      RecordHistory(s, "exploration", "Kit cancelled · " + result.message, city,
                    order[0]);
    }
  }
  s.alpine.orders.clear();
}
// Independent workshops use the same local master, goods and shifts as
// their other work. Never interrupt a paid job, an ore cart or a voyage.
void ForeignClimbs(Save& s) {
  for (auto& c : s.local_artisans) {
    const int city = c.city;
    if ((s.turn + city * 17) % 240 != 0 || OwnsCity(s, city) || !Free(s, c) ||
        !Proficiency(c, "geology") ||
        std::none_of(
            s.facilities.begin(), s.facilities.end(), [&](const auto& f) {
              return f.city == city && f.kind == "school" && !f.mothballed;
            })) {
      continue;
    }
    auto& stock = s.stocks[city];
    if (stock[4] < 60 || stock[3] < 10 || stock[5] < 4 || stock[10] < 4) {
      continue;
    }
    auto bench = std::find_if(
        s.facilities.begin(), s.facilities.end(), [&](const auto& f) {
          return f.id == c.workplace && !f.mothballed &&
                 f.active_turn != s.turn && Proficiency(c, f.kind) &&
                 Length(f.position - c.position) <= 112;
        });
    if (bench == s.facilities.end()) {
      continue;
    }
    if (!Proficiency(c, "climber")) {
      --stock[4];
      c.practice["climber"] = 0;
      bench->active_turn = s.turn;
      ++bench->shifts;
      continue;
    }
    const auto peak =
        LocalMountain(s, city, int((s.turn + city * 17) / 240 % 8));
    if (!peak.height || !Traverse(c.position, peak.summit, s.seed)) {
      continue;
    }
    if (!s.alpine.kits[city]) {
      stock[3] -= 4;
      stock[5] -= 2;
      stock[10] -= 2;
      bench->active_turn = s.turn;
      ++bench->shifts;
      ++bench->completed;
      ++s.alpine.kits[city];
      continue;
    }
    --s.alpine.kits[city];
    stock[4] -= 24;
    Register(s, {.city = city,
                 .state = s.owners[city],
                 .peak = peak,
                 .members = {c.npc},
                 .start = {c.position},
                 .food = 24,
                 .gear = 1});
  }
}
void Arrive(Save& s, RopeTeam& team) {
  auto& ridge = s.alpine.records.at(team.peak.seed);
  const int count = PitchCount(team.peak);
  const int leader = team.members.front();
  const auto point = Member(s, leader)->position;
  const auto base = s.alpine.bases.find(team.peak.seed);
  const bool first_ledge =
      team.stage == 1 && base != s.alpine.bases.end() && !base->second.coastal;
  const bool nearby =
      !first_ledge || Length(point - base->second.position) <= 120;
  if (first_ledge && nearby && base->second.state == team.state) {
    team.fatigue = 0;
    team.status = "Base camp";
  }
  auto& survey = team.state ? ridge.surveyed_by[team.state] : ridge.surveyed;
  survey = std::max(survey, team.stage +
                                (TeamSkill(s, team, "cartographer") ? 3 : 1) +
                                team.equipment[kScope] * 2);
  if (auto cache = ridge.provisions.find(team.stage);
      nearby && cache != ridge.provisions.end() &&
      ridge.camps.at(team.stage) == team.state) {
    const int load = std::min(
        cache->second, std::max(0, int(team.members.size()) * 36 - team.food));
    team.food += load;
    cache->second -= load;
  }
  if (team.stage == count / 3 && TeamSkill(s, team, "naturalist")) {
    PracticeTeam(s, team, "naturalist");
    Discover(s, "Nature: alpine herbs", point, team.city, leader, team.state);
  }
  if (team.stage == count / 2) {
    Discover(s, "Mountain pass", point, team.city, leader, team.state);
    if (TeamSkill(s, team, "geology")) {
      PracticeTeam(s, team, "geology");
      Discover(s, "Outcrop: " + MineralName(Mineral(team.peak)), point,
               team.city, leader, team.state, team.peak.seed);
      team.cargo = std::min(ridge.remaining, 1);
      ridge.remaining -= team.cargo;
    }
    if (team.peak.height >= 3000) {
      team.rest =
          std::max(1, team.peak.height / 2000 - team.equipment[kOxygen]);
      team.equipment[kOxygen] = 0;
    }
  }
  if (team.stage == count) {
    team.returning = true;
    team.status = "Summit";
    const bool first = ridge.first < 0;
    if (first) {
      ridge.first = leader;
      ridge.date = s.turn + 1;
      ridge.state = team.state;
    }
    ++ridge.ascents;
    if (team.used_lanes != 3 && ridge.pioneers[team.lane] < 0) {
      ridge.pioneers[team.lane] = leader;
      Log(s, team,
          team.lane ? "First direct ascent" : "First complete traverse");
    }
    if (ridge.winter < 0 && TownClimate(s, team.city).season == "Winter") {
      ridge.winter = leader;
      Log(s, team, "First winter ascent");
    }
    const std::string deed =
        std::string(first ? "First ascent · " : "Summit · ") +
        std::to_string(team.peak.height) + " m";
    Log(s, team, deed + " · " + ResidentName(s, leader));
    Discover(s, "Summit route", point, team.city, leader, team.state);
    for (int id : team.members) {
      if (!team.state) {
        CreditDeed(s, id, deed, first ? 10 : 2);
      }
    }
    PracticeTeam(s, team, "climber");
    PracticeTeam(s, team, "cartographer");
  }
}
void AdvanceTeam(Save& s, RopeTeam& team) {
  auto& ridge = s.alpine.records.at(team.peak.seed);
  const int people = int(team.members.size());
  const auto key = ObjectId(team.stage, int(s.turn / 3), team.peak.seed);
  const bool night = OceanConditions(team.peak.summit, s.seed, s.turn).night;
  const bool storm = key % 11 == 0;
  const auto elapsed = s.turn - team.departure;
  if (team.cache_order) {
    team.cache_order = false;
    const auto camp = ridge.camps.find(team.stage);
    if (camp == ridge.camps.end() && team.gear > 1) {
      --team.gear;
      ridge.camps[team.stage] = team.state;
    }
    if (ridge.camps.contains(team.stage) &&
        ridge.camps.at(team.stage) == team.state && team.food >= 12) {
      team.food -= 6;
      ridge.provisions[team.stage] += 6;
      Log(s, team, "Left six fish in a ridge camp");
    }
  }
  if (elapsed % 6 == 0) {
    team.food = std::max(0, team.food - people);
  }
  if (team.exposure) {
    team.status = "Distress signal";
    if (--team.exposure) {
      return;
    }
    team.returning = true;
    Log(s, team, "Emergency retreat");
  }
  if (team.rest) {
    team.status = "Camp · resting";
    team.fatigue = std::max(0, team.fatigue - 6 - 3 * team.equipment[kStove]);
    --team.rest;
    return;
  }
  if (!team.returning && team.food / people * 6 <= team.stage * 2 + 5) {
    team.returning = true;
    team.extraction = 0;
    Log(s, team, "Turned back for provisions");
  }
  if (team.returning) {
    team.status = "Descent";
    if (team.progress) {
      team.progress = std::max(0, team.progress - 90);
    } else if (team.stage) {
      --team.stage;
      team.lane = (team.direct_pitches >> team.stage) & 1;
      team.progress = std::max(
          0, MountainPitch(team.peak, team.stage, team.lane).distance - 90);
    }
    MoveTeam(s, team);
    // The first party pitches its last tent on the way home, never from
    // the summit. An existing first-ledge tent is already paid for.
    if (team.stage == 1 && !team.progress &&
        ridge.first == team.members.front() &&
        !s.alpine.bases.contains(team.peak.seed) &&
        (!ridge.camps.contains(1) || ridge.camps.at(1) == team.state)) {
      if (!ridge.camps.contains(1)) {
        --team.gear;
        ridge.camps[1] = team.state;
      }
      s.alpine.bases.emplace(
          team.peak.seed,
          BaseCamp{team.peak, Member(s, ridge.first)->position, team.state,
                   s.turn + 1, team.members, false});
      team.status = "Base camp";
      Log(s, team,
          "Established base camp · " + std::to_string(team.peak.height) +
              " m peak");
    }
    return;
  }
  if (team.progress == 0 &&
      (team.fatigue >= 12 || (night && !team.sheltered))) {
    team.status = "Pitching tents";
    team.sheltered = true;
    team.rest = 2;
    if (team.stage > 0 && team.gear > 1 && !ridge.camps.contains(team.stage)) {
      --team.gear;
      ridge.camps[team.stage] = team.state;
    }
    return;
  }
  if (!night) {
    team.sheltered = false;
  }
  if (storm && !TeamSkill(s, team, "weather")) {
    team.status = "Storm shelter";
    return;
  }
  if (team.extraction) {
    if (!ridge.remaining) {
      team.extraction = 0;
      return;
    }
    if (!ridge.hoist) {
      if (ridge.contract_end > s.turn &&
          s.owners[ridge.partner] == ridge.partner_state) {
        auto& balance = s.treasury[ridge.partner];
        if (balance < 68 || s.coins > 999992) {
          team.status = "Investment suspended";
          team.extraction = 0;
          return;
        }
        balance -= 8;
        s.coins += 8;
        Log(s, team, "Hoist investment · 8 gold");
      }
      team.equipment[kHoist] = 0;
      ridge.hoist = true;
      team.status = "Installing hoist";
      team.extraction = 1;
    } else {
      const int capacity = TeamSkill(s, team, "porter") ? 5 : 2;
      const int amount =
          std::min(ridge.remaining, std::max(0, capacity - team.cargo));
      ridge.remaining -= amount;
      team.cargo += amount;
      if (amount > 0) {
        PracticeTeam(s, team, "mining");
      }
      team.extraction = 0;
      team.status = "Hauling ore";
      Log(s, team,
          "Extracted " + std::to_string(amount) + " · " +
              MineralName(Mineral(team.peak)));
    }
    return;
  }
  const auto pitch = MountainPitch(team.peak, team.stage, team.lane);
  const bool icy = pitch.surface >= 24;
  const int level = TeamSkill(s, team, "climber") +
                    TeamSkill(s, team, "guide") +
                    (icy ? team.equipment[kIceAxes] : 0);
  const auto bit = uint64_t{1} << team.stage;
  const bool rope = ridge.anchors[team.lane] & bit;
  const auto hazard = ObjectId(team.stage, int(s.turn), team.peak.seed);
  if (!rope &&
      hazard % 140 < unsigned(std::max(0, pitch.difficulty - level - people))) {
    const int victim = team.members[(hazard >> 8) % people];
    auto& c = *Member(s, victim);
    const int damage = TeamSkill(s, team, "ship_doctor") ? 3 : 12;
    PracticeTeam(s, team, "ship_doctor");
    c.health = std::max(
        1, c.health - std::max(1, damage - 8 * team.equipment[kMedicine]));
    team.equipment[kMedicine] = 0;
    if (victim == s.controlled_npc) {
      s.health = c.health;
    }
    team.exposure = 6;
    team.status = pitch.hazard;
    Log(s, team,
        std::string(pitch.hazard) + " · " + ResidentName(s, victim) +
            " needs assistance");
    return;
  }
  const int pace =
      std::clamp(78 + level * 9 + int(rope) * 14 - pitch.difficulty * 6 -
                     int(night) * 10 - team.fatigue - team.cargo * 2 +
                     (icy ? team.equipment[kSnowshoes] * 9 : 0),
                 24, 120);
  team.used_lanes |= 1 << team.lane;
  if (team.lane) {
    team.direct_pitches |= bit;
  }
  team.progress += pace;
  if (storm) {
    PracticeTeam(s, team, "weather");
  }
  team.fatigue +=
      1 + std::max(0, pitch.difficulty / 4 - team.equipment[kCoats]);
  team.status = pitch.type;
  if (team.progress >= pitch.distance) {
    team.progress = 0;
    ++team.stage;
    if (!rope && TeamSkill(s, team, "guide")) {
      ridge.anchors[team.lane] |= bit;
      PracticeTeam(s, team, "guide");
    }
    MoveTeam(s, team);
    Arrive(s, team);
  } else {
    MoveTeam(s, team);
  }
}
}  // namespace
void AdvanceAlpine(Save& s) {
  if (!s.strategy_mode || s.turn_steps != 1) {
    return;
  }
  MakeKits(s);
  ForeignClimbs(s);
  if ((s.turn + 1) % 24 == 0) {
    for (auto& [id, ridge] : s.alpine.records) {
      for (auto& [stage, food] : ridge.provisions) {
        if (food > 0) {
          --food;
        }
        if (ObjectId(stage, int(s.turn / 24), id) % 64 == 0) {
          food = 0;
          if (stage != 1 || !s.alpine.bases.contains(id)) {
            ridge.camps.erase(stage);
          }
        }
      }
      std::erase_if(ridge.provisions,
                    [](const auto& entry) { return entry.second == 0; });
    }
  }
  for (auto& team : s.alpine.teams) {
    AdvanceTeam(s, team);
  }
  for (auto& team : s.alpine.teams) {
    if (!team.exposure) {
      continue;
    }
    for (auto& other : s.alpine.teams) {
      if (other.exposure || other.peak.seed != team.peak.seed ||
          !TeamSkill(s, other, "rescue") ||
          other.food <= int(other.members.size()) ||
          team.food >= 36 * int(team.members.size()) ||
          Length(Member(s, team.members.front())->position -
                 Member(s, other.members.front())->position) > 120) {
        continue;
      }
      --other.food;
      ++team.food;
      team.exposure = 0;
      team.rescued = team.returning = true;
      PracticeTeam(s, other, "rescue");
      Log(s, team, "Relieved by " + ResidentName(s, other.members.front()));
      if (!other.state) {
        CreditDeed(s, other.members.front(), "Mountain rescue", 6);
      }
      break;
    }
  }
  std::erase_if(s.alpine.teams, [&](const RopeTeam& team) {
    if (!team.returning || team.stage || team.progress) {
      return false;
    }
    auto& food = s.stocks[team.city][4];
    if (food > 1000000 - team.food) {
      return false;
    }
    food += team.food;
    s.alpine.kits[team.city] += team.gear;
    for (int i = 0; i < kAlpineTools; ++i) {
      if (team.equipment[i]) {
        ++s.alpine.tools[team.city][i];
      }
    }
    if (team.cargo) {
      PracticeTeam(s, team, "porter");
      auto& ridge = s.alpine.records.at(team.peak.seed);
      const int mineral = Mineral(team.peak);
      const int price = team.cargo * (3 + mineral * 2);
      const int share = price / 2;
      if (!team.state && ridge.hoist && ridge.contract_end > s.turn &&
          s.owners[ridge.partner] == ridge.partner_state &&
          s.region_fund >= price && s.coins <= 1000000 - (price - share) &&
          s.treasury[ridge.partner] <= 1000000 - share) {
        s.region_fund -= price;
        s.coins += price - share;
        s.treasury[ridge.partner] += share;
        ridge.proceeds += price;
        Log(s, team, "Joint sale · " + std::to_string(price) + " gold");
      } else {
        s.alpine.samples[team.city][mineral] += team.cargo;
      }
    }
    Log(s, team, "Party returned · " + std::to_string(team.cargo) + " samples");
    return true;
  });
}
void ValidateAlpine(const Save& s) {
  for (const auto& [id, base] : s.alpine.bases) {
    const auto& peak = base.peak;
    if (id != peak.seed || !std::isfinite(Length(peak.summit)) ||
        Length(peak.summit) > 150000 || MountainAt(s, peak.summit).seed != id ||
        MountainAt(s, peak.summit).height != peak.height ||
        !std::isfinite(Length(base.position)) ||
        Length(base.position - peak.summit) > 3001 || base.founded < 1 ||
        base.founded > s.turn || base.state < 0 ||
        base.state > int(s.owners.size()) || base.founders.empty() ||
        base.founders.size() > 6) {
      throw std::runtime_error("Invalid mountain base");
    }
    for (int npc : base.founders) {
      if (npc < 0 ||
          std::count(base.founders.begin(), base.founders.end(), npc) != 1 ||
          (!base.state && !GetCitizen(s, npc))) {
        throw std::runtime_error("Invalid base founder");
      }
    }
    const auto ridge = s.alpine.records.find(id);
    if (base.coastal) {
      bool valid = false;
      for (int i = 0; i < 3; ++i) {
        const auto& coast = s.coasts[i];
        if (!s.survey_camps[i].y ||
            Length(s.survey_camps[i] - base.position) > 1) {
          continue;
        }
        valid = Length(coast.summit - peak.summit) < .01f
                    ? coast.first_climber == base.founders.front() &&
                          coast.summit_turn <= base.founded
                    : ridge != s.alpine.records.end() &&
                          ridge->second.first == base.founders.front() &&
                          ridge->second.date <= base.founded;
      }
      if (!valid || base.state || base.founders.size() != 2) {
        throw std::runtime_error("Invalid coastal base");
      }
    } else if (ridge == s.alpine.records.end() ||
               ridge->second.first != base.founders.front() ||
               ridge->second.date > base.founded ||
               ridge->second.state != base.state ||
               !ridge->second.camps.contains(1) ||
               ridge->second.camps.at(1) != base.state ||
               !Dry(base.position, s.seed)) {
      throw std::runtime_error("Invalid pioneer base");
    }
  }
  const auto city_ok = [&](int city) {
    return city >= 0 && city < int(s.stocks.size());
  };
  for (const auto& [city, kits] : s.alpine.kits) {
    if (!city_ok(city) || kits < 0 || kits > 1000000) {
      throw std::runtime_error("Invalid mountain store");
    }
  }
  for (const auto& [city, order] : s.alpine.orders) {
    if (!city_ok(city) || !GetCitizen(s, order[0]) || order[1] < 0 ||
        order[1] > kAlpineTools) {
      throw std::runtime_error("Invalid kit order");
    }
  }
  for (const auto& [city, tools] : s.alpine.tools) {
    if (!city_ok(city) || std::any_of(tools.begin(), tools.end(), [](int n) {
          return n < 0 || n > 1000000;
        })) {
      throw std::runtime_error("Invalid mountain equipment");
    }
  }
  for (const auto& [city, goods] : s.alpine.samples) {
    if (!city_ok(city) || std::any_of(goods.begin(), goods.end(), [](int n) {
          return n < 0 || n > 1000000;
        })) {
      throw std::runtime_error("Invalid samples");
    }
  }
  for (const auto& [id, r] : s.alpine.records) {
    if (!std::isfinite(Length(r.peak.summit)) ||
        Length(r.peak.summit) > 150000 || id != r.peak.seed ||
        MountainAt(s, r.peak.summit).seed != id ||
        MountainAt(s, r.peak.summit).height != r.peak.height ||
        r.events.size() > 64 || r.remaining < 0 || r.remaining > 18 ||
        r.date > s.turn || r.ascents < 0 || r.contract_end < 0 ||
        r.contract_end > s.turn + 120 || r.proceeds < 0 || r.proceeds > 450 ||
        (r.contract_end && (!city_ok(r.partner) || r.partner_state <= 0 ||
                            r.partner_state > int(s.owners.size()))) ||
        (r.ascents > 0) != (r.first >= 0) ||
        ((r.anchors[0] | r.anchors[1]) >> PitchCount(r.peak))) {
      throw std::runtime_error("Invalid mountain record");
    }
    for (auto [stage, amount] : r.provisions) {
      if (!r.camps.contains(stage) || amount < 0 || amount > 1000000) {
        throw std::runtime_error("Invalid high camp");
      }
    }
    for (auto [stage, state] : r.camps) {
      if (stage < 0 || stage >= PitchCount(r.peak) || state < 0 ||
          state > int(s.owners.size())) {
        throw std::runtime_error("Invalid camp owner");
      }
    }
  }
  std::unordered_set<int> busy;
  for (const auto& t : s.alpine.teams) {
    const auto record = s.alpine.records.find(t.peak.seed);
    if (record == s.alpine.records.end() || !city_ok(t.city) ||
        t.members.empty() ||
        std::any_of(t.equipment.begin(), t.equipment.end(),
                    [](int n) { return n < 0 || n > 1; }) ||
        t.members.size() > 6 || t.members.size() != t.start.size() ||
        !std::isfinite(Length(t.peak.summit)) ||
        Length(record->second.peak.summit - t.peak.summit) > .01f ||
        t.peak.height != record->second.peak.height || t.lane < 0 ||
        t.lane > 1 || t.stage < 0 || t.stage > PitchCount(t.peak) ||
        t.progress < 0 || t.used_lanes < 0 || t.used_lanes > 3 ||
        (t.direct_pitches >> PitchCount(t.peak)) ||
        (t.stage == PitchCount(t.peak)
             ? (!t.returning || t.progress != 0)
             : t.progress >= MountainPitch(t.peak, t.stage, t.lane).distance) ||
        t.food < 0 || t.food > 216 || t.gear < 0 || t.gear > 2 ||
        (!t.gear &&
         (!t.returning || t.stage > 1 || (t.stage == 1 && t.progress) ||
          !s.alpine.bases.contains(t.peak.seed) ||
          record->second.first != t.members.front())) ||
        t.exposure < 0 || t.exposure > 6 || t.extraction < 0 ||
        t.extraction > 2 ||
        (t.extraction && (t.returning || t.progress || t.state ||
                          t.stage != PitchCount(t.peak) / 2 ||
                          (!record->second.hoist && !t.equipment[kHoist]))) ||
        t.cargo < 0 || t.cargo > 5 || t.rest < 0 || t.rest > 5 ||
        t.fatigue < 0 || t.fatigue > 200 || t.departure < 0 ||
        t.departure > s.turn) {
      throw std::runtime_error("Invalid rope team");
    }
    for (size_t i = 0; i < t.members.size(); ++i) {
      const auto* c = GetCitizen(s, t.members[i]);
      if (!c && t.state) {
        for (const auto& worker : s.local_artisans) {
          if (worker.npc == t.members[i]) {
            c = &worker;
            break;
          }
        }
      }
      if (!c || !busy.insert(c->npc).second || c->city != t.city ||
          c->state != "active" || c->lessons || c->order.kind != "idle" ||
          (!i && !Proficiency(*c, "climber")) ||
          std::any_of(s.ports.begin(), s.ports.end(),
                      [&](const auto& p) {
                        return p.captain == c->npc || p.sailor == c->npc ||
                               p.specialist == c->npc || p.builder == c->npc ||
                               p.works.worker == c->npc ||
                               p.log.settler == c->npc;
                      }) ||
          std::any_of(s.production.begin(), s.production.end(),
                      [&](const auto& job) { return job.artisan == c->npc; }) ||
          t.state < 0 || t.state > int(s.owners.size()) ||
          !std::isfinite(Length(t.start[i])) ||
          Length(t.start[i] - Settlements()[t.city].pos) >
              (t.state ? 900 : 161) ||
          Length(t.peak.summit - t.start[i]) > 3001 ||
          Length(c->position - RoutePosition(t, i, s.seed)) > 1) {
        throw std::runtime_error("Invalid mountain resident");
      }
    }
  }
}
}  // namespace frontier
