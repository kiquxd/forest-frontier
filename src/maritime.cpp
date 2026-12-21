#include "maritime.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "adventure.hpp"
#include "alpine.hpp"
#include "careers.hpp"
#include "discoveries.hpp"
#include "exchange.hpp"
#include "freight.hpp"
#include "nation.hpp"
#include "ocean.hpp"
#include "progress.hpp"
#include "settlement_system.hpp"
#include "strategy.hpp"
#include "vessels.hpp"

namespace frontier {
bool HasAnnex(const Port& p, Annex annex) {
  return (p.works.annexes & (1 << annex)) != 0;
}
PierPlan AnnexPlan(Annex annex) {
  static constexpr std::array<PierPlan, kAnnexCount> kPlans = {
      {{"Repair workshop", 18, 10, 5, 3},
       {"Lighthouse", 10, 24, 3, 4},
       {"Inner harbor", 32, 18, 6, 4},
       {"Chart room", 14, 8, 2, 2},
       {"Supply depot", 18, 8, 3, 2},
       {"Great shipyard", 42, 22, 12, 4},
       {"Port authority", 26, 28, 8, 4}}};
  return kPlans.at(annex);
}
std::string AnnexEffect(Annex annex) {
  static constexpr std::array<const char*, kAnnexCount> kEffects = {
      "Repair the reserve while the fleet sails",
      "Shelter ships within 900 of this pier",
      "Store a second reserve ship",
      "Archive 64 survey stations on return",
      "Pack four repair timbers instead of two",
      "Commission large hulls in one turn",
      "Recall all outbound state expeditions"};
  return kEffects.at(annex);
}
std::string SurveySpecialty(int model) {
  switch (model) {
    case 12:
      return "cartographer";
    case 13:
      return "ship_doctor";
    case 14:
      return "ship_carpenter";
    case 15:
      return "naturalist";
    default:
      return {};
  }
}
static std::string ShipSpecialty(const Port& p) {
  return p.log.mission == Mission::kAscent ? "climber"
                                           : SurveySpecialty(p.model);
}
int FreightAdvance(int fee, int percent) {
  return fee < 2 ? 0 : std::clamp((fee * percent + 50) / 100, 1, fee - 1);
}
int MaxAdvance(const Save& s) {
  return std::clamp(20 + 10 * (s.freight_rating / 2), 20, 80);
}
bool IslandTown(int city) {
  return city >= 0 && city < int(Settlements().size()) &&
         Settlements()[city].pos.y < kPolarLatitude;
}
bool IslandDelegation(const Save& s, int city) {
  if (!IslandTown(city) || !s.relations.at(city).discovered) {
    return false;
  }
  for (const auto& port : s.ports) {
    if (port.phase != "visiting" || port.destination != city ||
        !OwnsCity(s, port.city)) {
      continue;
    }
    const auto* captain = GetCitizen(s, port.captain);
    if (captain && captain->state == "active" &&
        Length(captain->position - FreightDepot(city)) < 1) {
      return true;
    }
  }
  return false;
}
int ChartDepth(Vec point, uint64_t seed) {
  const auto terrain = TerrainAt(point, seed);
  if (terrain == Terrain::kDeep) {
    return 12 + int(ElevationAt(point, seed) * 68);
  }
  if (terrain != Terrain::kShallow) {
    return 0;
  }
  // Soundings follow the nearest land tile; shallow channels can exclude
  // a heavy keel even if its beam fits between the banks.
  for (int ring = 1; ring <= 3; ++ring) {
    const float d = ring * kTileSize;
    for (auto offset : {Vec{d, 0}, Vec{-d, 0}, Vec{0, d}, Vec{0, -d}}) {
      const auto t = TerrainAt(point + offset, seed);
      if (t == Terrain::kSand || t == Terrain::kForest) {
        return ring;
      }
    }
  }
  return 4;
}
int Draft(int model) {
  return 1 + int(Vessel(model).width >= 28) + int(Vessel(model).width >= 40);
}
namespace {
// Berths are append-only in save order. Even a wreck leaves its slot in
// place. The first pier remains the town's public freight office.
template <typename State>
auto FindPort(State& s, int city, int berth) -> decltype(s.ports.data()) {
  if (berth < 0 || berth >= kMaxBerths) {
    return nullptr;
  }
  for (auto& p : s.ports) {
    if (p.city == city && berth-- == 0) {
      return &p;
    }
  }
  return nullptr;
}
bool Planning(const Save& s, int city) {
  return s.strategy_mode && !s.turn_steps && OwnsCity(s, city);
}
bool Attending(const Save& s, const Citizen& c) {
  for (const auto& f : s.facilities) {
    if (f.city == c.city && f.id && f.id == c.workplace &&
        f.kind == "shipyard" && !f.mothballed &&
        Length(f.position -
               (c.npc == s.controlled_npc ? s.player : c.position)) <= 112) {
      return true;
    }
  }
  return false;
}
const Citizen* AtYard(const Save& s, int city, const std::string& trade,
                      int except = -1, bool navigator = false,
                      int reserved = -1) {
  for (const auto& c : s.citizens) {
    if (c.city != city || c.state != "active" || c.health <= 0 ||
        c.npc == except || c.npc == reserved ||
        (navigator && !Proficiency(c, "navigator")) || c.lessons ||
        c.order.kind != "idle" || c.underwater || !Proficiency(c, trade) ||
        FieldWorker(s, city, c.npc) ||
        std::any_of(s.production.begin(), s.production.end(),
                    [&](const auto& job) { return job.artisan == c.npc; }) ||
        std::any_of(s.citizens.begin(), s.citizens.end(),
                    [&](const auto& student) {
                      return student.teacher == c.npc && student.lessons;
                    })) {
      continue;
    }
    if (Attending(s, c)) {
      return &c;
    }
  }
  return nullptr;
}
bool Wet(const Save& s, Vec pos, float radius, int draft = 1) {
  if (draft > 1 && ChartDepth(pos, s.seed) < draft) {
    return false;
  }
  for (Vec offset : {Vec{}, Vec{radius, 0}, Vec{-radius, 0}, Vec{0, radius},
                     Vec{0, -radius}}) {
    if (!OpenWater(s, pos + offset)) {
      return false;
    }
  }
  return true;
}
bool ClearLeg(const Save& s, Vec a, Vec b, float radius, int draft = 1) {
  const int count = std::max(1, int(std::ceil(Length(b - a) / 12)));
  for (int i = 0; i <= count; ++i) {
    if (!Wet(s, a + (b - a) * (float(i) / count), radius, draft)) {
      return false;
    }
  }
  return true;
}
// Only the first shoreline can serve a depot: never cross a lake to
// reach an ocean berth. Prefer open northern water over inland bays.
constexpr float kBerthSpacing = 300;
Vec Dock(const Save& s, int city) {
  const Vec depot = FreightDepot(city);
  for (float slope : {0.f, -.25f, .25f, -.5f, .5f, -1.f, 1.f, -.125f, .125f,
                      -.75f, .75f, -1.5f, 1.5f, -2.f, 2.f}) {
    const auto direction = Normalized({slope, -1});
    for (int d = 12; d <= 3900; d += 12) {
      const auto point = depot + direction * d;
      if (!OpenWater(s, point)) {
        continue;
      }
      const auto end = point + direction * 144;
      if (point.y < -2410 && ClearLeg(s, point, end, 0) && Wet(s, end, 42, 3) &&
          std::none_of(
              s.ports.begin(), s.ports.end(),
              [&](const Port& port) {
                return Length(port.dock - end) < kBerthSpacing;
              })) {
        return end;
      }
      break;
    }
  }
  return {};
}
Vec NorthernCamp(uint64_t seed, int region) {
  const float x = (region - 1) * 18000.f;
  for (float y = -25800; y >= -32000; y -= 24) {
    if (TerrainAt({x, y}, seed) == Terrain::kForest) {
      return {x, y - 144};
    }
  }
  return {};
}
Vec SurveyPoint(const Save& s, int sector) {
  if (sector >= 7 && sector <= 9) {
    const auto camp = NorthernCamp(s.seed, sector - 7);
    if (!camp.y) {
      return {};
    }
    for (int d = 144; d <= 1800; d += 48) {
      const Vec end = camp + Vec{0, float(d)};
      if (Wet(s, end, 64, 3)) {
        return end;
      }
    }
    return {};
  }
  const Vec center{(sector - 3) * 6000.f, -18000};
  for (int d = 300; d <= 3000; d += 48) {
    Vec end = center + Vec{0, float(d)};
    if (Wet(s, end, 64, 3)) {
      return end;
    }
  }
  return {};
}
// Bounded A* on open water. Check the swept beam as well as endpoints.
std::vector<Vec> Course(const Save& s, Vec from, Vec to, int model) {
  const auto radius = Vessel(model).width / 2;
  const auto draft = Draft(model);
  constexpr float kStep = 192;
  // Long diagonals otherwise exhaust the node budget on near-equal
  // open-water alternatives before reaching the outer coast.
  const float heuristic = std::min(from.y, to.y) < -22500 ? 1.35f : 1.f;
  auto point = [&](Coord c) { return from + Vec{c.x * kStep, c.y * kStep}; };
  struct Node {
    Coord cell;
    float score;
    bool operator<(const Node& other) const {
      return score > other.score;
    }
  };
  std::priority_queue<Node> pending;
  std::unordered_map<Coord, Coord, CoordHash> parent;
  std::unordered_map<Coord, float, CoordHash> cost;
  std::unordered_set<Coord, CoordHash> visited;
  pending.push({{}, 0});
  cost[{}] = 0;
  while (!pending.empty() && visited.size() < 3000) {
    auto c = pending.top().cell;
    pending.pop();
    if (!visited.insert(c).second) {
      continue;
    }
    Vec a = point(c);
    if (Length(to - a) < kStep * 2 && ClearLeg(s, a, to, radius, draft)) {
      std::vector<Vec> path{to};
      while (c != Coord{}) {
        path.push_back(point(c));
        c = parent.at(c);
      }
      path.push_back(from);
      std::reverse(path.begin(), path.end());
      return path;
    }
    for (int x = -1; x <= 1; ++x) {
      for (int y = -1; y <= 1; ++y) {
        Coord next{c.x + x, c.y + y};
        const Vec b = point(next);
        const float candidate = cost.at(c) + Length(b - a);
        if (visited.contains(next) ||
            (cost.contains(next) && cost.at(next) <= candidate) ||
            !ClearLeg(s, a, b, radius, draft)) {
          continue;
        }
        cost[next] = candidate;
        parent[next] = c;
        pending.push({next, candidate + heuristic * Length(to - b)});
      }
    }
  }
  return {};
}
void Chart(Save& s, Vec center, float reach, const Port& expedition) {
  const auto cell = MapCell(center);
  const int span = int(reach / kMapCellSize);
  for (int y = -span; y <= span; ++y) {
    for (int x = -span; x <= span; ++x) {
      if (x * x + y * y <= span * span) {
        s.explored.insert({cell.x + x, cell.y + y});
      }
    }
  }
  for (int city = 0; city < int(s.relations.size()); ++city) {
    if (Length(Settlements()[city].pos - center) <= reach) {
      if (!s.relations[city].discovered && IslandTown(city) &&
          OwnsCity(s, expedition.city)) {
        Discover(s, "Island: " + Settlements()[city].name,
                 Settlements()[city].pos, expedition.city, expedition.captain);
      }
      s.relations[city].discovered = true;
    }
  }
}
template <typename State>
auto Mariner(State& s, int npc) -> decltype(s.citizens.data()) {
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
void Place(Save& s, int npc, Vec pos) {
  if (auto* c = Mariner(s, npc); c && c->state == "active") {
    c->position = pos;
    if (npc == s.controlled_npc) {
      s.player = pos;
    }
  }
}
void Crew(Save& s, const Port& p, Vec pos) {
  Place(s, p.captain, pos);
  if (p.log.survivor >= 0) {
    Place(s, p.log.survivor, pos);
  }
  if (p.log.settler >= 0) {
    Place(s, p.log.settler, pos);
    for (int id : p.log.companions) {
      if (id >= 0) {
        Place(s, id, pos);
      }
    }
  }
  if (p.specialist >= 0) {
    Place(s, p.specialist, pos);
  }
  if (p.sailor >= 0) {
    Place(s, p.sailor, pos);
  }
}
void Practice(Save& s, int npc, const std::string& skill) {
  if (auto* c = Mariner(s, npc)) {
    CreditPractice(*c, skill);
  }
}
bool ContractOpen(const Save& s, const Port& p) {
  return s.owners[p.city] == p.contract.owner &&
         OwnsCity(s, p.contract.client) && OwnsCity(s, p.destination) &&
         s.relations[p.city].treaty != Treaty::kSuspended;
}
void SettleCarrier(Save& s, Port& p, bool delivered) {
  int amount = std::exchange(p.contract.escrow, 0);
  if (!amount) {
    return;
  }
  if (delivered) {
    s.treasury[p.city] += amount;
  } else {
    s.coins += amount;
  }
  RecordHistory(s, "shipping",
                std::string(delivered ? "Paid " : "Refunded ") +
                    std::to_string(amount) + " gold · " +
                    Settlements()[p.city].name,
                p.contract.client, p.captain);
}
int Bill(const FreightLot& lot) {
  return lot.price + lot.fee;
}
const FreightLot& CurrentLoad(const FreightJob& job) {
  return job.returning ? job.terms.back : job.terms.outward;
}
void RateFreight(Save& s, int delta) {
  s.freight_rating = std::clamp(s.freight_rating + delta, -10, 10);
}
// The buyer takes title when the laden ship moves. Empty approaches and
// loading never release the price of goods or the freight advance.
void ReleaseAdvance(Save& s, Port& p) {
  auto& job = p.freight;
  auto& hire = p.contract;
  if (!p.cargo) {
    return;
  }
  int paid = 0;
  if (job.rounds && !job.departed) {
    const auto& lot = CurrentLoad(job);
    paid = FreightAdvance(lot.fee, job.advance_percent);
    s.treasury[job.returning ? job.terms.buyer : job.terms.source] += lot.price;
    s.coins += paid;
    job.escrow -= paid + lot.price;
    job.departed = true;
  } else if (hire.escrow && !hire.departed && p.phase == "outbound") {
    paid = FreightAdvance(hire.fee, hire.advance_percent);
    s.treasury[p.city] += paid + hire.goods;
    hire.escrow -= paid + hire.goods;
    hire.departed = true;
  }
  if (paid) {
    RecordHistory(s, "shipping",
                  "Freight advance · " + std::to_string(paid) + " gold", p.city,
                  p.captain);
  }
}
void CancelFreight(Save& s, Port& p) {
  auto& job = p.freight;
  if (!job.escrow) {
    return;
  }
  const auto& t = job.terms;
  const int unused = job.returning ? 0 : Bill(t.back);
  s.treasury[t.source] += unused;
  s.treasury[job.returning ? t.source : t.buyer] += job.escrow - unused;
  if (p.cargo) {
    RateFreight(s, -3);
    RecordHistory(s, "shipping", "Freight lost · unpaid balance released",
                  p.city, p.captain);
  }
  job.escrow = 0;
  job.rounds = 1;
}
void Wreck(Save& s, Port& p) {
  // Only a crew that had time to abandon ship can launch a raft.
  const bool raft = p.phase == "distress" && !p.log.distress && p.IsSurvey() &&
                    ResidentActive(s, p.captain);
  const auto manifests = p.log;
  FinishLog(s, p, true);
  p.log = manifests;
  CancelFreight(s, p);
  p.freight = {};
  SettleCarrier(s, p, false);
  p.contract = {};
  auto works = std::move(p.works);
  works.from_store = false;
  works.to_store = false;
  p.works = {};
  p.hull = 0;
  p.phase = "wreck";
  if (raft) {
    p.log.raft_turns = 180;
    RecordHistory(s, "shipwreck",
                  ResidentName(s, p.captain) + " aboard a raft · " +
                      ShipName(s, p) + " · 180 turns",
                  p.city, p.captain);
  }
  s.wrecks.push_back(p);
  RecordHistory(s, "shipwreck",
                Vessel(p.model).name + " lost with " + std::to_string(p.cargo) +
                    " " + GoodName(p.good),
                p.city, p.captain);
  p = Port{.city = p.city,
           .dock = p.dock,
           .position = p.dock,
           .works = std::move(works)};
  const auto& lost = s.wrecks.back();
  if (lost.ReturningGroup()) {
    for (int id : lost.log.companions) {
      if (id >= 0) {
        LoseResident(s, id, false);
      }
    }
  }
  for (int id : {lost.captain, lost.sailor, lost.specialist, lost.log.settler,
                 lost.log.survivor}) {
    if (raft && id == lost.captain) {
      continue;
    }
    if (id >= 0) {
      auto local =
          std::find_if(s.local_artisans.begin(), s.local_artisans.end(),
                       [&](const Citizen& c) { return c.npc == id; });
      if (local != s.local_artisans.end()) {
        // A dead independent must remain a tombstone if the town later joins.
        local->state = "dead";
        local->health = 0;
        s.citizens.push_back(std::move(*local));
        s.local_artisans.erase(local);
        continue;
      }
      LoseResident(s, id, false);
    }
  }
}
bool MoveToward(Vec& pos, Vec target, float distance) {
  if (Length(target - pos) <= distance) {
    pos = target;
    return true;
  }
  pos = pos + Normalized(target - pos) * distance;
  return false;
}
// Dedicated tanks hold crew water, not tradable warehouse cargo.
int WaterTurns(int model) {
  return model == 13 ? 480 : 300;
}
int CampTimber(const Save& s, int target) {
  return target <= -7 && target >= -9 && !s.survey_camps[-target - 7].y ? 2 : 0;
}
void TurnSurveyHome(Save& s, Port& p, const std::string& reason) {
  p.phase = "return";
  --p.leg;
  RecordHistory(s, "exploration", reason, p.city, p.captain);
}
bool AtPier(const Save& s, const Port& pier, Vec point) {
  if (Length(point - pier.dock) <= 1) {
    return true;
  }
  for (Vec slot : GuestBerths(s, pier)) {
    if (Length(point - slot) <= 1) {
      return true;
    }
  }
  return false;
}

bool BerthBusy(const Save& s, const Port& arriving, Vec slot) {
  for (const auto& other : s.ports) {
    if (&other == &arriving || !other.hull) {
      continue;
    }
    if (Length(other.position - slot) < 52) {
      return true;
    }
    if (other.phase != "outbound" || other.course.empty()) {
      continue;
    }
    // A wide channel may need several legs to reach the allotted berth.
    const int pickup =
        other.freight.rounds ? other.freight.pickup : other.contract.pickup;
    if (Length(other.course.back() - slot) < 1 ||
        (pickup > 0 && other.leg <= pickup &&
         Length(other.course.at(pickup) - slot) < 1)) {
      return true;
    }
  }
  return false;
}

// Reserve on approach, not at departure. The actual stop is part of the
// saved course, including the intermediate stop on a hired freight route.
bool ApproachHarbor(const Save& s, Port& p) {
  int& pickup = p.freight.rounds ? p.freight.pickup : p.contract.pickup;
  const bool collecting = p.leg == pickup;
  const int city = collecting ? (p.freight.rounds ? p.freight.terms.source
                                                  : p.contract.client)
                              : p.destination;
  const auto* public_pier = Harbor(s, city, collecting ? p.contract.berth : 0);
  if (!public_pier || Length(p.course[p.leg] - public_pier->dock) > 1) {
    return true;
  }
  for (const auto& pier : s.ports) {
    if (pier.city != city || pier.construction ||
        ((collecting || p.works.to_store) && &pier != public_pier)) {
      continue;
    }
    for (Vec slot : GuestBerths(s, pier)) {
      if (BerthBusy(s, p, slot)) {
        continue;
      }
      auto approach = Course(s, p.course[p.leg - 1], slot, p.model);
      if (approach.size() < 2 || p.course.size() + approach.size() - 2 > 3002 ||
          !ClearLeg(s, p.position, approach[1], Vessel(p.model).width / 2,
                    Draft(p.model))) {
        continue;
      }
      if (collecting) {
        auto onward = Course(s, slot, p.course[p.leg + 1], p.model);
        if (onward.size() < 2 ||
            p.course.size() + approach.size() + onward.size() - 5 > 3002) {
          continue;
        }
        pickup += int(approach.size()) - 2;
        approach.insert(approach.end(), onward.begin() + 1, onward.end() - 1);
      }
      p.course.erase(p.course.begin() + p.leg);
      p.course.insert(p.course.begin() + p.leg, approach.begin() + 1,
                      approach.end());
      return true;
    }
  }
  return false;
}

// Keep short steps even for a whole-turn simulation. Test the swept beam
// against nearby hulls; prefer starboard when both headings are clear.
bool Steer(const Save& s, Vec& position, Vec goal, int model, float& budget) {
  const auto radius = Vessel(model).width / 2;
  const int draft = Draft(model);
  while (budget > 0) {
    const float distance = Length(goal - position);
    if (distance == 0) {
      return true;
    }
    const float step = std::min({8.f, distance, budget});
    const Vec forward = Normalized(goal - position);
    Vec side{-forward.y, forward.x};
    struct Contact {
      Vec offset;
      float clearance;
    };
    std::vector<Contact> nearby;
    auto consider = [&](const Vec& point, int type) {
      if (&point == &position || Length(point - position) > 140) {
        return;
      }
      nearby.push_back({point - position, radius + Vessel(type).width / 2 + 3});
    };
    for (const auto& other : s.ports) {
      if (other.hull && other.model && other.phase != "distress") {
        consider(other.position, other.model);
      }
    }
    for (const auto& coast : s.coasts) {
      const auto& fleet = coast.fleet;
      for (const CoastalShip* ship :
           {static_cast<const CoastalShip*>(&fleet), &fleet.second}) {
        if (ship->destination >= 0 && !ship->lost) {
          consider(ship->position, 1);
        }
      }
    }
    // Pass on the clear side rather than oscillating across the bow of
    // a crossing ship. Head-on ships both prefer their own starboard.
    float nearest = 100;
    for (const auto& [offset, clearance] : nearby) {
      const auto along = offset.x * forward.x + offset.y * forward.y;
      const auto lateral = offset.y * forward.x - offset.x * forward.y;
      if (along > 0 && along < nearest && std::abs(lateral) < clearance) {
        nearest = along;
        side = Vec{-forward.y, forward.x} * (lateral > 1 ? -1.f : 1.f);
      }
    }
    bool moved = false;
    // On the last few metres yield instead of swinging broadside twice
    // around a vessel that is already clearing the waypoint.
    const int headings = distance < 60 ? 8 : 10;
    for (int i = 0; i <= headings; ++i) {
      const float angle = (i % 2 ? 1 : -1) * ((i + 1) / 2) * .26179939f;
      const Vec heading = forward * std::cos(angle) + side * std::sin(angle);
      const Vec next =
          !i && step == distance ? goal : position + heading * step;
      bool blocked = false;
      for (const auto& [offset, clearance] : nearby) {
        const float along = offset.x * heading.x + offset.y * heading.y;
        if (along <= 0) {
          continue;
        }
        const float look = std::min({along, distance, 48.f});
        if (Length(offset - heading * look) < clearance) {
          blocked = true;
          break;
        }
      }
      if (blocked ||
          (i && (distance < step + 1 || Length(goal - next) >= distance ||
                 !ClearLeg(s, position, next, radius, draft) ||
                 !ClearLeg(s, next, goal, radius, draft)))) {
        continue;
      }
      position = next;
      budget -= step;
      if (!i && step == distance) {
        return true;
      }
      moved = true;
      break;
    }
    if (!moved) {
      break;
    }
  }
  return false;
}

// Expeditions cover more sea per turn on shorter campaigns. Cargo lanes
// keep their contracted pace, and a climb is governed by terrain and food.
int ExpeditionPace(const Save& s, const Port& p) {
  return p.IsSurvey() || p.destination <= -7
             ? kPlanets.at(s.planet).expedition_pace
             : 1;
}
void Sail(Save& s, Port& p) {
  if (p.sail_turn == s.turn && p.stopped) {
    return;
  }
  const bool outbound = p.phase == "outbound";
  const auto& model = Vessel(p.model);
  const bool circuit = p.log.mission == Mission::kCircumnavigate;
  const Vec goal = p.course.at(p.leg);
  const bool crossing =
      p.destination == -6 && MeridianPair(s, p.position, goal);
  if (p.sail_turn != s.turn) {
    p.sail_turn = s.turn;
    p.stopped = true;
    p.sailed = p.allowance = 0;
    // Keep the time already spent at sea in reserve for the return leg.
    if (p.IsSurvey() && outbound &&
        ((p.water_turns <= WaterTurns(p.model) / 2 &&
          !(circuit && p.soundings >= 2)) ||
         p.rations <= (p.log.rescue ? 5 : 1))) {
      TurnSurveyHome(s, p, "Survey cut short to conserve water and food");
      return;
    }
    for (int id :
         {p.captain, p.sailor, p.specialist, p.log.settler, p.log.survivor}) {
      if (id >= 0 && Mariner(s, id)->state != "active") {
        Wreck(s, p);
        return;
      }
    }
    if (p.IsSurvey() && p.hull <= 50 &&
        p.spares > (outbound ? (p.log.rescue ? 2 : CampTimber(s, p.destination))
                             : 0) &&
        (p.model == 14 || Proficiency(*GetCitizen(s, p.captain), "shipyard"))) {
      --p.spares;
      p.hull += 10;
      RecordHistory(s, "shipyard", "Survey repairs · one timber used", p.city,
                    p.captain);
    }
    if (outbound && p.contract.client >= 0 && p.cargo && !p.contract.departed &&
        !ContractOpen(s, p)) {
      SettleCarrier(s, p, false);
      p.phase = "return";
      --p.leg;
      return;
    }
    const Vec heading = crossing ? Vec{outbound ? 1.f : -1.f, 0}
                                 : Normalized(goal - p.position);
    // Storm fronts travel east; current is fixed by latitude, wind by day.
    const int x = std::floor(p.position.x / 3000);
    const int y = std::floor(p.position.y / 3000);
    const auto weather =
        ObjectId(x - int(s.turn % 12000) / 3, y, s.seed + s.turn / 12);
    const bool beacon =
        std::any_of(s.ports.begin(), s.ports.end(), [&](const Port& dock) {
          return HasAnnex(dock, kLighthouse) &&
                 Length(dock.dock - p.position) <= 900;
        });
    const bool storm = weather % 23 == 0 && !beacon;
    const float wind = (int(weather % 9) - 4) * .06f;
    const auto sea = OceanConditions(p.position, s.seed, s.turn);
    const float current = (y % 2 == 0 ? .14f : -.14f) + sea.current;
    const float speed = std::clamp(
        model.speed * (1 + wind * heading.y + current * heading.x), .65f, 3.f);
    if (!crossing &&
        !ClearLeg(s, p.position, goal, model.width / 2, Draft(p.model))) {
      return;
    }
    p.storm = storm;
    if (storm) {
      if (p.IsSurvey() || p.log.mission != Mission::kChart) {
        ++p.log.storms;
      }
      const int protection =
          p.IsSurvey() && ResearchBranchKnown(s, "meteorology") ? 2 : 0;
      const int ice_belt =
          p.model == 14 && p.position.y < kPolarLatitude ? 3 : 0;
      const int rigging = p.destination <= -7 && s.coasts[1].manual ? 1 : 0;
      p.hull -=
          std::max(1, 10 - Proficiency(*Mariner(s, p.captain), "captain") -
                          protection - ice_belt - rigging);
    }
    if (p.rations == 0 || (p.IsSurvey() && !p.water_turns)) {
      p.hull -= p.model == 13                                               ? 1
                : p.IsSurvey() && ResearchBranchKnown(s, "marine_medicine") ? 2
                                                                            : 5;
    }
    if (p.water_turns) {
      --p.water_turns;
    }
    if (p.hull <= 0) {
      Wreck(s, p);
      return;
    }
    if (p.IsSurvey() && storm && p.hull <= 15 &&
        p.log.mission != Mission::kRescue && p.position.y < -22500) {
      if (outbound) {
        --p.leg;
      }
      p.phase = "distress";
      p.log.distress = 240;
      RecordHistory(s, "exploration",
                    ShipName(s, p) + " lost contact · last signal " +
                        std::to_string(int(p.position.x)) + ", " +
                        std::to_string(int(p.position.y)),
                    p.city, p.captain);
      return;
    }
    const int ration_period =
        p.IsSurvey() && ResearchBranchKnown(s, "preservation") ? 8 : 6;
    if (s.turn % ration_period == 0 && p.rations) {
      --p.rations;
    }
    const float fraction = float(ShipLoad(p)) / ShipCapacity(p);
    p.allowance = (storm ? 96.f : 300 * speed) * (1 - .10f * fraction) *
                  ExpeditionPace(s, p);
    if (sea.fog && !(p.destination <= -7 &&
                     s.coasts.at(-p.destination - 7).treaty_until > s.turn)) {
      p.allowance *= p.destination <= -7 && s.coasts[2].manual ? .9f : .8f;
    }
    if (sea.ice && p.model != 14) {
      p.allowance *= p.destination <= -7 && s.coasts[0].manual ? .75f : .6f;
    }
    if (sea.night && !beacon && p.destination <= -7 &&
        s.coasts.at(-p.destination - 7).trust < 3 &&
        !Proficiency(*Mariner(s, p.captain), "navigator")) {
      p.allowance *= .9f;
    }
    p.stopped = false;
  }
  // Spend only the portion unlocked by resolved simulation steps. A port
  // call ends sailing for this turn even when distance remains.
  const float progress =
      float(kStrategyTurnSteps + 1 - s.turn_steps) / kStrategyTurnSteps;
  float remaining = p.allowance * progress - p.sailed;
  while (remaining > 0) {
    if (outbound && p.destination >= 0 && p.leg > 0 &&
        (p.leg + 1 == int(p.course.size()) || p.leg == p.contract.pickup ||
         p.leg == p.freight.pickup) &&
        !ApproachHarbor(s, p)) {
      p.sailed = p.allowance * progress;
      return;
    }
    const auto waypoint = p.course.at(p.leg);
    // Both chart edges represent the same meridian. Switch coordinates
    // only at the exact boundary, in either direction (including recall).
    if (p.destination == -6 && MeridianPair(s, p.position, waypoint)) {
      p.position = waypoint;
      p.consignment = waypoint;
      Crew(s, p, waypoint);
      LogPosition(p);
    }
    if (!ClearLeg(s, p.position, waypoint, model.width / 2, Draft(p.model))) {
      return;
    }
    const auto before = p.position;
    const bool reached = Steer(s, p.position, waypoint, p.model, remaining);
    p.sailed = p.allowance * progress - (reached ? remaining : 0);
    if (Length(p.position - before) > 0) {
      ReleaseAdvance(s, p);
    }
    p.consignment = p.position;
    Crew(s, p, p.position);
    if (p.IsSurvey() || p.log.mission != Mission::kChart) {
      LogPosition(p);
    }
    if (p.contract.client < 0) {
      const float survey_bonus =
          p.IsSurvey() && ResearchBranchKnown(s, "cartography") ? .2f : 0;
      const float mapping =
          p.model == 12
              ? .05f * Proficiency(*GetCitizen(s, p.specialist), "cartographer")
              : 0;
      Chart(s, p.position, model.view * (1 + survey_bonus + mapping), p);
    }
    if (!reached) {
      return;
    }
    const auto& job = p.contract;
    if (p.IsSurvey() && outbound &&
        std::binary_search(p.stations.begin(), p.stations.end(), p.leg)) {
      // Include exact equator entry and closure even if the last sample
      // fell within the ordinary 800-unit decimation interval.
      if (circuit && p.log.track.size() < 512 &&
          (p.log.track.empty() ||
           Length(p.log.track.back() - p.position) > 0)) {
        p.log.track.push_back(p.position);
      }
      RecordHistory(s, "exploration",
                    "Sounding " + std::to_string(int(p.position.x)) + ", " +
                        std::to_string(int(p.position.y)) + " · " +
                        std::to_string(ChartDepth(p.position, s.seed)) + " m" +
                        (ResearchBranchKnown(s, "oceanography")
                             ? (int(std::floor(p.position.y / 3000)) % 2 == 0
                                    ? " · east current"
                                    : " · west current")
                             : ""),
                    p.city, p.captain);
      Practice(s, p.captain, "navigator");
      ++p.soundings;
      if (p.log.mission == Mission::kRescue) {
        for (auto& wreck : s.wrecks) {
          if (wreck.ship_id != p.log.rescue || !wreck.log.raft_turns ||
              Length(wreck.position - p.position) >= 2 || p.rations <= 4) {
            continue;
          }
          wreck.log.raft_turns = 0;
          p.log.survivor = wreck.captain;
          Place(s, p.log.survivor, p.position);
          p.rations -= 4;
          ++p.log.observations;
          CreditDeed(s, p.captain, "Survivor recovered", 5);
          RecordHistory(s, "exploration",
                        ShipName(s, p) + " rescued " +
                            ResidentName(s, wreck.captain) + " from " +
                            ShipName(s, wreck),
                        p.city, p.captain);
          break;
        }
        for (auto& stranded : s.ports) {
          if (stranded.ship_id == p.log.rescue &&
              stranded.phase == "distress" &&
              Length(stranded.position - p.position) < 2 && p.spares >= 2 &&
              p.rations > 4) {
            stranded.hull += 20;
            stranded.rations += 4;
            stranded.phase = "return";
            stranded.log.distress = 0;
            // A later berth in the same tick must not sail immediately.
            stranded.sail_turn = s.turn;
            stranded.stopped = true;
            stranded.sailed = stranded.allowance = 0;
            p.rations -= 4;
            p.spares -= 2;
            ++p.log.observations;
            CreditDeed(s, p.captain, "Rescue at sea", 5);
            RecordHistory(s, "exploration",
                          ShipName(s, p) + " restored contact with " +
                              ShipName(s, stranded),
                          p.city, p.captain);
          }
        }
      }
      if (p.specialist >= 0 && p.log.mission != Mission::kAscent) {
        Practice(s, p.specialist, SurveySpecialty(p.model));
        if (p.model == 15) {
          RecordHistory(
              s, "exploration",
              "Habitat survey · " +
                  std::string(BiomeName(BiomeAt(p.position, s.seed))) + " · " +
                  std::to_string(int(p.position.x)) + ", " +
                  std::to_string(int(p.position.y)),
              p.city, p.specialist);
        }
      }
      if (p.leg + 1 < int(p.course.size())) {
        ++p.leg;
        p.stopped = true;
        return;
      }
    }
    if (p.freight.rounds && p.leg == p.freight.pickup) {
      p.stopped = true;
      if (outbound) {
        p.phase = "collect";
        p.consignment = FreightDepot(p.freight.terms.source);
      } else if (p.cargo) {
        p.phase = "handoff";
      } else {
        --p.leg;
      }
      return;
    }
    if (job.pickup && p.leg == job.pickup) {
      p.stopped = true;
      auto& shed = FindPort(s, job.client, job.berth)->works;
      if (outbound) {
        if (!ContractOpen(s, p)) {
          SettleCarrier(s, p, false);
          p.phase = "return";
          --p.leg;
          return;
        }
        shed.stored -= job.quantity;
        p.cargo = job.quantity;
      } else if (p.cargo) {
        shed.stored += p.cargo;
        p.cargo = 0;
      }
      p.leg += outbound ? 1 : -1;
      return;
    }
    if (p.leg == 0 || p.leg + 1 == int(p.course.size())) {
      p.stopped = true;
      break;
    }
    p.leg += outbound ? 1 : -1;
    if (remaining <= 0) {
      return;
    }
  }
  if (p.leg == 0) {
    p.storm = false;
    p.phase = "ashore";
    p.leg = 0;
  } else if (p.leg + 1 == int(p.course.size()) && outbound) {
    p.storm = false;
    p.phase = "unloading";
    p.leg = 0;
    if (p.freight.rounds) {
      p.phase = "handoff";
    } else if (p.log.mission == Mission::kFish) {
      p.log.catch_count = HaulNets(s, p.position, ShipCapacity(p));
      if (p.log.catch_count) {
        Discover(s, "Fishing ground", p.position, p.city, p.captain);
      }
      RecordHistory(
          s, "shipping",
          "Nets hauled · " + std::to_string(p.log.catch_count) + " fish aboard",
          p.city, p.captain);
    } else if (p.destination >= 0 && !p.cargo) {
      p.phase = "landing";
      Chart(s, Settlements()[p.destination].pos, 500, p);
      RecordHistory(s, "exploration",
                    "Made landfall at " + Settlements()[p.destination].name,
                    p.destination, p.captain);
    } else if (p.destination <= -7) {
      p.phase = "shore party";
      RecordHistory(s, "exploration",
                    "Northern coast sighted · " + Vessel(p.model).name + " #" +
                        std::to_string(p.ship_id),
                    p.city, p.captain);
    } else if (p.destination == -6) {
      if (p.log.mission == Mission::kCircumnavigate) {
        p.phase = "return";
        p.leg = p.stations.front() - 1;
        RecordHistory(s, "exploration",
                      "All longitudes crossed · returning to port", p.city,
                      p.captain);
        return;
      }
      RecordCircuit(s, p);
      RecordHistory(s, "exploration",
                    "Survey complete · returning along charted route", p.city,
                    p.captain);
    } else if (p.destination < 0) {
      const Vec island{(-p.destination - 3) * 6000.f, -18000};
      RecordHistory(
          s, "exploration",
          "Outer islands: " + std::string(BiomeName(BiomeAt(island, s.seed))),
          p.city, p.captain);
    }
  }
}
bool CanStore(const Port& p, int good, int amount) {
  const auto& w = p.works;
  return amount > 0 && !p.construction && w.trip.empty() &&
         (!w.stored || w.good == good) &&
         amount <= PierCapacity(p) / FreightWeight(good) - w.stored;
}
float ServiceSpeed(const Port& p) {
  return p.works.level ? 540.f : 360.f;
}
void ResolveCart(Save& s, Port& p) {
  auto& w = p.works;
  if (w.trip.empty()) {
    return;
  }
  auto* worker = GetCitizen(s, w.worker);
  if (!worker || worker->state != "active") {
    const auto* relief = AtYard(s, p.city, "docker");
    if (!relief) {
      return;
    }
    w.worker = relief->npc;
    w.home = relief->position;
    worker = GetCitizen(s, w.worker);
  }
  const float speed = ServiceSpeed(p);
  auto position = worker->position;
  if (Length(position - w.cart) > 1) {
    MoveToward(position, w.cart, speed);
    Place(s, w.worker, position);
    return;
  }
  const bool outbound = w.trip == "send" || w.trip == "fetch";
  const auto goal = outbound           ? p.dock
                    : w.trip == "home" ? w.home
                                       : FreightDepot(p.city);
  const bool arrived = MoveToward(w.cart, goal, speed);
  Place(s, w.worker, w.cart);
  if (!arrived) {
    return;
  }
  if (w.trip == "home") {
    Practice(s, w.worker, "docker");
    w.worker = -1;
    w.trip.clear();
    return;
  }
  if (w.trip == "fetch") {
    w.load = w.stored;
    w.stored = 0;
    w.trip = "receive";
    return;
  }
  if (w.trip == "return") {
    w.trip = "home";
    return;
  }
  if (outbound) {
    w.stored += w.load;
  } else {
    auto& stock = s.stocks[p.city][w.good];
    if (stock > 1000000 - w.load) {
      return;
    }
    stock += w.load;
  }
  RecordHistory(
      s, "shipping",
      std::string(outbound ? "Stored at pier: " : "Received at depot: ") +
          std::to_string(w.load) + " " + GoodName(w.good),
      p.city, w.worker);
  w.load = 0;
  w.trip = outbound ? "return" : "home";
}
bool CanExport(const Save& s, int city, int good, int amount, int fish) {
  const auto& office = s.cabinets[city];
  const auto& stock = s.stocks[city];
  if (office.protected_good == good ||
      stock[good] - amount < office.rules.targets[good] ||
      stock[4] - fish - (good == 4 ? amount : 0) < office.rules.targets[4]) {
    return false;
  }
  return (!fish && good != 4 && good != 2) ||
         stock[4] + stock[2] - fish - ((good == 2 || good == 4) ? amount : 0) >=
             std::max(office.reserve, 1) * FoodDemand(CityPopulation(s, city));
}
bool OpenMarket(const Save& s, int city) {
  const auto* pier = Harbor(s, city);
  return pier && !pier->construction && !OwnsCity(s, city) &&
         s.relations[city].discovered &&
         s.relations[city].treaty != Treaty::kSuspended;
}
bool TradeAccess(const Save& s, const FreightNotice& t) {
  return OpenMarket(s, t.source) && OpenMarket(s, t.buyer) &&
         s.owners[t.source] == t.source_owner &&
         s.owners[t.buyer] == t.buyer_owner;
}
bool HasLot(const Save& s, int from, int to, const FreightLot& lot) {
  return !lot.quantity || (s.cabinets[from].allow_exports &&
                           CanExport(s, from, lot.good, lot.quantity, 0) &&
                           s.stocks[from][lot.good] - s.stocks[to][lot.good] >=
                               2 * lot.quantity);
}
bool CanFund(const Save& s, const FreightNotice& t) {
  return TradeAccess(s, t) && HasLot(s, t.source, t.buyer, t.outward) &&
         HasLot(s, t.buyer, t.source, t.back) &&
         s.treasury[t.buyer] >= Bill(t.outward) + 10 &&
         (!t.back.quantity || s.treasury[t.source] >= Bill(t.back) + 10);
}
void FundFreight(Save& s, Port& p) {
  auto& job = p.freight;
  const auto& t = job.terms;
  job.returning = false;
  job.due = 0;
  job.departed = false;
  job.escrow = Bill(t.outward) + Bill(t.back);
  s.treasury[t.buyer] -= Bill(t.outward);
  s.treasury[t.source] -= Bill(t.back);
  p.good = t.outward.good;
}
void ResolveFreight(Save& s, Port& p) {
  auto& job = p.freight;
  const auto& t = job.terms;
  const auto& lot = CurrentLoad(job);
  const int from = job.returning ? t.buyer : t.source;
  const int to = job.returning ? t.source : t.buyer;
  if (p.phase == "collect") {
    if (!p.cargo) {
      if (!TradeAccess(s, t) || !HasLot(s, from, to, lot)) {
        CancelFreight(s, p);
        RecordHistory(s, "shipping",
                      "Freight cancelled before pickup · deposits released",
                      p.city, p.captain);
        p.consignment = p.position;
        p.phase = "return";
        p.leg = job.returning ? int(p.course.size()) - 2 : job.pickup - 1;
        return;
      }
      s.stocks[from][lot.good] -= lot.quantity;
      p.cargo = lot.quantity;
      p.good = lot.good;
      job.due = s.turn + lot.transit_turns;
    }
    if (MoveToward(p.consignment, p.position, ServiceSpeed(*Harbor(s, from)))) {
      p.phase = job.returning ? "return" : "outbound";
      p.leg = job.returning ? int(p.course.size()) - 2 : job.pickup + 1;
    }
    return;
  }
  // Signed lots already in transit have safe conduct for depot handoff.
  // New pickups, including the backhaul, always recheck diplomatic access.
  auto& stock = s.stocks[to][lot.good];
  if (stock > 1000000 - p.cargo || !MoveToward(p.consignment, FreightDepot(to),
                                               ServiceSpeed(*Harbor(s, to)))) {
    return;
  }
  stock += p.cargo;
  p.cargo = 0;
  const bool late = s.turn > job.due;
  const int earned = lot.fee - FreightAdvance(lot.fee, job.advance_percent);
  s.coins += earned;
  job.escrow -= earned;
  job.departed = false;
  job.due = 0;
  RateFreight(s, late ? -2 : 1);
  RecordHistory(
      s, "shipping",
      std::string(late ? "Late delivery · " : "Freight delivered · ") +
          std::to_string(lot.quantity) + " " + GoodName(lot.good) +
          " · balance paid " + std::to_string(earned) + " gold",
      to, p.captain);
  if (!job.returning && t.back.quantity) {
    job.returning = true;
    p.phase = "collect";
    return;
  }
  p.phase = "return";
  p.leg = job.returning ? job.pickup - 1 : int(p.course.size()) - 2;
  p.consignment = p.position;
}
bool RepeatFreight(Save& s, Port& p) {
  auto& job = p.freight;
  if (job.rounds <= 1) {
    return false;
  }
  // Drop the previous round's guest reservations before sailing again.
  const auto source = Harbor(s, job.terms.source)->dock;
  auto route = Course(s, p.dock, source, p.model);
  const auto onward =
      Course(s, source, Harbor(s, p.destination)->dock, p.model);
  if (route.size() < 2 || onward.size() < 2 ||
      route.size() + onward.size() > 3003) {
    return false;
  }
  const int pickup = int(route.size()) - 1;
  route.insert(route.end(), onward.begin() + 1, onward.end());
  int fish = 2 + int(route.size()) / 3;
  // A second island crossing exposes the captain to two more storm legs.
  if (p.hull < 60 || !CanFund(s, job.terms) ||
      !CanExport(s, p.city, 4, 0, fish) ||
      !Attending(s, *GetCitizen(s, p.captain)) ||
      (p.sailor >= 0 && !Attending(s, *GetCitizen(s, p.sailor)))) {
    RecordHistory(s, "shipping",
                  "Freight agreement ended · check markets, crew and supplies",
                  p.city, p.captain);
    return false;
  }
  --job.rounds;
  job.pickup = pickup;
  p.course = std::move(route);
  FundFreight(s, p);
  s.stocks[p.city][4] -= fish;
  p.rations = fish;
  p.phase = "loading";
  p.consignment = FreightDepot(p.city);
  return true;
}
bool RepeatSupplies(Save& s, Port& p, int trips) {
  const auto& coast = s.coasts.at(-p.destination - 7);
  const int passage = 2 + int(p.course.size()) / 3;
  if (p.hull < 60 || !OwnsCity(s, p.city) || coast.settlers.empty() ||
      coast.building || coast.food > 490 ||
      !ResearchBranchKnown(s, "astronomy") ||
      !Attending(s, *GetCitizen(s, p.captain)) ||
      (p.sailor >= 0 && !Attending(s, *GetCitizen(s, p.sailor))) ||
      !CanExport(s, p.city, 4, 10, passage) ||
      std::any_of(s.ports.begin(), s.ports.end(), [&](const auto& other) {
        return other.destination == p.destination &&
               (other.log.kit || other.log.pickup >= 0);
      })) {
    RecordHistory(s, "shipping",
                  "Colony line stopped: check crew, reserves, hull and landing",
                  p.city, p.captain);
    return false;
  }
  s.stocks[p.city][4] -= 10 + passage;
  p.rations = passage;
  p.log = {.mission = Mission::kColony,
           .departure = s.turn,
           .track = {p.dock},
           .kit = true,
           .supply_trips = trips - 1};
  p.consignment = FreightDepot(p.city);
  p.phase = "loading";
  return true;
}
bool RepeatLine(Save& s, Port& p) {
  if (p.line.trips <= 1 || p.hull < 30 || !OwnsCity(s, p.destination)) {
    return false;
  }
  const auto* destination = Harbor(s, p.destination);
  if (!destination || destination->construction ||
      !Attending(s, *GetCitizen(s, p.captain)) ||
      (p.sailor >= 0 && !Attending(s, *GetCitizen(s, p.sailor)))) {
    return false;
  }
  auto route = Course(s, p.dock, destination->dock, p.model);
  if (route.size() < 2 || route.size() > 3002) {
    return false;
  }
  const int fish = 2 + int(route.size()) / 3;
  if (!CanExport(s, p.city, p.line.good, p.line.amount, fish)) {
    return false;
  }
  --p.line.trips;
  p.course = std::move(route);
  p.good = p.line.good;
  p.cargo = p.line.amount;
  p.rations = fish;
  s.stocks[p.city][p.good] -= p.cargo;
  s.stocks[p.city][4] -= fish;
  p.phase = "loading";
  p.consignment = FreightDepot(p.city);
  return true;
}
void Resolve(Save& s, Port& p) {
  const bool hired = p.contract.client >= 0;
  if (!OwnsCity(s, p.city) && !hired) {
    return;
  }
  if (hired && p.contract.preparation) {
    const auto* skipper = Mariner(s, p.captain);
    if (!skipper || skipper->state != "active") {
      Wreck(s, p);
      return;
    }
    if (!Attending(s, *skipper)) {
      return;
    }
    if (!--p.contract.preparation) {
      p.hull = 100;
      if (!p.launched) {
        p.launched = s.turn + 1;
      }
      Practice(s, p.captain, "shipyard");
    }
    return;
  }
  ResolveCart(s, p);
  auto& works = p.works;
  if (works.repair_turns) {
    auto* worker = GetCitizen(s, works.repairer);
    if (!worker || worker->state != "active") {
      const auto* replacement = AtYard(s, p.city, "shipyard");
      works.repairer = replacement ? replacement->npc : -1;
    }
    if (works.repairer >= 0 && Attending(s, *GetCitizen(s, works.repairer)) &&
        !--works.repair_turns) {
      works.reserve.hull = 100;
      Practice(s, works.repairer, "shipyard");
      RecordHistory(s, "shipyard", "Reserve hull repaired", p.city,
                    works.repairer);
      works.repairer = -1;
    }
  }
  if (p.sail_turn == s.turn && p.stopped) {
    return;
  }
  if (p.construction) {
    const auto* builder = GetCitizen(s, p.builder);
    if (!builder || builder->state != "active") {
      builder = AtYard(s, p.city, "shipyard");
      if (builder) {
        p.builder = builder->npc;
      }
    }
    if (!builder || !Attending(s, *builder)) {
      return;
    }
    if (--p.construction == 0) {
      Practice(s, p.builder, "shipyard");
      p.builder = -1;
      p.position = p.dock;
      Chart(s, p.dock, 300, p);
      auto& w = p.works;
      if (w.building >= 0) {
        const auto annex = static_cast<Annex>(w.building);
        w.annexes |= 1 << w.building;
        w.building = -1;
        RecordHistory(s, "shipyard",
                      std::string(AnnexPlan(annex).name) + " opened", p.city);
        return;
      }
      if (w.rotating) {
        std::swap(w.reserve, w.inner);
        w.rotating = false;
        return;
      }
      if (p.fitting) {
        p.fitting = false;
        p.merchant = true;
        RecordHistory(s, "shipyard", "Merchant hold fitted", p.city);
        return;
      }
      if (w.upgrading) {
        const auto plan = NextPierPlan(p);
        ++w.level;
        w.upgrading = false;
        RecordHistory(s, "shipyard", std::string(plan.name) + " completed",
                      p.city);
        return;
      }
      if (w.exchanging) {
        auto& r = w.reserve;
        std::swap(p.model, r.model);
        std::swap(p.ship_id, r.ship_id);
        std::swap(p.hull, r.hull);
        std::swap(p.launched, r.launched);
        std::swap(p.voyages, r.voyages);
        std::swap(p.merchant, r.merchant);
        w.exchanging = false;
        RecordHistory(s, "shipyard",
                      p.model ? "Reserve ship launched" : "Ship laid up",
                      p.city);
        return;
      }
      if (p.model) {
        if (!p.hull) {
          p.launched = s.turn + 1;
        }
        p.hull = 100;
      }
      RecordHistory(s, "shipyard",
                    p.model ? "Ship ready for service" : "Pier completed",
                    p.city);
    }
    return;
  }
  if (p.phase == "berth") {
    return;
  }
  for (int id :
       {p.captain, p.sailor, p.specialist, p.log.settler, p.log.survivor}) {
    if (id >= 0 && Mariner(s, id)->state != "active") {
      Wreck(s, p);
      return;
    }
  }
  if (p.phase == "distress") {
    return;
  }
  if (p.phase == "inland" || p.phase == "back to camp") {
    const int region = -p.destination - 7;
    const auto camp = s.survey_camps.at(region);
    auto pos = GetCitizen(s, p.captain)->position;
    const bool inland = p.phase == "inland";
    // Retrace the same straight transect. Sample more finely than one
    // walking turn so the party cannot skip across a narrow inlet.
    const bool climb = p.log.mission == Mission::kAscent;
    const bool field = climb || p.log.mission == Mission::kProspect ||
                       p.log.mission == Mission::kNature;
    const Vec site = climb ? ClimbTarget(s, p)
                     : p.log.mission == Mission::kProspect
                         ? camp + Vec{-720, -2100}
                         : camp + Vec{450, -1320};
    const Vec goal =
        inland ? (field ? site : Vec{camp.x + 1100, -35550}) : camp;
    // Both legs of a mountain trip use the same walking scale. The
    // descent reserve below assumes ten 12-unit steps per turn.
    int steps = climb ? 10 : 10 * ExpeditionPace(s, p);
    if (climb) {
      auto& book = p.log;
      const auto* leader = GetCitizen(s, p.specialist);
      const int level = Proficiency(*leader, "climber");
      if (book.field_turns % 6 == 0 && book.field_food) {
        --book.field_food;
      }
      ++book.field_turns;
      if (inland) {
        const int descent = int(std::ceil(Length(pos - camp) / 120.f)) + 2;
        const int remaining_meals =
            book.field_food * 6 + (6 - (book.field_turns - 1) % 6);
        if (remaining_meals <= descent + 1 || leader->health < 40) {
          book.acclimatization = 0;
          p.phase = "back to camp";
          RecordHistory(s, "exploration",
                        "Summit attempt abandoned · reserve for descent",
                        p.city, p.specialist);
          return;
        }
        if (book.acclimatization) {
          --book.acclimatization;
          return;
        }
        if (ClimbingStorm(s, region, level)) {
          if (s.turn % 3 == 0) {
            ++book.storms;
          }
          return;
        }
        const auto party = ShoreTeam(s, p);
        const auto pitch = MountainPitch(
            party.peak, std::min(party.stage, PitchCount(party.peak) - 1), 0);
        steps = std::min(10, 8 + level - pitch.difficulty / 2);
        if (OceanConditions(pos, s.seed, s.turn).night) {
          steps -= 2;
        }
      }
    }
    const float halfway = Length(site - camp) * .5f;
    const bool below_pass = climb && inland && Length(pos - camp) < halfway;
    for (int i = 0; i < steps; ++i) {
      auto next = pos;
      const bool reached = MoveToward(next, goal, 12);
      const auto terrain = TerrainAt(next, s.seed);
      if (inland &&
          (terrain == Terrain::kShallow || terrain == Terrain::kDeep)) {
        if (!field && next.y < -34000 && !s.freshwater[region].y) {
          s.freshwater[region] = next;
          Discover(s, "Fresh water", next, p.city, p.captain);
          ++p.log.observations;
          CreditDeed(s, p.captain, "Freshwater survey", 2);
          RecordHistory(s, "exploration",
                        ResidentName(s, p.captain) + " found fresh water at " +
                            std::to_string(int(next.x)) + ", " +
                            std::to_string(int(next.y)),
                        p.city, p.captain);
        }
        p.phase = "back to camp";
        break;
      }
      pos = next;
      if (reached) {
        if (inland && field) {
          if (climb) {
            Place(s, p.specialist, pos);
            Place(s, p.captain, pos);
            Practice(s, p.specialist, "climber");
            Chart(s, pos, 1400, p);
          }
          VisitCoast(s, p);
          if (p.log.mission == Mission::kProspect &&
              s.coasts[region].summit.y) {
            Chart(s, s.coasts[region].summit, 180, p);
          }
        }
        if (!inland && climb && p.log.summit_reached) {
          const auto peak = MountainAt(s, site);
          const int first = p.log.ridge_target.y
                                ? s.alpine.records.at(peak.seed).first
                                : s.coasts[region].first_climber;
          if (first == p.specialist &&
              s.alpine.bases
                  .try_emplace(peak.seed, BaseCamp{peak,
                                                   camp,
                                                   0,
                                                   s.turn + 1,
                                                   {p.specialist, p.captain},
                                                   true})
                  .second) {
            RecordHistory(s, "exploration", "Established coastal mountain base",
                          p.city, p.specialist);
          }
        }
        p.phase = inland ? "back to camp" : "embarking";
        break;
      }
    }
    if (below_pass && p.phase == "inland" && Length(pos - camp) >= halfway) {
      const int height = SummitHeight(s, site);
      if (height >= 3000) {
        p.log.acclimatization = 1 + (height >= 4000) + (height >= 4500);
      }
    }
    Place(s, p.captain, pos);
    if (p.specialist >= 0) {
      Place(s, p.specialist, pos);
    }
    Chart(s, pos, 360, p);
    if (p.log.track.size() < 512 &&
        (p.log.track.empty() || Length(p.log.track.back() - pos) >= 240)) {
      p.log.track.push_back(pos);
    }
    return;
  }
  if (p.phase == "shore party" || p.phase == "embarking") {
    const int region = -p.destination - 7;
    const bool landing = p.phase == "shore party";
    const auto camp = NorthernCamp(s.seed, region);
    auto pos = GetCitizen(s, p.captain)->position;
    const bool arrived = MoveToward(pos, landing ? camp : p.position, 120);
    Place(s, p.captain, pos);
    if (p.log.settler >= 0) {
      Place(s, p.log.settler, pos);
      for (int id : p.log.companions) {
        if (id >= 0) {
          Place(s, id, pos);
        }
      }
    }
    if (p.specialist >= 0) {
      Place(s, p.specialist, pos);
    }
    Chart(s, pos, 520, p);
    if (!arrived) {
      return;
    }
    if (!landing) {
      p.phase = "return";
      p.leg = int(p.course.size()) - 2;
      return;
    }
    if (p.log.mission == Mission::kAscent) {
      p.phase = "inland";
      RecordHistory(s, "exploration",
                    ResidentName(s, p.specialist) + " leads the ascent of " +
                        (p.log.ridge_target.y ? "the atlas ridge"
                                              : FeatureName(s, region, 2)),
                    p.city, p.specialist);
      return;
    }
    if (p.log.mission == Mission::kProspect ||
        p.log.mission == Mission::kNature) {
      if (p.rations >= 4) {
        p.rations -= 3;
        p.phase = "inland";
      } else {
        p.phase = "embarking";
        RecordHistory(s, "exploration",
                      "Field party turned back · short of fish", p.city,
                      p.captain);
      }
      return;
    }
    VisitCoast(s, p);
    if (p.log.mission == Mission::kContact && s.coasts[region].trust >= 2) {
      Chart(s, camp, 2200, p);
    }
    if (!p.IsSurvey()) {
      p.phase = "embarking";
      return;
    }
    if (s.discoverers.at(region) < 0) {
      s.discoverers[region] = p.captain;
      Discover(s, "Landfall: " + FeatureName(s, region, 0), camp, p.city,
               p.captain);
      ++p.log.observations;
      CreditDeed(s, p.captain, "First northern landfall", 5);
      RecordHistory(
          s, "exploration",
          ResidentName(s, p.captain) + " made first landfall in region " +
              std::to_string(region + 1) + " aboard " + Vessel(p.model).name +
              " #" + std::to_string(p.ship_id) + " · " +
              BiomeName(BiomeAt(camp, s.seed)),
          p.city, p.captain);
    }
    if (!s.survey_camps[region].y && p.spares >= 2 && p.rations >= 2) {
      p.spares -= 2;
      --p.rations;
      s.survey_camps[region] = camp;
      RecordHistory(s, "exploration",
                    "Survey camp established at " +
                        std::to_string(int(camp.x)) + ", " +
                        std::to_string(int(camp.y)),
                    p.city, p.captain);
    }
    if (s.survey_camps[region].y && !s.freshwater[region].y && p.rations >= 5) {
      p.rations -= 3;
      p.phase = "inland";
      RecordHistory(s, "exploration",
                    "Inland freshwater search · three fish packed", p.city,
                    p.captain);
    } else {
      p.phase = "embarking";
    }
    return;
  }
  if (p.phase == "collect" || p.phase == "handoff") {
    ResolveFreight(s, p);
    return;
  }
  if (p.phase == "outbound" || p.phase == "return") {
    Sail(s, p);
    return;
  }
  if (p.phase == "visiting") {
    return;
  }
  if (p.phase == "landing" || p.phase == "boarding") {
    const bool landing = p.phase == "landing";
    auto position = GetCitizen(s, p.captain)->position;
    const bool arrived = MoveToward(
        position, landing ? FreightDepot(p.destination) : p.position, 180);
    Place(s, p.captain, position);
    if (arrived) {
      p.phase = landing ? "visiting" : "return";
      if (!landing) {
        p.leg = int(p.course.size()) - 2;
      }
    }
    return;
  }
  if (p.phase == "unloading") {
    // Paid cargo has safe conduct. Wait for room instead of giving the
    // seller both the imported goods and the money.
    if (hired && p.contract.departed) {
      const auto* pier = Harbor(s, p.destination);
      if (!pier || pier->construction ||
          s.stocks[p.destination][p.good] > 1000000 - p.cargo ||
          s.treasury[p.city] > 10000000 - p.contract.escrow) {
        return;
      }
    }
    if (p.destination >= 0 &&
        (hired ? p.contract.departed : OwnsCity(s, p.destination))) {
      auto& stock = s.stocks[p.destination][p.good];
      auto* dest = FindPort(s, p.destination, 0);
      if (p.works.to_store) {
        // The requesting ship retains the lot until the last lift. A busy
        // or full shed sends it back aboard, never into municipal stock.
        if (dest && !PierBooked(s, *dest) && CanStore(*dest, p.good, p.cargo)) {
          if (dest->works.level < 3 && p.leg == 0) {
            p.leg = 1;
            return;
          }
          dest->works.good = p.good;
          dest->works.stored += p.cargo;
          RecordHistory(s, "shipping",
                        "Unloaded at quay: " + std::to_string(p.cargo) + " " +
                            GoodName(p.good),
                        p.destination, p.captain);
          p.cargo = 0;
        }
      } else if (dest && !dest->construction && stock <= 1000000 - p.cargo) {
        if (!MoveToward(p.consignment, FreightDepot(p.destination),
                        ServiceSpeed(*dest))) {
          return;
        }
        stock += p.cargo;
        RecordHistory(
            s, "shipping",
            "Delivered " + std::to_string(p.cargo) + " " + GoodName(p.good),
            p.destination, p.captain);
        p.cargo = 0;
      }
    }
    if (hired) {
      SettleCarrier(s, p, p.cargo == 0);
    }
    if (p.line.trips) {
      if (p.cargo) {
        p.line = {};
      } else if (p.line.back_amount &&
                 CanExport(s, p.destination, p.line.back_good,
                           p.line.back_amount, 0)) {
        // The cart is at the receiving depot, so it can load there and
        // follow the existing recall leg back to the waiting ship.
        p.good = p.line.back_good;
        p.cargo = p.line.back_amount;
        s.stocks[p.destination][p.good] -= p.cargo;
      } else if (p.line.back_amount) {
        RecordHistory(s, "shipping", "Return load unavailable; sailing empty",
                      p.destination, p.captain);
      }
    }
    p.works.to_store = false;
    // If access or capacity changed during unloading, bring the actual
    // consignment back to the hull before casting off.
    if (p.cargo && !MoveToward(p.consignment, p.position, 360)) {
      p.phase = "recall";
      return;
    }
    p.phase = "return";
    p.leg = int(p.course.size()) - 2;
    return;
  }
  if (p.phase == "recall") {
    if (MoveToward(p.consignment, p.position, 360)) {
      p.phase = "return";
      p.leg = int(p.course.size()) - 2;
    }
    return;
  }
  const bool loading = p.phase == "loading";
  const int ticks = std::max(
      1,
      int(std::ceil(Length(p.dock - FreightDepot(p.city)) / ServiceSpeed(p))));
  p.leg = std::min(p.leg + 1, ticks);
  const float t = loading ? float(p.leg) / ticks : 1 - float(p.leg) / ticks;
  p.consignment = p.works.from_store ? p.dock
                                     : FreightDepot(p.city) +
                                           (p.dock - FreightDepot(p.city)) * t;
  Place(s, p.captain, p.captain_home + (p.dock - p.captain_home) * t);
  if (p.log.survivor >= 0) {
    Place(s, p.log.survivor, p.consignment);
  }
  if (p.log.settler >= 0) {
    Place(s, p.log.settler,
          p.log.settler_home + (p.dock - p.log.settler_home) * t);
    for (int id : p.log.companions) {
      if (id >= 0) {
        Place(s, id, p.consignment);
      }
    }
  }
  if (p.sailor >= 0) {
    Place(s, p.sailor, p.sailor_home + (p.dock - p.sailor_home) * t);
  }
  if (p.specialist >= 0) {
    Place(s, p.specialist,
          p.specialist_home + (p.dock - p.specialist_home) * t);
  }
  if (p.leg < ticks) {
    return;
  }
  if (loading) {
    if (p.IsSurvey()) {
      p.water_turns = WaterTurns(p.model);
    }
    p.works.from_store = false;
    p.phase = "outbound";
    p.leg = 1;
    return;
  }
  auto& stock = s.stocks[p.city];
  if (stock[0] > 1000000 - p.spares || stock[p.good] > 1000000 - p.cargo ||
      stock[4] > 1000000 - p.rations - p.log.catch_count - p.log.field_food -
                     (p.good == 4 ? p.cargo : 0)) {
    return;
  }
  if (p.log.mission == Mission::kManual) {
    if (stock[6] > 1000000 - p.log.iron) {
      return;
    }
    stock[6] += p.log.iron;
    if (p.log.quantity) {
      const int region = -p.destination - 7;
      s.coasts.at(region).manual = true;
      RecordHistory(s, "trade",
                    CoastManual(region) + " delivered to the port authority",
                    p.city, p.captain);
    }
  }
  if (p.log.mission == Mission::kTrade || p.log.mission == Mission::kColony) {
    auto& count = s.imports[p.city].stock.at(p.log.lot);
    if (count > 1000000 - p.log.quantity || stock[6] > 1000000 - p.log.iron) {
      return;
    }
    count += p.log.quantity;
    stock[6] += p.log.iron;
  }
  stock[p.good] += p.cargo;
  stock[0] += p.spares;
  p.spares = 0;
  p.water_turns = 0;
  if (HasAnnex(p, kChartRoom)) {
    auto& charts = p.works.charts;
    for (int i = 0; i < p.soundings; ++i) {
      const auto station = p.course.at(p.stations.at(i));
      Discover(s, "Survey station", station, p.city, p.captain);
      if (std::none_of(charts.begin(), charts.end(),
                       [&](Vec v) { return Length(v - station) < 48; })) {
        if (charts.size() == 64) {
          charts.erase(charts.begin());
        }
        charts.push_back(station);
      }
    }
  }
  stock[4] += p.log.catch_count + p.log.field_food;
  if (p.log.survivor >= 0) {
    auto* passenger = GetCitizen(s, p.log.survivor);
    passenger->workplace = 0;
    RecordHistory(s, "exploration",
                  ResidentName(s, passenger->npc) + " landed safely at " +
                      Settlements()[p.city].name,
                  p.city, passenger->npc);
  }
  p.hull = std::max(1, p.hull - 5);
  const int supplies = p.log.supply_trips;
  FinishLog(s, p, false);
  p.soundings = 0;
  p.stations.clear();
  stock[4] += p.rations;
  Practice(s, p.captain, "captain");
  if (p.sailor >= 0) {
    Practice(s, p.sailor, "sailor");
  }
  RecordHistory(s, "shipping", "Returned to port", p.city, p.captain);
  p.cargo = p.rations = p.leg = 0;
  ++p.voyages;
  if ((supplies > 1 && RepeatSupplies(s, p, supplies)) || RepeatFreight(s, p) ||
      RepeatLine(s, p)) {
    return;
  }
  if (p.line.trips > 1) {
    RecordHistory(s, "shipping",
                  "Freight line stopped: check crew, hull, stocks and pier",
                  p.city, p.captain);
  }
  p.line = {};
  p.freight = {};
  p.captain = p.sailor = p.specialist = -1;
  p.phase = "berth";
  p.contract = {};
  p.course.clear();
}
}  // namespace
int BerthCount(const Save& s, int city) {
  return std::count_if(s.ports.begin(), s.ports.end(),
                       [city](const Port& p) { return p.city == city; });
}
bool NavigateTraffic(const Save& s, CoastalShip& ship, Vec goal,
                     float& budget) {
  return Steer(s, ship.position, goal, 1, budget);
}

std::vector<Vec> GuestBerths(const Save& s, const Port& pier) {
  std::vector<Vec> slots;
  const Vec out = Normalized(pier.dock - FreightDepot(pier.city));
  const Vec side{-out.y, out.x};
  // Append in a fixed order: an upgrade cannot move a moored ship.
  for (float angle : {0.f, .78539816f, -.78539816f, 1.57079633f, -1.57079633f,
                      2.35619449f, -2.35619449f, 3.14159265f}) {
    const Vec point =
        pier.dock + (out * std::cos(angle) + side * std::sin(angle)) * 104;
    if (Wet(s, point, 22)) {
      slots.push_back(point);
      if (int(slots.size()) >= 1 + pier.works.level) {
        break;
      }
    }
  }
  return slots;
}

const Port* Harbor(const Save& s, int city, int berth) {
  return FindPort(s, city, berth);
}
bool PierBooked(const Save& s, const Port& pier) {
  for (const auto& p : s.ports) {
    const auto& job = p.contract;
    if (job.pickup && (job.escrow || p.cargo) &&
        Harbor(s, job.client, job.berth) == &pier) {
      return true;
    }
  }
  return false;
}
bool SeaDuty(const Save& s, int npc) {
  if (Climbing(s, npc)) {
    return true;
  }
  if (npc >= 0 &&
      std::any_of(s.wrecks.begin(), s.wrecks.end(), [&](const Port& w) {
        return w.log.raft_turns && w.captain == npc;
      })) {
    return true;
  }
  if (SettledAbroad(s, npc)) {
    return true;
  }
  return npc >= 0 &&
         std::any_of(s.ports.begin(), s.ports.end(), [&](const Port& p) {
           return p.captain == npc || p.sailor == npc || p.specialist == npc ||
                  p.log.settler == npc || p.log.survivor == npc ||
                  p.builder == npc || p.works.worker == npc ||
                  p.works.repairer == npc;
         });
}
int HoldSize(int model) {
  if (!model || model == 3) {
    return 0;
  }
  const auto& v = Vessel(model);
  return std::max(4, int(v.length * v.width / 100));
}
int ShipCapacity(const Port& p) {
  const int base = HoldSize(p.model);
  return p.merchant ? base + base / 2 : base;
}
int ShipLoad(const Port& p) {
  const int companions = p.ReturningGroup() ? int(p.log.companions[0] >= 0) +
                                                  int(p.log.companions[1] >= 0)
                                            : 0;
  const int climbing = p.log.mission == Mission::kAscent
                           ? p.log.field_food + (p.log.field_turns ? 0 : 8)
                           : 0;
  return climbing + companions + p.cargo * FreightWeight(p.good) +
         p.log.catch_count + 2 * p.log.iron + p.log.quantity +
         (p.log.survivor >= 0 ? 1 : 0) +
         (p.log.kit ? (p.log.settler >= 0 ? 20 : 10) : int(p.log.settler >= 0));
}
Action FitMerchant(Save& s, int city, int berth) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || p->phase != "berth" || !p->model ||
      p->works.level != kDryDock || p->construction || p->merchant ||
      p->IsSurvey() || !HasSkill(s, "trading") ||
      !MissingSkillPrerequisites(s, "trading").empty()) {
    return {false, "Need Trading and a ship in an idle dry dock"};
  }
  const auto* builder = AtYard(s, city, "shipyard");
  if (!builder || s.stocks[city][0] < 12 || s.stocks[city][6] < 2) {
    return {false, "Need a shipwright, 12 wood and 2 iron"};
  }
  s.stocks[city][0] -= 12;
  s.stocks[city][6] -= 2;
  p->builder = builder->npc;
  p->construction = 2;
  p->fitting = true;
  MarkTownOrder(s, city);
  return {true, "Fitting merchant hold · 2 turns"};
}
Action StartLine(Save& s, int city, int berth, int destination,
                 MerchantLine line) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || !OwnsCity(s, destination) || line.trips < 1 ||
      line.trips > 10 || line.good < 0 || line.good >= kGoodTypes ||
      line.amount < 1 ||
      line.amount > ShipCapacity(*p) / FreightWeight(line.good) ||
      line.back_good < 0 || line.back_good >= kGoodTypes ||
      line.back_amount < 0 ||
      line.back_amount > ShipCapacity(*p) / FreightWeight(line.back_good) ||
      !HasSkill(s, "trading") ||
      !MissingSkillPrerequisites(s, "trading").empty()) {
    return {false, "Check Trading, ports, trips and both loads"};
  }
  auto result = DispatchShip(s, city, destination, line.good, line.amount,
                             berth, false, false, true);
  if (result.ok) {
    p->line = line;
  }
  return result;
}
Action StopLine(Save& s, int city, int berth) {
  auto* p = FindPort(s, city, berth);
  if (Planning(s, city) && p && p->freight.rounds) {
    p->freight.rounds = 1;
    return {true, "Finishing the signed freight round"};
  }
  if (!Planning(s, city) || !p || !p->line.trips) {
    return {false, "No active line"};
  }
  p->line.trips = 1;
  return {true, "Crew will finish the current round trip"};
}
int FreightWeight(int good) {
  return good == 1 || good == 6 || good == 7 || good == 10 ? 2 : 1;
}
Action QuotePort(const Save& s, int city, int berth) {
  if (!Planning(s, city) || berth != BerthCount(s, city) ||
      berth >= kMaxBerths) {
    return {false, "Choose the next free berth after completing the pier"};
  }
  if (berth > 0) {
    const auto* previous = Harbor(s, city, berth - 1);
    if (previous->construction && !previous->model) {
      return {false, "Finish the current pier first"};
    }
  }
  const auto* builder = AtYard(s, city, "shipyard");
  if (!builder || !HasSkill(s, "sailing") ||
      !MissingSkillPrerequisites(s, "sailing").empty()) {
    return {false, "Need Seamanship and a shipwright at the local yard"};
  }
  const auto dock = Dock(s, city);
  if (!dock.y) {
    return {false, "No open coast within 3900 of the depot"};
  }
  auto& stock = s.stocks[city];
  if (stock[0] < 20 || stock[1] < 8) {
    return {false, "Pier needs 20 wood and 8 stone"};
  }
  return {true, "Ready to build pier"};
}
Action BuildPort(Save& s, int city, int berth) {
  const auto quote = QuotePort(s, city, berth);
  if (!quote.ok) {
    return quote;
  }
  const auto* builder = AtYard(s, city, "shipyard");
  const auto dock = Dock(s, city);
  auto& stock = s.stocks[city];
  stock[0] -= 20;
  stock[1] -= 8;
  s.ports.push_back(
      {.city = city, .dock = dock, .construction = 4, .builder = builder->npc});
  MarkTownOrder(s, city);
  return {true, "Pier under construction"};
}
PierPlan NextPierPlan(const Port& p) {
  switch (p.works.level) {
    case 0:
      return {"Port road", 6,
              4 + int(std::ceil(Length(p.dock - FreightDepot(p.city)) / 300)),
              0, 2};
    case 1:
      return {"Quay warehouse", 18, 8, 0, 3};
    case 2:
      return {"Cargo crane", 12, 4, 3, 3};
    case 3:
      return {"Dry dock", 24, 16, 6, 4};
    default:
      return {"Complete", 0, 0, 0, 0};
  }
}
int PierCapacity(const Port& p) {
  return p.works.level >= 3 ? 60 : p.works.level >= 2 ? 20 : 0;
}
Action UpgradePier(Save& s, int city, int berth) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || p->phase != "berth" || p->construction ||
      p->works.level >= kDryDock || !p->works.trip.empty()) {
    return {false, "Need an idle pier and cart"};
  }
  const auto plan = NextPierPlan(*p);
  const auto* builder = AtYard(s, city, "shipyard");
  if (!builder || !HasSkill(s, "sailing") ||
      !MissingSkillPrerequisites(s, "sailing").empty()) {
    return {false, "Need Seamanship and a shipwright at the yard"};
  }
  auto& stock = s.stocks[city];
  if (stock[0] < plan.wood || stock[1] < plan.stone || stock[6] < plan.iron) {
    return {false, "Not enough local construction materials"};
  }
  stock[0] -= plan.wood;
  stock[1] -= plan.stone;
  stock[6] -= plan.iron;
  p->builder = builder->npc;
  p->construction = plan.turns;
  p->works.upgrading = true;
  MarkTownOrder(s, city);
  return {true, std::string(plan.name) + " under construction"};
}
Action BuildAnnex(Save& s, int city, int berth, Annex annex) {
  auto* p = FindPort(s, city, berth);
  if (annex < 0 || annex >= kAnnexCount || !Planning(s, city) || !p ||
      p->phase != "berth" || p->construction || p->works.level != kDryDock ||
      HasAnnex(*p, annex)) {
    return {false, "Select an unbuilt facility at an idle dry dock"};
  }
  if (!ResearchBranchKnown(s, "navigation_school") ||
      (annex == kChartRoom && !ResearchBranchKnown(s, "cartography")) ||
      (annex == kGreatYard && !ResearchBranchKnown(s, "shipbuilding"))) {
    return {false,
            "Need Navigation school, Cartography for charts or Shipbuilding "
            "for a great yard"};
  }
  const auto plan = AnnexPlan(annex);
  const auto* worker = AtYard(s, city, "shipyard");
  auto& stock = s.stocks[city];
  if (!worker || stock[0] < plan.wood || stock[1] < plan.stone ||
      stock[6] < plan.iron) {
    return {false, "Need a shipwright and local materials"};
  }
  stock[0] -= plan.wood;
  stock[1] -= plan.stone;
  stock[6] -= plan.iron;
  p->builder = worker->npc;
  p->construction = plan.turns;
  p->works.building = annex;
  MarkTownOrder(s, city);
  return {true, std::string(plan.name) + " under construction"};
}
Action RepairReserve(Save& s, int city, int berth) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || !HasAnnex(*p, kRepairShop) ||
      p->works.repair_turns || p->works.rotating || p->works.exchanging ||
      !p->works.reserve.model || p->works.reserve.hull == 100) {
    return {false, "Need a damaged reserve hull and free workshop"};
  }
  auto& w = p->works;
  const int wood = (109 - w.reserve.hull) / 10;
  const auto* builder = AtYard(s, city, "shipyard");
  if (!builder || s.stocks[city][0] < wood) {
    return {false, "Need a free shipwright and repair wood"};
  }
  s.stocks[city][0] -= wood;
  w.repairer = builder->npc;
  w.repair_turns = 2;
  MarkTownOrder(s, city);
  return {true, "Workshop booked for two turns"};
}
Action RotateReserve(Save& s, int city, int berth) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || !HasAnnex(*p, kInnerHarbor) ||
      p->construction || p->phase != "berth" || p->works.repair_turns ||
      (!p->works.reserve.model && !p->works.inner.model)) {
    return {false, "Need an idle inner harbor with a stored ship"};
  }
  const auto* worker = AtYard(s, city, "shipyard");
  if (!worker) {
    return {false, "Send a shipwright to the yard"};
  }
  p->works.rotating = true;
  p->builder = worker->npc;
  p->construction = 1;
  MarkTownOrder(s, city);
  return {true, "Moving reserves between slips"};
}
Action RecallFleet(Save& s, int city, int berth) {
  const auto* p = Harbor(s, city, berth);
  if (!Planning(s, city) || !p || !HasAnnex(*p, kPortAuthority)) {
    return {false, "Need a port authority"};
  }
  int recalled = 0;
  for (auto& boat : s.ports) {
    if (OwnsCity(s, boat.city) && boat.IsSurvey() && boat.phase == "outbound" &&
        boat.leg > 0) {
      TurnSurveyHome(s, boat, "Port authority recall");
      ++recalled;
    }
  }
  return {recalled > 0, "Expeditions recalled: " + std::to_string(recalled)};
}
Action ExchangeHull(Save& s, int city, int berth) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || p->phase != "berth" || p->construction ||
      p->works.level != kDryDock || p->works.repair_turns ||
      (!p->model && !p->works.reserve.model)) {
    return {false, "Need an idle dry dock and a ship"};
  }
  const auto* builder = AtYard(s, city, "shipyard");
  if (!builder) {
    return {false, "Need a shipwright at the yard"};
  }
  p->builder = builder->npc;
  p->construction = 1;
  p->works.exchanging = true;
  MarkTownOrder(s, city);
  return {true, "Dry dock booked for one turn"};
}
Action HaulPierGoods(Save& s, int city, int berth, int good, int amount,
                     bool to_town) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || !PierCapacity(*p) || p->construction ||
      PierBooked(s, *p) || !p->works.trip.empty() || good < 0 ||
      good >= kGoodTypes || amount <= 0) {
    return {false, "Need an available quay warehouse"};
  }
  auto& w = p->works;
  auto& stock = s.stocks[city][good];
  if ((w.stored && w.good != good) ||
      (to_town ? (amount != w.stored || stock > 1000000 - amount)
               : (amount > stock || !CanStore(*p, good, amount)))) {
    return {false, "Check the lot, stock and free space"};
  }
  StoreControlled(s);
  const auto* worker = AtYard(s, city, "docker");
  if (!worker) {
    return {false, "Send a trained dockworker to the yard"};
  }
  w.worker = worker->npc;
  w.home = worker->position;
  w.cart = FreightDepot(city);
  w.good = good;
  w.trip = to_town ? "fetch" : "send";
  if (!to_town) {
    stock -= amount;
    w.load = amount;
  }
  MarkTownOrder(s, city);
  return {true, "Port cart dispatched"};
}
Action FitHull(Save& s, int city, int model, int berth) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || p->construction || p->phase != "berth" ||
      model < 1 || model > kLastHull || model == 3 ||
      (p->model && model != p->model)) {
    return {false, "Need a free pier and a surface vessel"};
  }
  auto* builder = AtYard(s, city, "shipyard");
  if (!builder) {
    return {false, "Assign a shipwright to the local yard"};
  }
  const bool rapid = p->model
                         ? p->works.level == kDryDock
                         : HasAnnex(*p, kGreatYard) && HoldSize(model) >= 20;
  if (p->model) {
    if (p->hull == 100) {
      return {false, "Hull already sound"};
    }
    const int wood = (100 - p->hull + 9) / 10;
    if (s.stocks[city][0] < wood) {
      return {false, "Repair needs " + std::to_string(wood) + " wood"};
    }
    s.stocks[city][0] -= wood;
  } else {
    auto missing = VesselDesignRequirement(s, model);
    if (!missing.empty()) {
      return {false, missing};
    }
    const auto product =
        model <= 2 ? Vessel(model).id : "vessel:" + Vessel(model).id;
    auto& store = s.city_products[city];
    if (!store.contains(product) || store.at(product) < 1) {
      return {false, "Build this hull in Production first"};
    }
    --store.at(product);
    p->model = model;
    p->ship_id = s.next_entity++;
  }
  p->builder = builder->npc;
  p->construction = rapid ? 1 : 2;
  MarkTownOrder(s, city);
  return {true, rapid ? "One turn of yard work" : "Two turns of yard work"};
}
Action SailHome(Save& s, int city, int berth) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || p->phase != "visiting") {
    return {false, "No delegation ashore"};
  }
  p->phase = "boarding";
  return {true, "Captain returning to the pier"};
}
namespace {
Action PrepareVoyage(Save& s, int city, int target, int good, int amount,
                     int berth, bool from_store, bool to_store,
                     bool respect_reserves, FreightJob* job,
                     const std::vector<Vec>& stations = {},
                     Mission mission = Mission::kChart, uint64_t rescue = 0,
                     int lot = -1) {
  auto* p = FindPort(s, city, berth);
  const bool visit = amount == 0 && IslandTown(target) && !OwnsCity(s, target);
  if (!Planning(s, city) || !p || p->phase != "berth" || p->construction ||
      p->hull < 30 || target == city || target < -9 || good < 0 ||
      good >= kGoodTypes || amount < 0 ||
      amount > ShipCapacity(*p) / FreightWeight(good) ||
      (target < 0 ? amount != 0 : amount == 0 && !visit)) {
    return {false, "Check berth, cargo and hull (minimum 30%)"};
  }
  auto* dest = Harbor(s, target);
  if (target <= -7 &&
      (!ResearchBranchKnown(s, "astronomy") || p->model == 10)) {
    return {false, "Ocean crossing needs Astronomy and an ocean survey vessel"};
  }
  const bool fishing = mission == Mission::kFish;
  const bool colony = mission == Mission::kColony;
  const bool overseas = mission == Mission::kTrade ||
                        mission == Mission::kManual || colony ||
                        mission == Mission::kEvacuate;
  if ((mission == Mission::kTrade || mission == Mission::kManual) &&
      (p->IsSurvey() || !HasSkill(s, "trading") ||
       !MissingSkillPrerequisites(s, "trading").empty() ||
       !s.coasts.at(-target - 7).contact ||
       !s.coasts.at(-target - 7).surveyed || s.stocks[city][6] < 4 ||
       ShipCapacity(*p) < 8)) {
    return {false,
            "Need contact, resource survey, Trading, 4 iron and 8 spaces"};
  }
  if (fishing && (p->IsSurvey() || p->merchant || !HasSkill(s, "fishing") ||
                  !MissingSkillPrerequisites(s, "fishing").empty())) {
    return {false, "Fishing needs a standard hull and Fishing"};
  }
  if ((p->IsSurvey() || fishing || overseas) != (target < 0) ||
      ((target == -6) != !stations.empty()) || stations.size() > 6 ||
      (p->IsSurvey() && (!VesselDesignRequirement(s, p->model).empty() ||
                         from_store || to_store))) {
    return {false,
            "Survey ships only for expeditions; standard ships for trade and "
            "visits"};
  }
  if (target >= 0 && !visit &&
      (!OwnsCity(s, target) || !dest || dest->construction)) {
    return {false, "Destination needs an owned pier"};
  }
  if (visit && dest && dest->construction) {
    return {false, "Island pier is closed"};
  }
  if (to_store &&
      (!dest || PierBooked(s, *dest) || !CanStore(*dest, good, amount))) {
    return {false,
            "Destination needs an open warehouse with space for this lot"};
  }
  StoreControlled(s);
  const auto* captain = AtYard(s, city, "captain", -1, p->IsSurvey());
  if (!captain) {
    return {false, p->IsSurvey()
                       ? "Send a captain trained as Navigator to the yard"
                       : "Send a captain to the yard"};
  }
  const auto* sailor = ShipCapacity(*p) >= 20
                           ? AtYard(s, city, "sailor", captain->npc)
                           : nullptr;
  if (!sailor && ShipCapacity(*p) >= 20 && Proficiency(*captain, "sailor")) {
    if (auto* alternate =
            AtYard(s, city, "captain", captain->npc, p->IsSurvey())) {
      sailor = captain;
      captain = alternate;
    }
  }
  if (ShipCapacity(*p) >= 20 && !sailor) {
    return {false, "Large hull needs a second resident trained as sailor"};
  }
  const bool ascent = mission == Mission::kAscent;
  if (ascent && (p->model != 11 || !HasSkill(s, "geology") ||
                 !MissingSkillPrerequisites(s, "geology").empty() ||
                 !s.coasts.at(-target - 7).summit.y ||
                 !s.survey_camps.at(-target - 7).y)) {
    return {false, "Prospect a peak first · Caravel and Geology required"};
  }
  const auto specialty = ascent ? "climber" : SurveySpecialty(p->model);
  const Citizen* specialist = nullptr;
  if (!specialty.empty()) {
    specialist = AtYard(s, city, specialty, captain->npc, false, sailor->npc);
    // Either of the initial picks may be the only qualified specialist.
    for (const auto* candidate : {captain, sailor}) {
      if (specialist || !Proficiency(*candidate, specialty)) {
        continue;
      }
      auto* skipper = AtYard(s, city, "captain", candidate->npc, true);
      if (!skipper) {
        continue;
      }
      auto* mate =
          AtYard(s, city, "sailor", candidate->npc, false, skipper->npc);
      if (!mate && Proficiency(*skipper, "sailor")) {
        mate = skipper;
        skipper = AtYard(s, city, "captain", candidate->npc, true, mate->npc);
      }
      if (mate && skipper) {
        specialist = candidate;
        captain = skipper;
        sailor = mate;
      }
    }
    if (!specialist) {
      return {false,
              "Send a separate " + Profession(specialty) + " to the yard"};
    }
  }
  for (Vec point : stations) {
    const bool ocean = p->model != 10 && ResearchBranchKnown(s, "astronomy");
    if (!std::isfinite(Length(point)) ||
        std::abs(point.x) > (ocean ? s.Meridian() : 20000) ||
        (!fishing && point.y > -2400) || point.y < (ocean ? -46000 : -22000) ||
        !Wet(s, point, Vessel(p->model).width / 2, Draft(p->model))) {
      return {false, "Choose navigable northern water"};
    }
  }
  const auto endpoint = !stations.empty() ? stations.front()
                        : dest            ? dest->dock
                        : visit           ? Dock(s, target)
                                          : SurveyPoint(s, -target);
  if (!endpoint.y) {
    return {false, "No safe approach to this coast"};
  }
  auto path = Course(s, p->dock, endpoint, p->model);
  std::vector<int> stops;
  if (p->IsSurvey()) {
    if (path.size() < 2 || Length(p->dock - endpoint) < 48) {
      return {false, "No safe route to first station"};
    }
    stops.push_back(int(path.size()) - 1);
    for (size_t i = 1; i < stations.size(); ++i) {
      if (mission == Mission::kCircumnavigate && i == 2) {
        path.push_back({-s.Meridian(), kWorldLane});
      } else if (mission == Mission::kChart &&
                 WrapSurvey(s, path.back(), stations[i])) {
        const Vec exit{std::copysign(s.Meridian(), path.back().x), kWorldLane};
        const Vec entry{-exit.x, kWorldLane};
        const float span =
            Length(exit - path.back()) + Length(entry - stations[i]);
        if (span < 48) {
          return {false, "Stations too close across the date line"};
        }
        if (Length(exit - path.back()) > 0) {
          const auto approach = Course(s, path.back(), exit, p->model);
          if (approach.size() < 2 || path.size() + approach.size() > 3000) {
            return {false, "No safe approach to the date line"};
          }
          path.insert(path.end(), approach.begin() + 1, approach.end());
        }
        path.push_back(entry);
        if (Length(entry - stations[i]) == 0) {
          stops.push_back(int(path.size()) - 1);
          continue;
        }
      }
      auto leg = Course(s, path.back(), stations[i], p->model);
      if (leg.size() < 2 || Length(stations[i] - stations[i - 1]) < 48 ||
          path.size() + leg.size() > 3001) {
        return {false, "Stations too close or no safe route"};
      }
      path.insert(path.end(), leg.begin() + 1, leg.end());
      stops.push_back(int(path.size()) - 1);
    }
  }
  if (job && path.size() >= 2) {
    auto leg = Course(s, endpoint, Harbor(s, job->terms.buyer)->dock, p->model);
    if (leg.size() < 2 || path.size() + leg.size() > 3002) {
      return {false, "No safe freight lane"};
    }
    job->pickup = int(path.size()) - 1;
    path.insert(path.end(), leg.begin() + 1, leg.end());
  }
  if (path.size() < 2) {
    return {false, "No navigable sea lane"};
  }
  const bool field =
      mission == Mission::kProspect || mission == Mission::kNature;
  const int fish = (fishing ? 5 : 2) + int(path.size()) / 3 + (rescue ? 4 : 0) +
                   (field ? 3 : 0) +
                   (target <= -7 && !s.freshwater.at(-target - 7).y ? 4 : 0);
  if (respect_reserves &&
      !CanExport(s, city, colony ? 4 : good, colony ? 10 : amount, fish)) {
    return {false, "Town reserves protect cargo or provisions"};
  }
  auto& stock = s.stocks[city];
  auto& w = p->works;
  if (mission == Mission::kProspect && !captain->cargo.pickaxe) {
    return {false, "Issue a pickaxe to the captain first"};
  }
  if (rescue && stock[0] < 2) {
    return {false, "Rescue needs two repair timbers"};
  }
  const Citizen* settler = nullptr;
  if (colony) {
    const int region = -target - 7;
    const auto& coast = s.coasts.at(region);
    if (p->IsSurvey() || !s.freshwater[region].y || !coast.surveyed ||
        !coast.contact || coast.building || coast.food > 490 ||
        std::any_of(s.ports.begin(), s.ports.end(), [&](const auto& other) {
          return other.destination == target &&
                 (other.log.kit || other.log.pickup >= 0);
        })) {
      return {false, "Need contact, survey, fresh water and a free landing"};
    }
    if (coast.stage < 3 && (lot != -2 || coast.settlers.empty())) {
      settler = AtYard(s, city, "docker", captain->npc, false,
                       sailor ? sailor->npc : -1);
      if (!settler || lot != settler->npc || ShipCapacity(*p) < 20 ||
          stock[0] < 4 || stock[1] < 2 || stock[10] < 1 ||
          !settler->cargo.axe) {
        return {false,
                "Confirm dockworker with axe · 20 spaces, 4 wood, 2 stone, 1 "
                "steel"};
      }
    }
    if (ShipCapacity(*p) < 10 || stock[4] < fish + 10) {
      return {false, "Need 10 fish beyond passage supplies"};
    }
  }
  if (from_store && (!amount || PierBooked(s, *p) || w.good != good ||
                     !w.trip.empty() || w.stored < amount)) {
    return {false, "Check the quay lot and cart"};
  }
  if (!overseas && stock[0] < CampTimber(s, target)) {
    return {false, "Bring two wood for the landing camp"};
  }
  int& source = from_store ? w.stored : stock[good];
  if (ascent && (!specialist->cargo.pickaxe || specialist->health < 40 ||
                 stock[3] < 4 || stock[10] < 2 || stock[4] < fish + 10)) {
    return {false,
            "Fit mountaineer with pickaxe · pack 4 reeds, 2 steel and 10 extra "
            "fish"};
  }
  if (source < amount ||
      stock[4] < fish + (!from_store && good == 4 ? amount : 0)) {
    return {false,
            "Need cargo and " + std::to_string(fish) + " fish for passage"};
  }
  source -= amount;
  stock[4] -= fish;
  p->captain = captain->npc;
  p->captain_home = captain->position;
  if (specialist) {
    p->specialist = specialist->npc;
    p->specialist_home = specialist->position;
  }
  if (sailor) {
    p->sailor = sailor->npc;
    p->sailor_home = sailor->position;
  }
  p->course = std::move(path);
  p->stations = std::move(stops);
  if (p->IsSurvey()) {
    p->spares = std::min(
        (HasAnnex(*p, kSupplyDepot) ? 4 : 2) + CampTimber(s, target), stock[0]);
    stock[0] -= p->spares;
  }
  p->destination = target;
  p->log = {.mission = mission, .departure = s.turn, .rescue = rescue};
  if (ascent) {
    stock[3] -= 4;
    stock[10] -= 2;
    stock[4] -= 10;
    p->log.field_food = 10;
  }
  if (mission == Mission::kAccord) {
    p->log.treaty_turns = lot;
  }
  if (mission == Mission::kEvacuate) {
    p->log.pickup = lot;
  }
  if (mission == Mission::kTrade || mission == Mission::kManual) {
    stock[6] -= 4;
    p->log.iron = 4;
    p->log.lot = lot;
  }
  if (colony) {
    stock[4] -= 10;
    p->log.kit = true;
    if (settler) {
      stock[0] -= 4;
      stock[1] -= 2;
      --stock[10];
      p->log.settler = settler->npc;
      p->log.settler_home = settler->position;
    }
  }
  if (p->IsSurvey() || fishing || overseas) {
    p->log.track.push_back(p->dock);
  }
  p->phase = "loading";
  w.from_store = from_store;
  w.to_store = to_store;
  p->consignment = from_store ? p->dock : FreightDepot(city);
  p->good = good;
  p->cargo = amount;
  p->rations = fish;
  if (job) {
    p->destination = job->terms.buyer;
    p->freight = *job;
    FundFreight(s, *p);
  }
  MarkTownOrder(s, city);
  // An island's public quay belongs to the town. Contact never creates
  // goods, residents, or a second treasury. Keep it off unexplored maps.
  if (visit && !dest) {
    s.ports.push_back({.city = target, .dock = endpoint, .position = endpoint});
  }
  return {true, "Consignment reserved; crew mustered"};
}
}  // namespace
std::vector<Vec> CoastalRoute(const Save& s, int source, int destination) {
  auto a = SurveyPoint(s, 7 + source), b = SurveyPoint(s, 7 + destination);
  if (!a.y || !b.y) {
    return {};
  }
  return Course(s, a, b, 1);
}
int ColonyPassenger(const Save& s, int city, int berth) {
  const auto* p = Harbor(s, city, berth);
  if (!p || p->IsSurvey()) {
    return -1;
  }
  auto* captain = AtYard(s, city, "captain");
  if (!captain) {
    return -1;
  }
  auto* sailor = ShipCapacity(*p) >= 20
                     ? AtYard(s, city, "sailor", captain->npc)
                     : nullptr;
  const auto* worker =
      AtYard(s, city, "docker", captain->npc, false, sailor ? sailor->npc : -1);
  return worker ? worker->npc : -1;
}
const Port* RescueTarget(const Save& s) {
  const Port* target = nullptr;
  int deadline = 241;
  auto consider = [&](const Port& p, int remaining) {
    if (!remaining || remaining >= deadline || !OwnsCity(s, p.city)) {
      return;
    }
    for (const auto& boat : s.ports) {
      if (boat.log.rescue == p.ship_id &&
          (boat.phase == "loading" || boat.phase == "outbound")) {
        return;
      }
    }
    deadline = remaining;
    target = &p;
  };
  for (const auto& p : s.ports) {
    consider(p, p.log.distress);
  }
  for (const auto& w : s.wrecks) {
    consider(w, w.log.raft_turns);
  }
  return target;
}
Action Descend(Save& s, int city, int berth) {
  auto* p = FindPort(s, city, berth);
  if (!p || !Planning(s, city) || p->phase != "inland" ||
      p->log.mission != Mission::kAscent) {
    return {false, "No party climbing"};
  }
  p->phase = "back to camp";
  p->log.acclimatization = 0;
  RecordHistory(s, "exploration",
                "Descent ordered · " + FeatureName(s, -p->destination - 7, 2),
                city, p->specialist);
  return {true, "Returning to base camp"};
}
Action SetSupplyLine(Save& s, int city, int berth, int region, int trips) {
  auto* p = FindPort(s, city, berth);
  if (!p || !Planning(s, city) || region < 0 || region >= 3) {
    return {false, "Select an owned berth"};
  }
  if (!trips && p->log.supply_trips > 1 && p->destination == -7 - region) {
    p->log.supply_trips = 1;
    return {true, "Last trip underway"};
  }
  if (trips < 2 || trips > 10 || s.coasts[region].settlers.empty() ||
      p->hull < 60) {
    return {false, "Need a settled coast, 60% hull and 2–10 trips"};
  }
  auto result = PrepareVoyage(s, city, -7 - region, 0, 0, berth, false, false,
                              true, nullptr, {}, Mission::kColony, 0, -2);
  if (result.ok) {
    p->log.supply_trips = trips;
  }
  return result;
}
Action SendMission(Save& s, int city, int berth, int region, Mission mission,
                   int variety) {
  if (region < 0 || region >= 3 || mission < Mission::kChart ||
      mission >= Mission::kCount) {
    return {false, "Invalid mission"};
  }
  if (mission == Mission::kRescue) {
    if (const auto* other = RescueTarget(s)) {
      return PrepareVoyage(s, city, -6, 0, 0, berth, false, false, false,
                           nullptr, {other->position}, mission, other->ship_id);
    }
    return {false, "No distress signals"};
  }
  if (mission == Mission::kCircumnavigate) {
    const auto* ship = Harbor(s, city, berth);
    if (!ship || ship->model != 13 || !ResearchBranchKnown(s, "astronomy")) {
      return {false, "World circuit requires Expedition Barque and Astronomy"};
    }
    return PrepareVoyage(
        s, city, -6, 0, 0, berth, false, false, false, nullptr,
        {{0, kWorldLane}, {s.Meridian(), kWorldLane}, {0, kWorldLane}},
        mission);
  }
  if (mission == Mission::kAccord) {
    const auto& partner = s.coasts[region];
    if (!s.survey_camps[region].y || !ResearchBranchKnown(s, "meteorology") ||
        !HasSkill(s, "trading") ||
        !MissingSkillPrerequisites(s, "trading").empty()) {
      return {false, "Chart treaty requires camp, Meteorology and Trading"};
    }
    if ((variety != 240 && variety != 480) || variety > AccordLimit(partner)) {
      return {false, "Survey exports first · trust 2 for 240 turns, 4 for 480"};
    }
    if (partner.treaty_until > s.turn ||
        std::any_of(s.ports.begin(), s.ports.end(), [&](const auto& other) {
          return other.log.mission == Mission::kAccord &&
                 other.destination == -7 - region;
        })) {
      return {false, "Treaty active or delegation at sea"};
    }
    return PrepareVoyage(s, city, -7 - region, 0, 0, berth, false, false, false,
                         nullptr, {}, mission, 0, variety);
  }
  if (mission == Mission::kFish) {
    auto* pier = Harbor(s, city, berth);
    if (!pier) {
      return {false, "Missing fishing pier"};
    }
    const auto heading = Normalized(pier->dock - FreightDepot(city));
    const auto offset = Vec{heading.y, -heading.x} * ((region - 1) * 600.f);
    for (int distance = 1800; distance >= 900; distance -= 150) {
      const auto site = pier->dock + heading * distance + offset;
      if (Wet(s, site, 64, 2)) {
        return PrepareVoyage(s, city, -6, 0, 0, berth, false, false, false,
                             nullptr, {site}, mission);
      }
    }
    return {false, "No deep fishing ground here"};
  }
  if (mission == Mission::kManual) {
    const auto& coast = s.coasts[region];
    if (coast.manual || !coast.manuscripts || coast.trust < 2 ||
        !ResearchBranchKnown(s, "meteorology") ||
        std::any_of(
            s.ports.begin(), s.ports.end(),
            [&](const auto& ship) {
              return ship.destination == -7 - region &&
                     ship.log.mission == Mission::kManual;
            })) {
      return {false, "Need trust 2, Meteorology and an available manuscript"};
    }
    return PrepareVoyage(s, city, -7 - region, 0, 0, berth, false, false, false,
                         nullptr, {}, mission);
  }
  if (mission == Mission::kTrade && variety >= 0 && variety < 3) {
    return PrepareVoyage(s, city, -7 - region, 0, 0, berth, false, false, false,
                         nullptr, {}, mission, 0, region * 3 + variety);
  }
  if (mission == Mission::kEvacuate) {
    const auto& settlers = s.coasts[region].settlers;
    const bool group = variety == -2;
    if (group) {
      if (settlers.size() < 2 || settlers.size() > 3 ||
          std::any_of(settlers.begin(), settlers.end(), [&](int id) {
            auto* c = GetCitizen(s, id);
            return !c || c->city != city;
          })) {
        return {false, "Group must share one home city"};
      }
      variety = settlers.front();
    }
    const auto* resident = GetCitizen(s, variety);
    const auto* ship = Harbor(s, city, berth);
    if (!ship || ship->IsSurvey() || !resident || resident->city != city ||
        std::find(settlers.begin(), settlers.end(), variety) ==
            settlers.end() ||
        std::any_of(s.ports.begin(), s.ports.end(), [&](const Port& other) {
          return other.destination == -7 - region &&
                 (other.log.kit || other.log.pickup >= 0);
        })) {
      return {false, "Send a free ship from the settler's home city"};
    }
    auto order = PrepareVoyage(s, city, -7 - region, 0, 0, berth, false, false,
                               false, nullptr, {}, mission, 0, variety);
    if (order.ok && group) {
      auto& log = FindPort(s, city, berth)->log;
      std::copy(settlers.begin() + 1, settlers.end(), log.companions.begin());
    }
    return order;
  }
  if (mission == Mission::kColony) {
    return PrepareVoyage(s, city, -7 - region, 0, 0, berth, false, false, false,
                         nullptr, {}, mission, 0, variety);
  }
  if (mission > Mission::kContact && mission != Mission::kAscent) {
    return {false, "No trading post"};
  }
  if (mission != Mission::kChart && !s.survey_camps[region].y) {
    return {false, "Establish a coastal camp first"};
  }
  return PrepareVoyage(s, city, -7 - region, 0, 0, berth, false, false, false,
                       nullptr, {}, mission);
}
Action DispatchShip(Save& s, int city, int target, int good, int amount,
                    int berth, bool from_store, bool to_store,
                    bool respect_reserves) {
  return PrepareVoyage(s, city, target, good, amount, berth, from_store,
                       to_store, respect_reserves, nullptr);
}
Action LaunchSurvey(Save& s, int city, int berth,
                    const std::vector<Vec>& points) {
  return PrepareVoyage(s, city, -6, 0, 0, berth, false, false, false, nullptr,
                       points);
}
Action RecallSurvey(Save& s, int city, int berth) {
  auto* p = FindPort(s, city, berth);
  if (!Planning(s, city) || !p || !p->IsSurvey() || p->phase != "outbound" ||
      p->leg < 1) {
    return {false, "No outbound expedition"};
  }
  TurnSurveyHome(s, *p, "Survey recalled");
  return {true, "Retracing the surveyed route"};
}
Action AnswerFreight(Save& s, int city, int berth, const FreightNotice& notice,
                     int premium, int rounds, bool backhaul,
                     int advance_percent, int extra_turns) {
  auto it = std::find(s.freight_board.begin(), s.freight_board.end(), notice);
  const auto* p = Harbor(s, city, berth);
  if (!Planning(s, city) || !p || it == s.freight_board.end() ||
      s.turn >= notice.expires) {
    return {false, "Freight notice expired"};
  }
  if (!rounds) {
    s.freight_board.erase(it);
    return {true, "Freight declined"};
  }
  if (!HasSkill(s, "trading") ||
      !MissingSkillPrerequisites(s, "trading").empty() || rounds < 1 ||
      rounds > 5 || premium < 0 || premium > 10 || advance_percent < 10 ||
      advance_percent > MaxAdvance(s) || advance_percent % 10 ||
      extra_turns < 0 || extra_turns > 10 ||
      (backhaul && !notice.back.quantity)) {
    return {false, "Check Trading and contract terms"};
  }
  FreightJob job;
  job.terms = notice;
  job.rounds = rounds;
  job.advance_percent = advance_percent;
  auto& t = job.terms;
  if (!backhaul) {
    t.back = {};
  }
  const int limit =
      std::clamp(2 + s.freight_rating / 2 +
                     int(s.relations[t.buyer].treaty == Treaty::kAlliance),
                 0, 8);
  const int allowance = limit + (20 - advance_percent) / 10 - extra_turns / 5;
  if (premium > allowance) {
    return {false, "Ruler refuses · reduce fee, advance or extra time"};
  }
  t.outward.transit_turns += extra_turns;
  if (t.back.quantity) {
    t.back.transit_turns += extra_turns;
  }
  t.outward.fee += premium;
  if (!CanFund(s, t)) {
    return {false, "Check market stocks and treasuries"};
  }
  for (const auto& lot : {t.outward, t.back}) {
    if (lot.quantity * FreightWeight(lot.good) > ShipCapacity(*p)) {
      return {false, "Freight exceeds hold capacity"};
    }
  }
  auto action =
      PrepareVoyage(s, city, t.source, 4, 0, berth, false, false, true, &job);
  if (!action.ok) {
    return action;
  }
  s.freight_board.erase(it);
  RecordHistory(s, "shipping",
                "Signed freight · " + Settlements()[t.source].name + " to " +
                    Settlements()[t.buyer].name + " · " +
                    std::to_string(rounds) + " round(s)",
                city, p->captain);
  return {true, "Freight frozen until departure with cargo"};
}
namespace {
const Citizen* CarrierMaster(const Save& s, int city) {
  for (const auto& worker : s.local_artisans) {
    if (worker.city == city && Attending(s, worker) &&
        Proficiency(worker, "shipyard") && Proficiency(worker, "captain") &&
        ResidentActive(s, worker.npc) && !FieldWorker(s, city, worker.npc) &&
        std::none_of(
            s.production.begin(), s.production.end(),
            [&](const auto& job) { return job.artisan == worker.npc; })) {
      return &worker;
    }
  }
  return nullptr;
}
struct FreightPlan {
  CarrierQuote quote;
  std::array<int, kGoodTypes> costs{};
  int preparation{};
  int skipper{-1};
};
FreightPlan PlanCarrier(const Save& s, const CarrierOffer& o) {
  FreightPlan plan;
  auto reject = [&](const std::string& text) {
    plan.quote.refusal = text;
    return plan;
  };
  const auto* carrier = Harbor(s, o.carrier);
  const auto* source = Harbor(s, o.client, o.berth);
  const auto* end = Harbor(s, o.destination);
  if (!Planning(s, o.client) || !source || !end ||
      !OwnsCity(s, o.destination) || !carrier || OwnsCity(s, o.carrier) ||
      !s.relations[o.carrier].discovered ||
      s.relations[o.carrier].treaty == Treaty::kSuspended ||
      !HasSkill(s, "trading") ||
      !MissingSkillPrerequisites(s, "trading").empty()) {
    return reject("Need Trading and a known peaceful foreign port");
  }
  if (carrier->phase != "berth" || carrier->construction ||
      source->construction || end->construction ||
      (carrier->model && carrier->model != 1)) {
    return reject("Carrier or pier unavailable");
  }
  const auto* master = CarrierMaster(s, o.carrier);
  if (!master) {
    return reject("No free shipwright-captain at this port");
  }
  plan.skipper = master->npc;
  if (o.good < 0 || o.good >= kGoodTypes || o.quantity < 1 ||
      o.quantity > HoldSize(1) / FreightWeight(o.good)) {
    return reject("Check the carrier's hold");
  }
  const bool purchase = o.client == o.destination;
  if (!purchase &&
      (PierBooked(s, *source) || !source->works.trip.empty() ||
       source->works.good != o.good || source->works.stored < o.quantity)) {
    return reject("Stage the cargo at your departure pier");
  }
  auto& quote = plan.quote;
  const auto& government = s.cabinets[o.carrier];
  if (purchase) {
    if (government.protected_good == o.good) {
      return reject("Supplier protects this resource");
    }
    quote.goods = MarketPrice(s, o.carrier, o.good, true) * o.quantity;
    plan.costs[o.good] = o.quantity;
  }
  // The foreign yard supplies its own hull and stores. Only a signed first
  // order starts the build; later contracts reuse the very same vessel.
  if (!carrier->model) {
    const auto& recipes = Recipes();
    const auto it =
        std::find_if(recipes.begin(), recipes.end(),
                     [](const Recipe& r) { return r.result == "boat"; });
    if (it == recipes.end() ||
        Proficiency(*master, "shipyard") < RequiredLevel(*it)) {
      return reject("Carrier cannot build the hull");
    }
    for (int i = 0; i < kGoodTypes; ++i) {
      plan.costs[i] += it->cost[i];
    }
    plan.preparation = 2;
  } else if (carrier->hull < 90) {
    plan.costs[0] += (100 - carrier->hull + 9) / 10;
    plan.preparation = 2;
  }
  const auto& stock = s.stocks[o.carrier];
  for (int i = 0; i < kGoodTypes; ++i) {
    if (plan.costs[i] &&
        stock[i] - plan.costs[i] < government.rules.targets[i]) {
      return reject(std::string("Supplier needs more ") + GoodName(i));
    }
  }
  const float distance = purchase ? Length(carrier->dock - end->dock)
                                  : Length(carrier->dock - source->dock) +
                                        Length(source->dock - end->dock);
  quote.minimum = 3 + int(std::ceil(distance / 1200)) +
                  o.quantity * FreightWeight(o.good) +
                  (carrier->model ? 0 : 6) +
                  (s.relations[o.carrier].treaty == Treaty::kAlliance ? 0 : 3);
  return plan;
}
}  // namespace
CarrierQuote QuoteCarrier(const Save& s, const CarrierOffer& offer) {
  return PlanCarrier(s, offer).quote;
}
Action HireCarrier(Save& s, const CarrierOffer& o) {
  auto plan = PlanCarrier(s, o);
  const auto& q = plan.quote;
  if (!q.refusal.empty()) {
    return {false, q.refusal};
  }
  if (o.advance_percent < 10 || o.advance_percent > 80 ||
      o.advance_percent % 10) {
    return {false, "Invalid advance"};
  }
  if (o.fee < q.minimum || o.fee > 10000) {
    return {false, "Ruler asks at least " + std::to_string(q.minimum) +
                       " gold for freight"};
  }
  const int price = q.goods + o.fee;
  if (s.coins < price || s.treasury[o.carrier] > 10000000 - price) {
    return {false, "Insufficient funds or treasury space"};
  }
  auto& p = *FindPort(s, o.carrier, 0);
  const auto& source = *Harbor(s, o.client, o.berth);
  const auto& end = *Harbor(s, o.destination);
  const bool purchase = o.client == o.destination;
  auto path = Course(s, p.dock, purchase ? end.dock : source.dock, 1);
  int pickup = 0;
  if (!purchase && !path.empty()) {
    auto leg = Course(s, source.dock, end.dock, 1);
    if (leg.empty()) {
      return {false, "No sea lane from pickup to destination"};
    }
    pickup = int(path.size()) - 1;
    path.insert(path.end(), leg.begin() + 1, leg.end());
  }
  if (path.size() < 2 || path.size() > 3002) {
    return {false, "No safe carrier route"};
  }
  const int fish = 2 + int(path.size()) / 3;
  auto& stock = s.stocks[o.carrier];
  plan.costs[4] += fish;
  if (stock[4] - plan.costs[4] < s.cabinets[o.carrier].rules.targets[4] ||
      stock[2] + stock[4] - plan.costs[2] - plan.costs[4] <
          FoodDemand(CityPopulation(s, o.carrier))) {
    return {false, "Carrier needs provisions and a food reserve"};
  }
  for (int i = 0; i < kGoodTypes; ++i) {
    stock[i] -= plan.costs[i];
  }
  s.coins -= price;
  p.contract = {
      o.client, s.owners[o.carrier], o.berth, pickup,  o.quantity,
      price,    plan.preparation,    o.fee,   q.goods, o.advance_percent};
  if (!p.model) {
    p.model = 1;
    p.ship_id = s.next_entity++;
  }
  p.captain = plan.skipper;
  p.captain_home = Mariner(s, p.captain)->position;
  p.good = o.good;
  p.cargo = purchase ? o.quantity : 0;
  p.rations = fish;
  p.destination = o.destination;
  p.course = std::move(path);
  p.position = p.dock;
  p.consignment = FreightDepot(p.city);
  p.phase = "loading";
  MarkTownOrder(s, o.client);
  RecordHistory(s, "shipping",
                "Hired " + Settlements()[p.city].name + " · " +
                    std::to_string(price) + " gold in escrow",
                o.client, p.captain);
  return {true, "Ruler accepted · funds frozen until departure with cargo"};
}
namespace {
FreightLot OfferLot(const Save& s, int from, int to) {
  if (!s.cabinets[from].allow_exports) {
    return {};
  }
  FreightLot best;
  int gap = 1;
  const float distance = Length(Harbor(s, from)->dock - Harbor(s, to)->dock);
  const float inland = Length(Harbor(s, from)->dock - FreightDepot(from)) +
                       Length(Harbor(s, to)->dock - FreightDepot(to));
  for (int good = 0; good < kGoodTypes; ++good) {
    const int difference = s.stocks[from][good] - s.stocks[to][good];
    if (difference <= gap) {
      continue;
    }
    const int quantity = std::min(4, difference / 2);
    if (!CanExport(s, from, good, quantity, 0)) {
      continue;
    }
    const int price = quantity * MarketPrice(s, from, good, true);
    const int fee =
        std::max(3, 5 + int(std::ceil(distance / 1200)) +
                        quantity * FreightWeight(good) + s.freight_rating / 2);
    if (s.treasury[to] < price + fee + 10) {
      continue;
    }
    gap = difference;
    best = {good, quantity, price, fee,
            10 + int(std::ceil(distance / 220 + inland / 360))};
  }
  return best;
}
void RefreshFreight(Save& s) {
  std::erase_if(s.freight_board, [&](const auto& t) {
    return t.expires <= s.turn + 1 || !TradeAccess(s, t);
  });
  if (s.turn + 1 < s.next_freight_board || !HasSkill(s, "trading") ||
      !MissingSkillPrerequisites(s, "trading").empty()) {
    return;
  }
  std::vector<int> markets;
  for (const auto& p : s.ports) {
    if (&p == Harbor(s, p.city) && IslandTown(p.city) &&
        OpenMarket(s, p.city)) {
      markets.push_back(p.city);
    }
  }
  if (markets.size() < 2) {
    return;
  }
  s.next_freight_board = s.turn + 21;
  const int limit = std::clamp(2 + s.freight_rating / 3, 1, 5);
  for (int from : markets) {
    for (int to : markets) {
      if (int(s.freight_board.size()) >= limit) {
        return;
      }
      if (s.owners[from] == s.owners[to]) {
        continue;
      }
      auto same_pair = [&](const FreightNotice& t) {
        return (t.source == from && t.buyer == to) ||
               (t.source == to && t.buyer == from);
      };
      if (std::any_of(s.freight_board.begin(), s.freight_board.end(),
                      same_pair) ||
          std::any_of(s.ports.begin(), s.ports.end(), [&](const Port& p) {
            return p.freight.rounds && same_pair(p.freight.terms);
          })) {
        continue;
      }
      auto lot = OfferLot(s, from, to);
      if (!lot.quantity) {
        continue;
      }
      s.freight_board.push_back({from, to, s.owners[from], s.owners[to], lot,
                                 OfferLot(s, to, from), s.next_freight_board});
      RecordHistory(s, "shipping",
                    Settlements()[to].name + " offers " +
                        std::to_string(lot.fee) + " gold to haul " +
                        GoodName(lot.good) + " from " +
                        Settlements()[from].name,
                    to);
    }
  }
}
}  // namespace
void AdvanceSailing(Save& s) {
  if (s.turn_steps <= 1 || s.turn_steps % 6 != 0) {
    return;
  }
  SailCoastalFleets(s);
  for (auto& p : s.ports) {
    if ((p.phase == "outbound" || p.phase == "return") &&
        (OwnsCity(s, p.city) || p.contract.client >= 0)) {
      Sail(s, p);
    }
  }
}
void AdvancePorts(Save& s) {
  if (s.turn_steps != 1) {
    return;
  }
  AdvanceOcean(s);
  const auto old_wrecks = s.wrecks.size();
  for (auto& p : s.ports) {
    Resolve(s, p);
  }
  for (auto& p : s.ports) {
    if (p.phase == "distress" && p.sail_turn != s.turn && !--p.log.distress) {
      Wreck(s, p);
    }
  }
  // Give arrivals the entire last turn. Newly launched rafts start next turn.
  for (size_t i = 0; i < old_wrecks; ++i) {
    auto& w = s.wrecks[i];
    if (w.log.raft_turns && !--w.log.raft_turns) {
      RecordHistory(s, "shipwreck", "Raft lost · " + ResidentName(s, w.captain),
                    w.city, w.captain);
      LoseResident(s, w.captain, false);
    }
  }
  if (!s.ports.empty()) {
    RefreshFreight(s);
  }
}
void ValidatePorts(const Save& s) {
  for (int i = 0; i < 3; ++i) {
    const auto camp = s.survey_camps[i];
    const auto water = s.freshwater[i];
    if (!std::isfinite(Length(water)) ||
        ((water.x || water.y) &&
         (!camp.y || water.y >= -34000 || water.y < -35550 ||
          std::abs(water.x - camp.x) > 1101 ||
          TerrainAt(water, s.seed) != Terrain::kShallow))) {
      throw std::runtime_error("Invalid freshwater discovery");
    }
    if (s.discoverers[i] < -1 ||
        (s.discoverers[i] >= 0 && !GetCitizen(s, s.discoverers[i])) ||
        !std::isfinite(Length(camp)) ||
        ((camp.x || camp.y) && (s.discoverers[i] < 0 ||
                                Length(camp - NorthernCamp(s.seed, i)) > 1))) {
      throw std::runtime_error("Invalid northern landfall");
    }
  }
  auto valid_terms = [&](const FreightNotice& t) {
    auto valid = [](const FreightLot& lot) {
      return lot.good >= 0 && lot.good < kGoodTypes && lot.quantity >= 1 &&
             lot.quantity <= 4 && lot.price > 0 && lot.price <= 100000 &&
             lot.fee >= 3 && lot.fee <= 1000 && lot.transit_turns > 0 &&
             lot.transit_turns <= 2000;
    };
    return IslandTown(t.source) && IslandTown(t.buyer) && t.source != t.buyer &&
           Harbor(s, t.source) && Harbor(s, t.buyer) && t.source_owner > 0 &&
           t.buyer_owner > 0 && t.source_owner != t.buyer_owner &&
           valid(t.outward) && (t.back == FreightLot{} || valid(t.back)) &&
           t.expires > 0 && t.expires <= s.turn + 21;
  };
  if (s.freight_rating < -10 || s.freight_rating > 10 ||
      s.freight_board.size() > 5 || s.next_freight_board < 0 ||
      s.next_freight_board > s.turn + 21 ||
      !std::all_of(s.freight_board.begin(), s.freight_board.end(),
                   valid_terms)) {
    throw std::runtime_error("Invalid freight board");
  }
  std::unordered_set<int> people;
  std::unordered_set<const Port*> bookings;
  std::unordered_map<int, std::vector<Vec>> docks;
  for (const auto& p : s.ports) {
    auto& local = docks[p.city];
    if (local.size() >= kMaxBerths ||
        std::any_of(local.begin(), local.end(), [&](Vec dock) {
          return Length(dock - p.dock) < kBerthSpacing;
        })) {
      throw std::runtime_error("Invalid berth spacing or count");
    }
    local.push_back(p.dock);
    const bool underway = p.phase != "berth";
    if (p.sail_turn < -1 || p.sail_turn > s.turn ||
        !std::isfinite(p.allowance) || !std::isfinite(p.sailed) ||
        p.allowance < 0 || p.allowance > 900 * ExpeditionPace(s, p) ||
        p.sailed < 0 || p.sailed > p.allowance + .01f) {
      throw std::runtime_error("Invalid sailing budget");
    }
    const bool visit =
        p.phase == "visiting" || p.phase == "landing" || p.phase == "boarding";
    if (p.city < 0 || p.city >= int(s.stocks.size()) || p.model < 0 ||
        p.model > kLastHull || p.model == 3 || p.hull < 0 || p.hull > 100 ||
        (p.model != 0) != (p.ship_id != 0) || p.voyages < 0 ||
        p.voyages > 1000000000 || p.launched < 0 || p.launched > s.turn + 1 ||
        p.construction < 0 || p.construction > 4 || p.good < 0 ||
        p.good >= kGoodTypes || p.cargo < 0 ||
        p.cargo > ShipCapacity(p) / FreightWeight(p.good) || p.rations < 0 ||
        p.rations > 1100 || p.leg < 0 || p.leg > 3000 || p.destination < -9 ||
        p.destination >= int(s.stocks.size()) ||
        !std::isfinite(Length(p.dock)) ||
        Length(p.dock - FreightDepot(p.city)) > 4100 ||
        !std::isfinite(Length(p.position)) || Length(p.position) > 100000 ||
        (p.construction > 0) != (p.builder >= 0) ||
        underway != (p.captain >= 0) ||
        (p.sailor >= 0) != (underway && ShipCapacity(p) >= 20) ||
        (p.specialist >= 0) != (underway && !ShipSpecialty(p).empty()) ||
        (p.specialist >= 0 &&
         (!GetCitizen(s, p.specialist) ||
          !Proficiency(*GetCitizen(s, p.specialist), ShipSpecialty(p)))) ||
        (!underway && (!p.course.empty() || p.cargo || p.rations || p.leg)) ||
        (underway &&
         (!p.model || (!p.hull && !p.contract.preparation) || p.construction ||
          p.course.size() < 2 || p.course.size() > 3002 ||
          p.destination == p.city || (p.destination < 0 && p.cargo) ||
          (p.phase != "outbound" && p.phase != "return" &&
           p.phase != "loading" && p.phase != "unloading" &&
           p.phase != "ashore" && p.phase != "recall" &&
           p.phase != "distress" && !visit &&
           !(p.destination <= -7 &&
             (p.phase == "shore party" || p.phase == "embarking" ||
              ((p.phase == "inland" || p.phase == "back to camp") &&
               s.survey_camps.at(-p.destination - 7).y))) &&
           !(p.freight.rounds &&
             (p.phase == "collect" || p.phase == "handoff"))) ||
          (visit && (p.cargo || p.destination < 0 ||
                     !s.relations[p.destination].discovered ||
                     Length(p.position - p.course.back()) > 1)) ||
          ((p.phase == "outbound" || p.phase == "return") &&
           p.leg >= int(p.course.size()))))) {
      throw std::runtime_error("Invalid port");
    }
    const auto& job = p.contract;
    if ((p.IsSurvey() && (p.merchant || p.fitting || p.line.trips ||
                          p.freight.rounds || job.client >= 0)) ||
        (SurveyHull(p.works.reserve.model) && p.works.reserve.merchant) ||
        p.spares < 0 ||
        p.spares > (HasAnnex(p, kSupplyDepot) ? 4 : 2) +
                       (p.destination <= -7 ? 2 : 0) ||
        p.stations.size() > 6 || p.soundings < 0 ||
        p.soundings > int(p.stations.size()) || p.water_turns < 0 ||
        p.water_turns > WaterTurns(p.model) ||
        (p.water_turns &&
         (!p.IsSurvey() || !underway || p.phase == "loading")) ||
        (underway &&
         (p.IsSurvey() || p.log.mission == Mission::kFish ||
          p.log.mission == Mission::kTrade ||
          p.log.mission == Mission::kManual ||
          p.log.mission == Mission::kColony ||
          p.log.mission == Mission::kEvacuate) != (p.destination < 0)) ||
        (p.IsSurvey() && underway
             ? (p.stations.empty() ||
                p.stations.back() != int(p.course.size()) - 1 ||
                !GetCitizen(s, p.captain) ||
                !Proficiency(*GetCitizen(s, p.captain), "navigator"))
             : (!p.stations.empty() || p.spares))) {
      throw std::runtime_error("Invalid survey ship");
    }
    int last = 0;
    for (int station : p.stations) {
      if (station <= last || station >= int(p.course.size())) {
        throw std::runtime_error("Invalid survey station");
      }
      last = station;
    }
    const auto& freight = p.freight;
    if (freight.rounds) {
      const auto& t = freight.terms;
      const auto& lot = CurrentLoad(freight);
      if (!underway || visit || job.client >= 0 || p.line.trips ||
          p.works.from_store || p.works.to_store || freight.rounds < 1 ||
          freight.rounds > 5 || !valid_terms(t) || p.destination != t.buyer ||
          p.city == t.source || freight.pickup < 1 ||
          freight.pickup >= int(p.course.size()) - 1 ||
          !AtPier(s, *Harbor(s, t.source), p.course[freight.pickup]) ||
          (freight.returning && !t.back.quantity) ||
          (p.phase != "collect" && p.phase != "handoff" &&
           p.phase != "loading" && p.phase != "outbound" &&
           p.phase != "return" && p.phase != "ashore") ||
          (p.phase == "handoff" && !p.cargo) ||
          (p.phase == "loading" && (p.cargo || freight.returning)) ||
          (p.phase == "outbound" &&
           (freight.returning || bool(p.cargo) != (p.leg > freight.pickup))) ||
          (p.phase == "return" && freight.escrow &&
           (!freight.returning || !p.cargo || p.leg < freight.pickup)) ||
          (p.phase == "collect" &&
           Length(p.position - p.course[freight.returning ? p.course.size() - 1
                                                          : freight.pickup]) >
               1) ||
          (p.phase == "handoff" &&
           Length(p.position -
                  p.course[freight.returning ? freight.pickup
                                             : p.course.size() - 1]) > 1) ||
          (p.phase == "ashore" && freight.escrow) ||
          (p.cargo && (p.good != lot.good || p.cargo != lot.quantity ||
                       !freight.escrow)) ||
          (bool(p.cargo) != (freight.due > 0)) || freight.due < 0 ||
          freight.due > s.turn + 2000 || freight.advance_percent < 10 ||
          freight.advance_percent > 80 || freight.advance_percent % 10 ||
          (freight.departed && (!p.cargo || p.phase == "collect")) ||
          (p.phase == "handoff" && !freight.departed) ||
          (!freight.escrow && p.phase != "return" && p.phase != "ashore") ||
          (freight.escrow &&
           (freight.escrow !=
            Bill(t.back) + (freight.returning ? 0 : Bill(t.outward)) -
                (freight.departed
                     ? lot.price +
                           FreightAdvance(lot.fee, freight.advance_percent)
                     : 0))) ||
          t.outward.quantity * FreightWeight(t.outward.good) >
              ShipCapacity(p) ||
          t.back.quantity * FreightWeight(t.back.good) > ShipCapacity(p)) {
        throw std::runtime_error("Invalid freight job");
      }
    } else if (freight.escrow || freight.departed) {
      throw std::runtime_error("Orphan freight funds");
    }
    const auto& line = p.line;
    if ((p.merchant && (!p.model || p.works.level != kDryDock)) ||
        (p.fitting &&
         (p.merchant || !p.model || !p.construction || p.construction > 2 ||
          p.works.level != kDryDock || p.works.exchanging)) ||
        (p.works.reserve.merchant && !p.works.reserve.model) ||
        (line.trips &&
         (line.trips < 1 || line.trips > 10 || !underway || visit ||
          job.client >= 0 || p.destination < 0 || p.works.from_store ||
          p.works.to_store || line.good < 0 || line.good >= kGoodTypes ||
          line.amount < 1 ||
          line.amount > ShipCapacity(p) / FreightWeight(line.good) ||
          line.back_good < 0 || line.back_good >= kGoodTypes ||
          line.back_amount < 0 ||
          line.back_amount >
              ShipCapacity(p) / FreightWeight(line.back_good)))) {
      throw std::runtime_error("Invalid merchant line");
    }
    if (job.client >= 0) {
      const auto* source = Harbor(s, job.client, job.berth);
      const auto* skipper = Mariner(s, p.captain);
      const bool returning =
          p.phase == "return" || p.phase == "ashore" || p.phase == "recall";
      if (!underway || visit || !source || p.destination < 0 || p.model != 1 ||
          !skipper || skipper->city != p.city ||
          !Proficiency(*skipper, "captain") || job.owner <= 0 ||
          job.client == p.city || job.pickup < 0 ||
          job.pickup >= int(p.course.size()) - 1 ||
          ((job.client != p.destination) != (job.pickup != 0)) ||
          job.quantity < 1 ||
          job.quantity > HoldSize(1) / FreightWeight(p.good) ||
          job.escrow < 0 || job.escrow > 1000000 || job.fee < 2 ||
          job.fee > 10000 || job.goods < 0 || job.goods > 100000 ||
          (job.pickup && job.goods) || job.advance_percent < 10 ||
          job.advance_percent > 80 || job.advance_percent % 10 ||
          (job.departed && !returning && (!p.cargo || p.phase == "loading")) ||
          (!job.departed && p.phase == "unloading") ||
          (!returning &&
           job.escrow !=
               (job.departed
                    ? job.fee - FreightAdvance(job.fee, job.advance_percent)
                    : job.fee + job.goods)) ||
          (returning != (job.escrow == 0)) || job.preparation < 0 ||
          job.preparation > 2 || (job.preparation && p.phase != "loading") ||
          (p.cargo && p.cargo != job.quantity) || p.works.from_store ||
          p.works.to_store ||
          (!returning &&
           (!job.pickup || p.phase == "unloading" ||
            (p.phase == "outbound" && p.leg > job.pickup)) != bool(p.cargo)) ||
          (job.pickup && !AtPier(s, *source, p.course[job.pickup]))) {
        throw std::runtime_error("Invalid sea contract");
      }
      if (job.pickup && (job.escrow || p.cargo)) {
        const auto& shed = source->works;
        if (!bookings.insert(source).second || !shed.trip.empty() ||
            shed.good != p.good ||
            (p.cargo
                 ? shed.stored >
                       PierCapacity(*source) / FreightWeight(p.good) - p.cargo
                 : shed.stored < job.quantity)) {
          throw std::runtime_error("Invalid contracted lot");
        }
      }
    } else if (job.client != -1 || job.escrow || job.preparation ||
               job.pickup || job.quantity) {
      throw std::runtime_error("Orphan sea contract");
    }
    const auto& w = p.works;
    const auto& r = w.reserve;
    const auto& inner = w.inner;
    if (w.annexes < 0 || w.annexes >= (1 << kAnnexCount) ||
        (w.annexes && w.level != kDryDock) || w.building < -1 ||
        w.building >= kAnnexCount ||
        (w.building >= 0 &&
         (w.level != kDryDock || !p.construction || w.rotating ||
          w.exchanging || p.fitting ||
          HasAnnex(p, static_cast<Annex>(w.building)) ||
          p.construction > AnnexPlan(static_cast<Annex>(w.building)).turns)) ||
        (w.rotating && (!HasAnnex(p, kInnerHarbor) || p.construction != 1 ||
                        w.exchanging || p.fitting)) ||
        w.repair_turns < 0 || w.repair_turns > 2 ||
        (w.repair_turns && (!HasAnnex(p, kRepairShop) || !r.model ||
                            r.hull == 100 || w.exchanging || w.rotating)) ||
        (!w.repair_turns && w.repairer >= 0) || inner.model < 0 ||
        inner.model > kLastHull || inner.model == 3 || inner.hull < 0 ||
        inner.hull > 100 || inner.voyages < 0 || inner.launched < 0 ||
        inner.launched > s.turn + 1 ||
        (inner.model
             ? (!HasAnnex(p, kInnerHarbor) || !inner.ship_id || !inner.hull ||
                (inner.merchant && SurveyHull(inner.model)))
             : (inner.ship_id || inner.hull || inner.launched ||
                inner.voyages || inner.merchant)) ||
        w.charts.size() > 64 ||
        (!w.charts.empty() && !HasAnnex(p, kChartRoom)) ||
        std::any_of(w.charts.begin(), w.charts.end(), [](Vec v) {
          return !std::isfinite(Length(v)) || Length(v) > 100000;
        })) {
      throw std::runtime_error("Invalid port facilities");
    }
    const bool sending = w.trip == "send";
    const bool receiving = w.trip == "receive";
    const bool fetching = w.trip == "fetch";
    if (w.level < 0 || w.level > kDryDock ||
        (w.upgrading &&
         (w.level == kDryDock || w.exchanging || !w.trip.empty() ||
          !p.construction || p.construction > NextPierPlan(p).turns)) ||
        (w.exchanging && (w.level != kDryDock || p.construction != 1 ||
                          (!p.model && !r.model))) ||
        r.model < 0 || r.model > kLastHull || r.model == 3 || r.hull < 0 ||
        r.hull > 100 || r.voyages < 0 || r.voyages > 1000000000 ||
        r.launched < 0 || r.launched > s.turn + 1 ||
        (r.model ? (!r.ship_id || !r.hull || w.level != kDryDock)
                 : (r.ship_id || r.hull || r.voyages || r.launched)) ||
        w.good < 0 || w.good >= kGoodTypes || w.stored < 0 || w.load < 0 ||
        w.load > 60 ||
        w.stored > PierCapacity(p) / FreightWeight(w.good) - w.load ||
        (w.to_store && (!p.cargo || p.destination < 0 ||
                        (p.phase != "loading" && p.phase != "outbound" &&
                         p.phase != "unloading"))) ||
        (w.from_store && (p.phase != "loading" || !p.cargo || w.level < 2 ||
                          Length(p.consignment - p.dock) > 1)) ||
        (!w.trip.empty() &&
         (w.level < 2 || (!sending && !receiving && !fetching &&
                          w.trip != "home" && w.trip != "return"))) ||
        (w.trip.empty() != (w.worker < 0)) ||
        ((sending || receiving) != (w.load > 0)) || (receiving && w.stored) ||
        (fetching && !w.stored)) {
      throw std::runtime_error("Invalid port works");
    }
    for (auto v : {p.captain_home, p.sailor_home, p.specialist_home,
                   p.consignment, w.home, w.cart}) {
      if (!std::isfinite(Length(v)) || Length(v) > 100000) {
        throw std::runtime_error("Invalid position");
      }
    }
    Vec previous = p.dock;
    for (size_t index = 0; index < p.course.size(); ++index) {
      const auto v = p.course[index];
      const bool seam =
          MeridianPair(s, previous, v) && p.destination == -6 && p.IsSurvey() &&
          ((p.log.mission == Mission::kCircumnavigate &&
            p.stations.size() == 3 && int(index) == p.stations[1] + 1) ||
           (p.log.mission == Mission::kChart && p.stations.size() >= 2 &&
            int(index) > p.stations.front()));
      if (!std::isfinite(Length(v)) || (!seam && Length(v - previous) > 385)) {
        throw std::runtime_error("Invalid voyage");
      }
      previous = v;
    }
    if (underway) {
      const auto* destination = Harbor(s, p.destination);
      const bool guest =
          destination &&
          std::any_of(s.ports.begin(), s.ports.end(), [&](const Port& pier) {
            return pier.city == p.destination &&
                   AtPier(s, pier, p.course.back());
          });
      if ((!destination && p.destination >= 0) ||
          Length(p.course.front() - p.dock) > 1 ||
          (!guest && p.destination != -6 &&
           Length(p.course.back() -
                  (destination ? destination->dock
                               : SurveyPoint(s, -p.destination))) > 1)) {
        throw std::runtime_error("Invalid sea endpoints");
      }
    }
    if (p.ReturningGroup()) {
      for (int id : p.log.companions) {
        if (id >= 0 && !people.insert(id).second) {
          throw std::runtime_error("Duplicate passenger");
        }
      }
    }
    for (int id : {p.captain, p.sailor, p.specialist, p.log.settler,
                   p.log.survivor, p.builder, w.worker, w.repairer}) {
      if (id >= 0 &&
          (!(id == p.captain && job.client >= 0 ? Mariner(s, id)
                                                : GetCitizen(s, id)) ||
           !people.insert(id).second)) {
        throw std::runtime_error("Invalid crew");
      }
    }
  }
  ValidateOcean(s);
  for (const auto& wreck : s.wrecks) {
    if (wreck.ReturningGroup()) {
      for (int id : wreck.log.companions) {
        if (id < 0) {
          continue;
        }
        const auto* passenger = GetCitizen(s, id);
        if (!passenger || passenger->state != "dead" ||
            !people.insert(id).second) {
          throw std::runtime_error("Invalid lost evacuation party");
        }
      }
    }
    if (wreck.log.raft_turns) {
      const auto* captain = GetCitizen(s, wreck.captain);
      if (!wreck.IsSurvey() || wreck.log.raft_turns < 1 ||
          wreck.log.raft_turns > 180 || !captain ||
          captain->state != "active" ||
          Length(captain->position - wreck.position) > 1 ||
          SettledAbroad(s, wreck.captain) ||
          !people.insert(wreck.captain).second) {
        throw std::runtime_error("Invalid life raft");
      }
    }
    if (wreck.log.settler >= 0) {
      const auto* passenger = GetCitizen(s, wreck.log.settler);
      if (!passenger || passenger->state != "dead" ||
          !(wreck.log.mission == Mission::kEvacuate
                ? wreck.log.pickup == wreck.log.settler
                : wreck.log.mission == Mission::kColony && wreck.log.kit) ||
          !people.insert(wreck.log.settler).second) {
        throw std::runtime_error("Invalid lost settler");
      }
    }
    const auto* specialist = GetCitizen(s, wreck.specialist);
    if ((wreck.specialist >= 0) != (!ShipSpecialty(wreck).empty()) ||
        (wreck.specialist >= 0 && (!specialist || specialist->state != "dead" ||
                                   !people.insert(wreck.specialist).second))) {
      throw std::runtime_error("Invalid lost specialist");
    }
    if (wreck.phase != "wreck" || wreck.hull || wreck.model < 1 ||
        wreck.model > kLastHull || wreck.model == 3 || wreck.city < 0 ||
        wreck.city >= int(s.stocks.size()) || wreck.good < 0 ||
        wreck.good >= kGoodTypes || wreck.cargo < 0 ||
        wreck.cargo > ShipCapacity(wreck) / FreightWeight(wreck.good) ||
        !std::isfinite(Length(wreck.position)) ||
        Length(wreck.position) > 100000) {
      throw std::runtime_error("Invalid wreck");
    }
  }
}
}  // namespace frontier
