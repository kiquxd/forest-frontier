#include <algorithm>
#include <iostream>
#include <stdexcept>

#include "adventure.hpp"
#include "exchange.hpp"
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
frontier::Save Start(uint64_t seed = 503) {
  frontier::Save s;
  s.seed = seed;
  frontier::ConfigureWorld(s.seed);
  frontier::InitializeCampaign(s, false);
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
int main() {
  try {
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
