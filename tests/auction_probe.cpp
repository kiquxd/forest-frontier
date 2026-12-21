#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "adventure.hpp"
#include "exchange.hpp"
#include "mine_fixture.hpp"
#include "nation.hpp"
#include "strategy.hpp"

namespace {
constexpr int kWindow = 90;
constexpr std::array kLimits{100, 250, 500, 1000};
constexpr std::array kModes{
    "base",  "off",   "strict", "overlap", "mixed",   "pair", "neutral",
    "land",  "soft",  "hybrid", "flat",    "staged",  "down", "vacant",
    "clock", "scale", "empty",  "price",   "history", "one",  "campaign"};
bool Timed(const std::string& mode) {
  return mode == "clock" || mode == "scale" || mode == "empty" ||
         mode == "price" || mode == "history" || mode == "one";
}
bool Downward(const std::string& mode) {
  return mode == "down" || mode == "vacant" || Timed(mode);
}
struct MarketStats {
  int fallback{};
  std::array<int, 5> excluded_rounds{};
  int single_bid{};
  int raised{};
  int retained{};
  int lower{};
  int paid{};
  int premium{};
  std::array<int, 3> lots{};
  int after_raise{};
  int critical{};
  std::array<int, 3> last_start{};
  std::array<bool, 3> published{};
};
struct Town {
  std::array<int, kWindow> cash{};
  int sum{};
  int tier{};
  int offer{};
  int bids{};
  int admitted{};
  int wins{};
  int lost_bills{};
  int imports{};
  int rebates{};
  int sea{};
  int64_t before{};
  int escrow{};
  bool damaged{};
  int reputation{};
  bool default_risk{};
  std::array<int, 3> trust{};
};
frontier::DayConditions Weather(const frontier::Save& s, int c) {
  const auto bits = frontier::Hash(s.seed + s.turn * 10007 + c);
  return frontier::ResolveExposure(bits % 16, (bits & 16) != 0);
}
void Check(bool ok) {
  if (!ok) {
    throw std::runtime_error("Auction probe invariant failed");
  }
}
struct Window {
  int floor{};
  int bonus{};
  int public_premium{};
  bool shortfall{};
};
// Collect standing offers before weather. Only the issuer sees the bid count.
// The optional response spends discretionary stock, never the municipal target
// or any of the three lots promised by a new contract.
void Collect(const frontier::Save& s, std::vector<Town>& towns,
             const std::string& mode, Window& window, MarketStats& stats) {
  const int round = s.turn / 120;
  const int day = s.turn % 120 + 1;
  const int buyer = round % 3;
  const int table = round % 5;
  const int good = std::array{0, 3, 7}[buyer];
  const int lot = buyer == 2 ? 1 : 4;
  const int market = round ? frontier::Hash(s.seed + round * 11213) % 8 : 0;
  const auto& house = s.exchange.houses[buyer];
  if (day == 1) {
    window = {table, 0, market == 1 ? 2 : 0};
    for (auto& town : towns) {
      town.offer = 0;
    }
  }
  if (market == 3) {
    return;
  }
  auto count = [&]() {
    return std::count_if(towns.begin(), towns.end(),
                         [](const Town& t) { return t.offer != 0; });
  };
  const bool history = mode == "history" || mode == "one";
  if (day == 1 && history) {
    // Measure the last non-embargoed tender, excluding charter arrivals.
    const bool shortfall = stats.published[buyer] &&
                           stats.lots[buyer] - stats.last_start[buyer] < 3;
    stats.published[buyer] = true;
    stats.last_start[buyer] = stats.lots[buyer];
    window.shortfall = shortfall;
  }
  if (day == 5 && mode != "clock" &&
      count() < ((mode == "empty" || history) ? 1 : 2)) {
    const int cover = house.inventory / lot + house.kits;
    int extra = cover == 0 ? 2 : cover < 3 ? 1 : 0;
    if (history) {
      extra = cover == 0 ? 1 + (mode == "history" && window.shortfall) : 0;
    }
    // Cover even the highest admissible ask, including any public premium.
    if (extra && house.cash >= 3 * ((market == 2 ? 4 : 6) +
                                    (market == 1 ? 2 : 0) + extra)) {
      window.bonus = extra;
      ++stats.raised;
      stats.critical += extra == 2;
    }
  }
  if (day == 9 && window.bonus && count() > 0) {
    ++stats.after_raise;
  }
  if (day >= 9 && count() < 2 && window.floor > 0) {
    --window.floor;
    stats.fallback += window.floor == table - 1;
  }
  for (int i = 0; i < static_cast<int>(towns.size()); ++i) {
    auto& t = towns[i];
    if (t.offer || t.tier > table || t.tier < window.floor) {
      continue;
    }
    const auto& office = s.cabinets[i];
    const int ask = std::min(
        market == 2 ? 4 : 6,
        4 + static_cast<int>(frontier::Hash(s.seed + round + i * 131) % 3));
    const int buffer =
        (good == 7 ? 2 : 24) - (mode == "price" ? 0 : window.bonus * lot);
    if (office.allow_exports && office.protected_good != good &&
        s.stocks[i][good] >=
            std::max(office.rules.targets[good], buffer) + 3 * lot &&
        s.relations[i].treaty != frontier::Treaty::kSuspended &&
        s.treasury[i] >= 3 && s.treasury[i] < 9999900 &&
        house.cash >= 3 * (ask + (market == 1 ? 2 : 0) + window.bonus)) {
      t.offer = ask;
    }
  }
}
// The engine revalidates bids, awards the contract and settles collections.
void Filter(frontier::Save& s, std::vector<Town>& towns,
            const std::string& mode, MarketStats& stats) {
  const int round = s.turn / 120;
  const int table = round % 5;
  auto& accounts = s.exchange.accounts;
  int exact = 0, nearby = 0, all = 0;
  std::array<int, 5> bids{};
  for (size_t i = 0; i < towns.size(); ++i) {
    if (accounts[i].bid) {
      ++all;
      ++bids[towns[i].tier];
      exact += towns[i].tier == table;
      nearby += std::abs(towns[i].tier - table) <= 1;
    }
  }
  const bool mixed = mode == "mixed" || mode == "hybrid" || mode == "staged";
  const bool reopen = mixed && nearby < 2 && all > nearby;
  stats.fallback += reopen;
  int floor = table;
  if (Timed(mode)) {
    floor = 0;
  } else if (Downward(mode)) {
    const int target = mode == "vacant" ? 1 : 2;
    int pool = exact;
    while (floor > 0 && pool < target) {
      pool += bids[--floor];
    }
    stats.fallback += pool > exact;
  }
  int admitted = 0;
  for (size_t i = 0; i < towns.size(); ++i) {
    auto& a = accounts[i];
    auto& t = towns[i];
    t.bids += a.bid != 0;
    const int gap = std::abs(t.tier - table);
    if (mode == "off" || (mode == "strict" && gap > 0) ||
        (Downward(mode) && (t.tier < floor || t.tier > table)) ||
        (mode == "staged" && exact >= 2 && gap > 0) ||
        ((mode == "overlap" || (mixed && !reopen)) && gap > 1)) {
      a.bid = 0;
    }
    t.admitted += a.bid != 0;
    admitted += a.bid != 0;
    // Test buyer-specific scoring without changing eligibility for credit.
    t.reputation = a.reputation;
    t.default_risk = a.loan.late && a.loan.due == s.turn + 1;
    if (mode == "pair") {
      a.reputation = t.trust[round % 3];
    }
    if (mode == "soft" || mode == "hybrid" || mode == "staged" ||
        Downward(mode)) {
      a.reputation = std::min(1, t.trust[round % 3]);
    }
    if (mode == "neutral") {
      a.reputation = 0;
    }
    // Historical arms supply their own score. A common shift preserves
    // ordering under the campaign's positive trust cap.
    a.trust[round % 3] = a.reputation - 3;
  }
  if (all && !admitted) {
    ++stats.excluded_rounds[table];
  }
  stats.single_bid += admitted == 1;
}
void Report(const frontier::Save& s, const std::string& mode,
            const std::vector<Town>& towns, const MarketStats& stats) {
  int missed = 0, delivered = 0;
  int rights = 0, rebates = 0, discounts = 0;
  for (const auto& house : s.exchange.houses) {
    missed += house.missed;
    delivered += house.delivered;
    rights += house.privileges;
    rebates += house.rebates;
    discounts += house.discounts;
  }
  for (size_t i = 0; i < towns.size(); ++i) {
    const auto& a = s.exchange.accounts[i];
    const auto& t = towns[i];
    const int wealth =
        s.treasury[i] + (static_cast<int>(i) == s.home_city ? s.coins : 0);
    const auto tender = a.trade - t.sea + t.imports - t.rebates;
    const auto net = a.sales - a.operations - a.upkeep;
    const auto other = s.treasury[i] - a.opening - net - a.trade - a.financing;
    std::cout << mode << ',' << s.seed << ',' << s.turn << ',' << i << ','
              << wealth << ',' << a.opening << ',' << a.sales << ','
              << a.operations << ',' << a.upkeep << ',' << tender << ','
              << t.sea << ',' << t.imports << ',' << a.financing << ',' << other
              << ',' << t.bids << ',' << t.admitted << ',' << t.wins << ','
              << t.lost_bills << ',' << stats.fallback << ','
              << (static_cast<int>(i) == s.home_city) << ','
              << frontier::Settlements()[i].name << ',' << stats.single_bid
              << ',' << missed;
    for (int count : stats.excluded_rounds) {
      std::cout << ',' << count;
    }
    std::cout << ',' << delivered << ',' << stats.raised << ','
              << stats.retained << ',' << stats.lower << ',' << stats.paid;
    for (const auto& house : s.exchange.houses) {
      std::cout << ',' << house.cash;
    }
    for (int lots : stats.lots) {
      std::cout << ',' << lots;
    }
    std::cout << ',' << stats.after_raise << ',' << stats.critical << ','
              << rights << ',' << rebates << ',' << discounts << '\n';
  }
}
void Run(uint64_t seed, int turns, const std::string& mode) {
  frontier::Save s;
  s.seed = seed;
  frontier::ConfigureWorld(seed);
  frontier::InitializeCampaign(s, false);
  frontier::InitializeAdventure(s);
  frontier::InitializeNation(s);
  s.strategy_mode = true;
  const auto money = frontier::MoneySupply(s);
  std::vector<Town> towns(s.stocks.size());
  MarketStats stats;
  Window window;
  const bool timed = Timed(mode);
  const bool campaign = mode == "campaign";
  frontier::World mines(seed);
  mines.SyncInfrastructure(s);
  for (int turn = 1; turn <= turns; ++turn) {
    const bool closing = turn % 120 == 12;
    const bool block_ship = mode == "land" && turn % 120 == 21;
    for (size_t i = 0; i < towns.size(); ++i) {
      auto& t = towns[i];
      auto& slot = t.cash[(turn - 1) % kWindow];
      t.sum -= slot;
      slot = s.treasury[i] + (static_cast<int>(i) == s.home_city ? s.coins : 0);
      t.sum += slot;
      if (turn % 120 == 1) {
        const int mean = t.sum / std::min(turn, kWindow);
        t.tier = std::upper_bound(kLimits.begin(), kLimits.end(), mean) -
                 kLimits.begin();
      }
      if (block_ship) {
        s.cabinets[i].allow_exports = false;
      }
      const auto& a = s.exchange.accounts[i];
      t.before = a.trade;
      t.escrow = a.ship.escrow;
    }
    if (!campaign && s.turn % 120 < 12) {
      // Isolate pre-staging experiments from the live admission policy.
      s.exchange.tender = {4, 0};
      for (auto& a : s.exchange.accounts) {
        a.bid = 0;
      }
    }
    if (timed && s.turn % 120 < 12) {
      Collect(s, towns, mode, window, stats);
    }
    const auto houses = s.exchange.houses;
    frontier::PlanExchange(s, s.home_city);
    frontier::ApproveTowns(s, false);
    Check(frontier::BeginStrategyTurn(s, nullptr, Weather).ok);
    for (size_t i = 0; i < houses.size(); ++i) {
      if (s.exchange.houses[i].rebates > houses[i].rebates) {
        auto& town = towns.at(houses[i].partner);
        ++town.rebates;
        ++town.imports;
      }
    }
    for (size_t i = 0; i < towns.size(); ++i) {
      auto& t = towns[i];
      const auto& a = s.exchange.accounts[i];
      // Isolate the size surcharge on the posted bill. Plans continue
      // to forecast normal costs; this is not a new generation rule.
      if (mode == "flat" && turn % frontier::kMaintenancePeriod == 0) {
        s.cabinets[i].maintenance += 1 - frontier::Settlements()[i].rarity;
      }
      if (block_ship) {
        s.cabinets[i].allow_exports = true;
      }
      // The automatic policy books only insured charters (fee 1 + cover 1).
      const int fee = !t.escrow && a.ship.escrow ? 2 : 0;
      t.sea -= fee;
      t.imports += t.before - a.trade - fee;
      t.escrow = a.ship.escrow;
      t.damaged = a.ship.damage;
    }
    s.game_time += 30;
    frontier::TickNation(s, 30);
    frontier::TickProduction(s, 30);
    s.turn_steps = 1;
    frontier::RunMineTravel(mines, s);
    if (closing && !campaign) {
      if (timed) {
        const auto& house = s.exchange.houses[turn / 120 % 3];
        for (size_t i = 0; i < towns.size(); ++i) {
          const int ask = towns[i].offer;
          s.exchange.accounts[i].bid =
              house.cash >= 3 * (ask + window.bonus + window.public_premium)
                  ? ask
                  : 0;
        }
      }
      Filter(s, towns, mode, stats);
    }
    if (campaign && turn % 120 == 8 && s.exchange.tender.bonus) {
      stats.after_raise +=
          std::any_of(s.exchange.accounts.begin(), s.exchange.accounts.end(),
                      [](const auto& a) { return a.bid != 0; });
    }
    if (campaign && closing) {
      int count = 0;
      for (size_t i = 0; i < towns.size(); ++i) {
        const bool bid = s.exchange.accounts[i].bid != 0;
        towns[i].bids += bid;
        towns[i].admitted += bid;
        count += bid;
      }
      stats.single_bid += count == 1;
    }
    const auto award = s.exchange.award;
    const int missed = s.exchange.houses[award.house].missed;
    frontier::FinishTurnEconomy(s);
    if (campaign && closing) {
      const auto& offer = s.exchange.tender;
      stats.premium = offer.bonus;
      stats.raised += offer.bonus > 0;
      stats.critical += offer.bonus == 2;
      const int winner = s.exchange.award.city;
      if (winner >= 0) {
        const int tier = s.exchange.accounts[winner].tier;
        Check(tier >= offer.floor && tier <= offer.table);
        stats.retained += offer.bonus && tier == offer.table;
        stats.lower += offer.bonus && tier < offer.table;
      }
    }
    if (closing && timed) {
      auto& contract = s.exchange.award;
      stats.premium = window.bonus;
      if (contract.city >= 0) {
        Check(towns[contract.city].tier >= window.floor);
        contract.price += window.bonus;
        Check(s.exchange.houses[contract.house].cash >=
              contract.price * 3 - contract.advance);
        if (window.bonus) {
          if (towns[contract.city].tier == turn / 120 % 5) {
            ++stats.retained;
          } else {
            ++stats.lower;
          }
        }
      }
    }
    if (award.city >= 0 && award.due == turn) {
      if (s.exchange.houses[award.house].missed == missed) {
        stats.paid += stats.premium;
        ++stats.lots[award.house];
      }
      auto& rating = towns[award.city].trust[award.house];
      if (!campaign) {
        auto& credit = s.exchange.accounts[award.city].reputation;
        credit = std::clamp(
            credit + (s.exchange.houses[award.house].missed > missed ? -2 : 1),
            -4, 4);
      }
      rating = std::clamp(
          rating + (s.exchange.houses[award.house].missed > missed ? -2 : 1),
          -4, 4);
    }
    Check(frontier::MoneySupply(s) == money);
    for (size_t i = 0; i < towns.size(); ++i) {
      auto& t = towns[i];
      auto& a = s.exchange.accounts[i];
      const auto& office = s.cabinets[i];
      if (closing) {
        if (mode == "pair" || mode == "neutral" || mode == "soft" ||
            mode == "hybrid" || mode == "staged" || Downward(mode)) {
          const bool defaulted = t.default_risk && a.loan.barred_until > turn;
          a.reputation = std::max(-4, t.reputation - (defaulted ? 2 : 0));
        }
        t.wins += s.exchange.award.city == static_cast<int>(i);
        if (Downward(mode) && s.exchange.award.city == static_cast<int>(i)) {
          Check(t.tier <= turn / 120 % 5);
        }
      }
      if (t.escrow && !a.ship.escrow) {
        const bool wreck = t.damaged && office.day.hit &&
                           office.day.hazard == frontier::Hazard::kGale;
        t.sea += wreck ? 6 : t.escrow;
      }
      if (mode == "off") {
        Check(a.trade == t.sea - t.imports);
      }
      t.lost_bills += office.paid < office.maintenance;
      Check(s.treasury[i] >= 0 &&
            *std::min_element(s.stocks[i].begin(), s.stocks[i].end()) >= 0);
    }
    if (turn == 1000 || turn == 10000 || turn == turns) {
      Report(s, mode, towns, stats);
    }
  }
}
}  // namespace
int main(int argc, char** argv) {
  if (argc != 2 || std::find(kModes.begin(), kModes.end(),
                             std::string(argv[1])) == kModes.end()) {
    return 1;
  }
  std::cout << "mode,seed,turn,city,wealth,opening,sales,operations,upkeep,"
               "tender,sea,imports,finance,other,bids,admitted,wins,missed,"
               "fallback,home,name,single_bid,missed_lots,excluded0,excluded1,"
               "excluded2,excluded3,excluded4,delivered,raised,retained,lower,"
               "paid,shipwrights,weavers,academy,wood,reeds,copper,after_raise,"
               "critical,rights,rebates,discounts\n";
  for (int seed : {42, 742019, 814013, 12233, 90321, 503}) {
    Run(seed, 40000, argv[1]);
  }
  for (int seed = 100001; seed <= 100024; ++seed) {
    Run(seed, 10000, argv[1]);
  }
}
