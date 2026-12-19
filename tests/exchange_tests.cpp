#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>

#include "adventure.hpp"
#include "exchange.hpp"
#include "gameplay.hpp"
#include "maritime.hpp"
#include "mine_fixture.hpp"
#include "nation.hpp"
#include "sea_trade.hpp"
#include "strategy.hpp"
#include "vessels.hpp"

namespace {
void Check(bool ok, const char* why) {
  if (!ok) {
    throw std::runtime_error(why);
  }
}
frontier::Save Start(uint64_t seed = 503, bool sandbox = false) {
  frontier::Save s;
  s.seed = seed;
  frontier::ConfigureWorld(s.seed);
  frontier::InitializeCampaign(s, sandbox);
  frontier::InitializeAdventure(s);
  frontier::InitializeNation(s);
  s.strategy_mode = true;
  for (auto& office : s.cabinets) {
    office.allow_exports = false;
  }
  return s;
}
void Settle(frontier::Save& s, int turn) {
  s.turn = turn - 1;
  s.turn_steps = 1;
  frontier::FinishExchange(s);
  s.turn_steps = 0;
  ++s.turn;
  Check(frontier::MoneySupply(s) == s.money_supply, "Ledger mismatch");
}
int NearestForeignIsland(const frontier::Save& s) {
  int island = -1;
  for (int city = 0; city < int(s.owners.size()); ++city) {
    if (frontier::IslandTown(city) && !frontier::OwnsCity(s, city) &&
        (island < 0 ||
         frontier::Length(frontier::Settlements()[city].pos) <
             frontier::Length(frontier::Settlements()[island].pos))) {
      island = city;
    }
  }
  Check(island >= 0, "No northern island");
  return island;
}
void IslandUnion(frontier::Save s) {
  const int home = s.home_city;
  const int island = NearestForeignIsland(s);
  s.skills.insert("trading");
  s.skills.insert("diplomacy");
  s.region_fund -= 300;
  s.coins += 300;
  s.relations[island] = {70, frontier::Treaty::kAlliance, false};
  Check(!frontier::Diplomacy(s, island, 4).ok, "Island joined remotely");
  s.relations[island] = {0, frontier::Treaty::kPeace, false};
  const auto stores = s.stocks[island];
  const int treasury = s.treasury[island];
  const auto initial = s.coins;
  const auto path =
      std::filesystem::temp_directory_path() /
      ("forest-island-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()) +
       ".json");
  auto reload = [&] {
    frontier::WriteSave(path, s);
    s = frontier::LoadSave(path);
    std::filesystem::remove(path);
  };
  auto run_until = [&](const std::string& phase) {
    for (int step = 0; step < 250 && s.ports.front().phase != phase; ++step) {
      s.turn_steps = 1;
      frontier::AdvancePorts(s);
      s.turn_steps = 0;
      ++s.turn;
      frontier::ValidatePorts(s);
      Check(frontier::MoneySupply(s) == s.money_supply,
            "Island ledger changed");
    }
    Check(s.ports.front().phase == phase, "Island voyage stalled");
  };
  Check(!frontier::DispatchShip(s, home, island, 0, 1).ok,
        "Foreign freight accepted");
  const auto visit = frontier::DispatchShip(s, home, island, 0, 0);
  Check(visit.ok, visit.message.c_str());
  Check(!s.relations[island].discovered, "Destination revealed before sailing");
  run_until("landing");
  Check(!frontier::IslandDelegation(s, island), "Crew still on ship");
  run_until("visiting");
  reload();
  Check(frontier::IslandDelegation(s, island) && !frontier::OwnsCity(s, island),
        "Landing did not persist");
  auto departed = s;
  departed.relations[island] = {75, frontier::Treaty::kAlliance, true};
  Check(frontier::SailHome(departed, home).ok &&
            !frontier::Diplomacy(departed, island, 4).ok,
        "Departed captain signed a remote union");
  for (int action : {0, 0, 3, 0, 0, 4}) {
    const auto result = frontier::Diplomacy(s, island, action);
    Check(result.ok, result.message.c_str());
  }
  Check(!frontier::Diplomacy(s, island, 4).ok &&
            frontier::OwnsCity(s, island) &&
            frontier::CityPopulation(s, island) > 0 &&
            s.stocks[island] == stores &&
            s.treasury[island] == treasury + 130 && s.coins == initial - 130,
        "Union duplicated assets or payment");
  reload();
  Check(frontier::SailHome(s, home).ok, "Captain unable to depart");
  run_until("berth");
  const auto load = frontier::DispatchShip(s, home, island, 1, 1);
  Check(load.ok, load.message.c_str());
  run_until("berth");
  Check(s.stocks[island][1] == stores[1] + 1,
        "Joined port cannot receive cargo");
  s.turn_steps = 1;
  frontier::FinishTurnEconomy(s);
  Check(frontier::MoneySupply(s) == s.money_supply &&
            frontier::OwnsCity(s, island),
        "Island economy failed at turn completion");
  reload();
}
void PaidCarrier(frontier::Save s, int other, bool stress) {
  const int home = s.home_city;
  s.skills.insert("trading");
  int city = -1;
  for (const auto& worker : s.local_artisans) {
    if (frontier::IslandTown(worker.city) &&
        worker.practice.contains("captain") &&
        (city < 0 ||
         frontier::Length(frontier::Settlements()[worker.city].pos) <
             frontier::Length(frontier::Settlements()[city].pos))) {
      city = worker.city;
    }
  }
  if (city < 0 && stress) {
    std::cout << "No island shipyard on this seed\n";
    return;
  }
  Check(city >= 0, "No maritime ruler");
  s.relations[city] = {50, frontier::Treaty::kAlliance, false};
  auto visit = frontier::DispatchShip(s, home, city, 0, 0);
  Check(visit.ok, visit.message.c_str());
  auto tick = [&] {
    s.turn_steps = 1;
    frontier::AdvancePorts(s);
    ++s.turn;
    s.turn_steps = 0;
    frontier::ValidatePorts(s);
    Check(frontier::MoneySupply(s) == s.money_supply, "Carrier ledger");
  };
  for (int n = 0; n < 300 && !frontier::IslandDelegation(s, city); ++n) {
    tick();
  }
  Check(frontier::SailHome(s, home).ok, "Cannot leave carrier port");
  for (int n = 0; n < 300 && s.ports.front().phase != "berth"; ++n) {
    tick();
  }
  s.stocks[city][4] = 500;
  s.region_fund -= 400;
  s.coins += 400;
  const int cash = s.coins;
  const int treasury = s.treasury[city];
  const int stone = s.stocks[other][1];
  const int staged = s.ports.front().works.stored;
  frontier::CarrierOffer offer{city, home, 0, other, 1, 4, 0};
  auto quote = frontier::QuoteCarrier(s, offer);
  Check(quote.minimum > 0, quote.refusal.c_str());
  const auto stock = s.stocks;
  Check(!frontier::HireCarrier(s, offer).ok && s.coins == cash &&
            stock == s.stocks,
        "Low bid spent resources");
  offer.fee = quote.minimum + 2;
  auto hire = frontier::HireCarrier(s, offer);
  Check(hire.ok, hire.message.c_str());
  Check(!frontier::HireCarrier(s, offer).ok && s.coins == cash - offer.fee &&
            s.treasury[city] == treasury &&
            s.ports.front().works.stored == staged &&
            !frontier::HaulPierGoods(s, home, 0, 1, staged, true).ok &&
            !frontier::DispatchShip(s, home, other, 1, 1, 0, true).ok,
        "Carrier reservation reused");
  auto reload = [&] {
    const auto path =
        std::filesystem::temp_directory_path() /
        ("forest-carrier-" +
         std::to_string(
             std::chrono::steady_clock::now().time_since_epoch().count()) +
         ".json");
    frontier::WriteSave(path, s);
    s = frontier::LoadSave(path);
    std::filesystem::remove(path);
  };
  reload();
  auto normal = s;
  normal.turn_steps = 1;
  frontier::FinishTurnEconomy(normal);
  Check(frontier::Harbor(normal, city)->contract.preparation == 1 &&
            frontier::MoneySupply(normal) == normal.money_supply,
        "Foreign economy interrupted outfitting");
  for (int n = 0; n < 300 && !frontier::Harbor(s, city)->cargo; ++n) {
    tick();
  }
  Check(s.ports.front().works.stored == staged - 4 &&
            frontier::Harbor(s, city)->cargo == 4,
        "No physical pickup");
  reload();
  const auto at_sea = s;
  for (auto& ship : s.ports) {
    if (ship.city == city) {
      ship.hull = 1;
      ship.rations = 0;
    }
  }
  tick();
  Check(s.coins == cash && s.treasury[city] == treasury,
        "Wreck before first movement released advance");
  s = at_sea;
  Check(s.treasury[city] == treasury &&
            !frontier::Harbor(s, city)->contract.departed,
        "Empty approach released advance");
  tick();
  reload();
  const int paid = frontier::FreightAdvance(offer.fee, 20);
  Check(frontier::Harbor(s, city)->contract.departed &&
            s.treasury[city] == treasury + paid &&
            frontier::Harbor(s, city)->contract.escrow == offer.fee - paid,
        "Carrier departure split");
  const auto underway = s;
  auto& hired = *std::find_if(s.ports.begin(), s.ports.end(),
                              [&](const auto& p) { return p.city == city; });
  const int captain = hired.captain;
  hired.hull = 1;
  hired.rations = 0;
  tick();
  reload();
  Check(s.coins == cash - paid && s.treasury[city] == treasury + paid &&
            s.wrecks.back().cargo == 4 &&
            frontier::GetCitizen(s, captain)->state == "dead" &&
            !frontier::PierBooked(s, s.ports.front()),
        "Carrier wreck lost escrow or resurrected crew");
  s = at_sea;
  auto finish = [&] {
    for (int n = 0; n < 500 && frontier::Harbor(s, city)->phase != "berth";
         ++n) {
      tick();
    }
    Check(frontier::Harbor(s, city)->phase == "berth",
          "Carrier never returned");
  };
  s.relations[city].treaty = frontier::Treaty::kWar;
  finish();
  Check(s.coins == cash && s.treasury[city] == treasury &&
            s.ports.front().works.stored == staged &&
            s.stocks[other][1] == stone,
        "War lost staged cargo or escrow");
  s = underway;
  finish();
  Check(s.coins == cash - offer.fee &&
            s.treasury[city] == treasury + offer.fee &&
            s.stocks[other][1] == stone + 4 &&
            !frontier::PierBooked(s, s.ports.front()),
        "Carrier payment or delivery failed");
  const auto id = frontier::Harbor(s, city)->ship_id;
  offer.destination = home;
  offer.quantity = 2;
  quote = frontier::QuoteCarrier(s, offer);
  offer.fee = quote.minimum;
  const int before = s.stocks[home][1];
  const int seller = s.stocks[city][1];
  const int balance = s.coins;
  Check(quote.goods > 0 && frontier::HireCarrier(s, offer).ok,
        "Supplier delivery refused");
  for (int n = 0; n < 100 && !frontier::Harbor(s, city)->contract.departed;
       ++n) {
    tick();
  }
  reload();
  Check(frontier::Harbor(s, city)->contract.escrow ==
            offer.fee - frontier::FreightAdvance(offer.fee, 20),
        "Import advance included goods");
  finish();
  reload();
  if (stress && s.seed == 12233) {
    Check(!frontier::Harbor(s, city)->model && !s.wrecks.empty() &&
              s.wrecks.back().ship_id == id && s.wrecks.back().cargo == 2 &&
              s.stocks[city][1] == seller - 2 && s.stocks[home][1] == before &&
              s.coins == balance - quote.goods -
                             frontier::FreightAdvance(offer.fee, 20),
          "Lost import did not settle on actual departure");
  } else {
    Check(s.coins == balance - quote.goods - offer.fee &&
              s.stocks[city][1] == seller - 2 &&
              s.stocks[home][1] == before + 2 &&
              frontier::Harbor(s, city)->ship_id == id,
          "Import or carrier identity drift");
  }
  int buyer = -1;
  if (s.ports.front().hull < 100) {
    Check(frontier::FitHull(s, home, 1).ok, "Cannot repair before sailing");
    tick();
  }
  frontier::GetCitizen(s, s.controlled_npc)->practice["captain"] = 40;
  std::vector<int> nearby;
  for (int i = 0; i < int(s.owners.size()); ++i) {
    if (i != city && frontier::IslandTown(i) && !frontier::OwnsCity(s, i)) {
      nearby.push_back(i);
    }
  }
  auto distance = [&](int i) {
    return frontier::Length(frontier::Settlements()[i].pos -
                            frontier::Settlements()[city].pos);
  };
  std::sort(nearby.begin(), nearby.end(),
            [&](int a, int b) { return distance(a) < distance(b); });
  for (int i : nearby) {
    auto visit_second = frontier::DispatchShip(s, home, i, 0, 0);
    if (visit_second.ok) {
      buyer = i;
      break;
    }
  }
  if (buyer < 0 && nearby.empty() && stress) {
    std::cout << "Only one foreign island; no broker pair\n";
    return;
  }
  Check(buyer >= 0, "No second island for freight");
  s.relations[buyer] = {50, frontier::Treaty::kAlliance, false};
  s.cabinets[city].allow_exports = true;
  s.cabinets[buyer].allow_exports = true;
  s.stocks[city][0] = 200;
  s.stocks[city][4] = 20;
  s.stocks[buyer][1] = 200;
  for (int n = 0; n < 400 && !frontier::IslandDelegation(s, buyer); ++n) {
    tick();
  }
  Check(frontier::SailHome(s, home).ok, "Second visit failed");
  for (int n = 0; n < 400 && s.ports.front().phase != "berth"; ++n) {
    tick();
  }
  if (s.ports.front().hull < 100) {
    Check(frontier::FitHull(s, home, 1).ok, "Cannot repair before freight");
    tick();
  }
  reload();
  Check(!s.freight_board.empty(), "No freight offer");
  const auto notice = s.freight_board.front();
  Check(notice.source == city && notice.buyer == buyer &&
            notice.outward.good == 0 && notice.back.good == 1 &&
            notice.back.quantity,
        "Wrong markets");
  const auto initial = s;
  Check(!frontier::AnswerFreight(s, home, 0, notice, 0, 1, true, 80).ok &&
            s.treasury == initial.treasury,
        "Advance ignored reputation");
  Check(frontier::AnswerFreight(s, home, 0, notice, 1, 1, true, 10, 5).ok,
        "Counteroffer refused");
  reload();
  Check(s.ports.front().freight.advance_percent == 10 &&
            s.ports.front().freight.terms.back.transit_turns ==
                notice.back.transit_turns + 5 &&
            s.coins == initial.coins,
        "Negotiated terms lost or advance paid at signing");
  s = initial;
  auto answer = [&](int extra, int rounds) {
    return frontier::AnswerFreight(s, home, 0, notice, extra, rounds, true);
  };
  Check(!answer(10, 1).ok && s.coins == initial.coins &&
            s.treasury == initial.treasury,
        "Counteroffer spent money");
  Check(answer(0, 0).ok && !answer(0, 1).ok && s.freight_board.empty(),
        "Declined notice replayed");
  s = initial;
  s.relations[city].treaty = frontier::Treaty::kWar;
  Check(!answer(0, 1).ok && s.treasury == initial.treasury,
        "Stale offer accepted");
  s = initial;
  s.cabinets[city].allow_exports = false;
  Check(!answer(0, 1).ok && s.stocks == initial.stocks, "Ignored export ban");
  s = initial;
  Check(frontier::AnswerFreight(s, home, 0, notice, 0, 1, false).ok,
        "Cannot decline return cargo");
  for (int n = 0; n < 500 && s.ports.front().phase != "berth"; ++n) {
    s.turn_steps = 1;
    frontier::FinishTurnEconomy(s);
    frontier::ValidatePorts(s);
    Check(frontier::MoneySupply(s) == s.money_supply,
          "Operating economy lost freight escrow");
  }
  Check(s.ports.front().phase == "berth" && !s.ports.front().freight.escrow &&
            s.freight_rating == 1,
        "Single delivery in operating economy failed");
  s = initial;
  const auto signed_job = answer(1, 2);
  Check(signed_job.ok, signed_job.message.c_str());
  Check(s.coins == initial.coins && s.stocks[city] == initial.stocks[city] &&
            frontier::MoneySupply(s) == s.money_supply && !answer(0, 1).ok,
        "Premature cargo or double booking");
  reload();
  const auto signed_state = s;
  auto run = [&] {
    for (int n = 0; n < 1000 && s.ports.front().phase != "berth"; ++n) {
      tick();
    }
    Check(s.ports.front().phase == "berth", "Freight ship failed to return");
  };
  s.stocks[city][0] = 0;
  run();
  Check(s.coins == initial.coins && s.treasury == initial.treasury &&
            s.freight_rating == 0,
        "Failed pickup charged a party");
  s = signed_state;
  for (int n = 0; n < 500 && !(s.ports.front().cargo &&
                               s.ports.front().phase == "outbound");
       ++n) {
    tick();
  }
  Check(s.ports.front().cargo == 4 && s.stocks[city][0] == 196,
        "Missing entrusted cargo");
  Check(s.coins == initial.coins && !s.ports.front().freight.departed,
        "Advance during loading");
  tick();
  reload();
  const int advance = frontier::FreightAdvance(notice.outward.fee + 1, 20);
  Check(s.coins == initial.coins + advance && s.ports.front().freight.departed,
        "Departure advance missing");
  const auto loaded = s;
  s.ports.front().hull = 1;
  s.ports.front().rations = 0;
  tick();
  reload();
  Check(s.freight_rating == -3 && s.coins == initial.coins + advance &&
            s.treasury[city] == initial.treasury[city] + notice.outward.price &&
            s.treasury[buyer] ==
                initial.treasury[buyer] - notice.outward.price - advance &&
            s.wrecks.back().cargo == 4,
        "Wrong wreck liability");
  s = loaded;
  s.ports.front().freight.due = s.turn - 1;
  Check(frontier::StopLine(s, home, 0).ok, "Cannot cancel future contracts");
  run();
  Check(s.freight_rating == -1 &&
            s.coins == initial.coins + notice.outward.fee + 1 + notice.back.fee,
        "Late delivery penalty");
  s = loaded;
  for (int n = 0;
       n < 500 && !(s.ports.front().freight.returning && s.ports.front().cargo);
       ++n) {
    tick();
  }
  reload();
  Check(s.ports.front().cargo == 4 &&
            s.ports.front().freight.escrow ==
                notice.back.price + notice.back.fee &&
            s.coins == initial.coins + notice.outward.fee + 1,
        "Missing backhaul or early advance");
  for (int n = 0;
       n < 40 && !s.ports.front().freight.departed && s.ports.front().cargo;
       ++n) {
    tick();
  }
  reload();
  Check(s.coins == initial.coins + notice.outward.fee + 1 +
                       frontier::FreightAdvance(notice.back.fee, 20),
        "Return advance");
  run();
  const bool lost = s.wrecks.size() > initial.wrecks.size();
  if (lost) {
    Check(!s.wrecks.back().cargo &&
              s.wrecks.back().ship_id == initial.ports.front().ship_id,
          "Lost paid cargo after delivery");
  }
  const int rounds =
      lost ? s.wrecks.back().voyages + 1 - initial.ports.front().voyages
           : s.ports.front().voyages - initial.ports.front().voyages;
  Check((rounds == 2 || (rounds == 1 && s.ports.front().hull < 60)) &&
            s.freight_rating == 2 * rounds &&
            s.coins == initial.coins + rounds * (notice.outward.fee + 1 +
                                                 notice.back.fee) &&
            s.stocks[city][0] == 200 - 4 * rounds &&
            s.stocks[buyer][1] == 200 - 4 * rounds &&
            s.stocks[city][1] == initial.stocks[city][1] + 4 * rounds &&
            s.stocks[buyer][0] == initial.stocks[buyer][0] + 4 * rounds,
        "Freight settlement drift");
  if (stress) {
    std::cout << "Broker rounds " << rounds << " earned "
              << s.coins - initial.coins << " hull " << s.ports.front().hull
              << "\n";
  }
}
void PortImprovements(frontier::Save s, int other, int receiver, bool stress) {
  const int home = s.home_city;
  const auto original = s.ports.front().ship_id;
  s.ports.front().hull = 61;
  s.ports.front().voyages = 7;
  s.stocks[home][0] = 200;
  s.stocks[home][1] = 200;
  s.stocks[home][6] = 0;
  auto tick = [&] {
    s.turn_steps = 1;
    frontier::AdvancePorts(s);
    ++s.turn;
    s.turn_steps = 0;
    frontier::ValidatePorts(s);
    Check(frontier::MoneySupply(s) == s.money_supply,
          "Port works changed ledger");
  };
  auto reload = [&] {
    const auto path =
        std::filesystem::temp_directory_path() /
        ("forest-works-" +
         std::to_string(
             std::chrono::steady_clock::now().time_since_epoch().count()) +
         ".json");
    frontier::WriteSave(path, s);
    s = frontier::LoadSave(path);
    std::filesystem::remove(path);
  };
  for (int level = 0; level < 4; ++level) {
    const auto plan = frontier::NextPierPlan(s.ports.front());
    if (level == 2) {
      const auto before = s.stocks;
      Check(!frontier::UpgradePier(s, home, 0).ok && before == s.stocks,
            "Unfunded crane");
      s.stocks[home][6] = 9;
      Check(!frontier::HaulPierGoods(s, home, 0, 1, 11, false).ok,
            "Warehouse overweight");
    }
    const auto before = s.stocks[home];
    Check(frontier::UpgradePier(s, home, 0).ok, "Cannot upgrade pier");
    Check(!frontier::UpgradePier(s, home, 0).ok &&
              !frontier::ExchangeHull(s, home, 0).ok &&
              !frontier::DispatchShip(s, home, other, 1, 1).ok,
          "Yard double booking");
    frontier::AdvancePorts(s);
    Check(s.ports.front().construction == plan.turns,
          "Planning advanced upgrade");
    tick();
    reload();
    for (int i = 1; i < plan.turns; ++i) {
      tick();
    }
    const auto& p = s.ports.front();
    Check(p.works.level == level + 1 && p.hull == 61 && p.ship_id == original &&
              p.voyages == 7 && s.stocks[home][0] == before[0] - plan.wood &&
              s.stocks[home][1] == before[1] - plan.stone &&
              s.stocks[home][6] == before[6] - plan.iron,
          "Upgrade changed ship or charged twice");
  }
  Check(!frontier::UpgradePier(s, home, 0).ok &&
            frontier::ExchangeHull(s, home, 0).ok,
        "Dry dock unavailable");
  reload();
  tick();
  Check(!s.ports.front().model &&
            s.ports.front().works.reserve.ship_id == original,
        "Lost parked hull");
  s.city_products[home]["boat"] = 1;
  Check(frontier::FitHull(s, home, 1).ok, "Cannot commission replacement");
  tick();
  tick();
  const auto replacement = s.ports.front().ship_id;
  Check(replacement != original && frontier::ExchangeHull(s, home, 0).ok,
        "Cannot swap");
  tick();
  reload();
  Check(s.ports.front().ship_id == original && s.ports.front().hull == 61 &&
            s.ports.front().voyages == 7 &&
            s.ports.front().works.reserve.ship_id == replacement &&
            !s.city_products[home]["boat"],
        "Swap reset ship history");
  const int wood = s.stocks[home][0];
  Check(frontier::FitHull(s, home, 1).ok, "Dry dock refit failed");
  tick();
  Check(s.ports.front().hull == 100 && s.stocks[home][0] == wood - 4,
        "Free or stalled refit");
  const auto before_line = s;
  s.technologies.insert("navigation_school");
  s.technologies.insert("shipbuilding");
  s.technologies.insert("cartography");
  s.stocks[home][0] = 300;
  s.stocks[home][1] = 300;
  s.stocks[home][6] = 60;
  for (int i = 0; i < frontier::kAnnexCount; ++i) {
    const auto annex = static_cast<frontier::Annex>(i);
    auto plan = frontier::AnnexPlan(annex);
    const auto stocks = s.stocks[home];
    Check(frontier::BuildAnnex(s, home, 0, annex).ok, "Cannot construct annex");
    tick();
    reload();
    for (int n = 1; n < plan.turns; ++n) {
      tick();
    }
    Check(frontier::HasAnnex(s.ports.front(), annex) &&
              !frontier::BuildAnnex(s, home, 0, annex).ok &&
              s.stocks[home][0] == stocks[0] - plan.wood &&
              s.stocks[home][1] == stocks[1] - plan.stone &&
              s.stocks[home][6] == stocks[6] - plan.iron,
          "Annex construction charge or timing drift");
  }
  s.ports.front().works.reserve.hull = 72;
  const int timber = s.stocks[home][0];
  Check(frontier::RepairReserve(s, home, 0).ok &&
            !frontier::ExchangeHull(s, home, 0).ok &&
            !frontier::RotateReserve(s, home, 0).ok,
        "Workshop lost its reserved hull");
  tick();
  reload();
  tick();
  Check(s.ports.front().works.reserve.hull == 100 &&
            s.stocks[home][0] == timber - 3 &&
            frontier::RotateReserve(s, home, 0).ok,
        "Reserve repair cost or labor");
  tick();
  reload();
  Check(s.ports.front().works.inner.ship_id == replacement &&
            !s.ports.front().works.reserve.ship_id &&
            s.ports.front().ship_id == original,
        "Inner harbor changed hull ownership");
  s = before_line;
  s.skills.insert("trading");
  s.stocks[home][6] = 2;
  s.stocks[other][0] = 200;
  s.stocks[home][4] = 500;
  Check(frontier::FitMerchant(s, home, 0).ok, "Cannot fit merchant hold");
  tick();
  reload();
  tick();
  Check(frontier::ShipCapacity(s.ports.front()) == 15 && !s.stocks[home][6] &&
            s.stocks[home][0] == wood - 16,
        "Merchant refit accounting");
  const auto supplies = s.stocks;
  s.cabinets[home].rules.targets[4] = 500;
  Check(!frontier::StartLine(s, home, 0, other, {1, 7, 0, 8, 3}).ok &&
            s.stocks == supplies,
        "First sailing bypassed reserves");
  s.cabinets[home].rules.targets[4] = 0;
  const auto order = frontier::StartLine(s, home, 0, other, {1, 7, 0, 8, 3});
  Check(order.ok, order.message.c_str());
  for (int n = 0; n < 500 && s.ports.front().phase != "berth"; ++n) {
    tick();
    if (s.ports.front().line.trips == 2 && s.ports.front().cargo == 8) {
      reload();
      Check(frontier::StopLine(s, home, 0).ok, "Cannot finish line early");
    }
  }
  Check(s.ports.front().phase == "berth" && s.ports.front().voyages == 9 &&
            s.stocks[home][1] == supplies[home][1] - 14 &&
            s.stocks[other][1] == supplies[other][1] + 14 &&
            s.stocks[home][0] == supplies[home][0] + 16 &&
            s.stocks[other][0] == supplies[other][0] - 16,
        "Round trip cargo drift");
  s = before_line;
  const int stone = s.stocks[home][1];
  Check(!frontier::HaulPierGoods(s, home, 0, 1, 24, false).ok &&
            s.stocks[home][1] == stone,
        "Unqualified docker");
  frontier::GetCitizen(s, s.controlled_npc)->practice["docker"] = 0;
  Check(frontier::HaulPierGoods(s, home, 0, 1, 24, false).ok,
        "Crane capacity missing");
  tick();
  reload();
  auto finish_cart = [&] {
    for (int n = 0; n < 50 && !s.ports.front().works.trip.empty(); ++n) {
      tick();
    }
    Check(s.ports.front().works.trip.empty(), "Cart stalled");
  };
  finish_cart();
  Check(s.ports.front().works.stored == 24 && s.stocks[home][1] == stone - 24 &&
            !frontier::HaulPierGoods(s, home, 0, 0, 1, false).ok,
        "Mixed or missing quay lot");
  PaidCarrier(s, other, stress);
  Check(!frontier::DispatchShip(s, home, other, 1, 5, 0, true, true).ok &&
            s.ports.front().works.stored == 24,
        "Shipment reserved without a receiving shed");
  s.stocks[other][0] = 100;
  s.stocks[other][1] = 100;
  for (int stage = 0; stage < 2; ++stage) {
    Check(frontier::UpgradePier(s, other, 0).ok,
          "Receiving pier upgrade failed");
    for (int n = 0; n < 4; ++n) {
      tick();
    }
  }
  const int destination_stock = s.stocks[other][1];
  Check(frontier::DispatchShip(s, home, other, 1, 5, 0, true, true).ok,
        "Pier transfer refused");
  auto departing = s;
  for (int n = 0; n < 180 && s.ports.front().phase != "unloading"; ++n) {
    tick();
  }
  tick();
  reload();
  Check(s.ports.front().cargo == 5 && s.ports.front().works.to_store,
        "Unloaded before manual lift completed");
  auto blocked = s;
  {
    auto heavy = std::move(departing);
    while (heavy.ports.front().phase == "loading") {
      heavy.turn_steps = 1;
      frontier::AdvancePorts(heavy);
      ++heavy.turn;
    }
    auto light = heavy;
    light.ports.front().cargo = 1;
    light.stocks[home][1] += 4;
    auto step = [](frontier::Save& state, int remaining) {
      state.turn_steps = remaining;
      frontier::AdvanceSailing(state);
      frontier::AdvancePorts(state);
    };
    for (int n = frontier::kStrategyTurnSteps; n > 150; --n) {
      step(heavy, n);
      step(light, n);
    }
    const auto& boat = heavy.ports.front();
    Check(boat.sailed > 0 && boat.sailed <= boat.allowance * .51f &&
              light.ports.front().sailed > boat.sailed,
          "Bad subturn movement or load scaling");
    const auto path =
        std::filesystem::temp_directory_path() /
        ("forest-sailing-" +
         std::to_string(
             std::chrono::steady_clock::now().time_since_epoch().count()) +
         ".json");
    frontier::WriteSave(path, heavy);
    auto restored = frontier::LoadSave(path);
    std::filesystem::remove(path);
    for (int n = 150; n > 0; --n) {
      step(heavy, n);
      step(restored, n);
    }
    Check(boat.sailed <= boat.allowance + .001f &&
              frontier::Length(boat.position -
                               restored.ports.front().position) < .001f &&
              boat.hull == restored.ports.front().hull &&
              boat.rations == restored.ports.front().rations,
          "Mid-turn reload repeated movement or weather");
  }
  blocked.ports.at(1).works.good = 0;
  blocked.ports.at(1).works.stored = 1;
  for (int n = 0; n < 180 && blocked.ports.front().phase != "berth"; ++n) {
    blocked.turn_steps = 1;
    frontier::AdvancePorts(blocked);
    ++blocked.turn;
    blocked.turn_steps = 0;
  }
  Check(blocked.stocks[home][1] == stone - 19 &&
            blocked.stocks[other][1] == destination_stock &&
            blocked.ports.at(1).works.stored == 1 &&
            !blocked.ports.front().cargo,
        "Blocked shed lost cargo");
  for (int n = 0; n < 180 && s.ports.front().phase != "berth"; ++n) {
    tick();
  }
  Check(frontier::Harbor(s, other)->works.stored == 5 &&
            s.stocks[other][1] == destination_stock &&
            s.ports.front().works.stored == 19,
        "Pier lot leaked into town");
  Check(frontier::DispatchShip(s, home, other, 1, 5, 0, true).ok,
        "Quay dispatch failed");
  reload();
  auto doomed = s;
  doomed.ports.front().hull = 1;
  doomed.ports.front().rations = 0;
  for (int n = 0; n < 40 && doomed.wrecks.empty(); ++n) {
    doomed.turn_steps = 1;
    frontier::AdvancePorts(doomed);
    ++doomed.turn;
  }
  Check(doomed.wrecks.size() == 1 && doomed.wrecks.front().cargo == 5 &&
            !doomed.wrecks.front().works.reserve.ship_id &&
            doomed.ports.front().works.reserve.ship_id == replacement &&
            doomed.ports.front().works.stored == 14 &&
            doomed.ports.front().works.level == 4,
        "Wreck sank the port");
  for (int i = 0; i < 180 && s.ports.front().phase != "berth"; ++i) {
    tick();
  }
  Check(s.stocks[other][1] == destination_stock + 5 &&
            s.ports.front().works.stored == 14 &&
            s.stocks[home][1] == stone - 24,
        "Quay freight duplicated");
  Check(frontier::HaulPierGoods(s, home, 0, 1, 14, true).ok,
        "Cannot fetch quay lot");
  finish_cart();
  Check(s.stocks[home][1] == stone - 10 && !s.ports.front().works.stored &&
            !s.ports.front().works.load,
        "Cart cargo drift");
  if (stress) {
    frontier::GetCitizen(s, receiver)->practice["docker"] = 0;
    s.stocks[other][6] = 3;
    Check(frontier::UpgradePier(s, other, 0).ok, "Receiving crane failed");
    for (int n = 0; n < 3; ++n) {
      tick();
    }
    s.stocks[home][0] = s.stocks[home][1] = s.stocks[home][4] = 20000;
    const auto& ship = s.ports.front();
    const auto& origin = ship.works;
    const auto& destination = frontier::Harbor(s, other)->works;
    const int initial = s.stocks[other][1] + destination.stored;
    for (int n = 0; n < 40000; ++n) {
      if (destination.stored && destination.trip.empty()) {
        Check(frontier::HaulPierGoods(s, other, 0, 1, destination.stored, true)
                  .ok,
              "Destination cart refused");
      }
      if (ship.phase == "berth" && !ship.construction && origin.trip.empty()) {
        if (ship.hull < 100) {
          Check(frontier::FitHull(s, home, 1).ok, "Dock refit stalled");
        } else if (!origin.stored) {
          Check(frontier::HaulPierGoods(s, home, 0, 1, 25, false).ok,
                "Quay replenishment failed");
        } else if (destination.trip.empty()) {
          Check(frontier::DispatchShip(s, home, other, 1, 5, 0, true, true).ok,
                "Quay shipment failed");
        }
      }
      tick();
      Check(s.stocks[home][1] + s.stocks[other][1] + ship.cargo +
                    origin.stored + origin.load + destination.stored +
                    destination.load ==
                20000 + initial,
            "Dock-to-dock cargo drift");
      Check(origin.reserve.ship_id == replacement && ship.ship_id == original,
            "Dry dock lost identity");
    }
    const int received = s.stocks[other][1] - initial;
    Check(received > 4000, "Dock route stalled");
    std::cout << "Upgraded ports: " << received
              << " stone received at town depot\n";
    return;
  }
  Check(frontier::HaulPierGoods(s, home, 0, 1, 1, false).ok,
        "Second cart unavailable");
  s.turn_steps = 1;
  frontier::FinishTurnEconomy(s);
  reload();
  Check(frontier::MoneySupply(s) == s.money_supply &&
            s.ports.front().works.worker == s.controlled_npc,
        "Cart lost at turn close");
}
void ParallelShipping(frontier::Save s, int other, int second, bool stress) {
  const int home = s.home_city;
  auto tick = [&] {
    s.turn_steps = 1;
    frontier::AdvancePorts(s);
    ++s.turn;
    s.turn_steps = 0;
    frontier::ValidatePorts(s);
    Check(frontier::MoneySupply(s) == s.money_supply,
          "Parallel shipping ledger");
  };
  s.city_products[home]["boat"] = 2;
  const auto stock = s.stocks[home];
  for (int berth = 1; berth < 3; ++berth) {
    auto build = frontier::BuildPort(s, home, berth);
    Check(build.ok, build.message.c_str());
    Check(!frontier::DispatchShip(s, home, other, 1, 1).ok,
          "Builder also sailed");
    for (int n = 0; n < 4; ++n) {
      tick();
    }
    Check(frontier::FitHull(s, home, 1, berth).ok, "Extra berth not usable");
    tick();
    tick();
  }
  Check(!frontier::BuildPort(s, home, 3).ok &&
            !frontier::BuildPort(s, home, 1).ok &&
            s.stocks[home][0] == stock[0] - 40 &&
            s.stocks[home][1] == stock[1] - 16 &&
            !s.city_products[home]["boat"],
        "Invalid pier or hull accounting");
  const int before = s.stocks[other][1];
  auto order = frontier::DispatchShip(s, home, other, 1, 3, 1);
  Check(order.ok, order.message.c_str());
  const auto reserved = s.stocks;
  Check(
      !frontier::DispatchShip(s, home, other, 1, 2).ok && reserved == s.stocks,
      "Captain or cargo reserved twice");
  auto* mate = frontier::GetCitizen(s, second);
  const auto* captain = frontier::GetCitizen(s, s.controlled_npc);
  mate->city = home;
  mate->position = captain->position;
  mate->workplace = captain->workplace;
  mate->practice["captain"] = 1;
  Check(frontier::DispatchShip(s, home, other, 1, 2).ok, "Second crew refused");
  const auto path =
      std::filesystem::temp_directory_path() /
      ("forest-berths-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()) +
       ".json");
  frontier::WriteSave(path, s);
  s = frontier::LoadSave(path);
  std::filesystem::remove(path);
  const auto& a = *frontier::Harbor(s, home);
  const auto& b = *frontier::Harbor(s, home, 1);
  Check(a.captain != b.captain && a.cargo == 2 && b.cargo == 3 &&
            a.ship_id != b.ship_id,
        "Lost berth identity");
  for (int n = 0; n < 180 && (!a.voyages || !b.voyages); ++n) {
    tick();
    Check(s.stocks[home][1] + s.stocks[other][1] + a.cargo + b.cargo ==
              stock[1] - 16 + before,
          "Parallel cargo drift");
  }
  Check(a.voyages == 1 && b.voyages == 1 &&
            !frontier::Harbor(s, home, 2)->voyages &&
            s.stocks[other][1] == before + 5,
        "Parallel delivery failed");
  if (!stress) {
    const int island = NearestForeignIsland(s);
    // First contact appends a public quay and may invalidate port references.
    Check(island >= 0 && frontier::DispatchShip(s, home, island, 0, 0, 1).ok,
          "Second berth cannot send a delegation");
    Check(frontier::DispatchShip(s, home, other, 1, 1).ok,
          "Delegation blocked freight");
    for (int n = 0; n < 250 && (!frontier::IslandDelegation(s, island) ||
                                frontier::Harbor(s, home)->voyages != 2);
         ++n) {
      tick();
    }
    Check(frontier::IslandDelegation(s, island) &&
              s.stocks[other][1] == before + 6 &&
              !frontier::SailHome(s, home).ok &&
              frontier::SailHome(s, home, 1).ok,
          "Mixed voyages crossed berths");
    for (int n = 0; n < 250 && frontier::Harbor(s, home, 1)->voyages != 2;
         ++n) {
      tick();
    }
    Check(frontier::Harbor(s, home, 1)->voyages == 2 &&
              !frontier::SeaDuty(s, second),
          "Delegation failed to return");
    return;
  }
  s.stocks[home][0] = s.stocks[home][1] = s.stocks[home][4] = 20000;
  const int delivered = s.stocks[other][1];
  for (int n = 0; n < 40000; ++n) {
    for (int berth : {0, 1}) {
      const auto* p = frontier::Harbor(s, home, berth);
      if (p->phase != "berth" || p->construction) {
        continue;
      }
      auto result = p->hull < 100
                        ? frontier::FitHull(s, home, 1, berth)
                        : frontier::DispatchShip(s, home, other, 1, 5, berth);
      Check(result.ok, result.message.c_str());
    }
    tick();
    Check(s.stocks[home][1] + s.stocks[other][1] + a.cargo + b.cargo ==
              20000 + delivered,
          "Two-ship cargo drift");
  }
  Check(a.voyages > 1000 && b.voyages > 1000 && s.wrecks.empty(),
        "Parallel shipping stalled");
  std::cout << "Two ships: " << a.voyages + b.voyages - 2 << " returns, "
            << s.stocks[other][1] - delivered << " stone delivered\n";
}
void Shipping(bool stress = false, uint64_t seed = 503) {
  auto s = Start(seed, true);
  s.skills = {"gathering", "fishing", "sailing", "crafting", "tools"};
  auto& c = *frontier::GetCitizen(s, s.controlled_npc);
  const int home = c.city;
  Check(home == 0, "Expected Pineford");
  auto yard_at = [&](int city) -> frontier::Facility& {
    auto it = std::find_if(s.facilities.begin(), s.facilities.end(),
                           [&](const auto& f) { return f.city == city; });
    Check(it != s.facilities.end(), "Missing fixture workshop");
    return *it;
  };
  auto& yard = yard_at(home);
  yard.kind = "shipyard";
  c.workplace = yard.id;
  c.position = s.player = yard.position + frontier::Vec{0, 70};
  c.practice["shipyard"] = 1;
  c.practice["captain"] = 1;
  s.stocks[home][0] = 80;
  s.stocks[home][1] = 40;
  s.stocks[home][4] = 500;
  auto advance = [&] {
    s.turn_steps = 1;
    frontier::AdvancePorts(s);
    s.turn_steps = 0;
    ++s.turn;
    frontier::ValidatePorts(s);
    Check(frontier::MoneySupply(s) == s.money_supply,
          "Shipping changed money supply");
  };
  const auto build = frontier::BuildPort(s, home);
  Check(build.ok, build.message.c_str());
  frontier::AdvancePorts(s);
  Check(s.ports.front().construction == 4 && !frontier::BuildPort(s, home).ok,
        "Duplicate pier or offline progress");
  for (int i = 0; i < 4; ++i) {
    advance();
  }
  s.city_products[home]["boat"] = 1;
  const auto empty_pier = s;
  const auto launch = frontier::FitHull(s, home, 1);
  Check(launch.ok, launch.message.c_str());
  advance();
  advance();
  Check(!s.city_products[home]["boat"] && s.ports.front().hull == 100,
        "Hull must have one owner");
  IslandUnion(s);
  Check(!frontier::DispatchShip(s, home, -3, 0, 0).ok &&
            !frontier::FitHull(s, home, 10).ok,
        "Ordinary hull started research or changed class");
  auto expedition = [&]() {
    auto campaign = empty_pier;
    campaign.city_products[home]["vessel:survey_cutter"] = 1;
    Check(!frontier::FitHull(campaign, home, 10).ok,
          "Commissioned without Navigation school");
    campaign.technologies.insert("navigation_school");
    Check(frontier::FitHull(campaign, home, 10).ok,
          "Cannot commission survey cutter");
    for (int i = 0; i < 2; ++i) {
      campaign.turn_steps = 1;
      frontier::AdvancePorts(campaign);
      ++campaign.turn;
    }
    campaign.turn_steps = 0;
    Check(campaign.ports.front().IsSurvey() &&
              campaign.city_products[home]["boat"] == 1 &&
              campaign.city_products[home]["vessel:survey_cutter"] == 0 &&
              !frontier::DispatchShip(campaign, home, -3, 0, 0).ok,
          "Survey ownership or navigator requirements");
    frontier::GetCitizen(campaign, campaign.controlled_npc)
        ->practice["navigator"] = 0;
    return campaign;
  };
  {
    auto active = expedition();
    Check(frontier::DispatchShip(active, home, -3, 0, 0).ok,
          "Cannot start survey");
    auto plotted = expedition();
    const auto& route = active.ports.front().course;
    const auto stores = plotted.stocks;
    Check(!frontier::LaunchSurvey(plotted, home, 0, {{0, 0}}).ok &&
              plotted.stocks == stores,
          "Charged for land waypoint");
    Check(
        frontier::LaunchSurvey(plotted, home, 0, {route.at(3), route.at(8)}).ok,
        "Multi-station survey refused");
    auto& scout = plotted.ports.front();
    for (int n = 0; n < 200 && !scout.voyages; ++n) {
      plotted.turn_steps = 1;
      frontier::AdvancePorts(plotted);
      ++plotted.turn;
      plotted.turn_steps = 0;
      frontier::ValidatePorts(plotted);
    }
    Check(scout.voyages == 1 &&
              frontier::GetCitizen(plotted, plotted.controlled_npc)
                      ->practice.at("navigator") == 2 &&
              !frontier::DispatchShip(plotted, home,
                                      NearestForeignIsland(plotted), 0, 0)
                   .ok,
          "Survey ship missed stations or doubled as a delegation");
    for (int i = 0; i < 15; ++i) {
      active.turn_steps = 1;
      frontier::AdvancePorts(active);
      ++active.turn;
    }
    active.turn_steps = 17;
    auto emergency = active;
    emergency.ports.front().water_turns = 150;
    emergency.turn_steps = 1;
    const auto position = emergency.ports.front().position;
    frontier::AdvancePorts(emergency);
    Check(
        emergency.ports.front().phase == "return" &&
            frontier::Length(emergency.ports.front().position - position) == 0,
        "Low-water turnback moved the ship");
    const auto path =
        std::filesystem::temp_directory_path() /
        ("forest-voyage-" +
         std::to_string(
             std::chrono::steady_clock::now().time_since_epoch().count()) +
         ".json");
    frontier::WriteSave(path, active);
    auto restored = frontier::LoadSave(path);
    std::filesystem::remove(path);
    Check(restored.turn_steps == 17 &&
              restored.ports.front().water_turns ==
                  active.ports.front().water_turns &&
              active.ports.front().water_turns > 150 &&
              restored.ports.at(0).phase == "outbound" &&
              restored.ports.front().leg == active.ports.front().leg &&
              frontier::Length(restored.player - active.player) < .01f,
          "Lost crew or course on reload");
    for (int i = 0; i < 250; ++i) {
      for (auto* world : {&restored, &active}) {
        world->turn_steps = 1;
        frontier::AdvancePorts(*world);
        ++world->turn;
      }
    }
    Check(restored.wrecks.size() == active.wrecks.size() &&
              restored.ports.front().hull == active.ports.front().hull &&
              restored.stocks == active.stocks,
          "Reload rerolled voyage");
  }
  const int other = 2;
  s.owners[other] = 0;
  auto& dockyard = yard_at(other);
  dockyard.kind = "shipyard";
  auto& shipwright = *std::find_if(
      s.citizens.begin(), s.citizens.end(),
      [&](const auto& other_worker) { return other_worker.npc != c.npc; });
  shipwright.city = other;
  shipwright.position = dockyard.position + frontier::Vec{0, 70};
  shipwright.workplace = dockyard.id;
  shipwright.practice["shipyard"] = 1;
  s.stocks[other][0] = 25;
  s.stocks[other][1] = 25;
  Check(frontier::BuildPort(s, other).ok, "Second port unreachable");
  for (int i = 0; i < 4; ++i) {
    advance();
  }
  PortImprovements(s, other, shipwright.npc, stress);
  ParallelShipping(s, other, shipwright.npc, stress);
  if (stress) {
    s.stocks[home][0] = 20000;
    s.stocks[home][1] = 20000;
    s.stocks[home][4] = 20000;
    const int stone = s.stocks[home][1] + s.stocks[other][1];
    for (int i = 1; i <= 40000; ++i) {
      const auto& p = s.ports.front();
      if (p.phase == "berth" && !p.construction) {
        const auto result = p.hull < 100
                                ? frontier::FitHull(s, home, 1)
                                : frontier::DispatchShip(s, home, other, 1, 5);
        Check(result.ok, result.message.c_str());
      }
      advance();
      Check(s.stocks[home][1] + s.stocks[other][1] + p.cargo == stone,
            "Cargo drift");
      if (i == 100 || i == 500 || i == 1000 || i == 5000 || i == 10000 ||
          i == 40000) {
        std::cout << i << " turns: " << p.voyages << " returns, "
                  << s.stocks[other][1] - 17 << " stone delivered, "
                  << 20000 - s.stocks[home][0] << " repair wood, "
                  << 20000 - s.stocks[home][4] - p.rations << " fish spent\n";
      }
    }
    return;
  }
  const int before = s.stocks[other][1];
  for (const auto& model : frontier::Vessels()) {
    auto fleet = s;
    auto& port = fleet.ports.front();
    port.model = 0;
    port.hull = 0;
    port.ship_id = 0;
    const auto product = model.number <= 3 ? model.id : "vessel:" + model.id;
    fleet.city_products[home][product] = 1;
    for (const auto& node : frontier::ResearchNodes()) {
      fleet.technologies.insert(node.id);
    }
    fleet.technologies.insert("shipbuilding");
    if (frontier::SurveyHull(model.number)) {
      auto factory = fleet;
      factory.city_products[home][product] = 0;
      factory.stocks[home].fill(200);
      factory.coins += 200;
      factory.money_supply += 200;
      const auto& recipes = frontier::Recipes();
      const auto recipe =
          std::find_if(recipes.begin(), recipes.end(),
                       [&](const auto& r) { return r.result == product; });
      Check(recipe != recipes.end(), "Missing research hull recipe");
      const int index = recipe - recipes.begin();
      auto& worker = *frontier::GetCitizen(factory, factory.controlled_npc);
      worker.practice["shipyard"] = 100;
      const auto stock = factory.stocks;
      auto reject = [&] {
        const auto before = factory.stocks;
        Check(
            !frontier::CheckProduction(factory, index, home, yard.id)
                    .missing.empty() &&
                !frontier::QueueProduction(factory, index, home, yard.id).ok &&
                factory.stocks == before && factory.production.empty() &&
                frontier::MoneySupply(factory) == factory.money_supply,
            "Invalid survey production reserved resources");
      };
      factory.technologies.erase("navigation_school");
      reject();
      factory.technologies.insert("navigation_school");
      worker.practice.erase("shipyard");
      reject();
      worker.practice["shipyard"] = 100;
      factory.stocks[home][0] = 0;
      reject();
      factory.stocks = stock;
      const auto queued =
          frontier::QueueProduction(factory, index, home, yard.id);
      Check(queued.ok, queued.message.c_str());
      const auto duration =
          factory.production.front().due - factory.production_time;
      factory.player.x += 500;
      Check(!frontier::TickProduction(factory, duration),
            "Unattended research hull completed");
      factory.player.x -= 500;
      Check(frontier::TickProduction(factory, duration) == 1 &&
                factory.city_products[home][product] == 1 &&
                frontier::MoneySupply(factory) == factory.money_supply,
            "Hull production or ledger drift");
      for (int g = 0; g < frontier::kGoodTypes; ++g) {
        Check(factory.stocks[home][g] == stock[home][g] - recipe->cost[g],
              "Research hull material drift");
      }
    }
    const auto fit = frontier::FitHull(fleet, home, model.number);
    if (model.number == 3) {
      Check(!fit.ok, "Submarine commissioned as a surface freighter");
      continue;
    }
    Check(fit.ok, fit.message.c_str());
    fleet.turn_steps = 1;
    frontier::AdvancePorts(fleet);
    ++fleet.turn;
    frontier::AdvancePorts(fleet);
    ++fleet.turn;
    fleet.turn_steps = 0;
    if (frontier::HoldSize(model.number) >= 20) {
      Check(!frontier::DispatchShip(fleet, home, other, 1, 1).ok,
            "Large vessel sailed short handed");
      auto& mate = *frontier::GetCitizen(fleet, shipwright.npc);
      mate.city = home;
      mate.position = yard.position;
      mate.workplace = yard.id;
      mate.practice["sailor"] = 0;
    }
    const auto order = frontier::DispatchShip(fleet, home, other, 1, 1);
    if (port.IsSurvey()) {
      Check(!order.ok && !frontier::FitMerchant(fleet, home, 0).ok,
            "Survey vessel accepted commercial work");
      frontier::GetCitizen(fleet, fleet.controlled_npc)->practice["navigator"] =
          0;
      auto round_trip = [](const frontier::Save& state) {
        const auto path =
            std::filesystem::temp_directory_path() /
            ("forest-expedition-" +
             std::to_string(
                 std::chrono::steady_clock::now().time_since_epoch().count()) +
             ".json");
        frontier::WriteSave(path, state);
        auto loaded = frontier::LoadSave(path);
        std::filesystem::remove(path);
        return loaded;
      };
      if (model.number == 11) {
        for (int region = 0; region < 3; ++region) {
          auto far = fleet;
          auto& vessel = far.ports.front();
          auto sail = frontier::DispatchShip(far, home, -7 - region, 0, 0);
          Check(sail.ok, sail.message.c_str());
          const int wood = far.stocks[home][0];
          bool resumed = false;
          for (int turn = 0; turn < 450 && vessel.phase != "berth"; ++turn) {
            far.turn_steps = 1;
            frontier::AdvancePorts(far);
            ++far.turn;
            far.turn_steps = 0;
            frontier::ValidatePorts(far);
            if (!resumed && vessel.phase == "inland") {
              auto copy = round_trip(far);
              Check(copy.ports.front().phase == "inland" &&
                        copy.discoverers == far.discoverers &&
                        copy.stocks == far.stocks,
                    "Inland party lost on reload");
              resumed = true;
            }
          }
          Check(far.discoverers[region] == fleet.controlled_npc,
                "Missing first explorer");
          Check(far.survey_camps[region].y < -22500, "Camp not built");
          Check(resumed && far.freshwater[region].y < -34000,
                "No inland water found");
          Check(vessel.voyages == 1, "Caravel did not return");
          Check(far.stocks[home][0] >= wood &&
                    far.stocks[home][0] <= fleet.stocks[home][0] - 2 &&
                    frontier::MoneySupply(far) == far.money_supply,
                "Northern camp supply or ledger drift");
        }
      }
      const auto role = frontier::SurveySpecialty(port.model);
      if (!role.empty()) {
        const auto stock = fleet.stocks;
        Check(!frontier::DispatchShip(fleet, home, -3, 0, 0).ok &&
                  stock == fleet.stocks,
              "Missing specialist consumed provisions");
        auto specialist = std::find_if(
            fleet.citizens.begin(), fleet.citizens.end(),
            [&](const auto& person) {
              return person.npc != fleet.controlled_npc &&
                     person.npc != shipwright.npc && person.state == "active" &&
                     person.job != "guard";
            });
        Check(specialist != fleet.citizens.end(), "Need specialist fixture");
        specialist->city = home;
        specialist->position = yard.position;
        specialist->workplace = yard.id;
        specialist->practice[role] = 0;
      }
      auto launch_survey = frontier::DispatchShip(fleet, home, -3, 0, 0);
      Check(launch_survey.ok, launch_survey.message.c_str());
      frontier::ValidatePorts(fleet);
      if (!role.empty()) {
        const int id = port.specialist;
        Check(frontier::SeaDuty(fleet, id) && id != port.captain &&
                  id != port.sailor,
              "Overlapping research crew");
        for (int i = 0; i < 60 && port.phase == "loading"; ++i) {
          fleet.turn_steps = 1;
          frontier::AdvancePorts(fleet);
          ++fleet.turn;
        }
        fleet.turn_steps = 1;
        frontier::AdvancePorts(fleet);
        Check(frontier::Length(frontier::GetCitizen(fleet, id)->position -
                               port.position) < .01f,
              "Scientist left behind");
        ++fleet.turn;
        fleet.turn_steps = 0;
        auto resumed = round_trip(fleet);
        Check(resumed.ports.front().specialist == id,
              "Specialist lost on reload");
        for (int i = 0; i < 350 && resumed.ports.front().phase != "berth";
             ++i) {
          resumed.turn_steps = 1;
          frontier::AdvancePorts(resumed);
          ++resumed.turn;
        }
        Check(resumed.ports.front().voyages == 1 &&
                  !frontier::SeaDuty(resumed, id) &&
                  frontier::Length(frontier::GetCitizen(resumed, id)->position -
                                   port.specialist_home) < .01f,
              "Specialist failed to return");
        port.hull = 1;
        port.spares = 0;
        port.rations = 0;
        port.phase = "return";
        port.leg = 0;
        fleet.turn_steps = 1;
        frontier::AdvancePorts(fleet);
        Check(!fleet.wrecks.empty() && fleet.wrecks.back().specialist == id &&
                  frontier::GetCitizen(fleet, id)->state == "dead",
              "Specialist survived lost vessel");
        frontier::ValidatePorts(fleet);
      }
      continue;
    }
    Check(order.ok, order.message.c_str());
    for (int i = 0; i < 100 && !port.voyages; ++i) {
      fleet.turn_steps = 1;
      frontier::AdvancePorts(fleet);
      ++fleet.turn;
    }
    Check(port.voyages == 1 && fleet.stocks[other][1] == before + 1,
          "Surface hold failed delivery");
  }
  Check(!frontier::DispatchShip(s, home, other, 1, 6).ok, "Overloaded hold");
  auto dispatch = frontier::DispatchShip(s, home, other, 1, 5);
  Check(dispatch.ok, dispatch.message.c_str());
  Check(s.stocks[home][1] == 27 && s.stocks[other][1] == before &&
            frontier::FieldWorker(s, home, c.npc),
        "Cargo or captain duplicated");
  auto blocked = s;
  blocked.owners[other] = other + 1;
  for (int i = 0; i < 100 && !blocked.ports.front().voyages; ++i) {
    blocked.turn_steps = 1;
    frontier::AdvancePorts(blocked);
    ++blocked.turn;
  }
  Check(blocked.stocks[home][1] == 32 && blocked.stocks[other][1] == before,
        "Lost ownership must return cargo");
  auto doomed = s;
  doomed.ports.front().hull = 1;
  doomed.ports.front().rations = 0;
  for (int i = 0; i < 30 && doomed.wrecks.empty(); ++i) {
    doomed.turn_steps = 1;
    frontier::AdvancePorts(doomed);
    ++doomed.turn;
  }
  Check(doomed.wrecks.size() == 1 && doomed.wrecks.front().cargo == 5 &&
            !doomed.ports.front().model &&
            frontier::GetCitizen(doomed, c.npc)->state == "dead",
        "Wreck duplicated cargo or crew");
  for (int i = 0; i < 100 && !s.ports.front().voyages; ++i) {
    advance();
  }
  Check(s.stocks[other][1] == before + 5 && s.ports.front().voyages == 1 &&
            !frontier::SeaDuty(s, c.npc),
        "Unloading and return");
  Check(frontier::FitHull(s, home, 1).ok, "Refit failed");
  advance();
  advance();
  s = expedition();
  const auto survey = frontier::DispatchShip(s, home, -3, 0, 0);
  Check(survey.ok, survey.message.c_str());
  for (int i = 0; i < 300 && s.ports.front().voyages == 0 && s.wrecks.empty();
       ++i) {
    advance();
  }
  Check(s.ports.front().voyages == 1 &&
            std::any_of(s.explored.begin(), s.explored.end(),
                        [&](auto cell) {
                          const frontier::Vec point{
                              (cell.x + .5f) * frontier::kMapCellSize,
                              (cell.y + .5f) * frontier::kMapCellSize};
                          return point.y < -14500 &&
                                 frontier::ChartDepth(point, s.seed) == 0;
                        }),
        "Survey did not chart island land or return");
}
void Recovery() {
  auto town = Start();
  const int c = town.home_city == 0 ? 1 : 0;
  town.turn = 71;
  town.relations[c].treaty = frontier::Treaty::kPeace;
  town.cabinets[c].allow_exports = true;
  town.stocks[c][0] = 30;
  town.region_fund += town.treasury[c];
  town.treasury[c] = 0;
  town.facilities.push_back({c, "forge", {}, town.next_entity++, true});
  frontier::PlanExchange(town, c);
  Check(town.facilities.back().mothballed &&
            !town.exchange.accounts[c].loan.balance,
        "An insolvent town closes idle additions without borrowing against "
        "imaginary income");
  auto& report = town.exchange.accounts[c].latest;
  report.sales = 40;
  report.running = 18;
  report.billed = 10;
  frontier::PlanExchange(town, c);
  Check(town.treasury[c] == 22 && town.stocks[c][0] == 24 &&
            town.exchange.accounts[c].loan.balance == 25 &&
            frontier::MoneySupply(town) == town.money_supply,
        "A recent operating surplus supports one secured bridge loan");
}
void RegionalSurveys(uint64_t seed) {
  auto s = Start(seed);
  frontier::World world(s.seed);
  world.SyncInfrastructure(s);
  for (int round = 0; round < 2; ++round) {
    s.turn = 60 + 120 * round;
    for (int city = 0; city < static_cast<int>(s.stocks.size()); ++city) {
      s.stocks[city][0] = 80;
      s.stocks[city][2] = 50;
      for (int good : {6, 7, 8, 10}) {
        s.stocks[city][good] = 10;
      }
      frontier::PlanExchange(s, city);
      Check(s.exchange.accounts[city].deposit.steps > 0,
            "Place regional claim");
    }
    for (int i = 0; i < 8; ++i) {
      s.turn_steps = 300;
      frontier::RunMineTravel(world, s);
      Settle(s, s.turn + 1);
    }
    for (int city = 0; city < static_cast<int>(s.stocks.size()); ++city) {
      const auto& d = s.exchange.accounts[city].deposit;
      if (d.steps || d.remaining < 0 ||
          (round && d.mined[frontier::PrimaryOre(s, city) - 6] != 3)) {
        for (const auto& worker : s.local_artisans) {
          if (worker.city == city && d.target >= 6) {
            const auto& site = d.sites[d.target - 6];
            std::cerr << seed << " " << worker.order.status
                      << " worker=" << worker.position.x << ","
                      << worker.position.y
                      << " clear=" << world.Clear(worker.position, s)
                      << " claim=" << site.x << "," << site.y
                      << " origin=" << d.origin[0] << "," << d.origin[1]
                      << " clear=" << world.Clear({d.origin[0], d.origin[1]}, s)
                      << " returning=" << d.returning
                      << " town=" << frontier::Settlements()[city].pos.x << ","
                      << frontier::Settlements()[city].pos.y << '\n';
          }
        }
        throw std::runtime_error(
            "Regional claim stalled in town " + std::to_string(city) +
            " steps " + std::to_string(d.steps) + " load " +
            std::to_string(d.load) + " round " + std::to_string(round) +
            " left " + std::to_string(d.remaining));
      }
    }
  }
}
void Survey() {
  auto s = Start();
  frontier::World world(s.seed);
  world.SyncInfrastructure(s);
  auto advance = [&] {
    s.turn_steps = 300;
    frontier::RunMineTravel(world, s);
    Settle(s, s.turn + 1);
  };
  const int c = s.home_city;
  auto& f = s.exchange.accounts[c].deposit;
  auto missing = [&](const std::string& profession) {
    auto other = s;
    for (auto& resident : other.citizens) {
      resident.practice.erase(profession);
    }
    Check(!frontier::ExchangeOrder(other, c, "field").ok &&
              other.stocks == s.stocks && other.treasury == s.treasury &&
              !other.exchange.accounts[c].deposit.steps,
          "A missing specialist must block the order before reservation");
  };
  missing("geology");
  Check(frontier::ExchangeOrder(s, c, "field").ok && f.steps == 3,
        "Survey begins");
  const int surveyor = f.worker;
  auto corrupt = frontier::WriteExchange(s.exchange);
  corrupt["accounts"][c]["trade"] = 50;
  bool rejected = false;
  try {
    auto other = s;
    frontier::ReadExchange(corrupt, other);
  } catch (const std::runtime_error&) {
    rejected = true;
  }
  Check(rejected, "Reject cash flows not backed by outside balances");
  s.cabinets[c].day = {frontier::Hazard::kFlood, true};
  advance();
  Check(f.steps == 3, "Flood suspends field work");
  s.cabinets[c].day = {};
  for (int t = 2; t <= 4; ++t) {
    advance();
  }
  const int reserve = f.remaining;
  const auto stock = s.stocks[c];
  Check(reserve >= 6, "Finite deposit");
  missing("mining");
  const auto* trained = frontier::GetCitizen(s, surveyor);
  Check(trained && trained->practice.at("geology") == 1 &&
            trained->practice.at("mining") == 0,
        "Survey practice does not count towards mining");
  while (f.remaining > 0) {
    Check(frontier::ExchangeOrder(s, c, "field").ok, "Extract");
    for (int i = 0; i < 5; ++i) {
      advance();
      if (i == 3) {
        Check(f.load > 0 && f.steps == 1 &&
                  !frontier::ExchangeOrder(s, c, "stop").ok,
              "Loaded ore stays with the miner");
        auto copy = s;
        frontier::ReadExchange(frontier::WriteExchange(s.exchange), copy);
        Check(copy.exchange.accounts[c].deposit.load == f.load,
              "Save the loaded cart");
      }
    }
  }
  int mined = 0;
  for (int g : {6, 7, 8}) {
    mined += s.stocks[c][g] - stock[g];
  }
  Check(mined == reserve && !frontier::ExchangeOrder(s, c, "field").ok,
        "No extra extraction");
  s.stocks[c][0] = 200;
  const int primary = static_cast<int>(
      std::find(f.mined.begin(), f.mined.end(), reserve) - f.mined.begin());
  Check(primary < 3, "Only the surveyed seam produced ore");
  const auto action = "ore" + std::to_string(primary + 6);
  const int before = s.stocks[c][primary + 6];
  const int cash = s.treasury[c];
  Check(frontier::ExchangeOrder(s, c, action).ok && f.steps == 12 &&
            !frontier::ExchangeOrder(s, c, action).ok,
        "Fund one shaft at a time");
  auto loaded = s;
  frontier::ReadExchange(frontier::WriteExchange(s.exchange), loaded);
  Check(loaded.exchange.accounts[c].deposit.target == primary + 6,
        "Retain shaft target");
  auto complete = [&] {
    for (int i = 0; f.steps && i < 20; ++i) {
      advance();
    }
    Check(!f.steps, "Miner returned");
  };
  complete();
  Check(f.shaft[primary] && s.stocks[c][primary + 6] == before,
        "Opening a shaft yields no metal");
  for (int i = 0; i < 2; ++i) {
    Check(frontier::ExchangeOrder(s, c, action).ok && f.steps == 9,
          "Paid deep extraction");
    complete();
  }
  Check(s.treasury[c] == cash - 19 && s.stocks[c][primary + 6] == before + 4 &&
            f.remaining == 0 && frontier::MoneySupply(s) == s.money_supply,
        "Deep mining charges equipment and upkeep without refilling surface "
        "stock");
  const int next = (primary + 1) % 3;
  for (int i = 0; i < 2 && f.secondary[next] < 0; ++i) {
    Check(frontier::ExchangeOrder(s, c, "ore" + std::to_string(next + 6)).ok &&
              f.steps == 6,
          "Targeted survey");
    complete();
  }
  Check(f.secondary[next] >= 6 && !f.remaining,
        "A new vein is independent of the depleted seam");
  auto bad = frontier::WriteExchange(s.exchange);
  bad["accounts"][c]["deposit"]["remaining"] = 1;
  rejected = false;
  try {
    auto other = s;
    frontier::ReadExchange(bad, other);
  } catch (const std::runtime_error&) {
    rejected = true;
  }
  Check(rejected, "Reject a refilled surface seam over an open shaft");
  s.turn += 360;
  const int wood = s.stocks[c][0];
  Check(frontier::Disused(s, f.sites[primary]) &&
            frontier::ExchangeOrder(s, c, action).ok && f.steps == 11 &&
            s.stocks[c][0] == wood - 6,
        "Idle shaft requires timber and two restoring shifts");
  advance();
  auto repaired = s;
  frontier::ReadExchange(frontier::WriteExchange(s.exchange), repaired);
  complete();
  Check(!frontier::Disused(s, f.sites[primary]) &&
            s.stocks[c][primary + 6] == before + 6,
        "Repaired shaft delivers just one batch");
}
void Recycling() {
  auto s = Start();
  const int c = s.home_city;
  auto& store = s.city_products[c];
  const auto key = frontier::ScrapKey(6);
  store[key] = 4;
  auto& worker =
      *std::find_if(s.citizens.begin(), s.citizens.end(),
                    [&](const auto& w) { return w.npc == s.controlled_npc; });
  const auto id = s.next_entity++;
  s.facilities.push_back({c, "forge", s.player, id, true});
  worker.workplace = id;
  worker.practice["forge"] = 4;
  const int iron = s.stocks[c][6];
  const int fuel = s.stocks[c][0];
  Check(frontier::ExchangeOrder(s, c, "recycle6").ok && store.at(key) == 0 &&
            !frontier::ExchangeOrder(s, c, "close:" + std::to_string(id)).ok &&
            frontier::ExchangeOrder(s, c, "stop").ok && store.at(key) == 4 &&
            s.stocks[c][0] == fuel - 2,
        "Cancel restores reserved scrap but not fuel");
  Check(frontier::ExchangeOrder(s, c, "recycle6").ok, "Restart remelt");
  auto copy = s;
  frontier::ReadExchange(frontier::WriteExchange(s.exchange), copy);
  Check(copy.exchange.accounts[c].deposit.scrap == 4 &&
            copy.exchange.accounts[c].deposit.furnace == id,
        "Remelt reservations persist");
  s.player.x += 200;
  Settle(s, 1);
  s.player.x -= 200;
  Check(s.exchange.accounts[c].deposit.steps == 4, "No unattended recycling");
  for (int t = 2; t <= 5; ++t) {
    Settle(s, t);
  }
  const auto& d = s.exchange.accounts[c].deposit;
  Check(s.stocks[c][6] == iron + 3 && d.lost[0] == 1 && d.recovered[0] == 3 &&
            store.at(key) == 0 && s.stocks[c][0] == fuel - 4 &&
            frontier::MoneySupply(s) == s.money_supply,
        "Account for metal, slag and fuel");
}
void PortOrders() {
  auto s = Start();
  const int c = s.home_city;
  const int rival = c == 1 ? 2 : 1;
  const int cash = s.treasury[c];
  const int stock = s.stocks[c][10];
  Check(frontier::ExchangeOrder(s, c, "import6").ok &&
            frontier::ExchangeOrder(s, c, "withdraw-import").ok &&
            frontier::ExchangeOrder(s, c, "import10").ok,
        "Select a single port request");
  s.exchange.accounts[rival].import_request = 6;
  s.relations[rival].treaty = frontier::Treaty::kPeace;
  const int other = s.treasury[rival];
  Settle(s, 12);
  Check(s.treasury[c] == cash - 18 && s.treasury[rival] == other &&
            frontier::IncomingImport(s, c, 10) == 3 &&
            s.stocks[c][10] == stock &&
            !frontier::ExchangeOrder(s, c, "import6").ok,
        "Only the winning request is prepaid");
  auto saved = frontier::WriteExchange(s.exchange);
  frontier::ReadExchange(saved, s);
  s.relations[c].treaty = frontier::Treaty::kWar;
  Settle(s, 13);
  s.relations[c].treaty = frontier::Treaty::kPeace;
  for (int turn = 14; turn <= 20; ++turn) {
    Settle(s, turn);
  }
  Check(s.stocks[c][10] == stock, "War suspends paid deliveries");
  Settle(s, 21);
  Settle(s, 22);
  Check(s.stocks[c][10] == stock + 3 && !frontier::IncomingImport(s, c, 10) &&
            s.treasury[c] == cash - 18,
        "One paid port delivery after eight working turns");
}
void Lending() {
  auto s = Start();
  const int c = s.home_city;
  const auto cash = s.treasury[c];
  const auto wood = s.stocks[c][0];
  Check(frontier::ExchangeOrder(s, c, "short").ok &&
            !frontier::ExchangeOrder(s, c, "long").ok &&
            s.stocks[c][0] == wood - 6,
        "Collateral locked once");
  auto failed = s;
  for (int t : {60, 90, 120}) {
    Settle(s, t);
  }
  Check(s.treasury[c] == cash - 3 && s.stocks[c][0] == wood &&
            !s.exchange.accounts[c].loan.balance,
        "Principal and interest settle once");
  failed.region_fund += failed.treasury[c];
  failed.treasury[c] = 0;
  Settle(failed, 60);
  Check(frontier::ExchangeOrder(failed, c, "extend").ok &&
            !frontier::ExchangeOrder(failed, c, "extend").ok,
        "One negotiated extension");
  frontier::ReadExchange(frontier::WriteExchange(failed.exchange), failed);
  Settle(failed, 135);
  Check(failed.exchange.houses[0].inventory == 6 &&
            !frontier::ExchangeOrder(failed, c, "short").ok,
        "Seizure and credit freeze");
}
void Maritime() {
  auto s = Start();
  constexpr int c = 2;
  Check(frontier::NorthDock(s, c) > 0 && !frontier::NorthDock(s, 0),
        "North coast only");
  s.owners[c] = 0;
  s.relations[c].treaty = frontier::Treaty::kPeace;
  for (int cycle = 3; cycle < 300; cycle += 3) {
    s.turn = cycle * 120;
    if (frontier::ExchangeReport(s, c).front().title.starts_with("Urgent")) {
      break;
    }
  }
  const int cash = s.treasury[c];
  const int wood = s.stocks[c][0];
  Check(frontier::ExchangeOrder(s, c, "cover").ok &&
            !frontier::ExchangeOrder(s, c, "sea").ok,
        "One charter per window");
  Settle(s, s.turn + 1);
  Check(frontier::OpenWater(s, frontier::CharterPosition(s, c)) &&
            s.stocks[c][0] == wood - 8,
        "Cargo reaches sea");
  auto wreck = s;
  wreck.cabinets[c].day = {frontier::Hazard::kGale, true};
  Settle(wreck, wreck.turn + 1);
  frontier::ReadExchange(frontier::WriteExchange(wreck.exchange), wreck);
  Settle(wreck, wreck.turn + 1);
  Settle(wreck, wreck.turn + 1);
  Check(wreck.treasury[c] == cash + 4 &&
            !wreck.exchange.accounts[c].ship.cargo &&
            !wreck.exchange.houses[0].inventory,
        "Insurance once without unloading");
  for (int i = 0; i < 10; ++i) {
    Settle(s, s.turn + 1);
  }
  Check(s.treasury[c] == cash + 8 && s.exchange.houses[0].inventory == 8 &&
            !s.exchange.accounts[c].ship.cargo,
        "Paid at destination");
}
void Markets() {
  auto s = Start();
  const int c = s.home_city;
  s.stocks[c][7] = 3;
  int premium = 0, embargo = 0;
  for (int cycle = 1; cycle < 80; ++cycle) {
    auto world = s;
    world.turn = cycle * 120;
    const auto title = frontier::ExchangeReport(world, c).front().title;
    if (title.starts_with("Port embargo")) {
      Check(!frontier::ExchangeOrder(world, c, "bid").ok, "Blocked auction");
      ++embargo;
    }
    if (title.starts_with("Urgent")) {
      Check(frontier::ExchangeOrder(world, c, "bid").ok, "Published premium");
      Settle(world, cycle * 120 + 12);
      Check(world.exchange.award.price == 6, "Urgent buyer pays fixed premium");
      ++premium;
    }
  }
  Check(premium && embargo, "Both market extremes exercised");
}
void Factories() {
  auto s = Start();
  auto committed = s;
  const int home = s.home_city;
  auto& firm = committed.exchange.houses[0];
  // The first installment includes the prepaid two coins. None of the
  // remaining ten coins are available for wages.
  committed.exchange.award = {home, 0, 4, 3, 30, 2, 3};
  firm.inventory = 4;
  firm.cash = 10;
  committed.exchange.accounts[home].trade = 1187;
  committed.treasury[home] += 1187;
  Settle(committed, 17);
  Check(firm.cash == 10 && firm.inventory == 4 && !firm.manufactured,
        "Factory cannot spend a supplier's escrow");
  Settle(s, 5);
  Check(s.exchange.port_wages == 0, "No production without inputs");
  auto& x = s.exchange;
  x.houses[0].inventory = 4;
  Settle(s, 17);
  Check(x.houses[0].inventory == 0 && x.houses[0].kits == 1 &&
            x.port_wages == 2 && x.houses[0].cash == 1198,
        "Production spends stock and pays wages");
  auto town = s;
  auto embargo = s;
  for (int cycle = 1; cycle < 80; ++cycle) {
    embargo.turn = cycle * 120;
    if (frontier::ExchangeReport(embargo, home)
            .front()
            .title.starts_with("Port embargo")) {
      break;
    }
  }
  Check(!frontier::ExchangeOrder(embargo, home, "kit0").ok &&
            embargo.exchange.houses[0].kits == 1,
        "Embargo covers processed goods");
  const int c = town.home_city;
  const int bill = frontier::BuildingCost(town, c);
  const int cash = town.treasury[c];
  Check(frontier::ExchangeOrder(town, c, "kit0").ok &&
            !frontier::ExchangeOrder(town, c, "kit0").ok &&
            town.treasury[c] == cash - 6 &&
            frontier::BuildingCost(town, c) == bill - 8,
        "Buy exactly one kit with real cash");
  frontier::ReadExchange(frontier::WriteExchange(town.exchange), town);
  town.turn = 35;
  town.turn_steps = 1;
  town.cabinets[c].maintenance = frontier::MaintenanceDue(town, c);
  frontier::SettleConditions(town);
  ++town.turn;
  Check(town.treasury[c] == cash - bill + 2 &&
            frontier::BuildingCost(town, c) == bill &&
            frontier::MoneySupply(town) == town.money_supply,
        "Use kit once and conserve cash");
  frontier::ReadExchange(frontier::WriteExchange(town.exchange), town);
  auto invalid = frontier::WriteExchange(town.exchange);
  invalid["accounts"][c]["maintenance_kit"] = 0;
  bool rejected = false;
  try {
    auto other = town;
    frontier::ReadExchange(invalid, other);
  } catch (const std::runtime_error&) {
    rejected = true;
  }
  Check(rejected, "Reject a spent kit restored into town stock");
  for (auto& h : x.houses) {
    h.inventory = 80;
  }
  for (int t = 29; t < 600; t += 12) {
    Settle(s, t);
  }
  int64_t revenue = 0, produced = 0;
  for (const auto& h : x.houses) {
    revenue += h.overseas_revenue;
    produced += h.manufactured;
  }
  Check(revenue > 0 && x.port_wages + revenue == 2 * produced,
        "Overseas customers spend earned wages");
  frontier::ReadExchange(frontier::WriteExchange(x), s);
}
void TenderWindows() {
  auto s = Start();
  const int c = s.home_city;
  auto& x = s.exchange;
  x.accounts[c].tier = 0;
  x.tender = {2, 2, 0, frontier::Urgency::kEmergency, 12, 0};
  Check(!frontier::ExchangeOrder(s, c, "bid").ok, "Lower tier waits");
  Settle(s, 4);
  Check(x.tender.bonus == 2 && x.tender.floor == 2 &&
            !frontier::ExchangeOrder(s, c, "bid").ok,
        "Improved terms stay exclusive");
  frontier::ReadExchange(frontier::WriteExchange(x), s);
  Settle(s, 8);
  Check(x.tender.floor == 1 && !frontier::ExchangeOrder(s, c, "bid").ok,
        "Only one lower tier per turn");
  Settle(s, 9);
  Check(frontier::ExchangeOrder(s, c, "bid").ok,
        "Micro can accept the same terms");
  auto higher = s;
  higher.exchange.accounts[c].tier = 3;
  Check(!frontier::ExchangeOrder(higher, c, "bid").ok, "Never open upward");
  Settle(higher, 12);
  Check(higher.exchange.award.city < 0 &&
            higher.exchange.houses[0].last_lots == 0,
        "No fallback for failed tender");
  frontier::ReadExchange(frontier::WriteExchange(x), s);
  Settle(s, 12);
  Check(x.award.price == 6 && x.award.bond == 2 && x.award.advance == 2,
        "Premium and reduced security locked");
  auto failed = s;
  failed.stocks[c][0] = 0;
  for (int turn : {42, 72, 102}) {
    frontier::ReadExchange(frontier::WriteExchange(x), s);
    Settle(s, turn);
    Settle(failed, turn);
  }
  Check(x.accounts[c].trust[0] == 3 && x.accounts[c].trust[1] == 0 &&
            x.accounts[c].reputation == 0 && x.houses[0].partner == c &&
            x.houses[0].extra_paid == 6,
        "Trust, payment and privilege belong to this supplier pair");
  Check(failed.exchange.houses[0].partner < 0 &&
            failed.exchange.accounts[c].trust[0] == -4,
        "No privilege on default");
  auto rebate = s;
  const int cash = s.treasury[c];
  Check(frontier::ExchangeOrder(rebate, c, "rebate0").ok &&
            !frontier::ExchangeOrder(rebate, c, "rebate0").ok &&
            rebate.treasury[c] == cash + 1 &&
            frontier::MoneySupply(rebate) == s.money_supply,
        "Cash option redeemed exactly once");
  auto expired = s;
  Settle(expired, 162);
  Check(!frontier::ExchangeOrder(expired, c, "rebate0").ok,
        "Unclaimed priority expires");
  Settle(s, 113);
  frontier::ReadExchange(frontier::WriteExchange(x), s);
  Check(frontier::ExchangeOrder(s, c, "priority0").ok &&
            !frontier::ExchangeOrder(s, c, "rebate0").ok &&
            s.treasury[c] == cash - 4 &&
            frontier::MoneySupply(s) == s.money_supply,
        "Priority spends a real kit instead of rebate");
  frontier::ReadExchange(frontier::WriteExchange(x), s);
}
void TenderPolicy() {
  auto s = Start();
  const int c = s.home_city;
  auto& x = s.exchange;
  auto& h = x.houses[0];
  h.last_lots = 0;
  h.lost_orders = 3;
  h.idle_value = 12;
  frontier::CloseAccounts(s);
  Check(x.tender.urgency == frontier::Urgency::kEmergency,
        "Lost sales and empty tender escalate");
  auto bid = s;
  Check(frontier::ExchangeOrder(bid, c, "bid").ok, "Opening offer");
  Settle(bid, 4);
  Check(!bid.exchange.tender.bonus, "One funded bid prevents repricing");
  auto full = s;
  full.exchange.houses[0].inventory = 12;
  frontier::CloseAccounts(full);
  Check(!frontier::ExchangeOrder(full, c, "bid").ok,
        "Sufficient cover suppresses new demand");
  auto weak = s;
  weak.exchange.tender.idle_value = 3;
  Settle(weak, 4);
  Check(!weak.exchange.tender.bonus, "Lost revenue must cover the extra terms");
  auto thin = s;
  thin.exchange.houses[0].cash = 24;
  thin.exchange.accounts[c].trade = 1176;
  thin.treasury[c] += 1176;
  Settle(thin, 4);
  Check(!thin.exchange.tender.bonus,
        "Reserve the rebate as well as all three lots");
  x.accounts[c].tier = 0;
  for (int turn = 31; turn <= 120; ++turn) {
    s.turn = turn;
    frontier::CloseAccounts(s);
  }
  Check(x.accounts[c].tier == 1 && x.accounts[c].capital_sum == 0,
        "Include state cash in the 90-turn opening average");
  auto corrupt = frontier::WriteExchange(x);
  corrupt["tender"]["bonus"] = 2;
  bool rejected = false;
  try {
    frontier::ReadExchange(corrupt, s);
  } catch (const std::runtime_error&) {
    rejected = true;
  }
  Check(rejected, "No forged bonus before day five");
}
void Tender() {
  auto s = Start();
  const int c = s.home_city;
  const int rival = c == 0 ? 1 : 0;
  s.relations[rival].treaty = frontier::Treaty::kPeace;
  s.stocks[rival][0] = 50;
  s.exchange.accounts[rival].bid = 6;
  Check(frontier::ExchangeHeadlines(s, c)[0].title.find(
            frontier::Settlements()[rival].name) == std::string::npos,
        "Sealed bids stay private");
  Check(frontier::ExchangeOrder(s, c, "bid").ok, "Valid bid");
  auto empty = s;
  empty.exchange.houses[0].cash = 11;
  empty.exchange.accounts[c].trade = 1189;
  empty.treasury[c] += 1189;
  Settle(empty, 12);
  Check(empty.exchange.award.city < 0 && empty.exchange.houses[0].cash == 11,
        "Underfunded buyers cannot accept a tender or draw a bond");
  auto stale = s;
  stale.stocks[c][0] = 0;
  Settle(stale, 12);
  Check(stale.exchange.award.city == rival, "Recheck stock at award");
  Check(frontier::ExchangeHeadlines(stale, c)[0].title.find(
            frontier::Settlements()[rival].name) != std::string::npos,
        "Publish the winning supplier to other towns");
  Settle(s, 12);
  Check(s.exchange.award.city == c && !frontier::ExchangeOrder(s, c, "bid").ok,
        "Cheaper offer wins; closed tender");
  auto failed = s;
  const auto cash = s.treasury[c];
  const auto wood = s.stocks[c][0];
  failed.stocks[c][0] = 0;
  for (int turn : {42, 72, 102}) {
    frontier::ReadExchange(frontier::WriteExchange(s.exchange), s);
    Settle(s, turn);
    Settle(failed, turn);
  }
  Check(s.treasury[c] == cash + 13 && s.stocks[c][0] == wood - 12 &&
            s.exchange.houses[0].inventory == 12,
        "Pay three lots net of advance");
  frontier::ReadExchange(frontier::WriteExchange(s.exchange), s);
  Check(s.exchange.tender.supplier == c &&
            s.exchange.tender.signed_price == 4 &&
            s.exchange.tender.delivered == 3 &&
            failed.exchange.tender.missed == 3,
        "Keep final terms and performance after the award clears");
  Check(failed.treasury[c] == cash &&
            failed.exchange.houses[0].inventory == 0 &&
            failed.exchange.houses[0].missed == 3,
        "Default never creates goods");
  Check(frontier::ExchangeOrder(s, c, "buy0").ok &&
            s.stocks[c][0] == wood - 8 && s.exchange.houses[0].inventory == 8 &&
            frontier::MoneySupply(s) == s.money_supply,
        "Counted reimport");
}
}  // namespace
int main(int argc, char** argv) {
  try {
    if (argc == 2 && std::string(argv[1]) == "--shipping-stress") {
      for (uint64_t seed : {503, 42, 742019, 814013, 12233, 90321}) {
        std::cout << "Seed " << seed << '\n';
        Shipping(true, seed);
      }
      return 0;
    }
    Shipping();
    Tender();
    TenderWindows();
    TenderPolicy();
    Factories();
    Lending();
    Recovery();
    Survey();
    for (auto seed : {42, 742019, 814013, 12233, 90321, 503}) {
      RegionalSurveys(seed);
    }
    for (int i = 1; i <= 24; ++i) {
      RegionalSurveys(100000 + i);
    }
    Recycling();
    PortOrders();
    Markets();
    Maritime();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
