#include "sea_trade.hpp"

#include <algorithm>

#include "conditions.hpp"
#include "progress.hpp"
#include "vessels.hpp"

namespace frontier {
namespace {
constexpr int kLeg = 192;
constexpr int kCrossing = 10;
Vec North(int city, int distance) {
  return Settlements().at(city).pos + Vec{0, -static_cast<float>(distance)};
}
bool Clear(const Save& s, int city, int from, int to) {
  for (int distance = from; distance <= to; distance += 12) {
    for (float side : {-18.f, 0.f, 18.f}) {
      if (!OpenWater(s, North(city, distance) + Vec{side, 0})) {
        return false;
      }
    }
  }
  return true;
}
}  // namespace
int NorthDock(const Save& s, int city) {
  // The two lakes do not reach the ocean. Restrict charters to a short
  // shore approach and an uninterrupted, hull-wide northern shipping lane.
  if (Settlements().at(city).pos.y > -1800) {
    return 0;
  }
  for (int d = 12; d <= 720; d += 12) {
    const auto t = TerrainAt(North(city, d), s.seed);
    if (t == Terrain::kShallow || t == Terrain::kDeep) {
      const int dock = d + 48;
      return Clear(s, city, dock, dock + kCrossing * kLeg) ? dock : 0;
    }
  }
  return 0;
}
Vec CharterPosition(const Save& s, int city) {
  const auto& ship = s.exchange.accounts.at(city).ship;
  return North(city, ship.dock + ship.leg * kLeg);
}
void SailCharter(Save& s, int city) {
  if (s.turn_steps != 1) {
    return;
  }
  auto& a = s.exchange.accounts[city];
  auto& ship = a.ship;
  if (!ship.cargo || s.relations[city].treaty == Treaty::kSuspended) {
    return;
  }
  if (ship.leg < 0) {
    if (!Interrupted(s, city, Hazard::kFlood) &&
        NorthDock(s, city) == ship.dock) {
      ship.leg = 0;
    }
    return;
  }
  auto& house = s.exchange.houses[ship.house];
  if (ship.leg < kCrossing) {
    if (Interrupted(s, city, Hazard::kGale)) {
      if (!ship.damage) {
        ship.damage = 1;
        RecordHistory(s, "charter",
                      "Gale damaged the charter; a second hit will sink it",
                      city);
        return;
      }
      const int claim =
          ship.insured ? std::min(6, 10000000 - s.treasury[city]) : 0;
      house.cash += ship.escrow - claim;
      s.treasury[city] += claim;
      a.trade += claim;
      RecordHistory(s, "wreck",
                    "Charter lost with all cargo · insurance paid " +
                        std::to_string(claim),
                    city, -1, -1, 0, claim);
      const auto next = ship.next;
      ship = {};
      ship.next = next;
      return;
    }
    const int start = ship.dock + ship.leg * kLeg;
    if (!Clear(s, city, start, start + kLeg)) {
      return;
    }
    ++ship.leg;
  }
  if (ship.leg == kCrossing && s.treasury[city] <= 10000000 - ship.escrow) {
    house.inventory += ship.cargo;
    ++house.delivered;
    s.treasury[city] += ship.escrow;
    a.trade += ship.escrow;
    RecordHistory(s, "charter", "North Sea cargo received; escrow released",
                  city, -1, -1, 0, ship.escrow);
    const auto next = ship.next;
    ship = {};
    ship.next = next;
  }
}
}  // namespace frontier
