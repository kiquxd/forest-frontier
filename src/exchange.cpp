#include "exchange.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

#include "adventure.hpp"
#include "careers.hpp"
#include "conditions.hpp"
#include "discoveries.hpp"
#include "freight.hpp"
#include "geometry.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "progress.hpp"
#include "sea_trade.hpp"
#include "settlement_system.hpp"

namespace frontier {
using std::to_string;
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Loan, principal, rate, balance, installment,
                                   collateral, due, barred_until, late,
                                   extended)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MineSite, x, y, serviced, built)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Deposit, sites, origin, load, returning,
                                   worker, steps, remaining, secondary, shaft,
                                   mined, target, scrap, furnace, recovered,
                                   lost, used, opening, last_use)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SeaCharter, house, cargo, escrow, dock, leg,
                                   damage, insured, next)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Statement, sales, running, investment,
                                   upkeep, trade, financing, repairs, wood,
                                   cash, billed, timber_sales, kits,
                                   timber_lots, potential)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(TownAccounts, import_request, opening,
                                   previous, change, sales, operations, upkeep,
                                   trade, financing, bid, reputation, loan,
                                   deposit, ship, maintenance_kit, kits_used,
                                   trust, tier, capital_sum, repairs, mill_wood,
                                   timber_sales, mill_cost, boundary, latest,
                                   prior, timber_lots, potential)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(
    TradingHouse, customer, cargo, shifts, orders, cash, delivered, missed,
    inventory, kits, manufactured, local_sales, overseas_sales,
    overseas_revenue, collections, last_lots, extra_paid, lost_orders,
    idle_value, partner, priority_until, privileges, rebates, discounts)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Tender, table, floor, bonus, urgency,
                                   idle_value, cover, supplier, signed_price,
                                   delivered, missed)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SupplyAward, city, house, price, remaining,
                                   due, advance, bond)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Exchange, accounts, houses, award,
                                   port_wages, tender)
std::string ScrapKey(int good) {
  return "scrap:" + to_string(good);
}
int ScrapGood(const std::string& product) {
  if (product.starts_with("scrap:")) {
    for (int good : kSalvageGoods) {
      if (product == ScrapKey(good)) {
        return good;
      }
    }
  }
  return -1;
}
namespace {
constexpr std::array kNames{"North Sea Shipwrights", "Marshland Weavers",
                            "Royal Academy"};
constexpr std::array kGoods{0, 3, 7};
constexpr std::array kProducts{"Joinery kit", "Roofing kit", "Wiring kit"};
constexpr std::array kLots{4, 4, 1};
constexpr int kCycle = 120;
constexpr int kClose = 12;
constexpr int kShipments = 3;
constexpr int kBond = 3;
constexpr int kWage = 2;
constexpr int kShelf = 6;
constexpr std::array kTables{"Micro", "Small", "Medium", "Large", "Grand"};
constexpr std::array kUrgency{"Low", "Normal", "High", "Critical", "Emergency"};
int Tier(int64_t capital) {
  constexpr std::array kLimits{100, 250, 500, 1000};
  return std::upper_bound(kLimits.begin(), kLimits.end(), capital) -
         kLimits.begin();
}
int64_t Capital(const Save& save, int city) {
  return static_cast<int64_t>(save.treasury[city]) +
         (city == save.home_city ? save.coins : 0);
}
int Ore(const Save& s, int city) {
  const auto v = Hash(s.seed + city * 3791 + 8881) % 10;
  return v < 6 ? 7 : v < 9 ? 6 : 8;
}
int Reserve(const Save& s, int city) {
  return 6 + Hash(s.seed + city * 3791 + 8882) % 13;
}
int VeinSize(const Save& s, int city, int good) {
  if (good == Ore(s, city)) {
    return Reserve(s, city);
  }
  return 6 + static_cast<int>(
                 (Hash(s.seed + city * 3791 + good * 7919 + 8883) >> 8) % 13);
}
bool Available(const Save& s, int city, const Citizen& worker) {
  if (SeaDuty(s, worker.npc)) {
    return false;
  }
  if (worker.city != city || worker.state != "active" || worker.health <= 0 ||
      worker.underwater || worker.order.kind != "idle" || worker.lessons ||
      SurfaceCityAt(s, worker.position) != city || worker.practice.empty() ||
      (s.research_left && Proficiency(worker, "school")) ||
      s.cabinets[city].rules.rest == worker.npc) {
    return false;
  }
  return std::none_of(s.production.begin(), s.production.end(),
                      [&](const auto& job) {
                        return job.source == city &&
                               WorkshopArtisan(s, job) == worker.npc;
                      }) &&
         std::none_of(s.citizens.begin(), s.citizens.end(),
                      [&](const auto& pupil) {
                        return pupil.lessons && pupil.teacher == worker.npc;
                      });
}
int& Seam(Deposit& d, int primary, int good) {
  return primary == good ? d.remaining : d.secondary[good - 6];
}
// Within the settlement clearing prefer mineral-bearing bedrock and raised
// ridges. Keep the 355-unit wall ring and the warehouse approach free.
MineSite Prospect(const Save& s, int city, int good) {
  const Vec center = Settlements()[city].pos;
  const auto buildings = MakeBuildings();
  MineSite best;
  float score = -1;
  for (int x = -6; x <= 6; ++x) {
    for (int y = -6; y <= 6; ++y) {
      const int tx = static_cast<int>(std::floor(center.x / kTileSize)) + x;
      const int ty = static_cast<int>(std::floor(center.y / kTileSize)) + y;
      Vec p{(tx + .5f) * kTileSize, (ty + .5f) * kTileSize};
      const float radius = Length(p - center);
      if (radius < 123 || radius > 280 || Length(p - FreightDepot(city)) < 98 ||
          MineOccupied(s, p, 92) || TerrainAt(p, s.seed) != Terrain::kForest) {
        continue;
      }
      auto close = [&](Vec q) { return Length(p - q) < 92; };
      if (std::any_of(buildings.begin(), buildings.end(),
                      [&](const auto& b) { return close(b.pos); }) ||
          std::any_of(s.facilities.begin(), s.facilities.end(),
                      [&](const auto& f) { return close(f.position); }) ||
          std::any_of(s.buildings.begin(), s.buildings.end(),
                      [&](const auto& b) { return close(b.position); }) ||
          std::any_of(s.citizens.begin(), s.citizens.end(),
                      [&](const auto& c) {
                        return Length(p - c.position) < 44 ||
                               (c.order.exact && Length(p - c.order.site) < 48);
                      }) ||
          std::any_of(
              s.local_artisans.begin(), s.local_artisans.end(),
              [&](const auto& c) { return Length(p - c.position) < 44; }) ||
          std::any_of(s.freight_carts.begin(), s.freight_carts.end(),
                      [&](const auto& cart) {
                        return Length(p - cart.position) < 54;
                      })) {
        continue;
      }
      bool road = false;
      for (const auto& r : s.roads) {
        for (size_t i = 1; i < r.points.size(); ++i) {
          road |= SegmentDistance(p, r.points[i - 1], r.points[i]) < 60;
        }
      }
      if (road) {
        continue;
      }
      int rock = 0;
      for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
          auto roll = ObjectId(tx + dx, ty + dy, s.seed) % 100;
          rock += roll == 93 ? 4 : (roll >= 14 && roll < 18);
        }
      }
      const float ridge = ElevationAt(p, s.seed);
      const auto biome = BiomeAt(p, s.seed);
      const float rank = 10 + rock * 2 + ridge * (good == 8 ? 20 : 10) +
                         (biome == Biome::kHighlands ? 8
                          : biome == Biome::kMarsh   ? -6
                                                     : 0);
      if (rank > score) {
        best = {p.x, p.y, s.turn, false};
        score = rank;
      }
    }
  }
  return best;
}
struct MineOrder {
  std::string name;
  int shifts;
  int wood;
  int coins;
};
MineOrder MiningTerms(const Save& s, int city, int good) {
  const auto& d = s.exchange.accounts[city].deposit;
  const int left = good == Ore(s, city) ? d.remaining : d.secondary[good - 6];
  if (d.remaining < 0) {
    return {"Survey", 3, 2, 0};
  }
  if (left < 0) {
    return {"Prospect", 6, 4, 3};
  }
  const auto& site = d.sites[good - 6];
  const int repair = Disused(s, site) ? 2 : 0;
  if (left) {
    return {repair       ? "Rebrace & extract"
            : site.built ? "Extract"
                         : "Build & extract",
            5 + repair, 2 + repair, 0};
  }
  if (!d.shaft[good - 6]) {
    return {"Sink shaft", 12 + repair, 12 + repair, 15};
  }
  return {repair ? "Repair & mine" : "Deep mine", 9 + repair, 4 + repair, 2};
}
const char* FieldSkill(const Save& s, int city, int good) {
  const auto& d = s.exchange.accounts[city].deposit;
  const int left = good == Ore(s, city) ? d.remaining : d.secondary[good - 6];
  return left < 0 ? "geology" : "mining";
}
Action StartField(Save& s, int city, int good = -1) {
  auto& d = s.exchange.accounts[city].deposit;
  if (good < 0) {
    if (!d.remaining) {
      return {false, "Choose a deep shaft or another seam"};
    }
    good = Ore(s, city);
  } else if (d.remaining < 0) {
    return {false, "Survey the primary seam first"};
  }
  const auto terms = MiningTerms(s, city, good);
  if (d.steps || s.stocks[city][0] < terms.wood ||
      s.treasury[city] < terms.coins) {
    return {false, "Need idle crew, " + to_string(terms.wood) + " wood and " +
                       to_string(terms.coins) + " town coins"};
  }
  auto& workers = OwnsCity(s, city) ? s.citizens : s.local_artisans;
  const auto skill = FieldSkill(s, city, good);
  Citizen* best = nullptr;
  for (auto& worker : workers) {
    if (!Available(s, city, worker) || !Proficiency(worker, skill)) {
      continue;
    }
    if (!best || Proficiency(worker, skill) > Proficiency(*best, skill)) {
      best = &worker;
    }
  }
  if (best) {
    auto& worker = *best;
    auto& site = d.sites[good - 6];
    if (site.serviced < 0) {
      site = Prospect(s, city, good);
      if (site.serviced < 0) {
        return {false, "No open bedrock clear of roads and buildings"};
      }
    }
    d.origin = {worker.position.x, worker.position.y};
    worker.order = {};
    worker.order.status = "Walking to the claim";
    s.stocks[city][0] -= terms.wood;
    s.treasury[city] -= terms.coins;
    s.region_fund += terms.coins;
    s.exchange.accounts[city].operations += terms.coins;
    d.worker = worker.npc;
    d.target = good;
    d.steps = terms.shifts;
    RecordHistory(s, "geology", terms.name + " started", city, worker.npc, -1,
                  0, -terms.coins);
    return {true, Profession(skill) + " assigned"};
  }
  return {false, "Need an idle " + Profession(skill) +
                     " in town · Production > School"};
}
const Facility* Furnace(const Save& s, int city, const Citizen& worker) {
  const auto pos = worker.npc == s.controlled_npc ? s.player : worker.position;
  for (const auto& site : s.facilities) {
    if (site.city == city && site.id == worker.workplace &&
        site.kind == "forge" && !site.mothballed &&
        Length(pos - site.position) <= 112 &&
        Proficiency(worker, "forge") > 0) {
      return &site;
    }
  }
  return nullptr;
}
const Citizen* Recycler(const Save& s, int city) {
  const auto& workers = OwnsCity(s, city) ? s.citizens : s.local_artisans;
  const Citizen* best = nullptr;
  for (const auto& worker : workers) {
    if (Available(s, city, worker) && Furnace(s, city, worker) &&
        (!best || Proficiency(worker, "forge") > Proficiency(*best, "forge"))) {
      best = &worker;
    }
  }
  return best;
}
int Batch(const Citizen& worker) {
  return std::array{0, 3, 4, 6}[Proficiency(worker, "forge")];
}
Action Recycle(Save& s, int city, int good) {
  auto& d = s.exchange.accounts[city].deposit;
  const auto* smith = Recycler(s, city);
  if (d.steps || !smith || s.stocks[city][0] < 2) {
    return {false, "Need an idle smith at an open forge and two wood"};
  }
  const int batch = Batch(*smith);
  auto& store = s.city_products[city];
  const auto key = ScrapKey(good);
  if (!store.contains(key) || store.at(key) < batch) {
    return {false, "Need " + to_string(batch) + " scrap"};
  }
  store.at(key) -= batch;
  s.stocks[city][0] -= 2;
  d.worker = smith->npc;
  d.target = good;
  d.scrap = batch;
  d.furnace = smith->workplace;
  d.steps = 4;
  RecordHistory(
      s, "recycling",
      "Reserved " + to_string(batch) + " " + GoodName(good) + " scrap", city,
      d.worker);
  return {true, "Scrap and fuel reserved for four forge shifts"};
}
void FieldShift(Save& s, int city) {
  auto& d = s.exchange.accounts[city].deposit;
  if (!d.steps || Interrupted(s, city, Hazard::kBreakdown) ||
      Interrupted(s, city, Hazard::kFlood)) {
    return;
  }
  auto& workers = OwnsCity(s, city) ? s.citizens : s.local_artisans;
  const auto found =
      std::find_if(workers.begin(), workers.end(),
                   [&](const auto& w) { return w.npc == d.worker; });
  if (found == workers.end() || !Available(s, city, *found)) {
    return;
  }
  const int good = d.target;
  if (d.scrap) {
    const auto* site = Furnace(s, city, *found);
    if (!site || site->id != d.furnace || Batch(*found) < d.scrap ||
        s.stocks[city][good] > 1000000 - (d.scrap - 1)) {
      return;
    }
    for (auto& forge : s.facilities) {
      if (forge.id == d.furnace && forge.active_turn != s.turn) {
        forge.active_turn = s.turn;
        ++forge.shifts;
      }
    }
    if (--d.steps) {
      return;
    }
    const int index = good == 10 ? 3 : good - 6;
    s.stocks[city][good] += d.scrap - 1;
    d.recovered[index] += d.scrap - 1;
    ++d.lost[index];
    RecordHistory(s, "recycling",
                  "Recovered " + to_string(d.scrap - 1) + " " + GoodName(good) +
                      " · 1 lost",
                  city, d.worker);
    d.worker = d.target = -1;
    d.furnace = 0;
    d.scrap = 0;
    return;
  }
  const int index = good - 6;
  auto& site = d.sites[index];
  if (d.steps == 1) {
    if (!d.returning ||
        Length(found->position - Vec{d.origin[0], d.origin[1]}) > .1f) {
      return;
    }
    found->order = {};
    d.returning = false;
    d.steps = 0;
    d.worker = d.target = -1;
    return;
  }
  const auto skill = FieldSkill(s, city, good);
  if (!Proficiency(*found, skill) ||
      Length(found->position - Vec{site.x, site.y}) > 68) {
    return;
  }
  auto& left = Seam(d, Ore(s, city), good);
  const int quantity = d.shaft[index] ? 2 : std::clamp(left, 0, 3);
  if (left >= 0) {
    if (Disused(s, site) && d.steps > MiningTerms(s, city, good).shifts - 1) {
      --d.steps;
      return;
    }
    site.built = true;
    site.serviced = s.turn;
  }
  if (--d.steps > 1) {
    return;
  }
  found->order = {};
  CreditPractice(*found, skill);
  d.returning = !quantity;
  d.load = quantity;
  if (left < 0) {
    const auto geology = Hash(s.seed + city * 3791 + good * 7919 + 8883);
    if (good != Ore(s, city) && left == -1 && geology % 4 == 0) {
      left = -2;
      RecordHistory(s, "geology",
                    std::string("Dry bore for ") + GoodName(good) +
                        "; adjacent ridge mapped",
                    city, d.worker);
    } else {
      left = VeinSize(s, city, good);
      Discover(s, std::string("Seam: ") + GoodName(good), {site.x, site.y},
               city, d.worker, s.owners[city]);
      RecordHistory(s, "geology",
                    "Located " + to_string(left) + " " + GoodName(good), city,
                    d.worker);
    }
  } else if (!quantity) {
    d.shaft[index] = true;
    RecordHistory(s, "geology",
                  std::string("Opened deep shaft: ") + GoodName(good), city,
                  d.worker);
  } else {
    if (left > 0) {
      left -= quantity;
    }
    d.mined[index] += quantity;
    RecordHistory(s, "geology",
                  "Extracted " + to_string(quantity) + " " + GoodName(good),
                  city, d.worker);
  }
}
// Ten percent rounded up for a short note, twenty for a longer term.
int Repayment(int principal, int rate) {
  return principal + (principal * rate + 99) / 100;
}
int Interval(const Loan& loan) {
  return loan.rate == 10 ? 30 : 60;
}
bool Privileged(const Tender& tender) {
  return tender.urgency == Urgency::kEmergency && tender.bonus > 0;
}
int Bond(const Tender& tender) {
  return tender.bonus && tender.urgency >= Urgency::kCritical ? 2 : kBond;
}
int FreeCash(const Exchange& x, int house) {
  const auto& d = x.award;
  const auto& h = x.houses[house];
  return h.cash - (h.partner >= 0) -
         (d.city >= 0 && d.house == house
              ? d.price * d.remaining - d.advance + Privileged(x.tender)
              : 0);
}
Action Borrow(Save& s, int c, int rate) {
  auto& x = s.exchange;
  auto& a = x.accounts[c];
  constexpr int kPrincipal = 22;
  constexpr int kPledge = 6;
  if (a.loan.balance || s.turn < a.loan.barred_until || a.reputation <= -3 ||
      FreeCash(x, 0) < kPrincipal + 50 || s.stocks[c][0] < kPledge ||
      s.treasury[c] > 10000000 - kPrincipal ||
      s.relations[c].treaty == Treaty::kSuspended) {
    return {false,
            "Loan declined: check trust, prior debt, security, peace and "
            "lender funds"};
  }
  const int debt = Repayment(kPrincipal, rate);
  a.loan = {kPrincipal,     rate,    debt,
            (debt + 2) / 3, kPledge, s.turn + (rate == 10 ? 60 : 120)};
  s.stocks[c][0] -= kPledge;
  s.treasury[c] += kPrincipal;
  x.houses[0].cash -= kPrincipal;
  a.financing += kPrincipal;
  RecordHistory(
      s, "loan",
      "Shipwrights lent 22 against six wood · repay " + to_string(debt), c, -1,
      -1, 0, kPrincipal);
  return {true, "Loan signed; six wood pledged"};
}
Action Service(Save& s, int c, bool early) {
  auto& a = s.exchange.accounts[c];
  auto& loan = a.loan;
  auto& bank = s.exchange.houses[0];
  const int payment =
      early ? loan.balance : std::min(loan.balance, loan.installment);
  if (!payment) {
    return {false, "No loan"};
  }
  if (s.treasury[c] < payment ||
      (payment == loan.balance && s.stocks[c][0] > 1000000 - loan.collateral)) {
    if (early) {
      return {false, "Need cash and room for collateral"};
    }
    if (!loan.late) {
      loan.late = true;
      loan.due += 15;
      RecordHistory(s, "loan", "Overdue installment · 15 turns to cure", c);
    } else {
      bank.inventory += loan.collateral;
      loan = {};
      loan.barred_until = s.turn + 360;
      a.reputation = std::max(-4, a.reputation - 2);
      RecordHistory(s, "default",
                    "Six pledged wood seized · credit suspended for 360 turns",
                    c);
    }
    return {false, "Payment missed"};
  }
  s.treasury[c] -= payment;
  a.financing -= payment;
  bank.cash += payment;
  loan.balance -= payment;
  loan.late = false;
  loan.due += Interval(loan);
  if (!loan.balance) {
    s.stocks[c][0] += loan.collateral;
    loan = {};
  }
  RecordHistory(
      s, "loan",
      loan.balance ? "Loan installment" : "Loan repaid; wood released", c, -1,
      -1, 0, -payment);
  return {true, "Loan payment sent"};
}
Action Extend(Save& s, int c) {
  auto& l = s.exchange.accounts[c].loan;
  if (!l.late || l.extended) {
    return {false, "No extension available"};
  }
  l.extended = true;
  l.balance += 2;
  l.installment += 2;
  l.due += 60;
  RecordHistory(s, "loan", "Extension: 60 turns for two extra coins", c);
  return {true, "Debt rescheduled"};
}
int Buyer(const Save& save) {
  return save.turn / kCycle % 3;
}
// Only the currently published tender changes; signed prices never float.
int Market(const Save& save) {
  if (save.turn < kCycle) {
    return 0;
  }
  return Hash(save.seed + save.turn / kCycle * 11213) % 8;
}
int Premium(const Save& save) {
  return (Market(save) == 1 ? 2 : 0) + save.exchange.tender.bonus;
}
int Ceiling(const Save& save) {
  return Market(save) == 2 ? 4 : 6;
}
std::string Bulletin(const Save& save) {
  switch (Market(save)) {
    case 1:
      return "Urgent procurement · +2 per delivered lot";
    case 2:
      return "Credit squeeze · base ask capped at 4";
    case 3:
      return "Port embargo · no tender or imports";
    default:
      return "Normal trading · base ask capped at 6";
  }
}
int KitPrice(const Save& save) {
  return Market(save) == 1 ? 7 : Market(save) == 2 ? 5 : 6;
}
struct PortLot {
  int good;
  int house;
  int quantity;
  int price;
};
constexpr std::array<PortLot, 8> kPortLots{{{1, 0, 8, 9},
                                            {6, 0, 4, 12},
                                            {10, 0, 3, 18},
                                            {7, 1, 3, 12},
                                            {9, 1, 3, 16},
                                            {8, 2, 2, 14},
                                            {11, 2, 1, 20},
                                            {12, 2, 1, 26}}};
const PortLot* ImportLot(int good) {
  for (const auto& lot : kPortLots) {
    if (lot.good == good) {
      return &lot;
    }
  }
  return nullptr;
}
int PortPrice(const Save& save, const PortLot& lot) {
  return lot.price + (Market(save) == 1 ? 3 : Market(save) == 2 ? -2 : 0);
}
bool ImportOpen(const Save& s, int city, const PortLot& lot) {
  return s.turn % kCycle < kClose && Market(s) != 3 &&
         s.relations[city].treaty != Treaty::kSuspended &&
         s.exchange.houses[lot.house].customer < 0 &&
         s.treasury[city] >= PortPrice(s, lot) &&
         s.stocks[city][lot.good] <= 1000000 - lot.quantity;
}
// One overseas crew per firm. Buyers submit sealed requests at posted prices.
// The seller compares funded orders only; losing requests cost nothing.
void SettleImports(Save& s) {
  auto& x = s.exchange;
  for (auto& house : x.houses) {
    if (house.customer < 0 || Market(s) == 3 ||
        s.relations[house.customer].treaty == Treaty::kSuspended) {
      continue;
    }
    const auto& lot = *ImportLot(house.cargo);
    auto& stock = s.stocks[house.customer][lot.good];
    if (house.shifts > 1) {
      --house.shifts;
      continue;
    }
    if (stock > 1000000 - lot.quantity) {
      continue;
    }
    stock += lot.quantity;
    RecordHistory(
        s, "import",
        "Port delivered " + to_string(lot.quantity) + " " + GoodName(lot.good),
        house.customer);
    house.shifts = 0;
    house.customer = house.cargo = -1;
  }
  if (s.turn % kCycle != kClose - 1) {
    return;
  }
  std::array<int, 3> winners{-1, -1, -1};
  auto rank = [&](int city) {
    const auto& lot = *ImportLot(x.accounts[city].import_request);
    return std::pair{PortPrice(s, lot), Hash(s.seed + s.turn + city * 7919)};
  };
  for (int city = 0; city < static_cast<int>(x.accounts.size()); ++city) {
    const auto* lot = ImportLot(x.accounts[city].import_request);
    if (!lot || !ImportOpen(s, city, *lot)) {
      continue;
    }
    int& winner = winners[lot->house];
    if (winner < 0 || rank(city) > rank(winner)) {
      winner = city;
    }
  }
  for (int city = 0; city < static_cast<int>(x.accounts.size()); ++city) {
    auto& a = x.accounts[city];
    const auto* lot = ImportLot(a.import_request);
    if (!lot) {
      continue;
    }
    a.import_request = -1;
    if (winners[lot->house] != city) {
      RecordHistory(s, "import", "Port order lapsed without payment", city);
      continue;
    }
    auto& h = x.houses[lot->house];
    const int price = PortPrice(s, *lot);
    s.treasury[city] -= price;
    a.trade -= price;
    h.cash += price - kWage;
    x.port_wages += kWage;
    ++h.orders;
    h.customer = city;
    h.cargo = lot->good;
    h.shifts = 8;
    RecordHistory(s, "import",
                  std::string(kNames[lot->house]) + " accepted " +
                      GoodName(lot->good) + " order",
                  city, -1, -1, 0, -price);
  }
}
bool Available(const TradingHouse& h, int city) {
  return h.kits > (h.partner >= 0 && h.partner != city ? 1 : 0);
}
int PurchasePrice(const Save& save, int city, int seller) {
  return KitPrice(save) -
         (save.exchange.houses[seller].partner == city ? 2 : 0);
}
void ClearPrivilege(TradingHouse& house) {
  house.partner = -1;
  house.priority_until = 0;
}
Action Redeem(Save& save, int city, int seller) {
  auto& h = save.exchange.houses[seller];
  if (h.partner != city || save.treasury[city] >= 10000000) {
    return {false, "No redeemable supplier right"};
  }
  --h.cash;
  ++save.treasury[city];
  ++save.exchange.accounts[city].trade;
  ++h.rebates;
  ClearPrivilege(h);
  RecordHistory(save, "trade",
                std::string(kNames[seller]) + " paid a supplier rebate", city,
                -1, -1, 0, 1);
  return {true, "Supplier right exchanged for one coin"};
}
// A preferred seller can lose an order even when a competitor fills it.
// Bound foregone contribution by the output of one tender. It is an estimate,
// never a cash transfer or a guaranteed future sale.
void MissedSale(Exchange& x, int seller, int price) {
  auto& h = x.houses[seller];
  if (!h.kits && h.inventory < kLots[seller] && h.lost_orders < kShipments) {
    ++h.lost_orders;
    h.idle_value += price - kWage;
  }
}
Action ImportKit(Save& save, int city, int seller) {
  auto& x = save.exchange;
  auto& h = x.houses[seller];
  auto& a = x.accounts[city];
  const int price = PurchasePrice(save, city, seller);
  if (a.maintenance_kit >= 0 || !Available(h, city) ||
      save.treasury[city] < price || Market(save) == 3 ||
      save.relations[city].treaty == Treaty::kSuspended) {
    return {false, "Need an open market, funds, supply and an empty kit slot"};
  }
  --h.kits;
  if (h.partner == city) {
    ++h.discounts;
    ClearPrivilege(h);
  }
  ++h.local_sales;
  a.maintenance_kit = seller;
  save.treasury[city] -= price;
  a.trade -= price;
  h.cash += price;
  RecordHistory(save, "import",
                std::string(kProducts[seller]) + " from " + kNames[seller] +
                    " · next upkeep -8",
                city, -1, -1, 0, -price);
  return {true, "Imported maintenance kit; next upkeep reduced by eight"};
}
void SeekKit(Save& save, int city) {
  const auto& a = save.exchange.accounts[city];
  const auto& office = save.cabinets[city];
  for (int seller = 0; seller < 3; ++seller) {
    const auto& h = save.exchange.houses[seller];
    if (h.partner == city && h.priority_until <= save.turn + 1) {
      Redeem(save, city, seller);
    }
  }
  // Each town requests quotes on its own day, without observing future offers.
  const auto visit =
      Hash(save.seed + city * 919 + save.turn / kMaintenancePeriod * 337);
  if (save.turn % kMaintenancePeriod != visit % kMaintenancePeriod ||
      !office.rules.purchases || a.maintenance_kit >= 0 || a.loan.late ||
      save.treasury[city] <
          40 + BuildingCost(save, city) + a.loan.installment) {
    return;
  }
  for (int i = 0; i < 3; ++i) {
    if (save.exchange.houses[i].partner == city &&
        office.spending_limit >= PurchasePrice(save, city, i) &&
        ImportKit(save, city, i).ok) {
      return;
    }
  }
  if (office.spending_limit < KitPrice(save)) {
    return;
  }
  for (int n = 0; n < 3; ++n) {
    const int seller = (visit / kMaintenancePeriod + n) % 3;
    if (!n && Market(save) != 3 &&
        save.relations[city].treaty != Treaty::kSuspended) {
      MissedSale(save.exchange, seller, KitPrice(save));
    }
    if (save.exchange.houses[seller].kits && ImportKit(save, city, seller).ok) {
      return;
    }
  }
}
void RunFactories(Save& save) {
  auto& x = save.exchange;
  const auto day = save.turn + 1;
  if (day % 12 != 5) {
    return;
  }
  // One line per house. Finished stock cannot expand without orders, and
  // wages may not draw on funds already promised to a tender winner.
  for (int i = 0; i < 3; ++i) {
    auto& h = x.houses[i];
    if (h.inventory >= kLots[i] && h.kits < kShelf && FreeCash(x, i) >= kWage) {
      h.inventory -= kLots[i];
      h.cash -= kWage;
      x.port_wages += kWage;
      ++h.kits;
      ++h.manufactured;
    }
  }
  // Port customers prefer a particular supplier but accept a substitute.
  // A local embargo does not close overseas shops.
  const auto order = Hash(save.seed + day * 1777);
  if (order % 5 == 0) {
    return;
  }
  const int price = 5 + (order / 15) % 4;
  if (x.port_wages < price) {
    return;
  }
  MissedSale(x, (order / 5) % 3, price);
  for (int n = 0; n < 3; ++n) {
    auto& seller = x.houses[(order / 5 + n) % 3];
    if (!Available(seller, -1)) {
      continue;
    }
    x.port_wages -= price;
    seller.cash += price;
    --seller.kits;
    ++seller.overseas_sales;
    seller.overseas_revenue += price;
    break;
  }
}
void Publish(Save& save) {
  auto& x = save.exchange;
  const int buyer = Buyer(save);
  const auto& h = x.houses[buyer];
  // The founding towns normally all start at Small. Thereafter use the
  // same five-table rotation for every buyer.
  const int table = save.turn ? save.turn / kCycle % 5 : 1;
  auto& offer = x.tender;
  offer = {table, table};
  offer.cover = h.inventory / kLots[buyer] + h.kits;
  offer.idle_value = h.idle_value;
  if (offer.cover >= kShipments) {
    offer.urgency = Urgency::kLow;
  } else if (!offer.cover) {
    if (h.last_lots == kShipments) {
      offer.urgency = Urgency::kHigh;
    } else {
      offer.urgency = h.last_lots == 0 && h.lost_orders == kShipments
                          ? Urgency::kEmergency
                          : Urgency::kCritical;
    }
  }
}
bool Admitted(const Exchange& x, int city) {
  const int tier = x.accounts[city].tier;
  return x.tender.urgency != Urgency::kLow && tier >= x.tender.floor &&
         tier <= x.tender.table;
}
bool Eligible(const Save& save, int city, int price) {
  const int buyer = Buyer(save);
  return Admitted(save.exchange, city) && save.turn % kCycle < kClose &&
         save.exchange.award.city < 0 &&
         save.relations[city].treaty != Treaty::kSuspended &&
         save.treasury[city] >= Bond(save.exchange.tender) &&
         save.treasury[city] < 9999900 &&
         save.stocks[city][kGoods[buyer]] >= kLots[buyer] &&
         Market(save) != 3 && price >= 4 && price <= Ceiling(save) &&
         FreeCash(save.exchange, buyer) >=
             (price + Premium(save)) * kShipments +
                 Privileged(save.exchange.tender);
}
void ReviewTender(Save& save) {
  auto& x = save.exchange;
  const int day = save.turn % kCycle + 1;
  if (Market(save) == 3 || x.tender.urgency == Urgency::kLow ||
      (day != 4 && (day < 8 || day >= kClose))) {
    return;
  }
  int bids = 0;
  for (int i = 0; i < static_cast<int>(x.accounts.size()); ++i) {
    bids += Eligible(save, i, x.accounts[i].bid);
  }
  auto& offer = x.tender;
  const int buyer = Buyer(save);
  const auto& house = x.houses[buyer];
  if (day == 4) {
    if (!bids && offer.urgency >= Urgency::kHigh &&
        house.inventory < kLots[buyer] && !house.kits) {
      const int requested = offer.urgency >= Urgency::kCritical ? 2 : 1;
      const bool emergency = offer.urgency == Urgency::kEmergency;
      const int bonus =
          std::min(requested,
                   std::max(0, (offer.idle_value - 2 * emergency) / kShipments -
                                   Premium(save)));
      if (bonus && FreeCash(x, buyer) >=
                       (Ceiling(save) + Premium(save) + bonus) * kShipments +
                           emergency) {
        offer.bonus = bonus;
        RecordHistory(save, "auction",
                      std::string(kNames[buyer]) + " raised payment by " +
                          to_string(bonus) +
                          " per lot; original table has four more turns",
                      save.home_city);
      }
    }
  } else if (bids < 2 && offer.floor > 0) {
    --offer.floor;
    RecordHistory(save, "auction",
                  std::string(kNames[buyer]) + " opened bidding to " +
                      kTables[offer.floor] + " at unchanged terms",
                  save.home_city);
  }
}
void Award(Save& save) {
  auto& x = save.exchange;
  const int buyer = Buyer(save);
  int best = -1000;
  int winner = -1;
  int price = 0;
  for (int city = 0; city < static_cast<int>(x.accounts.size()); ++city) {
    auto& a = x.accounts[city];
    const int ask = a.bid;
    a.bid = 0;
    if (!Eligible(save, city, ask)) {
      continue;
    }
    const int capacity =
        std::min(3, save.stocks[city][kGoods[buyer]] / kLots[buyer]);
    const int score =
        (capacity + std::min(1, a.trust[buyer]) + 2 * (6 - ask)) * 100 +
        static_cast<int>(Hash(save.seed + save.turn + city * 919) % 100);
    if (score > best) {
      best = score;
      winner = city;
      price = ask + Premium(save);
    }
  }
  if (Market(save) == 3 || x.tender.urgency == Urgency::kLow) {
    return;
  }
  auto& house = x.houses[buyer];
  house.last_lots = 0;
  house.lost_orders = 0;
  house.idle_value = 0;
  if (winner >= 0) {
    x.tender.supplier = winner;
    x.tender.signed_price = price;
    constexpr int kAdvance = 2;
    const int bond = Bond(x.tender);
    x.award = {winner,         buyer,    price, kShipments,
               save.turn + 31, kAdvance, bond};
    save.treasury[winner] += kAdvance - bond;
    x.houses[buyer].cash -= kAdvance;
    x.accounts[winner].trade += kAdvance - bond;
    RecordHistory(save, "auction",
                  std::string(kNames[buyer]) + " awarded three lots at " +
                      std::to_string(price) + " coins each",
                  winner);
  } else {
    RecordHistory(
        save, "auction",
        std::string(kNames[buyer]) + " closed without a qualifying offer",
        save.home_city);
  }
}
void Deliver(Save& save) {
  auto& x = save.exchange;
  auto& d = x.award;
  if (d.city < 0 || save.turn + 1 < d.due) {
    return;
  }
  auto& a = x.accounts[d.city];
  auto& house = x.houses[d.house];
  auto& stock = save.stocks[d.city][kGoods[d.house]];
  const int quantity = kLots[d.house];
  const int payment = d.price - d.advance;
  const bool supplied = stock >= quantity &&
                        save.relations[d.city].treaty != Treaty::kSuspended &&
                        !Interrupted(save, d.city, Hazard::kFlood) &&
                        save.treasury[d.city] <= 9999990;
  if (supplied) {
    stock -= quantity;
    house.inventory += quantity;
    ++house.delivered;
    ++house.collections;
    ++house.last_lots;
    ++x.tender.delivered;
    house.extra_paid += x.tender.bonus;
    house.cash -= payment;
    save.treasury[d.city] += payment;
    a.trade += payment;
    auto& trust = a.trust[d.house];
    trust = std::min(4, trust + 1);
    RecordHistory(save, "export",
                  std::string(kNames[d.house]) + " collected " +
                      to_string(quantity) + " " + GoodName(kGoods[d.house]),
                  d.city, -1, -1, 0, payment);
  } else {
    ++house.missed;
    ++x.tender.missed;
    auto& trust = a.trust[d.house];
    trust = std::max(-4, trust - 2);
    // Recover the advance first. A reduced bond may leave no penalty coin.
    const int loss = std::min(d.bond, 1 + d.advance);
    house.cash += loss;
    d.bond -= loss;
    RecordHistory(save, "export",
                  "Missed collection: bond forfeited " + to_string(loss),
                  d.city);
  }
  d.advance = 0;
  if (--d.remaining) {
    d.due += 30;
  } else {
    if (house.last_lots == kShipments && Privileged(x.tender)) {
      house.partner = d.city;
      house.priority_until = save.turn + 1 + 60;
      ++house.privileges;
      RecordHistory(
          save, "trade",
          std::string(kNames[d.house]) +
              " granted 60 turns of priority: kit discount 2 or rebate 1",
          d.city);
    }
    const int refund = std::min(d.bond, 10000000 - save.treasury[d.city]);
    save.treasury[d.city] += refund;
    a.trade += refund;
    house.cash += d.bond - refund;
    d = {};
  }
}
void Require(bool valid) {
  if (!valid) {
    throw std::runtime_error("Invalid exchange ledger");
  }
}
}  // namespace
void OpenExchange(Save& save) {
  for (int cash : save.treasury) {
    const int city = save.exchange.accounts.size();
    save.exchange.accounts.push_back({cash, cash});
    save.exchange.accounts.back().tier = Tier(Capital(save, city));
    save.exchange.accounts.back().boundary.cash = cash;
  }
  Publish(save);
}
int64_t OutsideCash(const Save& save) {
  int64_t cash = save.exchange.port_wages;
  for (const auto& house : save.exchange.houses) {
    cash += house.cash;
  }
  for (const auto& a : save.exchange.accounts) {
    cash += a.ship.escrow;
  }
  return cash + save.exchange.award.bond;
}
namespace {
void CloseStatement(TownAccounts& a, int due) {
  const auto& b = a.boundary;
  const int64_t running = a.operations - a.mill_cost;
  a.prior = a.latest;
  a.latest = {a.sales - b.sales,
              running - b.running,
              a.mill_cost - b.investment,
              a.upkeep - b.upkeep,
              a.trade - b.trade,
              a.financing - b.financing,
              a.repairs - b.repairs,
              a.mill_wood - b.wood,
              a.previous - b.cash,
              due,
              a.timber_sales - b.timber_sales,
              a.kits_used - b.kits,
              a.timber_lots - b.timber_lots,
              a.potential - b.potential};
  a.boundary = {a.sales,        running,     a.mill_cost,   a.upkeep,   a.trade,
                a.financing,    a.repairs,   a.mill_wood,   a.previous, 0,
                a.timber_sales, a.kits_used, a.timber_lots, a.potential};
}
}  // namespace
void CloseAccounts(Save& save) {
  const int day = save.turn % kCycle;
  if (!day) {
    Publish(save);
  }
  int64_t flow = 0;
  for (size_t i = 0; i < save.exchange.accounts.size(); ++i) {
    auto& a = save.exchange.accounts[i];
    // Sample exactly the last 90 completed turns before each publication.
    if (day > 30 || (!day && save.turn)) {
      a.capital_sum += Capital(save, i);
      if (!day) {
        a.tier = Tier(a.capital_sum / 90);
        a.capital_sum = 0;
      }
    }
    flow += a.trade + a.financing;
    a.upkeep += save.cabinets[i].paid;
    a.change = save.treasury[i] - a.previous;
    a.previous = save.treasury[i];
    if (save.turn && save.turn % kMaintenancePeriod == 0) {
      CloseStatement(a, save.cabinets[i].maintenance);
    }
    if (!day && save.turn) {
      auto& field = a.deposit;
      for (int g = 0; g < 4; ++g) {
        field.last_use[g] = field.used[g] - field.opening[g];
        field.opening[g] = field.used[g];
      }
    }
  }
  Require(flow + OutsideCash(save) == kOutsideCapital &&
          MoneySupply(save) == save.money_supply);
}
int PrimaryOre(const Save& save, int city) {
  return Ore(save, city);
}
bool Disused(const Save& save, const MineSite& site) {
  return site.built && save.turn - site.serviced >= 360;
}
bool MineOccupied(const Save& save, Vec point, float clearance) {
  for (const auto& a : save.exchange.accounts) {
    for (const auto& site : a.deposit.sites) {
      if (site.serviced >= 0 &&
          Length(point - Vec{site.x, site.y}) < clearance) {
        return true;
      }
    }
  }
  return false;
}
bool MineTravel(const Save& save, const Citizen& worker) {
  return !SeaDuty(save, worker.npc) && worker.state == "active" &&
         worker.order.kind == "idle" &&
         FieldWorker(save, worker.city, worker.npc) &&
         !save.exchange.accounts[worker.city].deposit.scrap;
}
void TickMiner(const World& world, Save& s, Citizen& worker, float dt) {
  if (!s.turn_steps || !MineTravel(s, worker)) {
    return;
  }
  const int city = worker.city;
  auto& d = s.exchange.accounts[city].deposit;
  auto& order = worker.order;
  if (!Available(s, city, worker) || Interrupted(s, city, Hazard::kFlood) ||
      Interrupted(s, city, Hazard::kBreakdown)) {
    order.status = "Field work suspended";
    order.retry = 1;
    return;
  }
  const auto& site = d.sites[d.target - 6];
  const Vec target = d.load        ? FreightDepot(city)
                     : d.returning ? Vec{d.origin[0], d.origin[1]}
                                   : Vec{site.x, site.y};
  auto& p = worker.position;
  const float distance = Length(target - p);
  if (distance <= (d.load ? 10 : d.returning ? .1f : 68)) {
    order.route.clear();
    if (d.load) {
      auto& stock = s.stocks[city][d.target];
      if (stock > 1000000 - d.load) {
        order.status = "Warehouse full";
        order.retry = 1;
        return;
      }
      stock += d.load;
      RecordHistory(s, "geology",
                    "Unloaded " + to_string(d.load) + " " + GoodName(d.target),
                    city, d.worker);
      d.load = 0;
      d.returning = true;
    } else {
      order.status = d.returning ? "Back from the mine" : "At the mine";
      order.retry = 1;
    }
    return;
  }
  order.status = d.load        ? "Hauling ore"
                 : d.returning ? "Returning from claim"
                               : "Walking to claim";
  auto& route = order.route;
  if (route.empty() && distance > 22) {
    route = world.Path(p, target, s, true, city);
    // The local grid is anchored on the walker. A narrow exit that was
    // passable on arrival may disappear when the return grid shifts.
    // Retry from the depot/origin and walk the route in reverse.
    if (route.empty() && (d.returning || d.load)) {
      auto reverse = world.Path(target, p, s, true, city);
      if (!reverse.empty() && Length(reverse.back() - p) <= 16 &&
          Length(world.Move(p, reverse.back() - p, s, 12, false, true) -
                 reverse.back()) < .1f) {
        route.assign(reverse.rbegin(), reverse.rend());
        route.push_back(target);
      }
    }
    if (route.empty()) {
      order.status = "Mine path blocked";
      route.clear();
      order.retry = 5;
      return;
    }
  }
  const Vec waypoint = route.empty() ? target : route.front();
  const Vec delta = waypoint - p;
  const Vec step = Normalized(delta) * std::min(62.f * dt, Length(delta));
  const Vec next = world.Move(p, step, s, 12, false, true);
  if (Length(next - p) < .01f && Length(delta) > 1) {
    route.clear();
    order.status = "Mine path blocked";
    order.retry = 1;
    return;
  }
  p = next;
  if (!route.empty() && Length(p - waypoint) < 1) {
    route.erase(route.begin());
  }
}
bool FieldWorker(const Save& save, int city, int npc) {
  if (SeaDuty(save, npc)) {
    return true;
  }
  return city >= 0 && city < static_cast<int>(save.exchange.accounts.size()) &&
         npc >= 0 && save.exchange.accounts[city].deposit.worker == npc;
}
int RecyclingBatch(const Save& s, int city) {
  if (s.exchange.accounts[city].deposit.steps) {
    return 0;
  }
  const auto* smith = Recycler(s, city);
  return smith ? Batch(*smith) : 0;
}
int IncomingImport(const Save& save, int city, int good) {
  const auto* lot = ImportLot(good);
  if (!lot) {
    return 0;
  }
  const auto& h = save.exchange.houses[lot->house];
  return h.customer == city && h.cargo == good ? lot->quantity : 0;
}
int MineralFloor(const Save& save, int city, int good) {
  const int floor = save.cabinets[city].rules.targets[good];
  if ((good < 6 || good > 8) && good != 10) {
    return floor;
  }
  const auto& d = save.exchange.accounts[city].deposit;
  const auto used = d.last_use[good == 10 ? 3 : good - 6];
  return std::max(floor,
                  static_cast<int>(std::min<int64_t>(12, (used + 1) / 2)));
}
std::string MineralAdvice(const Save& save, int city) {
  const auto& d = save.exchange.accounts[city].deposit;
  std::string advice;
  for (int good : kSalvageGoods) {
    const auto used = d.last_use[good == 10 ? 3 : good - 6];
    if (!used) {
      continue;
    }
    const int stock = save.stocks[city][good];
    const auto cover = stock * kCycle / used;
    if (!advice.empty()) {
      advice += "\n";
    }
    advice += std::string(GoodName(good)) + ": " + to_string(stock) +
              " left · used " + to_string(used) + " in 120 turns · ~" +
              to_string(cover) + " turns at this rate";
    if (cover < 60) {
      advice += good == 10 ? " · Smelt or import" : " · Survey or recycle";
    }
  }
  return advice;
}
namespace {
Action BookCharter(Save& s, int city, bool insure) {
  const int house = Buyer(s);
  if (Market(s) != 1 || FreeCash(s.exchange, house) < 10) {
    return {false, "Express sale unavailable"};
  }
  const int goods = kGoods[house];
  const int lots = 2 * kLots[house];
  auto& a = s.exchange.accounts[city];
  auto& h = s.exchange.houses[house];
  const int fee = insure ? 2 : 1;
  const int dock = NorthDock(s, city);
  if (!dock || a.ship.cargo || s.turn < a.ship.next ||
      s.stocks[city][goods] < lots || s.treasury[city] < fee ||
      s.relations[city].treaty == Treaty::kSuspended) {
    return {false, "Need a clear northern lane, peace, cargo and charter fee"};
  }
  s.stocks[city][goods] -= lots;
  s.treasury[city] -= fee;
  a.trade -= fee;
  h.cash += fee - 10;
  a.ship = {house, lots, 10,     dock,
            -1,    0,    insure, s.turn - s.turn % kCycle + kCycle};
  RecordHistory(s, "charter",
                "Loaded " + std::to_string(lots) + " " + GoodName(goods) +
                    " for the North Sea",
                city, -1, -1, 0, -fee);
  return {true, "Charter reserved; payment on arrival"};
}
void ProposeBid(Save& save, int city) {
  const int buyer = Buyer(save);
  const auto& office = save.cabinets[city];
  const int good = kGoods[buyer];
  const int floor = std::max(
      MineralFloor(save, city, good),
      (good == 7 ? 2 : 24) - save.exchange.tender.bonus * kLots[buyer]);
  const int price =
      std::min(Ceiling(save),
               4 + static_cast<int>(
                       Hash(save.seed + save.turn / kCycle + city * 131) % 3));
  if (office.allow_exports && office.protected_good != good &&
      save.stocks[city][good] >= floor + kLots[buyer] * kShipments &&
      Eligible(save, city, price)) {
    save.exchange.accounts[city].bid = price;
  }
}
void ProposeCharter(Save& save, int city) {
  if (save.turn % kCycle != 20 || Market(save) != 1) {
    return;
  }
  const auto& office = save.cabinets[city];
  const int i = Buyer(save);
  const int good = kGoods[i];
  if (office.allow_exports && office.protected_good != good &&
      save.stocks[city][good] >=
          std::max(MineralFloor(save, city, good), good == 7 ? 4 : 40) +
              2 * kLots[i] &&
      FreeCash(save.exchange, i) >= 10) {
    BookCharter(save, city, true);
  }
}
void ProposeSurvey(Save& save, int city) {
  const auto& d = save.exchange.accounts[city].deposit;
  const auto& stock = save.stocks[city];
  if (!OwnsCity(save, city) && !d.steps && save.turn % 12 == 0 &&
      stock[2] + stock[4] >= 24 && stock[0] >= 24 &&
      save.relations[city].treaty != Treaty::kSuspended) {
    const auto quote = InspectLocalCraft(save, city);
    int good = quote.missing;
    if (good < 0 && !quote.ready && !quote.job &&
        save.treasury[city] >= 85 + 3 * BuildingCost(save, city)) {
      for (int ore : {6, 7, 8}) {
        if (stock[ore] + IncomingImport(save, city, ore) <
            MineralFloor(save, city, ore)) {
          good = ore;
          break;
        }
      }
    }
    for (int input : kSalvageGoods) {
      if (stock[input] < 6 &&
          save.city_products[city].contains(ScrapKey(input)) &&
          Recycle(save, city, input).ok) {
        return;
      }
    }
    if (good >= 6 && good <= 8 && !IncomingImport(save, city, good) &&
        std::none_of(save.freight_carts.begin(), save.freight_carts.end(),
                     [&](const auto& cart) {
                       return cart.to == city && cart.good == good &&
                              cart.quantity > 0;
                     })) {
      const auto terms = MiningTerms(save, city, good);
      if (save.treasury[city] >= terms.coins + BuildingCost(save, city) + 40) {
        StartField(save, city, d.remaining < 0 ? -1 : good);
        return;
      }
    }
  }
  if (save.turn % 120 == 60 && !d.steps && d.remaining != 0 && stock[0] >= 45 &&
      stock[2] + stock[4] >= 24 &&
      (d.remaining < 0 || stock[Ore(save, city)] < 12)) {
    StartField(save, city);
  }
}
bool CanClose(const Facility& site);
bool WorkshopBusy(const Save& save, const Facility& site) {
  if (save.exchange.accounts[site.city].deposit.furnace == site.id) {
    return true;
  }
  return std::any_of(
             save.production.begin(), save.production.end(),
             [&](const auto& job) { return job.facility == site.id; }) ||
         std::any_of(save.citizens.begin(), save.citizens.end(),
                     [&](const auto& worker) {
                       return worker.workplace == site.id && worker.lessons;
                     });
}
void RecoverBudget(Save& save, int city) {
  if (OwnsCity(save, city) || !MaintenanceDue(save, city)) {
    return;
  }
  const auto& accounts = save.exchange.accounts[city];
  const auto& last = accounts.latest;
  for (auto& site : save.facilities) {
    if (site.city != city || site.mothballed || !CanClose(site) ||
        WorkshopBusy(save, site) ||
        site.active_turn >= save.turn - save.turn % kMaintenancePeriod) {
      continue;
    }
    if (save.treasury[city] >= BuildingCost(save, city)) {
      break;
    }
    site.mothballed = true;
    RecordHistory(save, "industry",
                  "Suspended idle " + site.kind + " to reduce an unfunded bill",
                  city);
  }
  const int due = BuildingCost(save, city);
  if (save.treasury[city] >= due) {
    return;
  }
  // A bridge loan needs evidence of operating income. Never count another
  // loan, a grant or an undelivered sale as repayment capacity.
  const auto surplus = last.sales - last.running - last.billed;
  if (surplus < 10 || !save.cabinets[city].allow_exports) {
    return;
  }
  if (accounts.loan.late && !accounts.loan.extended) {
    Extend(save, city);
  } else if (!accounts.loan.balance && save.treasury[city] + 22 >= due &&
             save.stocks[city][0] >= 12) {
    Borrow(save, city, 10);
  }
}
void ProposeInvestment(Save& save, int city) {
  const auto& office = save.cabinets[city];
  const auto& stock = save.stocks[city];
  if ((save.turn + 1) % 8 == 0 && office.allow_mill && !office.sawmill &&
      office.spending_limit >= 20 && stock[0] >= 38 && stock[1] >= 5 &&
      stock[2] + stock[4] >= 24 && save.treasury[city] >= 48 &&
      save.treasury[city] < 70) {
    Borrow(save, city, 20);
  }
}
}  // namespace
void PlanExchange(Save& save, int city) {
  if (save.turn_steps || city < 0 ||
      city >= static_cast<int>(save.exchange.accounts.size())) {
    return;
  }
  ProposeInvestment(save, city);
  if (!OwnsCity(save, city) && save.turn % kCycle == kClose - 1 &&
      save.relations[city].discovered) {
    const auto craft = InspectLocalCraft(save, city);
    const auto* lot = ImportLot(craft.missing);
    if (lot && (lot->good < 6 || lot->good > 8) &&
        ImportOpen(save, city, *lot) &&
        save.treasury[city] - PortPrice(save, *lot) >=
            70 + 3 * BuildingCost(save, city) &&
        std::none_of(save.freight_carts.begin(), save.freight_carts.end(),
                     [&](const auto& cart) {
                       return cart.to == city && cart.good == lot->good &&
                              cart.product.empty();
                     })) {
      save.exchange.accounts[city].import_request = lot->good;
    }
  }
  ProposeSurvey(save, city);
  ProposeCharter(save, city);
  SeekKit(save, city);
  RecoverBudget(save, city);
  if (save.turn % kCycle < kClose && !save.exchange.accounts[city].bid) {
    ProposeBid(save, city);
  }
}
void FinishExchange(Save& save) {
  if (save.turn_steps != 1) {
    return;
  }
  if (save.turn % kCycle == 0 && Market(save) >= 1 && Market(save) <= 3) {
    RecordHistory(save, "market",
                  std::string(kNames[Buyer(save)]) + " · " + Bulletin(save));
  }
  for (auto& h : save.exchange.houses) {
    if (h.partner >= 0 && h.priority_until <= save.turn + 1) {
      RecordHistory(save, "trade", "Supplier priority expired", h.partner);
      ClearPrivilege(h);
    }
  }
  Deliver(save);
  SettleImports(save);
  RunFactories(save);
  for (int city = 0; city < static_cast<int>(save.stocks.size()); ++city) {
    FieldShift(save, city);
    SailCharter(save, city);
    auto& l = save.exchange.accounts[city].loan;
    if (l.balance && l.due <= save.turn + 1) {
      Service(save, city, false);
    }
    if (!OwnsCity(save, city) && l.late && !l.extended) {
      Extend(save, city);
    }
  }
  ReviewTender(save);
  if (save.turn % kCycle == kClose - 1) {
    Award(save);
  }
}
nlohmann::json WriteExchange(const Exchange& exchange) {
  return exchange;
}
void ReadExchange(const nlohmann::json& data, Save& save) {
  Require(data.at("accounts").size() == save.stocks.size() &&
          data.at("houses").size() == 3);
  for (const auto& row : data.at("accounts")) {
    if (!row.contains("import_request") ||
        !row.at("deposit").contains("sites")) {
      throw std::runtime_error(
          "World predates physical mines; start a new world");
    }
    const auto& d = row.at("deposit");
    Require(d.at("origin").is_array() && d.at("origin").size() == 2);
    for (const auto* key : {"secondary", "shaft", "mined", "sites"}) {
      Require(d.at(key).is_array() && d.at(key).size() == 3);
    }
    for (const auto* key :
         {"recovered", "lost", "used", "opening", "last_use"}) {
      Require(d.at(key).is_array() && d.at(key).size() == 4);
    }
  }
  auto& x = save.exchange;
  data.get_to(x);
  const auto& tender = x.tender;
  const int day = save.turn % kCycle;
  Require(tender.urgency >= Urgency::kLow &&
          tender.urgency <= Urgency::kEmergency && tender.idle_value >= 0 &&
          tender.idle_value <= 18 && tender.cover >= 0 &&
          tender.cover <= 100000006);
  Require(tender.table >= 0 && tender.table < 5 && tender.floor >= 0 &&
          tender.floor <= tender.table && tender.bonus >= 0 &&
          tender.bonus <= 2);
  Require(tender.table - tender.floor <= std::max(0, day - 7));
  Require(tender.supplier >= -1 &&
          tender.supplier < static_cast<int>(x.accounts.size()) &&
          tender.delivered >= 0 && tender.delivered <= 3 &&
          tender.missed >= 0 && tender.missed <= 3 - tender.delivered);
  if (tender.supplier < 0) {
    Require(!tender.signed_price && !tender.delivered && !tender.missed &&
            x.award.city < 0);
  } else {
    Require(day >= kClose && tender.signed_price >= 4 + Premium(save) &&
            tender.signed_price <= Ceiling(save) + Premium(save));
    Require(tender.delivered + tender.missed == 3 - x.award.remaining);
    Require(x.award.city < 0 ? (tender.delivered + tender.missed == 3)
                             : (x.award.city == tender.supplier &&
                                x.award.price == tender.signed_price));
  }
  Require((tender.urgency == Urgency::kLow) == (tender.cover >= kShipments));
  Require((tender.urgency >= Urgency::kHigh) == (tender.cover == 0));
  if (tender.bonus) {
    Require(day >= 4 && Market(save) != 3 && tender.urgency >= Urgency::kHigh &&
            (tender.bonus == 1 || tender.urgency >= Urgency::kCritical) &&
            tender.cover == 0 &&
            Premium(save) * kShipments + 2 * Privileged(tender) <=
                tender.idle_value);
  }
  int64_t flow = 0;
  int64_t received = 0;
  const auto locations = GenerateSettlements(save.seed);
  Require(locations.size() == x.accounts.size());
  for (size_t city = 0; city < x.accounts.size(); ++city) {
    const auto& a = x.accounts[city];
    Require(a.timber_sales >= 0 && a.timber_sales <= a.sales &&
            (a.mill_cost == 0 || a.mill_cost == 20));
    Require(a.timber_lots >= 0 && a.timber_lots <= save.turn / 4 &&
            a.potential >= a.mill_wood && a.potential <= 2 * save.turn);
    for (const auto* sheet : {&a.boundary, &a.latest, &a.prior}) {
      Require(sheet->timber_lots >= 0 && sheet->timber_lots <= save.turn / 4 &&
              sheet->potential <= 2 * save.turn &&
              sheet->timber_sales <= 6 * sheet->timber_lots &&
              sheet->timber_sales >= 2 * sheet->timber_lots);
      for (auto value :
           {sheet->sales, sheet->running, sheet->investment, sheet->upkeep,
            sheet->repairs, sheet->wood, sheet->billed, sheet->timber_sales,
            sheet->kits, sheet->timber_lots, sheet->potential}) {
        Require(value >= 0 && value <= 1000000000000LL);
      }
      for (auto value : {sheet->cash, sheet->trade, sheet->financing}) {
        Require(value >= -1000000000000LL && value <= 1000000000000LL);
      }
    }
    Require(a.repairs >= 0 && a.repairs <= 1000000000000LL &&
            a.mill_wood >= 0 && a.mill_wood <= 2 * save.turn);
    Require(data.at("accounts").at(city).at("trust").size() == 3);
    Require(!a.bid || (day < kClose && Market(save) != 3 && Admitted(x, city) &&
                       a.bid <= Ceiling(save)));
    Require(a.tier >= 0 && a.tier < 5 && a.capital_sum >= 0 &&
            a.capital_sum <= 1800000000LL);
    for (int trust : a.trust) {
      Require(trust >= -4 && trust <= 4);
    }
    Require(a.maintenance_kit >= -1 && a.maintenance_kit < 3 &&
            a.kits_used >= 0 && a.kits_used <= save.turn / kMaintenancePeriod);
    received += a.kits_used + (a.maintenance_kit >= 0);
    const auto& field = a.deposit;
    const auto& ship = a.ship;
    Require(ship.next >= 0 && ship.next <= save.turn + 120);
    Require(ship.house == -1
                ? (!ship.cargo && !ship.escrow)
                : (ship.house >= 0 && ship.house < 3 &&
                   ship.cargo == 2 * kLots[ship.house] && ship.escrow == 10 &&
                   ship.dock >= 60 && ship.dock <= 768 && ship.dock % 12 == 0 &&
                   ship.leg >= -1 && ship.leg <= 10 && ship.damage >= 0 &&
                   ship.damage <= 1));
    Require(field.remaining >= -1 && field.remaining <= Reserve(save, city) &&
            field.steps >= 0);
    Require(field.load >= 0 && field.load <= 3 &&
            (!(field.load || field.returning) ||
             (!field.scrap && field.steps == 1 &&
              (field.returning != (field.load > 0)))));
    if (field.steps && !field.scrap) {
      Require(field.steps > 1 || field.load || field.returning);
      Require(field.target >= 6 && field.target <= 8);
      const auto& workers =
          OwnsCity(save, city) ? save.citizens : save.local_artisans;
      Require(
          std::any_of(workers.begin(), workers.end(), [&](const auto& worker) {
            return worker.npc == field.worker &&
                   worker.city == static_cast<int>(city) &&
                   worker.state == "active" &&
                   (field.returning ||
                    Proficiency(worker, FieldSkill(save, city, field.target)) >
                        0);
          }));
      Require(field.sites[field.target - 6].serviced >= 0 &&
              Length(Vec{field.origin[0], field.origin[1]} -
                     locations[city].pos) <= CityRadius(save, city) + 1);
      if (field.load) {
        const int index = field.target - 6;
        Require(field.mined[index] >= field.load && field.sites[index].built &&
                (field.shaft[index]
                     ? field.load == 2
                     : field.load == 3 || (field.target == Ore(save, city)
                                               ? field.remaining
                                               : field.secondary[index]) == 0));
      }
    }
    for (int i = 0; i < 3; ++i) {
      const bool primary = Ore(save, city) == 6 + i;
      const int left = primary ? field.remaining : field.secondary[i];
      const auto& site = field.sites[i];
      const float distance = Length(Vec{site.x, site.y} - locations[city].pos);
      if (site.serviced >= 0) {
        const Vec point{site.x, site.y};
        Require(std::abs(std::fmod(site.x, kTileSize)) == kTileSize / 2 &&
                std::abs(std::fmod(site.y, kTileSize)) == kTileSize / 2 &&
                Length(point - (locations[city].pos + Vec{55, 55})) >= 98);
        for (int j = 0; j < i; ++j) {
          const auto& other = field.sites[j];
          Require(other.serviced < 0 ||
                  Length(point - Vec{other.x, other.y}) >= 92);
        }
        for (const auto& road : save.roads) {
          for (size_t j = 1; j < road.points.size(); ++j) {
            Require(SegmentDistance(point, road.points[j - 1],
                                    road.points[j]) >= 60);
          }
        }
      }
      Require(site.serviced == -1
                  ? (!site.built && left == -1 && !site.x && !site.y)
                  : (site.serviced >= 0 && site.serviced <= save.turn &&
                     distance >= 123 && distance <= 280 &&
                     (!site.built || left >= 0) &&
                     (site.built || !field.mined[i])));
      Require(field.secondary[i] >= -2 && field.secondary[i] <= 18 &&
              (!(primary || field.remaining < 0) || field.secondary[i] == -1) &&
              (!field.shaft[i] || left == 0) && field.mined[i] >= 0 &&
              field.mined[i] <= 3000000000LL);
      const auto extra =
          field.mined[i] + std::max(0, left) - VeinSize(save, city, 6 + i);
      Require(left < 0         ? field.mined[i] == 0
              : field.shaft[i] ? extra >= 0 && extra % 2 == 0
                               : extra == 0);
    }
    for (int i = 0; i < 4; ++i) {
      Require(field.used[i] >= 0 && field.used[i] <= 1000000000000LL &&
              field.opening[i] >= 0 && field.opening[i] <= field.used[i] &&
              field.last_use[i] >= 0 && field.last_use[i] <= field.opening[i]);
      Require(field.lost[i] >= 0 && field.lost[i] <= 1000000000 &&
              field.recovered[i] >= 2 * field.lost[i] &&
              field.recovered[i] <= 5 * field.lost[i]);
    }
    if (field.scrap) {
      Require((field.scrap == 3 || field.scrap == 4 || field.scrap == 6) &&
              field.worker >= 0 && field.steps > 0 && field.steps <= 4 &&
              ScrapGood(ScrapKey(field.target)) >= 0 && field.furnace &&
              std::any_of(save.facilities.begin(), save.facilities.end(),
                          [&](const auto& site) {
                            return site.city == static_cast<int>(city) &&
                                   site.id == field.furnace &&
                                   site.kind == "forge" && !site.mothballed;
                          }));
    } else {
      Require(!field.furnace);
      Require(
          field.steps
              ? (field.worker >= 0 && field.target >= 6 && field.target <= 8 &&
                 (field.remaining >= 0 || field.target == Ore(save, city)) &&
                 field.steps <= MiningTerms(save, city, field.target).shifts)
              : field.worker == -1 && field.target == -1);
    }
    const auto& l = a.loan;
    Require(l.barred_until >= 0 && l.barred_until <= save.turn + 360);
    Require(l.balance
                ? (l.principal == 22 && (l.rate == 10 || l.rate == 20) &&
                   l.collateral == 6 && l.balance > 0 &&
                   l.balance <= Repayment(22, l.rate) + 2 &&
                   l.installment == (l.extended ? 11 : 9) &&
                   l.due > save.turn && l.due <= save.turn + 120)
                : (!l.collateral && !l.principal && !l.late && !l.extended));
    Require((a.bid == 0 || (a.bid >= 4 && a.bid <= 6)) && a.reputation >= -4 &&
            a.reputation <= 4);
    Require(a.opening >= 0 && a.opening <= 10000000 && a.previous >= 0 &&
            a.previous <= 10000000 && a.change >= -10000000 &&
            a.change <= 10000000);
    for (auto amount :
         {a.sales, a.operations, a.upkeep, a.trade, a.financing}) {
      Require(amount >= -1000000000000LL && amount <= 1000000000000LL);
    }
    flow += a.trade + a.financing;
  }
  for (const auto& a : x.accounts) {
    Require(a.import_request == -1 ||
            (day < kClose && ImportLot(a.import_request)));
  }
  int64_t wage_balance = 0;
  for (const auto& h : x.houses) {
    Require(h.orders >= 0 && h.orders <= 10000000 &&
            (h.customer == -1
                 ? (h.cargo == -1 && !h.shifts)
                 : (h.customer >= 0 &&
                    h.customer < static_cast<int>(x.accounts.size()) &&
                    h.orders && ImportLot(h.cargo) &&
                    &x.houses[ImportLot(h.cargo)->house] == &h &&
                    h.shifts >= 1 && h.shifts <= 8)));
    wage_balance += kWage * h.orders;
    Require(
        h.partner >= -1 && h.partner < static_cast<int>(x.accounts.size()) &&
        (h.partner < 0 ? h.priority_until == 0
                       : (h.priority_until > save.turn &&
                          h.priority_until <= save.turn + 60 && h.cash >= 1)));
    Require(h.privileges >= 0 && h.privileges <= h.collections / 3 &&
            h.rebates >= 0 && h.discounts >= 0 &&
            static_cast<int64_t>(h.rebates) + h.discounts + (h.partner >= 0) <=
                h.privileges);
    Require(h.lost_orders >= 0 && h.lost_orders <= 3 &&
            h.idle_value >= 3 * h.lost_orders &&
            h.idle_value <= 6 * h.lost_orders);
    Require(h.collections >= 0 && h.collections <= h.delivered &&
            h.last_lots >= 0 && h.last_lots <= 3 && h.extra_paid >= 0 &&
            h.extra_paid <= 2LL * h.collections);
    Require(h.kits >= 0 && h.kits <= kShelf && h.manufactured >= 0 &&
            h.manufactured <= 100000000 && h.local_sales >= 0 &&
            h.local_sales <= h.manufactured && h.overseas_sales >= 0 &&
            h.overseas_sales <= h.manufactured &&
            h.manufactured == h.kits + h.local_sales + h.overseas_sales &&
            h.overseas_revenue >= 5 * h.overseas_sales &&
            h.overseas_revenue <= 8 * h.overseas_sales);
    wage_balance += kWage * h.manufactured - h.overseas_revenue;
    received -= h.local_sales;
    Require(h.cash >= 0 && h.cash <= 10000000 && h.delivered >= 0 &&
            h.delivered <= 100000000 && h.missed >= 0 &&
            h.missed <= 100000000 && h.inventory >= 0 &&
            h.inventory <= 100000000);
  }
  Require(received == 0 && x.port_wages >= 0 && x.port_wages == wage_balance);
  const auto& d = x.award;
  Require(d.city >= -1 && d.city < static_cast<int>(save.stocks.size()) &&
          d.house >= 0 && d.house < 3);
  if (d.city >= 0) {
    Require(d.remaining >= 1 && d.remaining <= kShipments);
    Require(day >= kClose && d.house == Buyer(save) && Market(save) != 3 &&
            d.due == save.turn - day + kClose +
                         30 * (kShipments + 1 - d.remaining) &&
            x.houses[d.house].last_lots <= kShipments - d.remaining &&
            Admitted(x, d.city) && d.price >= 4 + Premium(save) &&
            d.price <= Ceiling(save) + Premium(save) &&
            d.bond <= Bond(tender) && x.houses[d.house].partner < 0);
  }
  Require(d.city == -1
              ? (d.bond == 0 && d.advance == 0 && d.remaining == 0)
              : (d.due > save.turn && d.due <= save.turn + 30 && d.bond >= 0 &&
                 d.bond <= kBond && d.advance == (d.remaining == 3 ? 2 : 0) &&
                 d.bond >= d.advance && FreeCash(x, d.house) >= 0));
  Require(flow + OutsideCash(save) == kOutsideCapital);
}
std::string MillOutlook(const Save& save, int city) {
  if (save.turn < kMaintenancePeriod) {
    return "Payback needs one full 36-turn statement.";
  }
  const auto& s = save.exchange.accounts[city].latest;
  // A generous scenario: value marginal pairs at the last average sale
  // less one handling coin. Never count that estimate as actual income.
  const int64_t pairs = std::min(s.timber_lots, s.potential / 2);
  if (!pairs) {
    return "No payback estimate: no timber sales or no room for extra lots "
           "last period.";
  }
  const int64_t margin =
      pairs * (s.timber_sales - s.timber_lots) - s.timber_lots;
  if (margin <= 0) {
    return "Last period's timber prices would not cover mill upkeep.";
  }
  const int64_t periods = (20 * s.timber_lots + margin - 1) / margin;
  return "Optimistic cash payback: " + to_string(periods * 36) + " turns if " +
         to_string(pairs) +
         " extra lots sell every 36 turns at recent prices. Excludes "
         "construction materials.";
}
namespace {
std::string SignedAmount(int64_t amount) {
  return (amount > 0 ? "+" : "") + to_string(amount);
}
std::string CompareAmount(int64_t current, int64_t previous, bool compare) {
  return to_string(current) +
         (compare ? " (" + SignedAmount(current - previous) + ")" : "");
}
bool CanClose(const Facility& site) {
  return site.placed && site.kind != "school" && !Profession(site.kind).empty();
}
std::string Supplier(const Save& save) {
  const auto& t = save.exchange.tender;
  if (t.supplier >= 0) {
    return Settlements().at(t.supplier).name;
  }
  if (Market(save) == 3) {
    return "Port embargo";
  }
  if (t.urgency == Urgency::kLow) {
    return "Order skipped";
  }
  return save.turn % kCycle < kClose ? "Supplier pending"
                                     : "No supplier qualified";
}
void FinanceStories(const Save& save, int city,
                    std::vector<ExchangeLine>& lines) {
  const auto& a = save.exchange.accounts[city];
  const auto& now = a.latest;
  const auto& prev = a.prior;
  const int64_t end = save.turn / kMaintenancePeriod * kMaintenancePeriod;
  const bool compare = end >= 2 * kMaintenancePeriod;
  auto amount = [&](int64_t value, int64_t old) {
    return CompareAmount(value, old, compare);
  };
  if (end) {
    lines.push_back(
        {"T" + to_string(end - kMaintenancePeriod + 1) + "–" + to_string(end) +
             " · Treasury " + SignedAmount(now.cash),
         (compare ? std::string("Changes vs previous 36 turns in brackets. ")
                  : "First full period. ") +
             "Regional sales " + amount(now.sales, prev.sales) +
             " · Running costs " + amount(now.running, prev.running) +
             " · Mill purchase " + amount(now.investment, prev.investment) +
             " · Upkeep paid " + amount(now.upkeep, prev.upkeep)});
    const auto regional = now.sales - now.running - now.investment - now.upkeep;
    lines.push_back(
        {"Regional balance " + SignedAmount(regional),
         "Timber sales " + amount(now.timber_sales, prev.timber_sales) +
             " · Reed sales " +
             amount(now.sales - now.timber_sales,
                    prev.sales - prev.timber_sales) +
             " · External net " + amount(now.trade, prev.trade) +
             " · Financing " + amount(now.financing, prev.financing) +
             " · Other net " +
             SignedAmount(now.cash - regional - now.trade - now.financing)});
    lines.push_back(
        {"Upkeep · " + to_string(now.upkeep) + " paid of " +
             to_string(now.billed),
         "Before savings " +
             to_string(now.billed + now.repairs + kKitCredit * now.kits) +
             " · Kit credit " + to_string(kKitCredit * now.kits) +
             " · Local repairs " + amount(now.repairs, prev.repairs) +
             " (used " + to_string(2 * now.repairs) + " wood, " +
             to_string(now.repairs) + " reeds) · Unpaid " +
             to_string(now.billed - now.upkeep)});
  }
  lines.push_back(
      {"Since T" + to_string(end) + " · Cash " +
           SignedAmount(save.treasury[city] - a.boundary.cash),
       "Regional sales " + to_string(a.sales - a.boundary.sales) +
           " · Operations " +
           to_string(a.operations - a.mill_cost - a.boundary.running) +
           " · Mill " + to_string(a.mill_cost - a.boundary.investment) +
           " · Next statement T" + to_string(end + kMaintenancePeriod)});
}
void WorksStories(const Save& save, int city,
                  std::vector<ExchangeLine>& lines) {
  const auto& a = save.exchange.accounts[city];
  int housing = 0;
  for (const auto& site : save.buildings) {
    housing += site.city == city && !site.remaining;
  }
  lines.push_back({"What the next bill covers",
                   "Homes and public buildings " +
                       to_string(6 + Settlements()[city].rarity) +
                       " · Founding district 3 · Extra housing " +
                       to_string(housing) + " · Sawmill " +
                       to_string(save.cabinets[city].sawmill) +
                       " · Each operating addition 1. Kits and local repairs "
                       "reduce the total."});
  if (save.cabinets[city].sawmill) {
    lines.push_back(
        {"Sawmill · " + to_string(a.mill_wood) + " extra wood since opening",
         "Last period: " +
             CompareAmount(a.latest.wood, a.prior.wood,
                           save.turn >= 2 * kMaintenancePeriod) +
             " extra wood after weather and stock limits. Investment: 20 "
             "coins, 12 wood, 5 stone. Timber sales include hand-cut wood."});
  } else {
    lines.push_back({"Sawmill · Investment under review",
                     "Costs 20 coins, 12 wood and 5 stone, then 1 per bill. "
                     "Adds up to 2 wood on cutting days. Full stores erase the "
                     "gain; sales are not guaranteed."});
  }
  lines.push_back({"Governor's estimate · " + to_string(a.latest.potential) +
                       " potential extra wood last period",
                   MillOutlook(save, city)});
  for (const auto& site : save.facilities) {
    if (site.city != city) {
      continue;
    }
    std::string name = site.kind;
    for (const auto& type : FacilityTypes()) {
      if (type.id == site.kind) {
        name = type.name;
      }
    }
    const std::string status = site.mothballed ? "Mothballed"
                               : !site.placed  ? "Founding district"
                               : site.shifts   ? "In service"
                                               : "No production recorded";
    std::string info = site.placed ? "Billed " + to_string(site.charges) +
                                         " times · Next charge " +
                                         to_string(WorkshopBilled(save, site))
                                   : "Included in the shared district bill";
    if (site.kind != "school" && !Profession(site.kind).empty()) {
      info += " · " + to_string(site.shifts) + " productive turns · " +
              to_string(site.completed) + " completed orders";
    }
    if (CanClose(site)) {
      info += ". Idle closures save 1 per bill. Restart costs 1 town coin.";
    }
    lines.push_back(
        {name + " #" + to_string(site.id) + " · " + status, info,
         CanClose(site) ? (site.mothballed ? "Restart · 1" : "Mothball") : "",
         (site.mothballed ? "restart:" : "close:") + to_string(site.id)});
  }
}
}  // namespace
Headlines ExchangeHeadlines(const Save& save, int city) {
  const auto& x = save.exchange;
  const auto& a = x.accounts.at(city);
  const auto& t = x.tender;
  const int buyer = Buyer(save);
  const int day = save.turn % kCycle;
  Headlines news;
  auto& tender = news[static_cast<int>(Desk::kTender)];
  tender.title =
      t.supplier >= 0
          ? Supplier(save) + " wins the " + kNames[buyer] + " contract"
          : std::string(kNames[buyer]) + " · " + Supplier(save);
  const std::string terms =
      "3 lots of " + to_string(kLots[buyer]) + " " + GoodName(kGoods[buyer]);
  if (t.supplier >= 0) {
    tender.detail =
        terms + " · Delivered " + to_string(t.delivered) + "/3" +
        (x.award.city >= 0 ? " · Next collection T" + to_string(x.award.due)
                           : " · Closed");
  } else if (day < kClose && Market(save) != 3 && t.urgency != Urgency::kLow) {
    tender.detail = terms + " · " +
                    (Eligible(save, city, 4) ? "You can bid"
                     : Admitted(x, city)     ? "Bid requirements unmet"
                                             : "Tier closed to you") +
                    " · Closes T" + to_string(save.turn - day + kClose);
  } else {
    tender.detail =
        terms + " · Next window T" + to_string(save.turn - day + kCycle);
  }
  news[static_cast<int>(Desk::kAccounts)] = {
      "Town ledger · " + to_string(save.treasury[city]) +
          " coins · Last turn " + SignedAmount(a.change),
      save.turn < kMaintenancePeriod
          ? "First statement T36 · Current change " +
                SignedAmount(save.treasury[city] - a.opening)
          : "Last 36-turn statement: cash " + SignedAmount(a.latest.cash) +
                " · Upkeep " +
                CompareAmount(a.latest.upkeep, a.prior.upkeep,
                              save.turn >= 2 * kMaintenancePeriod) +
                " · Local savings " + to_string(a.latest.repairs)};
  news[static_cast<int>(Desk::kWorks)] = {
      "Industry · Next upkeep " + to_string(BuildingCost(save, city)) +
          " before local repairs",
      "Sawmill: " +
          (save.cabinets[city].sawmill ? to_string(a.mill_wood) + " extra wood"
                                       : "not built") +
          " · Workshop activity, building costs and closures"};
  int stock = 0, rights = 0;
  for (const auto& h : x.houses) {
    stock += h.kits - (h.partner >= 0 && h.partner != city && h.kits > 0);
    rights += h.partner == city;
  }
  news[static_cast<int>(Desk::kTrade)] = {
      "Port news · " + to_string(stock) + " kits available · " +
          to_string(rights) + " supplier rights",
      a.ship.cargo ? "Charter underway · " + to_string(a.ship.escrow) +
                         " coins in escrow"
                   : "Imports, shipments and overseas workshop budgets"};
  news[static_cast<int>(Desk::kCredit)] = {
      "Credit and exploration · " + (a.loan.balance
                                         ? to_string(a.loan.balance) + " owed"
                                         : "No active debt"),
      a.loan.balance
          ? "Next payment T" + to_string(a.loan.due)
          : "Loan terms and local surveys · " +
                (a.deposit.steps ? to_string(a.deposit.steps) + " shifts left"
                                 : "No field crew assigned")};
  return news;
}
std::vector<ExchangeLine> ExchangeReport(const Save& save, int city) {
  const auto& x = save.exchange;
  const auto& a = x.accounts.at(city);
  const auto net = save.treasury[city] - a.opening;
  const auto other =
      net - a.sales + a.operations + a.upkeep - a.trade - a.financing;
  std::vector<ExchangeLine> lines;
  size_t first = 0;
  auto section = [&](Desk desk) {
    while (first < lines.size()) {
      lines[first++].desk = desk;
    }
  };
  const int buyer = Buyer(save);
  const auto& d = x.award;
  if (d.city == city) {
    lines.push_back(
        {std::string(kNames[d.house]) + " · Collection T" + to_string(d.due),
         "Lots remaining: " + to_string(d.remaining) +
             "\nBond still held: " + to_string(d.bond) +
             "\nAdvance outstanding: " + to_string(d.advance)});
  }
  lines.push_back(
      {Bulletin(save), "Market conditions until T" +
                           to_string(save.turn - save.turn % kCycle + kCycle) +
                           " · Signed terms are fixed."});
  section(Desk::kTender);
  const auto& ship = a.ship;
  if (ship.cargo) {
    lines.push_back(
        {"North Sea · " + to_string(ship.cargo) + " " +
             GoodName(kGoods[ship.house]) + " · 10 in escrow",
         (ship.leg < 0 ? "To dock" : "Leg " + to_string(ship.leg) + "/10") +
             (ship.insured ? " · Insured" : " · Uninsured") +
             (ship.damage ? " · Damaged!" : "") +
             " · Suspension or blocked channels pause movement."});
  } else if (save.turn >= ship.next && Market(save) == 1 &&
             FreeCash(x, buyer) >= 10 && NorthDock(save, city)) {
    lines.push_back(
        {"Express sale · " + to_string(2 * kLots[buyer]) + " " +
             GoodName(kGoods[buyer]) + " for 10",
         "One turn to dock + 10 at sea. Fee 1. First gale damages hull; second "
         "sinks cargo. Insurance costs 1 extra and pays 6 on loss.",
         "Charter", "sea", "Insured", "cover"});
  }
  for (int seller = 0; seller < 3; ++seller) {
    const auto& h = x.houses[seller];
    if (h.partner == city) {
      lines.push_back(
          {std::string(kProducts[seller]) + " · Priority until T" +
               to_string(h.priority_until),
           "First available kit at 2 off, or take 1 coin instead. Choosing "
           "either spends the right.",
           Available(h, city) && a.maintenance_kit < 0 && Market(save) != 3
               ? "Buy for " + to_string(PurchasePrice(save, city, seller))
               : "",
           "priority" + to_string(seller), "Take 1",
           "rebate" + to_string(seller)});
    }
  }
  const auto day = save.turn % kCycle;
  for (const auto& house : x.houses) {
    if (house.customer == city) {
      const auto& lot = *ImportLot(house.cargo);
      lines.push_back(
          {"Paid order · " + to_string(lot.quantity) + " " + GoodName(lot.good),
           to_string(house.shifts) +
               " port shifts left · Suspension, embargo or a "
               "full warehouse delay receipt."});
    }
  }
  if (day < kClose && Market(save) != 3) {
    for (const auto& lot : kPortLots) {
      if (x.houses[lot.house].customer >= 0) {
        continue;
      }
      const bool requested = a.import_request == lot.good;
      lines.push_back(
          {std::string(kNames[lot.house]) + " · " + to_string(lot.quantity) +
               " " + GoodName(lot.good),
           to_string(PortPrice(save, lot)) + " town coins on award · " +
               to_string(kClose - day) +
               " turns left\nOne request per town. Highest value per firm wins."
               "\nDelivery in 8 port shifts. Suspension and embargoes pause "
               "delivery.",
           requested ? "Withdraw" : "Request",
           requested ? "withdraw-import" : "import" + to_string(lot.good)});
    }
  }
  section(Desk::kTrade);
  const auto& offer = x.tender;
  const auto close = save.turn - day + kClose;
  const std::string lot =
      to_string(kLots[buyer]) + " " + GoodName(kGoods[buyer]);
  const std::string schedule =
      "Warehouse collection: " + lot + " per lot\nCollection turns: T" +
      to_string(close + 30) + ", T" + to_string(close + 60) + ", T" +
      to_string(close + 90);
  const std::string security =
      "Bond: " + to_string(Bond(offer)) +
      " coins\nAdvance: 2 coins, deducted from the first payment";
  const std::string table = std::string(kTables[offer.table]) + " table · " +
                            kUrgency[static_cast<int>(offer.urgency)];
  if (offer.supplier >= 0) {
    lines.push_back({"Supplier: " + Supplier(save),
                     "Buyer: " + std::string(kNames[buyer]) + " · " + table +
                         "\n" + schedule +
                         "\nDelivered: " + to_string(offer.delivered) +
                         " of 3\nMissed: " + to_string(offer.missed)});
    lines.push_back({"Contract · " + to_string(3 * offer.signed_price) +
                         " if fully delivered",
                     "Price per lot: " + to_string(offer.signed_price) +
                         " coins (includes " + to_string(Premium(save)) +
                         " bonus)\n" + "Earned before bond adjustments: " +
                         to_string(offer.delivered * offer.signed_price) +
                         " coins\n" + security});
  }
  if (day < kClose && Market(save) != 3 && offer.urgency == Urgency::kLow) {
    lines.push_back({std::string(kNames[buyer]) + " · Low demand",
                     "Order skipped: raw stock and kits cover " +
                         to_string(offer.cover) + " lots."});
  } else if (day < kClose && Market(save) != 3 &&
             FreeCash(x, buyer) <
                 (4 + Premium(save)) * kShipments + Privileged(offer)) {
    lines.push_back(
        {std::string(kNames[buyer]) + " · Funding shortfall",
         "Buyer cannot cover three lots. No funded bids available."});
  } else if (save.turn % kCycle < kClose && Market(save) != 3) {
    const bool admitted = Admitted(x, city);
    const std::string access =
        admitted ? (Eligible(save, city, 4)
                        ? "Admitted"
                        : "Need peace, bond cash and one lot in stock")
        : a.tier > offer.table ? "Above table limit"
                               : "Waiting for lower tables";
    const int next = a.bid >= 4 && a.bid < Ceiling(save) ? a.bid + 1 : 4;
    lines.push_back({"Delivery schedule · 3 lots",
                     schedule + "\nYour warehouse: " +
                         to_string(save.stocks[city][kGoods[buyer]]) + " " +
                         GoodName(kGoods[buyer])});
    lines.push_back(
        {"Sealed bid · Closes T" + to_string(close),
         "Your base ask: " + (a.bid ? to_string(a.bid) + " coins" : "No bid") +
             "\nBuyer bonus: +" + to_string(Premium(save)) + " per lot" +
             (a.bid ? "\nYour price: " + to_string(a.bid + Premium(save)) +
                          " per lot"
                    : "") +
             (admitted ? "\nNext bid pays " + to_string(next + Premium(save)) +
                             " per lot if awarded."
                       : ""),
         admitted ? "Bid " + to_string(next) : "", "bid",
         a.bid ? "Withdraw" : "", "withdraw"});
    lines.push_back(
        {"Payment and risk",
         security +
             "\nFlood, suspension or shortage can cost the advance and one "
             "more bond "
             "coin."
             "\nUnused security is refunded." +
             (Privileged(offer) ? "\nDeliver all three lots for 60 turns of "
                                  "priority: save 2 on a kit or claim 1 coin."
                                : "")});
    const std::string stages =
        day < 4   ? "No bids by day 4: price review."
        : day < 8 ? "Original table through day 8."
                  : "Below two bids: open one lower tier per turn.";
    lines.push_back(
        {table + " · Day " + to_string(day + 1) + "/12",
         "Your tier: " + std::string(kTables[a.tier]) + " · " + access +
             "\nLowest admitted tier: " + kTables[offer.floor] + ". " + stages +
             "\nTrust: " + to_string(a.trust[buyer]) +
             ". Lower asks, stock and trust win." +
             "\nOpening cover: " + to_string(offer.cover) +
             " lots\nLost sales less wages: " + to_string(offer.idle_value) +
             " coins"});
  } else {
    lines.push_back(
        {"Next tender T" + to_string(save.turn - save.turn % kCycle + kCycle),
         "One sealed bid per town. Terms and budgets are public."});
  }
  section(Desk::kTender);
  FinanceStories(save, city, lines);
  lines.push_back(
      {"Since founding · Town cash " + to_string(save.treasury[city]) +
           " · Last turn " + to_string(a.change),
       "Since founding: net " + to_string(net) + " · Regional sales " +
           to_string(a.sales) + " · Operations -" +
           to_string(a.operations - a.mill_cost) + " · Mill -" +
           to_string(a.mill_cost) + " · Upkeep -" + to_string(a.upkeep) +
           " · External trade " + to_string(a.trade) + " · Financing " +
           to_string(a.financing) + " · Other net " + to_string(other)});
  lines.push_back(
      {"Next upkeep " + to_string(BuildingCost(save, city)) +
           (a.maintenance_kit >= 0
                ? " · " + std::string(kProducts[a.maintenance_kit]) + " applied"
                : "") +
           " · Outside cash " + to_string(OutsideCash(save)),
       "Domestic cash including escrow " +
           to_string(MoneySupply(save) - OutsideCash(save)) + " · Net inflow " +
           to_string(kOutsideCapital - OutsideCash(save))});
  section(Desk::kAccounts);
  WorksStories(save, city, lines);
  section(Desk::kWorks);
  const auto& l = a.loan;
  if (l.balance) {
    lines.push_back({"Shipwright debt " + to_string(l.balance) + " · " +
                         to_string(l.rate) + "% total",
                     "Next " + to_string(std::min(l.balance, l.installment)) +
                         " at T" + to_string(l.due) + " · 6 wood pledged" +
                         (l.late ? " · Overdue: seizure on next miss" : "") +
                         " · Extension once: 60 turns for 2",
                     "Pay off", "repay", l.late && !l.extended ? "Extend" : "",
                     "extend"});
  } else if (save.turn < l.barred_until) {
    lines.push_back(
        {"Credit suspended", "Reapply at T" + to_string(l.barred_until)});
  } else {
    lines.push_back({"Borrow 22 · Shipwrights · Pledge 6 wood",
                     "10%: repay 9/9/7 at 60/90/120 turns. 20%: 9/9/9 at "
                     "120/180/240. Interest rounded up. Default forfeits wood "
                     "and blocks loans for 360 turns.",
                     "Sign 10%", "short", "Sign 20%", "long"});
  }
  const auto& f = a.deposit;
  if (f.load || f.returning) {
    lines.push_back(
        {f.load ? "Ore cart · " + to_string(f.load) + " " + GoodName(f.target)
                : "Returning to work",
         "Worker #" + to_string(f.worker) +
             (f.load ? " · Stock credited only at the warehouse. Clear the "
                       "path and leave storage space."
                     : " · Walking back to the original workplace.")});
    lines.back().claim = f.target - 6;
  } else if (f.steps) {
    lines.push_back(
        {f.scrap
             ? "Recycling " + to_string(f.scrap) + " " + GoodName(f.target) +
                   " scrap"
             : MiningTerms(save, city, f.target).name +
                   (f.remaining < 0 ? ""
                                    : " · " + std::string(GoodName(f.target))),
         (f.scrap ? "Smith" : Profession(FieldSkill(save, city, f.target))) +
             " · " + ResidentName(save, f.worker) + " · " + to_string(f.steps) +
             " shifts left · Needs local attendance, idle tools "
             "and dry ground. Cancel loses supplies.",
         "Cancel", "stop"});
    if (!f.scrap) {
      lines.back().claim = f.target - 6;
    }
  } else if (f.remaining < 0) {
    lines.push_back(
        {"Unsurveyed ground",
         "Two wood and a Geologist for 3 shifts. Unlocks targeted surveys.",
         "Survey", "field"});
    lines.back().claim = Ore(save, city) - 6;
  } else {
    for (int good : {6, 7, 8}) {
      const auto terms = MiningTerms(save, city, good);
      const int left =
          good == Ore(save, city) ? f.remaining : f.secondary[good - 6];
      const auto status = left == -2   ? "Ridge mapped"
                          : left == -1 ? "Unknown · dry bore possible"
                          : left ? to_string(left) + " left · up to 3 per run"
                          : f.shaft[good - 6] ? "Deep · 2 per run"
                                              : "Exhausted · open deep access";
      lines.push_back(
          {std::string(GoodName(good)) + " · " + status +
               (Disused(save, f.sites[good - 6]) ? " · Disused" : ""),
           Profession(FieldSkill(save, city, good)) + " · Stock " +
               to_string(save.stocks[city][good]) + " · Mined " +
               to_string(f.mined[good - 6]) + " · " + to_string(terms.shifts) +
               " shifts · " + to_string(terms.wood) + " wood · " +
               to_string(terms.coins) + " town coins",
           terms.name, "ore" + to_string(good)});
      lines.back().claim = good - 6;
    }
  }
  const int batch = RecyclingBatch(save, city);
  for (int good : kSalvageGoods) {
    const auto key = ScrapKey(good);
    const auto& store = save.city_products[city];
    const int count = store.contains(key) ? store.at(key) : 0;
    const int index = good == 10 ? 3 : good - 6;
    if (count || f.recovered[index]) {
      lines.push_back({std::string(GoodName(good)) + " scrap · " +
                           to_string(count) + " stored · " +
                           to_string(f.recovered[index]) + " reclaimed",
                       batch ? to_string(batch) + " scrap + 2 wood → " +
                                   to_string(batch - 1) + " usable · 4 shifts"
                             : "Assign an idle smith to an open forge",
                       batch && count >= batch ? "Recycle" : "",
                       "recycle" + to_string(good)});
    }
  }
  section(Desk::kCredit);
  lines.push_back(
      {"Your table · " + std::string(kTables[a.tier]),
       "90-turn mean cash at opening (home includes state funds). Micro 0 · "
       "Small 100 · Medium 250 · Large 500 · Grand 1000."});
  section(Desk::kTender);
  lines.push_back(
      {"Overseas workshops · Port wallet " + to_string(x.port_wages),
       "One raw lot and 2 in wages make a kit. Port customers spend wages on "
       "kits. Import one to cut the next bill by 8. Kits do not stack."});
  for (size_t i = 0; i < x.houses.size(); ++i) {
    const auto& h = x.houses[i];
    lines.push_back({kNames[i], std::string("Buys ") + GoodName(kGoods[i]) +
                                    " · Budget " + to_string(h.cash) +
                                    " · Deliveries " + to_string(h.delivered) +
                                    " · Missed " + to_string(h.missed) +
                                    " · Your trust " + to_string(a.trust[i]) +
                                    " · Extra paid " +
                                    to_string(h.extra_paid)});
    const bool offered = a.maintenance_kit < 0 && Available(h, city) &&
                         Market(save) != 3 && h.partner != city;
    lines.push_back(
        {std::string(kProducts[i]) + " · Stock " + to_string(h.kits),
         (h.partner >= 0 ? std::string("First kit reserved · ") : "") + "Raw " +
             to_string(h.inventory) + " " + GoodName(kGoods[i]) +
             " · Sold to towns " + to_string(h.local_sales) + " · Overseas " +
             to_string(h.overseas_sales) + " for " +
             to_string(h.overseas_revenue) + " coins",
         offered ? "Buy for " + to_string(KitPrice(save)) : "",
         "kit" + to_string(i)});
    if (h.inventory >= kLots[i] && Market(save) != 3) {
      lines.push_back(
          {"Import " + to_string(kLots[i]) + " " + GoodName(kGoods[i]),
           "Collected stock · Available " + to_string(h.inventory) +
               " · Pay 8 town coins",
           "Import", "buy" + to_string(i)});
    }
  }
  section(Desk::kTrade);
  return lines;
}
Action ExchangeOrder(Save& save, int city, const std::string& action) {
  if (!save.strategy_mode || save.turn_steps || city < 0 ||
      city >= static_cast<int>(save.exchange.accounts.size()) ||
      !OwnsCity(save, city)) {
    return {false, "Select an owned town while planning"};
  }
  auto& a = save.exchange.accounts[city];
  if (action == "withdraw-import" && a.import_request >= 0) {
    a.import_request = -1;
    return {true, "Port request withdrawn"};
  }
  for (const auto& lot : kPortLots) {
    if (action == "import" + to_string(lot.good)) {
      if (!ImportOpen(save, city, lot)) {
        return {false, "Check funds, warehouse space, peace and port access"};
      }
      a.import_request = lot.good;
      return {true, "Port request filed; replaces any earlier request"};
    }
  }
  if (action.starts_with("restart:") || action.starts_with("close:")) {
    for (auto& site : save.facilities) {
      if (site.city != city || !CanClose(site) ||
          action !=
              (site.mothballed ? "restart:" : "close:") + to_string(site.id)) {
        continue;
      }
      if (site.mothballed) {
        if (save.treasury[city] < 1) {
          return {false, "Need one town coin to restart"};
        }
        --save.treasury[city];
        ++save.region_fund;
        ++a.operations;
      } else if (WorkshopBusy(save, site)) {
        return {false, "Finish queued work and lessons first"};
      }
      site.mothballed = !site.mothballed;
      MarkTownOrder(save, city);
      const auto message = (site.mothballed ? "Mothballed " : "Reopened ") +
                           site.kind + " #" + to_string(site.id);
      RecordHistory(save, "industry", message, city);
      return {true, message};
    }
    return {false, "Workshop status changed"};
  }
  if (action == "sea" || action == "cover") {
    return BookCharter(save, city, action == "cover");
  }
  if (action == "field") {
    return StartField(save, city);
  }
  for (int good : {6, 7, 8}) {
    if (action == "ore" + to_string(good)) {
      return StartField(save, city, good);
    }
  }
  if (action == "stop" && a.deposit.steps) {
    if (a.deposit.load) {
      return {false, "Unload the ore cart first"};
    }
    if (a.deposit.scrap) {
      auto& stock = save.city_products[city][ScrapKey(a.deposit.target)];
      if (stock > 1000000 - a.deposit.scrap) {
        return {false, "Make room for the reserved scrap"};
      }
      stock += a.deposit.scrap;
      a.deposit.scrap = 0;
      a.deposit.furnace = 0;
    } else {
      auto& workers =
          OwnsCity(save, city) ? save.citizens : save.local_artisans;
      for (auto& worker : workers) {
        if (worker.npc == a.deposit.worker && MineTravel(save, worker)) {
          worker.order = {};
          a.deposit.steps = 1;
          a.deposit.returning = true;
          return {true, "Crew recalled; supplies spent"};
        }
      }
    }
    a.deposit.returning = false;
    a.deposit.worker = -1;
    a.deposit.target = -1;
    a.deposit.steps = 0;
    return {true, "Field work cancelled"};
  }
  for (int good : kSalvageGoods) {
    if (action == "recycle" + to_string(good)) {
      return Recycle(save, city, good);
    }
  }
  if (action == "short" || action == "long") {
    return Borrow(save, city, action == "short" ? 10 : 20);
  }
  if (action == "repay") {
    return Service(save, city, true);
  }
  if (action == "extend") {
    return Extend(save, city);
  }
  for (size_t i = 0; i < kGoods.size(); ++i) {
    if (action == "priority" + to_string(i)) {
      if (save.exchange.houses[i].partner != city) {
        return {false, "Supplier priority expired"};
      }
      return ImportKit(save, city, i);
    }
    if (action == "rebate" + to_string(i)) {
      return Redeem(save, city, i);
    }
    if (action == "kit" + to_string(i)) {
      return ImportKit(save, city, i);
    }
    if (action != "buy" + to_string(i)) {
      continue;
    }
    if (Market(save) == 3) {
      return {false, "Port embargo"};
    }
    auto& h = save.exchange.houses[i];
    auto& stock = save.stocks[city][kGoods[i]];
    if (h.inventory < kLots[i] || save.treasury[city] < 8 ||
        stock > 1000000 - kLots[i] ||
        save.relations[city].treaty == Treaty::kSuspended) {
      return {false, "Cannot import this lot"};
    }
    h.cash += 8;
    save.treasury[city] -= 8;
    a.trade -= 8;
    h.inventory -= kLots[i];
    stock += kLots[i];
    return {true, "Imported one lot"};
  }
  if (action == "withdraw") {
    a.bid = 0;
    return {true, "Bid withdrawn"};
  }
  if (action == "bid") {
    if (!Admitted(save.exchange, city)) {
      return {false, "Town outside current tender tiers or procurement paused"};
    }
    const int price = a.bid >= 4 && a.bid < Ceiling(save) ? a.bid + 1 : 4;
    if (!Eligible(save, city, price)) {
      return {false, "Check deadline, peace, buyer budget, stock and bond"};
    }
    a.bid = price;
    return {true, "Sealed bid including bonus: " +
                      to_string(price + Premium(save)) + " per lot"};
  }
  return {false, "Expired exchange action"};
}
}  // namespace frontier
