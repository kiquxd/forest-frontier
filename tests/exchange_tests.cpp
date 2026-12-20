#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>

#include "adventure.hpp"
#include "alpine.hpp"
#include "careers.hpp"
#include "exchange.hpp"
#include "freight.hpp"
#include "gameplay.hpp"
#include "maritime.hpp"
#include "mine_fixture.hpp"
#include "nation.hpp"
#include "ocean.hpp"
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
    const auto slots = frontier::GuestBerths(s, s.ports.front());
    Check(int(slots.size()) == level + 1, "Missing guest berth");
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
    Check(frontier::GuestBerths(s, s.ports.front()).size() == slots.size(),
          "Guest berth opened before construction finished");
    tick();
    reload();
    for (int i = 1; i < plan.turns; ++i) {
      tick();
    }
    const auto& p = s.ports.front();
    const auto expanded = frontier::GuestBerths(s, p);
    Check(expanded.size() == slots.size() + 1 &&
              std::equal(slots.begin(), slots.end(), expanded.begin(),
                         [](auto a, auto b) {
                           return frontier::Length(a - b) < .01f;
                         }),
          "Expansion moved an existing berth");
    Check(p.works.level == level + 1 && p.hull == 61 && p.ship_id == original &&
              p.voyages == 7 && s.stocks[home][0] == before[0] - plan.wood &&
              s.stocks[home][1] == before[1] - plan.stone &&
              s.stocks[home][6] == before[6] - plan.iron,
          "Upgrade changed ship or charged twice");
  }
  Check(frontier::NameHull(s, home, 0, "Ardent").ok, "Cannot name idle hull");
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
            frontier::ShipName(s, s.ports.front()) == "Ardent" &&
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
  {
    auto fishery = s;
    auto& boat = fishery.ports.front();
    auto ground = fishery;
    ground.fishing_pressure.clear();
    ground.pods = {};
    ground.turn = 12;
    ground.turn_steps = 1;
    const auto whale = frontier::PodPosition(ground, 1, ground.turn);
    const int fish = frontier::SchoolSize(ground, whale);
    frontier::AdvanceOcean(ground);
    // Whales and dolphins can feed in the same cell.
    int consumed = 0;
    for (const auto& item : ground.fishing_pressure) {
      consumed += item.second;
    }
    Check(frontier::SchoolSize(ground, whale) <= fish - 3 &&
              consumed == 2 * frontier::kOceanPods,
          "Pod feeding drift");
    auto hungry = ground;
    for (int i = 2; i <= 4; ++i) {
      hungry.turn = i * 12;
      const auto at = frontier::PodPosition(hungry, 1, hungry.turn);
      frontier::HaulNets(hungry, at, 40);
      frontier::AdvanceOcean(hungry);
    }
    Check(hungry.pods[1].animals == 2,
          "Depleted grounds did not affect whale survival");
    for (int pod = 0; pod < frontier::kOceanPods; ++pod) {
      for (int turn = 0; turn < 960; turn += 6) {
        const auto point = frontier::PodPosition(ground, pod, turn);
        Check(
            frontier::TerrainAt(point, ground.seed) == frontier::Terrain::kDeep,
            "Migration crossed land");
      }
    }
    ground.turn = 3;
    ground.turn_steps = 1;
    const int shoal = frontier::SchoolSize(ground, boat.dock);
    Check(frontier::HaulNets(ground, boat.dock, 40) == shoal &&
              frontier::HaulNets(ground, boat.dock, 40) == 0,
          "School harvested twice");
    frontier::AdvanceOcean(ground);
    Check(frontier::SchoolSize(ground, boat.dock) == 1,
          "Fishing ground did not recover");
    boat.merchant = false;
    fishery.stocks[home][4] = 500;
    const auto trip =
        frontier::SendMission(fishery, home, 0, 1, frontier::Mission::kFish);
    Check(trip.ok, trip.message.c_str());
    const auto provisions = fishery.stocks[home][4];
    bool caught = false;
    for (int i = 0; i < 350 && boat.phase != "berth"; ++i) {
      fishery.turn_steps = 1;
      frontier::AdvancePorts(fishery);
      ++fishery.turn;
      fishery.turn_steps = 0;
      frontier::ValidatePorts(fishery);
      if (boat.log.catch_count) {
        caught = true;
        Check(fishery.stocks[home][4] == provisions,
              "Catch credited before unloading");
      }
    }
    Check(caught, "Nets stayed empty");
    Check(boat.phase == "berth" && boat.model, "Fishing boat did not return");
    Check(fishery.stocks[home][4] > provisions && !fishery.reports.empty(),
          "Missing fish or journal");
  }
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
  // Start both loaded ships on their last approach. At the first sailing
  // step only one may reserve the original slot, even before either docks.
  for (int level : {0, 1}) {
    auto traffic = s;
    for (auto& ship : traffic.ports) {
      if (ship.city == other) {
        ship.works.level = level;
      } else if (ship.phase == "loading") {
        ship.phase = "outbound";
        ship.leg = int(ship.course.size()) - 1;
        ship.position = ship.consignment = ship.course[ship.leg - 1];
      }
    }
    traffic.turn_steps = frontier::kStrategyTurnSteps;
    frontier::AdvanceSailing(traffic);
    auto reservations = [&](const frontier::Save& state) {
      const auto* pier = frontier::Harbor(state, other);
      int count = 0;
      for (auto slot : frontier::GuestBerths(state, *pier)) {
        int used = 0;
        for (const auto& ship : state.ports) {
          if (ship.destination == other && !ship.course.empty() &&
              frontier::Length(ship.course.back() - slot) < 1) {
            ++used;
          }
        }
        Check(used <= 1, "Guest berth double booked");
        count += used;
      }
      return count;
    };
    Check(reservations(traffic) == level + 1,
          "Wrong number of inbound ships admitted");
    frontier::WriteSave(path, traffic);
    Check(reservations(frontier::LoadSave(path)) == level + 1,
          "Lost approach on reload");
    std::filesystem::remove(path);
  }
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
  if (seed == 503) {
    auto abroad = s;
    auto& shore = abroad.coasts[1];
    shore.iron = 20;
    auto closed = abroad;
    closed.coasts[1].Person(frontier::CoastRole::kShipwright).level = 0;
    closed.coasts[1].Person(frontier::CoastRole::kArtisan).level = 0;
    closed.coasts[1].Person(frontier::CoastRole::kFisher).level = 0;
    closed.coasts[1].Person(frontier::CoastRole::kForester).level = 0;
    closed.turn_steps = 1;
    for (int t = 0; t < 48; ++t) {
      frontier::AdvanceOcean(closed);
      ++closed.turn;
    }
    Check(!closed.coasts[1].fleet.hull &&
              !closed.coasts[1].Person(frontier::CoastRole::kPilot).level &&
              closed.coasts[1].iron == 20 &&
              closed.coasts[1].fleet.provisions == 90 &&
              closed.coasts[1].fleet.timber == 40,
          "Absent northern specialists taught or crafted");
    for (int i = 0; i < 10; ++i) {
      abroad.turn_steps = 1;
      frontier::AdvanceOcean(abroad);
      ++abroad.turn;
    }
    Check(shore.fleet.timber == 22 && shore.fleet.reeds == 10 &&
              shore.fleet.hull == 100 &&
              shore.Person(frontier::CoastRole::kPilot).lessons == 6,
          "Unfunded or unstaffed foreign ship");
    for (int i = 0; i < 300 && !shore.fleet.deliveries; ++i) {
      frontier::AdvanceOcean(abroad);
      ++abroad.turn;
      frontier::ValidateOcean(abroad);
    }
    Check(shore.fleet.deliveries == 1 && shore.fleet.returning &&
              shore.fleet.exchanged &&
              frontier::MoneySupply(abroad) == abroad.money_supply,
          "Independent fleet failed barter");
    {
      auto pair = abroad;
      auto& town = pair.coasts[1];
      auto& yard = town.fleet;
      const int timber = yard.timber;
      const int reeds = yard.reeds;
      const auto shifts = town.Person(frontier::CoastRole::kShipwright).shifts;
      for (int i = 0; i < 9; ++i) {
        frontier::AdvanceOcean(pair);
        ++pair.turn;
      }
      Check(yard.second.hull == 100 &&
                town.Person(frontier::CoastRole::kSecondPilot).lessons == 6 &&
                town.Person(frontier::CoastRole::kShipwright).shifts ==
                    shifts + 9 &&
                yard.timber <= timber - 17 && yard.reeds <= reeds - 7,
            "Second hull bypassed shared yard or pilot training");
      yard.provisions = 90;
      town.market[0] = 6;
      for (auto& neighbor : pair.coasts) {
        neighbor.market[0] = 6;
      }
      for (int i = 0; i < 31 && yard.second.destination < 0; ++i) {
        frontier::AdvanceOcean(pair);
        ++pair.turn;
      }
      Check(yard.second.destination >= 0 && yard.destination >= 0 &&
                yard.second.cargo == 2 && yard.second.rations == 40,
            "Second crew did not sail independently");
      yard.second.hull = 1;
      yard.second.rations = 0;
      frontier::AdvanceOcean(pair);
      ++pair.turn;
      frontier::ValidateOcean(pair);
      Check(yard.second.lost && !yard.lost &&
                town.Person(frontier::CoastRole::kPilot).posting ==
                    frontier::Posting::kShip &&
                town.Person(frontier::CoastRole::kSecondPilot).posting ==
                    frontier::Posting::kLost,
            "One wreck affected both crews");
    }
    const auto origin = shore.fleet.position;
    abroad.turn_steps = 150;
    frontier::AdvanceSailing(abroad);
    const auto midpoint = shore.fleet.position;
    frontier::AdvanceSailing(abroad);
    Check(frontier::Length(midpoint - origin) > 0 &&
              frontier::Length(midpoint - origin) < 140 &&
              frontier::Length(midpoint - shore.fleet.position) == 0,
          "Foreign ship overspent its turn");
    abroad.turn_steps = 1;
    for (int i = 0; i < 600 && shore.fleet.factor_post < 0; ++i) {
      frontier::AdvanceOcean(abroad);
      ++abroad.turn;
      frontier::ValidateOcean(abroad);
    }
    Check(shore.fleet.factor_post >= 0 && shore.fleet.factor_food > 0 &&
              shore.Person(frontier::CoastRole::kFactor).posting ==
                  frontier::Posting::kPost &&
              shore.Person(frontier::CoastRole::kPilot).posting ==
                  frontier::Posting::kShip,
          "Foreign factor never landed");
    {
      auto independent = abroad;
      const auto& fleet = independent.coasts[1].fleet;
      bool pact = false;
      for (int i = 0; i < 2400; ++i) {
        frontier::AdvanceOcean(independent);
        ++independent.turn;
        frontier::ValidateOcean(independent);
        for (int partner : {0, 2}) {
          pact |= fleet.pilotage[partner] > independent.turn;
        }
      }
      Check(pact && fleet.post_level == 3 &&
                frontier::MoneySupply(independent) == independent.money_supply,
            "Northern partners failed to establish pilotage or grow a port");
    }
    shore.fleet.hull = 1;
    shore.fleet.rations = 0;
    frontier::AdvanceOcean(abroad);
    ++abroad.turn;
    frontier::ValidateOcean(abroad);
    Check(shore.fleet.lost &&
              shore.Person(frontier::CoastRole::kPilot).lost_turn ==
                  abroad.turn &&
              !shore.Person(frontier::CoastRole::kFactor).lost_turn,
          "Wreck killed the factor ashore");
  }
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
    for (int i = 0; i < 50 && active.ports.front().phase == "loading"; ++i) {
      active.turn_steps = 1;
      frontier::AdvancePorts(active);
      ++active.turn;
    }
    active.turn_steps = 150;
    frontier::AdvanceSailing(active);
    active.turn_steps = 17;
    auto emergency = active;
    ++emergency.turn;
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
    if (model.number == 9 && seed == 503) {
      auto market = fleet;
      market.stocks[home][6] = 4;
      market.stocks[home][4] = 500;
      market.skills.insert("trading");
      auto& coast = market.coasts[1];
      Check(
          !frontier::SendMission(market, home, 0, 1, frontier::Mission::kTrade)
                  .ok &&
              market.stocks[home][6] == 4,
          "Unknown partner took goods");
      coast.surveyed = coast.contact = true;
      coast.trust = 1;
      {
        auto books = market;
        auto& guild = books.coasts[1];
        guild.trust = 2;
        guild.iron = 1;
        books.turn = 23;
        books.turn_steps = 1;
        const auto reeds = guild.fleet.reeds;
        frontier::AdvanceOcean(books);
        ++books.turn;
        books.turn_steps = 0;
        Check(guild.manuscripts == 1 && guild.fleet.reeds == reeds - 1,
              "Chart workshop did not consume reeds");
        auto order = frontier::SendMission(books, home, 0, 1,
                                           frontier::Mission::kManual);
        Check(order.ok, order.message.c_str());
        auto& boat = books.ports.front();
        bool loaded = false;
        for (int i = 0; i < 600 && boat.phase != "berth"; ++i) {
          books.turn_steps = 1;
          frontier::AdvancePorts(books);
          ++books.turn;
          books.turn_steps = 0;
          frontier::ValidatePorts(books);
          if (boat.phase == "return") {
            Check(!guild.manual && boat.log.quantity == 1 && !boat.log.iron,
                  "Manual learned before delivery");
            loaded = true;
          }
        }
        Check(loaded && guild.manual && !books.stocks[home][6],
              "Manual did not reach home");
      }
      auto sale = frontier::SendMission(market, home, 0, 1,
                                        frontier::Mission::kTrade, 1);
      Check(sale.ok, sale.message.c_str());
      auto& merchant = market.ports.front();
      for (int i = 0; i < 350 && merchant.phase != "berth"; ++i) {
        Check(!frontier::SellImport(market, home, 4).ok,
              "Sold a lot still at sea");
        market.turn_steps = 1;
        frontier::AdvancePorts(market);
        ++market.turn;
        market.turn_steps = 0;
        frontier::ValidatePorts(market);
        if (merchant.phase == "embarking") {
          Check(coast.iron == 4 && coast.market[1] == 2,
                "No exchange on landing");
        }
      }
      Check(coast.Person(frontier::CoastRole::kPilot).lessons == 6,
            "Foreign pilot did not train");
      if (!merchant.model) {
        Check(market.imports.empty() && !market.wrecks.empty() &&
                  frontier::MoneySupply(market) == market.money_supply,
              "Lost cargo credited");
        market = fleet;
        market.turn += 12;
        market.skills.insert("trading");
        market.stocks[home][6] = 4;
        market.stocks[home][4] = 500;
        market.coasts[1].surveyed = market.coasts[1].contact = true;
        market.coasts[1].trust = 1;
        Check(frontier::SendMission(market, home, 0, 1,
                                    frontier::Mission::kTrade, 1)
                  .ok,
              "Second crossing refused");
        for (int i = 0; i < 350 && market.ports.front().phase != "berth"; ++i) {
          market.turn_steps = 1;
          frontier::AdvancePorts(market);
          ++market.turn;
          market.turn_steps = 0;
        }
      }
      Check(market.imports[home].stock[4] == 2, "Imports not delivered");
      const auto price = frontier::ImportPrice(market, home, 4);
      const int balance = market.coins;
      Check(frontier::SellImport(market, home, 4).ok &&
                market.coins == balance + price &&
                frontier::MoneySupply(market) == market.money_supply &&
                frontier::ImportPrice(market, home, 4) < price,
            "Overseas sale ledger or demand drift");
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
      if (model.number == 10 && seed == 503) {
        auto rescue = fleet;
        auto& target = rescue.ports.at(1);
        auto& pilot = *frontier::GetCitizen(rescue, shipwright.npc);
        pilot.job = "idle";
        pilot.practice["navigator"] = pilot.practice["captain"] = 1;
        target.model = 10;
        target.ship_id = rescue.next_entity++;
        target.hull = 100;
        rescue.stocks[other][4] = 500;
        auto launch = frontier::DispatchShip(rescue, other, -3, 0, 0);
        Check(launch.ok, launch.message.c_str());
        auto step = [&] {
          rescue.turn_steps = 1;
          frontier::AdvancePorts(rescue);
          ++rescue.turn;
          rescue.turn_steps = 0;
          frontier::ValidatePorts(rescue);
        };
        for (int i = 0; i < 120 && target.phase != "unloading"; ++i) {
          step();
        }
        Check(target.phase == "unloading", "Missing rescue rendezvous");
        target.phase = "distress";
        target.log.distress = 240;
        target.leg = int(target.course.size()) - 2;
        target.hull = 10;
        auto lifeboat = rescue;
        const int stranded = target.captain;
        lifeboat.ports[1].log.distress = 1;
        auto tick_raft = [](frontier::Save& state) {
          state.turn_steps = 1;
          frontier::AdvancePorts(state);
          ++state.turn;
          state.turn_steps = 0;
          frontier::ValidatePorts(state);
        };
        tick_raft(lifeboat);
        Check(lifeboat.wrecks.back().log.raft_turns == 180 &&
                  frontier::SeaDuty(lifeboat, stranded) &&
                  !lifeboat.ports[1].model,
              "Timed-out expedition lost raft or retained its hull");
        auto expired = round_trip(lifeboat);
        expired.wrecks.back().log.raft_turns = 1;
        frontier::AdvancePorts(expired);
        Check(expired.wrecks.back().log.raft_turns == 1,
              "Planning consumed raft supplies");
        tick_raft(expired);
        Check(frontier::GetCitizen(expired, stranded)->state == "dead" &&
                  !frontier::RescueTarget(expired),
              "Expired survivor remained available");
        const auto recover = frontier::SendMission(lifeboat, home, 0, 1,
                                                   frontier::Mission::kRescue);
        Check(recover.ok, recover.message.c_str());
        Check(!frontier::RescueTarget(lifeboat), "Duplicate rescue target");
        for (int i = 0; i < 180 && lifeboat.wrecks.back().log.raft_turns; ++i) {
          tick_raft(lifeboat);
        }
        auto returning = round_trip(lifeboat);
        const auto& boat = returning.ports.front();
        Check(boat.log.survivor == stranded && frontier::ShipLoad(boat) == 1 &&
                  frontier::SeaDuty(returning, stranded) &&
                  !frontier::RescueTarget(returning),
              "Survivor not aboard after reload");
        for (int i = 0; i < 250 && boat.phase != "berth"; ++i) {
          tick_raft(returning);
        }
        const auto* landed = frontier::GetCitizen(returning, stranded);
        Check(boat.model && boat.phase == "berth" &&
                  landed->state == "active" &&
                  !frontier::SeaDuty(returning, stranded) &&
                  landed->city == other &&
                  frontier::Length(landed->position -
                                   frontier::FreightDepot(home)) < 1 &&
                  returning.wrecks.size() == 1 &&
                  frontier::MoneySupply(returning) == returning.money_supply,
              "Rescue changed identity, revived hull or skipped return trip");
        const auto aid = frontier::SendMission(rescue, home, 0, 1,
                                               frontier::Mission::kRescue);
        Check(aid.ok, aid.message.c_str());
        const auto saved = round_trip(rescue);
        Check(saved.ports.front().log.rescue == target.ship_id &&
                  saved.ports[1].log.distress == 240,
              "Distress lost on reload");
        for (int i = 0; i < 240 && target.phase == "distress"; ++i) {
          step();
        }
        Check(target.phase == "return" && target.hull >= 30 &&
                  rescue.ports.front().spares == 0 &&
                  frontier::Length(target.position -
                                   rescue.ports.front().position) < 2,
              "Rescue failed to meet distressed ship");
      }
      if (model.number == 11) {
        for (int region = 0; region < 3; ++region) {
          auto far = fleet;
          auto& vessel = far.ports.front();
          if (seed == 503 && region == 1) {
            frontier::GetCitizen(far, far.controlled_npc)->navigation_mentor =
                shipwright.npc;
            frontier::GetCitizen(far, shipwright.npc)->discoveries = 1;
          }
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
          if (seed == 503 && region == 1) {
            const auto legacy = round_trip(far);
            Check(
                frontier::GetCitizen(legacy, legacy.controlled_npc)
                            ->explorer_parent == shipwright.npc &&
                    frontier::Biography(legacy, legacy.controlled_npc)
                            .find("Generation 2") != std::string::npos &&
                    frontier::Biography(legacy, shipwright.npc).find("Heir:") !=
                        std::string::npos,
                "Explorer house lost after a successful return");
            Check(far.reports.size() == 1 &&
                      !far.reports.back().track.empty() &&
                      !far.reports.back().chart.empty() &&
                      far.reports.back().result.find("2 findings") !=
                          std::string::npos &&
                      far.reports.back().result.ends_with(
                          std::to_string(vessel.hull) + "% hull"),
                  "Return chart or findings missing");
            auto field = far;
            field.ports.front().hull = 100;
            field.inventory.pickaxe = false;
            Check(!frontier::SendMission(field, home, 0, region,
                                         frontier::Mission::kProspect)
                       .ok,
                  "Prospected without a pickaxe");
            field.inventory.pickaxe = true;
            const auto prospect = frontier::SendMission(
                field, home, 0, region, frontier::Mission::kProspect);
            Check(prospect.ok, prospect.message.c_str());
            for (int i = 0; i < 300 && !field.coasts[region].surveyed; ++i) {
              field.turn_steps = 1;
              frontier::AdvancePorts(field);
              ++field.turn;
              field.turn_steps = 0;
              frontier::ValidatePorts(field);
            }
            Check(field.coasts[region].surveyed &&
                      field.ports.front().phase == "back to camp",
                  "Prospecting party never reached the highlands");
            {
              auto alpine = far;
              alpine.coasts[region].summit = field.coasts[region].summit;
              alpine.coasts[region].surveyed = true;
              auto& peak = alpine.coasts[region];
              Check(peak.summit.y &&
                        frontier::Length(peak.summit -
                                         alpine.survey_camps[region]) > 1300,
                    "Missing surveyed peak");
              auto& boat = alpine.ports.front();
              boat.hull = 100;
              alpine.skills.insert("geology");
              alpine.stocks[home].fill(400);
              auto guide =
                  std::find_if(alpine.citizens.begin(), alpine.citizens.end(),
                               [&](const auto& c) {
                                 return c.npc != alpine.controlled_npc &&
                                        c.npc != shipwright.npc &&
                                        c.state == "active" && c.job != "guard";
                               });
              Check(guide != alpine.citizens.end(), "Need a guide");
              guide->city = home;
              guide->position = yard.position;
              guide->workplace = yard.id;
              guide->cargo.pickaxe = true;
              const int leader = guide->npc;
              auto climb = [&]() {
                return frontier::SendMission(alpine, home, 0, region,
                                             frontier::Mission::kAscent);
              };
              Check(!climb().ok && alpine.stocks[home][3] == 400,
                    "Unqualified climbing party");
              guide->practice["climber"] = 8;
              guide->cargo.pickaxe = false;
              Check(!climb().ok, "Climbed without a personal pickaxe");
              guide->cargo.pickaxe = true;
              alpine.stocks[home][10] = 1;
              const auto supplies = alpine.stocks[home];
              Check(
                  !climb().ok && alpine.stocks[home] == supplies &&
                      boat.phase == "berth" &&
                      !frontier::SeaDuty(alpine, leader),
                  "Incomplete climbing kit consumed supplies or reserved crew");
              alpine.stocks[home][10] = 400;
              auto ascent = climb();
              Check(ascent.ok, ascent.message.c_str());
              Check(boat.specialist == leader &&
                        alpine.stocks[home][3] == 396 &&
                        alpine.stocks[home][10] == 398 &&
                        frontier::ShipLoad(boat) == 18,
                    "Missing climbing supplies");
              bool saved = false;
              for (int i = 0; i < 500 && boat.phase != "berth"; ++i) {
                alpine.turn_steps = 1;
                frontier::AdvancePorts(alpine);
                ++alpine.turn;
                alpine.turn_steps = 0;
                frontier::ValidatePorts(alpine);
                if (!saved && boat.log.acclimatization) {
                  auto copy = round_trip(alpine);
                  auto resting = copy;
                  resting.turn_steps = 1;
                  frontier::AdvancePorts(resting);
                  Check(
                      resting.ports.front().log.acclimatization + 1 ==
                              boat.log.acclimatization &&
                          frontier::Length(
                              frontier::GetCitizen(resting, leader)->position -
                              guide->position) < 1,
                      "Acclimatization skipped or moved the party on reload");
                  Check(copy.ports.front().log.field_food ==
                                boat.log.field_food &&
                            frontier::Length(
                                frontier::GetCitizen(copy, leader)->position -
                                guide->position) < 1,
                        "Climbing party lost on reload");
                  const auto camp = copy.survey_camps[region];
                  const float distance =
                      frontier::Length(guide->position - camp);
                  Check(frontier::Descend(copy, home, 0).ok &&
                            frontier::Length(
                                frontier::GetCitizen(copy, leader)->position -
                                camp) == distance,
                        "Descent moved without a turn");
                  copy.turn_steps = 1;
                  frontier::AdvancePorts(copy);
                  Check(frontier::Length(
                            frontier::GetCitizen(copy, leader)->position -
                            camp) < distance &&
                            !copy.coasts[region].ascents,
                        "Retreat credited a summit");
                  saved = true;
                }
                if (boat.log.summit_reached &&
                    peak.summit_turn == alpine.turn) {
                  Check(frontier::Length(guide->position - peak.summit) < 1,
                        "Remote summit credit");
                }
              }
              Check(saved && boat.phase == "berth" &&
                        peak.first_climber == leader && peak.ascents == 1 &&
                        guide->cargo.pickaxe &&
                        !frontier::SeaDuty(alpine, leader) &&
                        frontier::Biography(alpine, leader)
                                .find("First ascent") != std::string::npos,
                    "Ascent or descent failed");
              const auto primary = frontier::MountainAt(alpine, peak.summit);
              Check(round_trip(alpine)
                            .alpine.bases.at(primary.seed)
                            .founders.front() == leader,
                    "Missing pioneer base at coastal camp");
              auto expedition = alpine;
              expedition.ports.front().hull = 100;
              auto base = expedition.survey_camps[region];
              frontier::Mountain alternate{};
              std::string rejection = "No rocky terrain";
              for (int i = 1; i <= 27 && !alternate.height; ++i) {
                for (int j = -27; j <= 27; ++j) {
                  const auto point = base + frontier::Vec{96.f * j, -96.f * i};
                  if (frontier::Length(point - base) > 2640) {
                    continue;
                  }
                  if (!frontier::RockyPeak(point, expedition.seed)) {
                    continue;
                  }
                  expedition.explored.insert(frontier::MapCell(point));
                  auto target = frontier::MountainAt(expedition, point);
                  const auto result =
                      frontier::SailToRidge(expedition, home, target);
                  rejection = result.message;
                  if (result.ok) {
                    alternate = target;
                    break;
                  }
                }
              }
              Check(alternate.height, rejection.c_str());
              expedition = round_trip(expedition);
              for (int i = 0;
                   i < 500 && expedition.ports.front().phase != "berth"; ++i) {
                expedition.turn_steps = 1;
                frontier::AdvancePorts(expedition);
                ++expedition.turn;
                expedition.turn_steps = 0;
                frontier::ValidatePorts(expedition);
              }
              Check(expedition.ports.front().phase == "berth" &&
                        expedition.coasts[region].ascents == 1 &&
                        expedition.alpine.records.contains(alternate.seed) &&
                        expedition.alpine.bases.at(alternate.seed).coastal &&
                        round_trip(expedition)
                                .alpine.records.at(alternate.seed)
                                .first == leader,
                    "Alternate peak changed the original summit record");
            }
            auto accord = far;
            accord.skills.insert("trading");
            accord.ports.front().hull = 100;
            auto& partner = accord.coasts[region];
            partner.contact = partner.surveyed = true;
            partner.trust = 2;
            const auto before_treaty = accord.stocks;
            Check(!frontier::SendMission(accord, home, 0, region,
                                         frontier::Mission::kAccord, 480)
                          .ok &&
                      before_treaty == accord.stocks,
                  "Ruler granted excessive term");
            auto dispatch = frontier::SendMission(
                accord, home, 0, region, frontier::Mission::kAccord, 240);
            Check(dispatch.ok, dispatch.message.c_str());
            Check(!partner.treaty_until, "Treaty started before landfall");
            for (int i = 0; i < 300 && !partner.treaty_until; ++i) {
              accord.turn_steps = 1;
              frontier::AdvancePorts(accord);
              ++accord.turn;
              accord.turn_steps = 0;
            }
            Check(partner.treaty_until == accord.turn + 240 &&
                      round_trip(accord).coasts[region].treaty_until ==
                          partner.treaty_until,
                  "Chart treaty dates lost");
            auto colony = far;
            auto& ship = colony.ports.front();
            ship.model = 9;
            ship.hull = 100;
            auto& shore = colony.coasts[region];
            shore.contact = shore.surveyed = true;
            shore.trust = 1;
            auto& passenger = *std::find_if(
                colony.citizens.begin(), colony.citizens.end(),
                [&](const auto& person) {
                  return person.state == "active" && person.job != "guard" &&
                         person.npc != shipwright.npc &&
                         person.npc != colony.controlled_npc;
                });
            passenger.city = home;
            passenger.workplace = yard.id;
            passenger.position = yard.position;
            passenger.practice["docker"] = 1;
            passenger.cargo.axe = true;
            const int id = passenger.npc;
            colony.stocks[home].fill(200);
            const int population = frontier::CityPopulation(colony, home);
            Check(!frontier::SendMission(colony, home, 0, region,
                                         frontier::Mission::kColony, -1)
                          .ok &&
                      colony.stocks[home][0] == 200,
                  "Reassigned anonymous passenger");
            auto sent = frontier::SendMission(colony, home, 0, region,
                                              frontier::Mission::kColony, id);
            Check(sent.ok, sent.message.c_str());
            Check(frontier::ShipLoad(ship) == 20 &&
                      colony.stocks[home][10] == 199,
                  "Missing settlement kit");
            for (int t = 0; t < 270 && !shore.stage; ++t) {
              colony.turn_steps = 1;
              frontier::AdvancePorts(colony);
              ++colony.turn;
              colony.turn_steps = 0;
              frontier::ValidatePorts(colony);
            }
            Check(shore.stage == 1 && shore.settlers.front() == id &&
                      frontier::CityPopulation(colony, home) == population - 1,
                  "Colony did not receive settler");
            auto restored = round_trip(colony);
            Check(frontier::SettledAbroad(restored, id) &&
                      frontier::SeaDuty(restored, id) &&
                      frontier::MoneySupply(restored) == restored.money_supply,
                  "Settler lost on reload");
            auto& outpost = restored.coasts[region];
            auto evacuation = restored;
            auto& transport = evacuation.ports.front();
            evacuation.coasts[region].food = 200;
            auto sail = [&]() {
              evacuation.turn_steps = 1;
              frontier::AdvancePorts(evacuation);
              ++evacuation.turn;
              evacuation.turn_steps = 0;
              frontier::ValidatePorts(evacuation);
            };
            for (int t = 0; t < 300 && transport.phase != "berth"; ++t) {
              sail();
            }
            transport.hull = 100;
            {
              auto group = evacuation;
              auto& town = group.coasts[region];
              auto other = std::find_if(
                  group.citizens.begin(), group.citizens.end(),
                  [&](const auto& c) {
                    return c.state == "active" &&
                           c.npc != group.controlled_npc && c.npc != id &&
                           c.npc != shipwright.npc &&
                           !frontier::SeaDuty(group, c.npc) &&
                           !frontier::Proficiency(c, "captain") &&
                           !frontier::Proficiency(c, "sailor");
                  });
              Check(other != group.citizens.end(), "Need a second settler");
              const int mate = other->npc;
              other->city = home;
              other->workplace = 0;
              other->position = group.survey_camps[region];
              town.settlers.push_back(mate);
              town.stage = 2;
              auto& boat = group.ports.front();
              Check(frontier::SendMission(group, home, 0, region,
                                          frontier::Mission::kEvacuate, -2)
                            .ok &&
                        !frontier::ShipLoad(boat) && town.settlers.size() == 2,
                    "Group picked up remotely");
              for (int i = 0; i < 320 && boat.phase != "return"; ++i) {
                group.turn_steps = 1;
                frontier::AdvancePorts(group);
                ++group.turn;
                group.turn_steps = 0;
                frontier::ValidatePorts(group);
              }
              Check(boat.ReturningGroup() && boat.log.Carries(mate) &&
                        frontier::ShipLoad(boat) == 2 &&
                        town.settlers.empty() &&
                        frontier::SeaDuty(round_trip(group), mate),
                    "Group lost during boarding");
              for (int i = 0; i < 320 && boat.phase != "berth"; ++i) {
                group.turn_steps = 1;
                frontier::AdvancePorts(group);
                ++group.turn;
                group.turn_steps = 0;
              }
              Check(boat.phase == "berth" && !frontier::SeaDuty(group, mate) &&
                        frontier::Length(
                            frontier::GetCitizen(group, mate)->position -
                            frontier::FreightDepot(home)) < 1,
                    "Second passenger did not disembark");
            }
            {
              auto line = evacuation;
              line.stocks[home][4] = 500;
              line.cabinets[home].protected_good = 4;
              Check(!frontier::SetSupplyLine(line, home, 0, region, 3).ok &&
                        line.stocks[home][4] == 500,
                    "Supply line bypassed food protection");
              line.cabinets[home].protected_good = -1;
              const auto order =
                  frontier::SetSupplyLine(line, home, 0, region, 3);
              Check(order.ok, order.message.c_str());
              auto repeat = round_trip(line);
              auto& vessel = repeat.ports.front();
              Check(vessel.log.supply_trips == 3 && vessel.log.settler < 0 &&
                        repeat.stocks[home][4] == 490 - vessel.rations &&
                        repeat.coasts[region].food ==
                            evacuation.coasts[region].food,
                    "Supply line prepaid or teleported fish");
              for (int i = 0; i < 650 && vessel.log.supply_trips == 3; ++i) {
                repeat.turn_steps = 1;
                frontier::AdvancePorts(repeat);
                ++repeat.turn;
                repeat.turn_steps = 0;
                frontier::ValidatePorts(repeat);
              }
              Check(vessel.log.supply_trips == 2 && vessel.phase == "loading" &&
                        vessel.log.kit,
                    "Supply line did not reload at home");
              const auto stock = repeat.stocks;
              Check(frontier::SetSupplyLine(repeat, home, 0, region, 0).ok &&
                        vessel.log.supply_trips == 1 && stock == repeat.stocks,
                    "Supply cancellation refunded cargo at sea");
            }
            auto rescue = frontier::SendMission(
                evacuation, home, 0, region, frontier::Mission::kEvacuate, id);
            Check(rescue.ok, rescue.message.c_str());
            Check(!frontier::ShipLoad(transport) &&
                      evacuation.coasts[region].settlers.size() == 1,
                  "Remote evacuation");
            auto late = evacuation;
            auto& deserted = late.coasts[region];
            deserted.food = 0;
            deserted.morale = 3;
            late.turn_steps = 1;
            for (int t = 0; t < 300 && late.ports.front().phase != "return";
                 ++t) {
              frontier::AdvancePorts(late);
              ++late.turn;
            }
            frontier::ValidatePorts(late);
            Check(late.ports.front().phase == "return" &&
                      late.ports.front().log.settler == -1 &&
                      frontier::GetCitizen(late, id)->state == "dead",
                  "Late evacuation resurrected a settler");
            for (int t = 0; t < 300 && transport.phase != "return"; ++t) {
              sail();
            }
            Check(transport.log.settler == id &&
                      frontier::ShipLoad(transport) == 1 &&
                      !evacuation.coasts[region].stage &&
                      frontier::CityPopulation(evacuation, home) ==
                          population - 1 &&
                      frontier::SeaDuty(round_trip(evacuation), id),
                  "Evacuee lost in transit");
            for (int t = 0; t < 300 && transport.phase != "berth"; ++t) {
              sail();
            }
            const auto* landed = frontier::GetCitizen(evacuation, id);
            Check(landed->cargo.axe && !frontier::SeaDuty(evacuation, id) &&
                      frontier::Length(landed->position -
                                       frontier::FreightDepot(home)) < 1 &&
                      frontier::CityPopulation(evacuation, home) == population,
                  "Evacuee did not return home");
            outpost.food = 0;
            outpost.morale = 3;
            for (int t = 0; t < 200 && outpost.stage; ++t) {
              restored.turn_steps = 1;
              frontier::AdvanceOcean(restored);
              ++restored.turn;
            }
            restored.turn_steps = 0;
            Check(!outpost.stage && outpost.settlers.empty() &&
                      frontier::GetCitizen(restored, id)->state == "dead" &&
                      restored.survey_camps[region].y,
                  "Collapsed outpost resurrected a settler or erased its camp");
            frontier::ValidateOcean(restored);
          }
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
      if (model.number == 13 && seed == 503) {
        for (int size = 0; size < int(frontier::kPlanets.size()); ++size) {
          auto globe = fleet;
          globe.planet = size;
          frontier::GetCitizen(globe, globe.controlled_npc)
              ->practice["captain"] = 100;
          frontier::GetCitizen(globe, globe.controlled_npc)
              ->practice["shipyard"] = 1;
          globe.stocks[home][0] = 10;
          // A departure at +60 on the longest route hits a storm front
          // at 300 degrees. Use a later weather window for this crossing.
          globe.turn += size == 5 ? 120 : 60;
          globe.stocks[home][4] = 500;
          auto custom = globe;
          const auto edge = globe.Meridian();
          auto plotted =
              frontier::LaunchSurvey(custom, home, 0,
                                     {{edge - 480, frontier::kWorldLane},
                                      {-edge + 480, frontier::kWorldLane}});
          Check(plotted.ok, plotted.message.c_str());
          const auto& chart = custom.ports.front();
          float span = 0;
          int seams = 0;
          for (int i = chart.stations.front() + 1; i <= chart.stations.back();
               ++i) {
            const auto a = chart.course[i - 1], b = chart.course[i];
            if (frontier::MeridianPair(custom, a, b)) {
              ++seams;
            } else {
              span += frontier::Length(a - b);
            }
          }
          Check(seams == 1 && std::abs(span - 960) < 1,
                "Custom survey took the long way around");
          frontier::ValidatePorts(custom);
          auto trip = frontier::SendMission(globe, home, 0, 1,
                                            frontier::Mission::kCircumnavigate);
          Check(trip.ok, trip.message.c_str());
          const auto& route = globe.ports.front();
          float distance = 0;
          for (int i = route.stations[0] + 1; i <= route.stations.back(); ++i) {
            const auto a = route.course[i - 1], b = route.course[i];
            if (!frontier::MeridianPair(globe, a, b)) {
              distance += frontier::Length(b - a);
            }
          }
          Check(std::abs(distance - 2 * globe.Meridian()) < 1 &&
                    round_trip(globe).planet == size,
                "Wrong equatorial length or planet save");
          for (auto point : {route.dock, route.course[route.stations[1]],
                             frontier::Vec{-17000, -35000}}) {
            Check(frontier::Length(
                      frontier::AtlasPoint(
                          globe, frontier::GlobeAngles(globe, point)) -
                      point) < .1f,
                  "Globe projection drift");
          }
          for (int t = 0;
               t < 600 && route.phase != "berth" && route.phase != "distress";
               ++t) {
            globe.turn_steps = 1;
            frontier::AdvancePorts(globe);
            ++globe.turn;
            globe.turn_steps = 0;
          }
          Check(globe.circumnavigator == globe.controlled_npc,
                "World circuit incomplete");
        }
        auto world = fleet;
        auto& barque = world.ports.front();
        // The early departure meets a destructive front before the seam.
        // A later expedition with a master captain can finish the circuit.
        frontier::GetCitizen(world, world.controlled_npc)->practice["captain"] =
            100;
        world.turn += 60;
        const auto launch = frontier::SendMission(
            world, home, 0, 1, frontier::Mission::kCircumnavigate);
        Check(launch.ok, launch.message.c_str());
        bool wrapped = false;
        for (int i = 0; i < 600 && barque.phase != "berth"; ++i) {
          const auto before = barque.position;
          world.turn_steps = 1;
          frontier::AdvancePorts(world);
          ++world.turn;
          world.turn_steps = 0;
          frontier::ValidatePorts(world);
          Check(barque.model, "World circuit lost its barque");
          auto delta = barque.position - before;
          if (delta.x < -world.Meridian()) {
            delta.x += 2 * world.Meridian();
            Check(!wrapped && world.circumnavigator < 0,
                  "Duplicate seam or premature award");
            auto copy = round_trip(world);
            Check(copy.ports.front().leg == barque.leg &&
                      copy.ports.front().soundings == 2,
                  "Meridian lost on reload");
            Check(frontier::RecallSurvey(copy, home, 0).ok,
                  "Cannot turn back past the meridian");
            for (int j = 0; j < 10 && copy.ports.front().position.x < 0; ++j) {
              copy.turn_steps = 1;
              frontier::AdvancePorts(copy);
              ++copy.turn;
              copy.turn_steps = 0;
              frontier::ValidatePorts(copy);
            }
            Check(copy.ports.front().position.x > 30000 &&
                      copy.circumnavigator < 0,
                  "Recall crossed the world or earned a false first");
            wrapped = true;
          }
          Check(frontier::Length(delta) <= barque.allowance + 1,
                "World route exceeded one turn of sailing");
        }
        Check(wrapped && barque.phase == "berth" &&
                  world.circumnavigator == world.controlled_npc &&
                  round_trip(world).circumnavigation_ship ==
                      frontier::ShipName(world, barque),
              "World circuit unfinished");
        const auto& result = world.reports.back().result;
        Check(result.find("whales") != std::string::npos &&
                  result.find("dolphins") != std::string::npos,
              "World log missed migrating pods");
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
