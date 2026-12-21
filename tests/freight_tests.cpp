#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "adventure.hpp"
#include "conditions.hpp"
#include "exchange.hpp"
#include "freight.hpp"
#include "mine_fixture.hpp"
#include "nation.hpp"
#include "obsolete_save.hpp"
#include "politics.hpp"
#include "settlement_system.hpp"
#include "strategy.hpp"

namespace {
void Check(bool ok, const char* message) {
  if (!ok) {
    throw std::runtime_error(message);
  }
}
frontier::Save NewState() {
  frontier::Save save;
  frontier::ConfigureWorld(save.seed);
  frontier::InitializeCampaign(save, true);
  frontier::InitializeAdventure(save);
  frontier::InitializeNation(save);
  save.owners[1] = 0;
  save.relations[0] = save.relations[1] = {50, frontier::Treaty::kPeace, true};
  for (const auto& skill : frontier::Skills()) {
    save.skills.insert(skill.id);
  }
  for (auto& stock : save.stocks) {
    stock.fill(100);
  }
  for (int y = -10; y <= 35; ++y) {
    for (int x = -10; x <= 55; ++x) {
      save.explored.insert({x, y});
    }
  }
  save.roads.push_back({0, 1, {{0, 0}, {1000, 350}, {2000, 700}}});
  return save;
}
void Terrain(frontier::World& world) {
  world.chunks.clear();
  world.buildings.clear();
  for (int y = -1; y <= 2; ++y) {
    for (int x = -1; x <= 4; ++x) {
      frontier::Chunk chunk;
      chunk.coord = {x, y};
      chunk.tiles.resize(frontier::kChunkTiles * frontier::kChunkTiles);
      world.chunks.emplace(chunk.coord, std::move(chunk));
    }
  }
}
void Run(frontier::World& world, frontier::Save& save, int ticks) {
  for (int i = 0; i < ticks; ++i) {
    frontier::TickFreight(world, save, .1f);
  }
}
void RoadCampaign(uint64_t seed, bool connected, int turns) {
  frontier::Save save;
  save.seed = seed;
  frontier::ConfigureWorld(seed);
  frontier::InitializeCampaign(save, false);
  frontier::InitializeAdventure(save);
  frontier::InitializeNation(save);
  save.strategy_mode = true;
  frontier::World world(seed);
  world.SyncInfrastructure(save);
  auto town_buildings = std::move(world.buildings);
  Terrain(world);
  for (int x = 5; x <= 8; ++x) {
    for (int y = -1; y <= 2; ++y) {
      frontier::Chunk chunk;
      chunk.coord = {x, y};
      chunk.tiles.resize(frontier::kChunkTiles * frontier::kChunkTiles);
      world.chunks.emplace(chunk.coord, std::move(chunk));
    }
  }
  for (int x = -5; x <= 100; ++x) {
    for (int y = -5; y <= 35; ++y) {
      save.explored.insert({x, y});
    }
  }
  for (int town : {0, 1, 3}) {
    save.relations[town] = {50, frontier::Treaty::kPeace, true};
    for (int other : {0, 1, 3}) {
      save.city_opinions[town][other] = 50;
    }
  }
  if (connected) {
    save.roads.push_back({0, 1, {{0, 0}, {1000, 350}, {2000, 700}}});
    save.roads.push_back({1, 3, {{2000, 700}, {3600, 700}}});
  }
  save.stocks[1][2] = save.stocks[1][4] = 0;
  save.stocks[0][2] = 100;
  int sent = 0, arrived = 0, rare = 0, bills = 0, hungry = 0, scrap = 0;
  for (int turn = 1; turn <= turns; ++turn) {
    frontier::ApproveTowns(save, false);
    Check(frontier::BeginStrategyTurn(
              save, nullptr,
              [](const auto& s, int city) {
                const auto bits =
                    frontier::Hash(s.seed + s.turn * 10007 + city);
                return frontier::ResolveExposure(bits % 16, (bits & 16) != 0);
              })
              .ok,
          "Road campaign approval");
    world.buildings.swap(town_buildings);
    frontier::RunMineTravel(world, save);
    world.buildings.swap(town_buildings);
    save.game_time += 30;
    frontier::TickNation(save, 30);
    frontier::TickProduction(save, 30);
    if (!save.freight_carts.empty()) {
      Run(world, save, 300);
    }
    for (const auto& cart : save.freight_carts) {
      arrived += cart.route.empty();
    }
    const auto boundary = save.next_entity;
    save.turn_steps = 1;
    frontier::FinishTurnEconomy(save);
    for (const auto& cart : save.freight_carts) {
      if (cart.id >= boundary) {
        ++sent;
        rare += cart.product.starts_with("specialty:");
        scrap += frontier::ScrapGood(cart.product) >= 0;
      }
    }
    for (int town : {0, 1, 3}) {
      const auto& c = save.cabinets[town];
      bills += c.maintenance > c.paid;
      hungry += save.stocks[town][2] + save.stocks[town][4] <
                4 + frontier::Settlements()[town].rarity;
      Check(save.treasury[town] >= 0 &&
                *std::min_element(save.stocks[town].begin(),
                                  save.stocks[town].end()) >= 0,
            "Road overdraft");
    }
    Check(frontier::MoneySupply(save) == save.money_supply &&
              sent == arrived + static_cast<int>(save.freight_carts.size()),
          "Road campaign escrow and wagon counts");
    if (turn == 100 || turn == 500 || turn == 1000 || turn == 5000 ||
        turn == 10000 || turn == 40000) {
      std::cout << seed << " T" << turn << " roads=" << connected
                << " sent=" << sent << " delivered=" << arrived
                << " specialties=" << rare << " short=" << bills
                << " low_food=" << hungry << " scrap=" << scrap << '\n';
      if (connected && turn >= 5000) {
        for (int good : frontier::kSalvageGoods) {
          const int index = good == 10 ? 3 : good - 6;
          int64_t mined = 0, used = 0, recovered = 0, lost = 0, stock = 0;
          for (int city : {0, 1, 3}) {
            const auto& d = save.exchange.accounts[city].deposit;
            mined += good == 10 ? 0 : d.mined[index];
            used += d.used[index];
            recovered += d.recovered[index];
            lost += d.lost[index];
            stock += save.stocks[city][good];
          }
          std::cout << "  " << frontier::GoodName(good) << " mined=" << mined
                    << " workshop_use=" << used << " recovered=" << recovered
                    << " loss=" << lost << " stock=" << stock << '\n';
        }
        for (int city : {0, 1, 3}) {
          for (const auto& worker : save.local_artisans) {
            if (worker.city == city && frontier::MineTravel(save, worker)) {
              const auto& d = save.exchange.accounts[city].deposit;
              auto mine = d.sites[d.target - 6];
              std::cout << "  miner=" << worker.npc << " "
                        << worker.order.status << " steps=" << d.steps
                        << " load=" << d.load << " at=" << worker.position.x
                        << "," << worker.position.y << " mine=" << mine.x << ","
                        << mine.y << " home=" << d.origin[0] << ","
                        << d.origin[1] << '\n';
            }
          }
          const auto craft = frontier::InspectLocalCraft(save, city);
          int imports = 0;
          for (const auto& [key, count] : save.city_products[city]) {
            const auto* item = frontier::Specialty(key);
            if (item && frontier::TownType(item->origin) !=
                            frontier::Settlements()[city].type) {
              imports += count;
            }
          }
          std::cout << "  city=" << city << " cash=" << save.treasury[city]
                    << " suspension="
                    << (save.relations[city].treaty ==
                        frontier::Treaty::kSuspended)
                    << " native=" << craft.stock << " imports=" << imports
                    << " craft=" << craft.status << '\n';
        }
      }
    }
  }
}
void Benchmark(frontier::World& world, frontier::Save save) {
  for (auto& stock : save.stocks) {
    stock.fill(100000);
  }
  for (int i = 0; i < 64; ++i) {
    Check(frontier::BuildFreightCart(save, 0).ok,
          "Benchmark cart setup failed");
    Check(frontier::DispatchFreight(save, 0, 1, 0, 1).ok,
          "Benchmark dispatch failed");
  }
  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + std::chrono::seconds(5);
  std::vector<double> times;
  double total = 0;
  while (Clock::now() < deadline) {
    for (const auto& cart : save.freight_carts) {
      if (cart.route.empty()) {
        Check(
            frontier::DispatchFreight(save, cart.city, 1 - cart.city, 0, 1).ok,
            "Benchmark return dispatch failed");
      }
    }
    auto begin = Clock::now();
    frontier::TickFreight(world, save, .1f);
    double elapsed =
        std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
    times.push_back(elapsed);
    total += elapsed;
  }
  std::sort(times.begin(), times.end());
  std::cout << "Synthetic CPU freight sample: 64 carts, 5 seconds, "
            << times.size() << " ticks; mean_ms=" << total / times.size()
            << ", p95_ms=" << times[times.size() * 95 / 100]
            << ", max_ms=" << times.back() << '\n';
}
}  // namespace
int main(int argc, char** argv) {
  const auto directory =
      std::filesystem::temp_directory_path() /
      ("frontier-freight-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    if (argc == 2 && (std::string(argv[1]) == "--market" ||
                      std::string(argv[1]) == "--market-stress")) {
      const int turns = std::string(argv[1]) == "--market" ? 10000 : 40000;
      for (auto seed : {42, 742019, 814013, 12233, 90321, 503}) {
        RoadCampaign(seed, false, turns);
        RoadCampaign(seed, true, turns);
      }
      return 0;
    }
    auto initial = NewState();
    frontier::World world(initial.seed);
    Terrain(world);
    if (argc == 2 && std::string(argv[1]) == "--benchmark") {
      Benchmark(world, initial);
      return 0;
    }
    auto save = initial;
    const auto money = frontier::MoneySupply(save);
    Check(!frontier::ShipGoods(save, 0, 1, 0, 5).ok && save.stocks[0][0] == 100,
          "No free or timer-based freight without a real cart");
    save.skills.erase("tools");
    Check(!frontier::BuildFreightCart(save, 0).ok,
          "Cart construction enforces the full ancestor branch");
    save.skills.insert("tools");
    Check(frontier::BuildFreightCart(save, 0).ok &&
              save.freight_carts.size() == 1 && save.stocks[0][0] == 80 &&
              save.stocks[0][1] == 95 && save.stocks[0][5] == 96 &&
              frontier::MoneySupply(save) == money,
          "Building one counted cart consumes materials without minting coins");
    auto ready = save;
    auto merchant = initial;
    merchant.owners[1] = 2;
    auto relocation = merchant;
    relocation.strategy_mode = true;
    relocation.turn = 73;
    relocation.region_fund += relocation.treasury[1];
    relocation.treasury[1] = 0;
    relocation.exchange.accounts[1].latest.billed = 9;
    relocation.exchange.accounts[1].prior.billed = 9;
    const int migrant = frontier::MigrationCandidate(relocation, 1);
    const auto natives = frontier::MakeNpcs();
    const int workers =
        frontier::PlanForeignEconomy(relocation, 1, natives).workers;
    frontier::FinishPolitics(relocation);
    const auto letter_it =
        std::find_if(relocation.dispatches.begin(), relocation.dispatches.end(),
                     [](const auto& d) { return d.kind == "migration"; });
    Check(
        migrant >= 0 && letter_it != relocation.dispatches.end() &&
            frontier::AnswerDispatch(relocation, letter_it->id, "accept").ok &&
            !frontier::ResidentActive(relocation, migrant) &&
            !frontier::GetCitizen(relocation, migrant) &&
            frontier::PlanForeignEconomy(relocation, 1, natives).workers ==
                workers - 1 &&
            frontier::MoneySupply(relocation) == money,
        "An accepted migrant leaves the original workforce, not the wagon");
    Run(world, relocation, 25);
    const auto migrant_path = directory / "migrant.json";
    frontier::WriteSave(migrant_path, relocation);
    relocation = frontier::LoadSave(migrant_path);
    relocation.relations[1].treaty = frontier::Treaty::kSuspended;
    Run(world, relocation, 650);
    frontier::ReceiveMigrants(relocation);
    Check(!frontier::GetCitizen(relocation, migrant) &&
              relocation.freight_carts.front().passenger == migrant,
          "Trade suspension pauses a saved passenger charter");
    relocation.relations[1].treaty = frontier::Treaty::kPeace;
    Run(world, relocation, 650);
    relocation.housing[0] = frontier::CityPopulation(relocation, 0);
    frontier::ReceiveMigrants(relocation);
    Check(!frontier::GetCitizen(relocation, migrant),
          "No admission without housing");
    ++relocation.housing[0];
    frontier::FinishPolitics(relocation);
    frontier::WriteSave(migrant_path, relocation);
    relocation = frontier::LoadSave(migrant_path);
    const auto* arrived = frontier::GetCitizen(relocation, migrant);
    Check(arrived && arrived->city == 0 && arrived->origin == 1 &&
              relocation.stocks[0][2] == 95 &&
              relocation.freight_carts.empty() &&
              frontier::PlanForeignEconomy(relocation, 1, natives).workers ==
                  workers - 1 &&
              frontier::MoneySupply(relocation) == money,
          "The same person settles once at the capital warehouse");
    auto market = merchant;
    market.strategy_mode = true;
    market.turn = 4;
    market.stocks[1][2] = market.stocks[1][4] = 0;
    market.city_opinions[1][0] = market.city_opinions[0][1] = 50;
    const auto offers = frontier::RoadMarket(market, 0, 1);
    Check(!offers.empty(), "Hungry town bids for road supplies");
    const auto lot = offers.front();
    auto limited = market;
    limited.treasury[1] = 40 + lot.payment + lot.freight - 1;
    const auto partial = frontier::RoadMarket(limited, 0, 1);
    Check(!partial.empty() && partial.front().quantity < lot.quantity &&
              partial.front().payment + partial.front().freight <=
                  limited.treasury[1] - 40,
          "A smaller load must cover the road fee and protect buyer reserves");
    const auto opening = market.treasury;
    const int region = market.region_fund;
    frontier::MatchRoadMarket(market);
    Check(market.freight_carts.empty(),
          "Independent buyers cannot take owned stock");
    auto interrupted = market;
    interrupted.roads.clear();
    Check(!frontier::TradeLot(interrupted, lot).ok &&
              interrupted.treasury == opening,
          "Lost route invalidates a quoted lot");
    Check(
        frontier::TradeLot(market, lot).ok &&
            !frontier::TradeLot(market, lot).ok &&
            market.region_fund == region + lot.freight &&
            market.treasury[1] == opening[1] - lot.payment - lot.freight &&
            market.treasury[0] == opening[0] &&
            market.stocks[1][lot.good] == 0 &&
            frontier::MoneySupply(market) == money,
        "Road fees settle on loading; inbound cargo invalidates the old offer");
    Run(world, market, 650);
    Check(market.stocks[1][lot.good] == lot.quantity &&
              market.treasury[0] == opening[0] + lot.payment &&
              frontier::MoneySupply(market) == money,
          "Pay the seller once after unloading");
    auto autonomous = interrupted;
    autonomous.roads = merchant.roads;
    autonomous.owners[0] = 1;
    frontier::MatchRoadMarket(autonomous);
    Check(autonomous.freight_carts.size() == 1 &&
              autonomous.freight_carts[0].to == 1 &&
              frontier::MoneySupply(autonomous) == money,
          "Independent buyers select one funded lot");
    auto competition = interrupted;
    competition.owners[0] = 1;
    competition.relations[3] = {50, frontier::Treaty::kPeace, true};
    competition.city_opinions[3][0] = competition.city_opinions[0][3] = 50;
    competition.roads = merchant.roads;
    competition.roads.push_back({1, 3, {{2000, 700}, {3600, 700}}});
    for (int x = 0; x < 100; ++x) {
      for (int y = 0; y < 40; ++y) {
        competition.explored.insert({x, y});
      }
    }
    competition.stocks[3][2] = competition.stocks[3][4] = 0;
    const auto direct = frontier::RoadMarket(competition, 0, 1);
    const auto transit = frontier::RoadMarket(competition, 0, 3);
    Check(!direct.empty() && !transit.empty() &&
              transit.front().freight > direct.front().freight,
          "Transit distance changes the landed price");
    auto blocked = competition;
    blocked.relations[1].treaty = frontier::Treaty::kSuspended;
    Check(frontier::RoadMarket(blocked, 0, 3).empty(),
          "Restricted transit closes market access");
    frontier::MatchRoadMarket(competition);
    Check(competition.freight_carts.size() == 1 &&
              frontier::MoneySupply(competition) == money,
          "Competing orders share one supplier slot");
    auto rare = competition;
    auto mill = competition;
    mill.turn = 4;
    mill.stocks[3][2] = 60;
    mill.stocks[3][6] = 6;
    mill.stocks[3][7] = 1;
    mill.stocks[3][10] = 0;
    auto smith =
        std::find_if(mill.local_artisans.begin(), mill.local_artisans.end(),
                     [](const auto& worker) { return worker.city == 3; });
    Check(smith != mill.local_artisans.end(), "Native smith");
    const auto bench = smith->position;
    smith->position = {0, 0};
    Check(!frontier::InspectLocalCraft(mill, 3).ready,
          "Steel needs the smith on site");
    smith->position = bench;
    auto charcoal = mill;
    charcoal.stocks[3][6] = 3;
    const int wood = charcoal.stocks[3][0];
    frontier::PlanIndependentWorkshops(charcoal);
    Check(frontier::InspectLocalCraft(charcoal, 3).job &&
              charcoal.stocks[3][6] == 0 && charcoal.stocks[3][7] == 0 &&
              charcoal.stocks[3][0] == wood - 2,
          "Short iron charge needs an extra charcoal firing");
    frontier::PlanIndependentWorkshops(mill);
    auto job = frontier::InspectLocalCraft(mill, 3).job;
    Check(job && job->recipe == "steel" && mill.stocks[3][6] == 2 &&
              mill.stocks[3][7] == 0,
          "Reserve ore before the finished piece");
    mill.turn_steps = 1;
    frontier::TickProduction(mill, 1800);
    mill.turn_steps = 0;
    Check(mill.stocks[3][10] == 3, "Smelt one physical batch");
    frontier::PlanIndependentWorkshops(mill);
    job = frontier::InspectLocalCraft(mill, 3).job;
    Check(job && job->recipe == "specialty_forge" && mill.stocks[3][6] == 0 &&
              mill.stocks[3][10] == 2,
          "The same forge uses the resulting steel for a seal");
    rare.stocks[1][2] = rare.stocks[3][2] = 60;
    rare.city_products[3]["specialty:forge"] = 2;
    rare.city_products[1]["specialty:forge"] = 0;
    rare.city_opinions[1][3] = rare.city_opinions[3][1] = 50;
    rare.treasury[1] += 100;
    rare.exchange.accounts[1].latest.sales = 54;
    rare.region_fund -= 100;
    for (int turn = 12; turn <= 1200; turn += 12) {
      rare.turn = turn;
      if (!frontier::RoadMarket(rare, 3, 1).empty()) {
        break;
      }
    }
    frontier::MatchRoadMarket(rare);
    Check(rare.freight_carts.size() == 2 &&
              rare.freight_carts.back().product == "specialty:forge" &&
              rare.city_products[3]["specialty:forge"] == 1 &&
              frontier::MoneySupply(rare) == money,
          "Collectors pay for one surplus regional piece at crossing quotes");
    auto households = rare;
    const int residents =
        frontier::PlanForeignEconomy(households, 1, natives).workers;
    households.turn = frontier::HouseholdPeriod(residents) - 1;
    households.turn_steps = 1;
    const auto local_count =
        households.city_products[1].at("specialty:village");
    Check(
        frontier::PlanForeignEconomy(households, 1, natives)
            .household.slot.empty(),
        "Neither incoming imports nor native pieces satisfy household demand");
    Run(world, households, 1200);
    Check(households.city_products[1].at("specialty:forge") == 1,
          "The imported piece reaches the buyer before distribution");
    frontier::FinishForeignEconomies(households);
    Check(households.city_products[1].at("specialty:forge") == 0 &&
              households.city_products[1].at("scrap:6") == 2 &&
              households.city_products[1].at("scrap:10") == 1 &&
              households.city_products[1].at("specialty:village") ==
                  local_count &&
              frontier::SpecialtyPrice(households, 1, "specialty:forge",
                                       false) > 0 &&
              frontier::MoneySupply(households) == money,
          "Household consumption reopens demand without selling native stock "
          "or minting money");
    auto buyer = merchant;
    buyer.strategy_mode = true;
    buyer.stocks[0][3] = 0;
    auto rules = buyer.cabinets[0].rules;
    rules.targets[3] = 5;
    Check(frontier::SetDirectives(buyer, 0, rules).ok &&
              frontier::DecideTown(buyer, 0, frontier::CivicPlan::kBalanced).ok,
          "Approve road purchase");
    const auto purchase = buyer.cabinets[0].approved_terms.order;
    Check(purchase.supplier == 1 && purchase.price > 0 &&
              purchase.price <= 20 && purchase.quantity > 0,
          "Only affordable local offers qualify");
    buyer.roads.clear();
    Check(!frontier::BeginStrategyTurn(buyer).ok &&
              buyer.coins == merchant.coins && buyer.freight_carts.empty(),
          "Lost road reopens plan without charging");
    buyer.roads = merchant.roads;
    frontier::ApproveTowns(buyer, false);
    Check(frontier::BeginStrategyTurn(
              buyer, nullptr,
              [](const auto&, int) {
                return frontier::DayConditions{frontier::Hazard::kFlood, true};
              }).ok &&
              buyer.freight_carts.size() == 1 && buyer.stocks[0][3] == 0 &&
              buyer.coins == merchant.coins - purchase.price &&
              frontier::MoneySupply(buyer) == money,
          "Municipal purchase uses physical cargo and escrow");
    const auto departure = buyer.freight_carts.front().position;
    Run(world, buyer, 300);
    Check(frontier::Length(buyer.freight_carts.front().position - departure) ==
                  0 &&
              buyer.freight_carts.front().payment == purchase.price &&
              buyer.freight_carts.front().quantity == purchase.quantity,
          "Flood suspends freight without losing cargo or releasing payment");
    buyer.cabinets[0].day = buyer.cabinets[1].day = {};
    Run(world, buyer, 650);
    Check(buyer.stocks[0][3] == purchase.quantity &&
              buyer.freight_carts.front().payment == 0 &&
              frontier::MoneySupply(buyer) == money,
          "Freight unloads exactly once after the road dries");
    auto supply = merchant;
    supply.owners[0] = 1;
    supply.strategy_mode = true;
    supply.turn = 4;
    supply.city_opinions[1][0] = 50;
    supply.stocks[1][3] = 0;
    supply.city_products[1]["specialty:village"] = 0;
    std::erase_if(supply.city_tasks, [](const auto& task) {
      return task.city == 1 && task.good == 3 && !task.accepted;
    });
    frontier::PlanIndependentWorkshops(supply);
    frontier::PlanIndependentWorkshops(supply);
    Check(
        supply.freight_carts.size() == 1 &&
            supply.freight_carts.front().good == 3 &&
            supply.stocks[0][3] == 98 && supply.stocks[1][3] == 0 &&
            !frontier::InspectLocalCraft(supply, 1).job,
        "Two independent towns reserve one wagon for missing workshop inputs");
    supply.relations[0].treaty = frontier::Treaty::kSuspended;
    Run(world, supply, 650);
    Check(supply.freight_carts.front().payment > 0 && supply.stocks[1][3] == 0,
          "Blocked foreign inputs cannot reach the workshop");
    supply.relations[0].treaty = frontier::Treaty::kPeace;
    Run(world, supply, 650);
    frontier::PlanIndependentWorkshops(supply);
    Check(frontier::InspectLocalCraft(supply, 1).job &&
              supply.stocks[1][3] == 0 && supply.stocks[1][0] == 96 &&
              frontier::MoneySupply(supply) == money,
          "Only unloaded materials can be reserved by the local artisan");
    auto pieces = merchant;
    const std::string item = "specialty:village";
    auto gallery = pieces;
    Check(frontier::ExhibitSpecialty(gallery, 0, item, true).ok &&
              !frontier::ExhibitSpecialty(gallery, 0, item, true).ok &&
              gallery.city_products[0].at(item) == 0 &&
              !frontier::IsFreightProduct("exhibit:" + item),
          "Public display reserves a single real piece");
    const auto gallery_path = directory / "exhibit.json";
    frontier::WriteSave(gallery_path, gallery);
    gallery = frontier::LoadSave(gallery_path);
    Check(frontier::ExhibitSpecialty(gallery, 0, item, false).ok &&
              !frontier::ExhibitSpecialty(gallery, 0, item, false).ok &&
              gallery.city_products[0].at(item) == 1,
          "Taking down a saved exhibit returns exactly one piece");
    auto homes = gallery;
    homes.strategy_mode = true;
    const int period =
        frontier::HouseholdPeriod(frontier::CityPopulation(homes, 0));
    const std::string slot = "issue:" + item;
    Check(frontier::ReserveHouseholdPiece(homes, 0, item, true).ok &&
              !frontier::ExhibitSpecialty(homes, 0, item, true).ok &&
              !frontier::IsFreightProduct(slot) &&
              frontier::ReserveHouseholdPiece(homes, 0, item, false).ok &&
              homes.city_products[0].at(item) == 1 &&
              !frontier::ReserveHouseholdPiece(homes, 1, item, true).ok,
          "Household reservations are exclusive, reversible and local");
    for (int i = 1; i < period; ++i) {
      frontier::ApproveTowns(homes, true);
      Check(frontier::BeginStrategyTurn(
                homes, nullptr,
                [](const auto&, int) { return frontier::DayConditions{}; })
                .ok,
            "Advance household calendar");
      homes.turn_steps = 1;
      frontier::FinishTurnEconomy(homes);
    }
    homes.stocks[0][2] = 100;
    homes.city_morale[0] = 50;
    Check(frontier::ReserveHouseholdPiece(homes, 0, item, true).ok,
          "Reserve on distribution eve");
    auto hungry = homes;
    hungry.stocks[0][2] = hungry.stocks[0][4] = 0;
    hungry.turn_steps = 1;
    frontier::ResolveStrategyUpkeep(hungry);
    Check(hungry.city_products[0].at(slot) == 1 && hungry.city_morale[0] == 40,
          "Hunger postpones household use");
    const auto quote =
        frontier::PreviewTown(homes, 0, frontier::CivicPlan::kBalanced);
    Check(quote.household.slot == slot && homes.city_products[0].at(slot) == 1,
          "Preview does not consume stock");
    frontier::ApproveTowns(homes, true);
    Check(frontier::BeginStrategyTurn(
              homes, nullptr,
              [](const auto&, int) {
                return frontier::DayConditions{};
              }).ok &&
              !frontier::ReserveHouseholdPiece(homes, 0, item, false).ok,
          "Committed issue cannot be cancelled");
    const auto issue_path = directory / "issue.json";
    frontier::WriteSave(issue_path, homes);
    homes = frontier::LoadSave(issue_path);
    homes.turn_steps = 1;
    frontier::FinishTurnEconomy(homes);
    frontier::FinishTurnEconomy(homes);
    Check(homes.city_products[0].at(slot) == 0 &&
              homes.city_products[0].at(item) == 0 &&
              homes.city_morale[0] == 57 && homes.turn == period &&
              frontier::MoneySupply(homes) == money,
          "Mid-turn reload issues one piece with one morale bonus");
    const int ask = frontier::SpecialtyPrice(pieces, 1, item, true);
    const int original = pieces.treasury[1];
    Check(ask > 0 && frontier::TradeSpecialty(pieces, 0, 1, item, true).ok &&
              !frontier::TradeSpecialty(pieces, 0, 1, item, true).ok &&
              pieces.city_products[1].at(item) == 0 &&
              pieces.city_products[0].at(item) == 1 &&
              pieces.treasury[1] == original &&
              frontier::MoneySupply(pieces) == money,
          "Only one inherited piece can be loaded; money stays in escrow");
    const auto piece_path = directory / "regional.json";
    frontier::WriteSave(piece_path, pieces);
    pieces = frontier::LoadSave(piece_path);
    pieces.relations[1].treaty = frontier::Treaty::kSuspended;
    Run(world, pieces, 650);
    Check(pieces.city_products[0].at(item) == 1 &&
              pieces.freight_carts.front().payment == ask &&
              pieces.freight_carts.front().product == item,
          "Blocked roads retain the exact piece and escrow");
    pieces.relations[1].treaty = frontier::Treaty::kPeace;
    Run(world, pieces, 650);
    const int bid = frontier::SpecialtyPrice(pieces, 1, item, false);
    const int town_cash = pieces.treasury[0];
    Check(pieces.city_products[0].at(item) == 2 &&
              pieces.treasury[1] == original + ask && bid > 0 && bid < ask &&
              frontier::TradeSpecialty(pieces, 0, 1, item, false).ok &&
              !frontier::TradeSpecialty(pieces, 0, 1, item, false).ok &&
              pieces.treasury[0] == town_cash,
          "Inbound supply covers demand without duplicate sales or profitable "
          "buyback");
    Run(world, pieces, 650);
    Check(pieces.treasury[0] == town_cash + bid &&
              pieces.city_products[1].at(item) == 1 &&
              frontier::MoneySupply(pieces) == money,
          "Sale pays the town once at arrival");
    auto relief = merchant;
    relief.stocks[0][2] = relief.stocks[0][4] = 0;
    relief.relations[1].treaty = frontier::Treaty::kAlliance;
    frontier::FinishPolitics(relief);
    const auto offer = std::find_if(
        relief.dispatches.begin(), relief.dispatches.end(),
        [](const auto& d) { return d.city == 1 && d.kind == "supplies"; });
    Check(offer != relief.dispatches.end() && offer->price == 8,
          "Ally responds to hunger with discounted food");
    const auto letter = offer->id;
    Check(frontier::AnswerDispatch(relief, letter, "accept").ok &&
              !frontier::AnswerDispatch(relief, letter, "accept").ok &&
              relief.freight_carts.size() == 1 && relief.stocks[0][2] == 0 &&
              frontier::MoneySupply(relief) == money,
          "Relief travels in a single paid wagon");
    const int seller = merchant.treasury[1];
    Check(frontier::HireMerchant(merchant, 1, 0, 0, 6, 12).ok &&
              merchant.stocks[1][0] == 94 && merchant.treasury[1] == seller &&
              frontier::MoneySupply(merchant) == money,
          "Merchant loads real stock and holds payment");
    Run(world, merchant, 35);
    merchant.relations[1].treaty = frontier::Treaty::kSuspended;
    Run(world, merchant, 600);
    Check(merchant.stocks[0][0] == 100 &&
              merchant.freight_carts.front().payment == 12,
          "Suspension blocks goods and payment");
    const auto shipment = directory / "charter.json";
    frontier::WriteSave(shipment, merchant);
    merchant = frontier::LoadSave(shipment);
    merchant.relations[1].treaty = frontier::Treaty::kPeace;
    Run(world, merchant, 650);
    Check(merchant.stocks[0][0] == 106 && merchant.treasury[1] == seller + 12 &&
              frontier::MoneySupply(merchant) == money,
          "After reopening only physical arrival settles the bill");
    Check(!frontier::ShipGoods(save, 0, 1, 0, 41).ok && save.stocks[0][0] == 80,
          "Capacity rejection is atomic");
    Check(frontier::ShipGoods(save, 0, 1, 0, 10).ok &&
              save.stocks[0][0] == 70 && save.freight_carts[0].quantity == 10 &&
              save.stocks[1][0] == 100 && save.shipments.empty(),
          "Dispatch moves goods into one cart, never a timer shipment");
    Check(!frontier::ShipGoods(save, 0, 1, 0, 5).ok,
          "An allocated cart cannot carry a second delivery");
    auto& cart = save.freight_carts[0];
    auto start = cart.position;
    frontier::TickFreight(world, save, 0);
    Check(cart.position.x == start.x && cart.position.y == start.y,
          "Paused simulation does not advance freight");
    Run(world, save, 1);
    Check(frontier::Length(cart.position - start) <= 10 &&
              save.stocks[1][0] == 100,
          "A cart moves gradually and does not teleport its cargo");
    Run(world, save, 100);
    Check(cart.quantity == 10 && cart.waypoint > 1 &&
              frontier::RoadAt(save, cart.position),
          "Visible freight follows the built road");
    auto midway = save;
    const auto path = directory / "freight.json";
    frontier::WriteSave(path, save);
    auto loaded = frontier::LoadSave(path);
    Check(loaded.freight_carts[0].quantity == 10 &&
              loaded.freight_carts[0].position.x == cart.position.x &&
              loaded.freight_carts[0].waypoint == cart.waypoint &&
              loaded.freight_carts[0].local_route.empty(),
          "An in-transit cart roundtrips with exact cargo and route progress");
    Run(world, loaded, 500);
    Check(loaded.freight_carts[0].route.empty() &&
              loaded.freight_carts[0].city == 1 &&
              loaded.freight_carts[0].quantity == 0 &&
              loaded.stocks[1][0] == 110 &&
              frontier::MoneySupply(loaded) == money,
          "Only arrival unloads cargo and leaves the reusable cart at the "
          "destination");
    Run(world, loaded, 100);
    Check(loaded.stocks[1][0] == 110, "Delivery cannot execute twice");
    Check(frontier::ShipGoods(loaded, 1, 0, 1, 8).ok,
          "The same cart can carry a return load in reverse road direction");
    Run(world, loaded, 600);
    Check(loaded.stocks[0][1] == 103 && loaded.freight_carts[0].city == 0,
          "Reverse dispatch follows the same road and delivers once");

    save = ready;
    save.submerged = true;
    frontier::ShipGoods(save, 0, 1, 0, 10);
    Run(world, save, 600);
    Check(save.stocks[1][0] == 110,
          "Road freight stays on the surface when the selected resident is "
          "underwater");
    save = midway;
    const auto id = save.freight_carts[0].id;
    Check(frontier::ReturnFreight(save, id).ok && save.stocks[0][0] == 70 &&
              !frontier::ReturnFreight(save, id).ok,
          "Cancellation starts one physical return, without an instant refund");
    frontier::WriteSave(directory / "return.json", save);
    auto returned = frontier::LoadSave(directory / "return.json");
    Run(world, returned, 600);
    Check(returned.freight_carts[0].route.empty() &&
              returned.stocks[0][0] == 80 && returned.stocks[1][0] == 100,
          "Saved return travel restores cargo only after reaching the source");

    save = ready;
    save.stocks[1][0] = 999995;
    frontier::ShipGoods(save, 0, 1, 0, 10);
    Run(world, save, 600);
    Check(save.stocks[1][0] == 1000000 && save.freight_carts[0].quantity == 5,
          "Full storage leaves the unaccepted remainder in the real cart");
    Check(frontier::ReturnFreight(save, save.freight_carts[0].id).ok,
          "A partially unloaded cart can return only its remaining cargo");
    Run(world, save, 600);
    Check(save.stocks[0][0] == 75 && save.stocks[1][0] == 1000000,
          "Partial delivery and return conserve the exact total quantity");

    save = midway;
    save.relations[1].treaty = frontier::Treaty::kSuspended;
    auto stopped = save.freight_carts[0].position;
    Run(world, save, 50);
    Check(save.freight_carts[0].position.x == stopped.x &&
              save.freight_carts[0].quantity == 10,
          "Restricted endpoint suspends freight without losing cargo");
    frontier::WriteSave(directory / "restricted.json", save);
    auto restricted = frontier::LoadSave(directory / "restricted.json");
    restricted.relations[1].treaty = frontier::Treaty::kPeace;
    Run(world, restricted, 600);
    Check(restricted.stocks[1][0] == 110,
          "Peace resumes a saved suspended delivery");

    save = ready;
    save.roads[0].points = {{0, 0}, {1000, 0}, {1000, 700}, {2000, 700}};
    frontier::ShipGoods(save, 0, 1, 0, 10);
    Run(world, save, 800);
    Check(save.stocks[1][0] == 110,
          "A cart follows bent polylines through exact corner waypoints");
    save = midway;
    world.chunks.erase({2, 0});
    Run(world, save, 600);
    Check(save.freight_carts[0].quantity == 10 && save.stocks[1][0] == 100 &&
              save.freight_carts[0].position.x < 1536,
          "The leading footprint stops before an unloaded road chunk");
    Terrain(world);
    Run(world, save, 600);
    Check(save.stocks[1][0] == 110,
          "Loading the next road chunk resumes the same delivery");
    save = midway;
    world.chunks.clear();
    Run(world, save, 50);
    Check(save.freight_carts[0].position.x ==
                  midway.freight_carts[0].position.x &&
              save.freight_carts[0].quantity == 10,
          "Unloaded terrain pauses physical freight rather than running "
          "background simulation");
    Terrain(world);
    world.chunks.at(frontier::ChunkAt(save.freight_carts[0].position))
        .enemies.push_back({900008, save.freight_carts[0].position,
                            save.freight_carts[0].position,
                            save.freight_carts[0].position});
    Run(world, save, 50);
    Check(
        save.freight_carts[0].position.x == midway.freight_carts[0].position.x,
        "A nearby threat pauses the transport");
    Terrain(world);
    save = ready;
    world.buildings = frontier::MakeBuildings();
    frontier::ShipGoods(save, 0, 1, 0, 10);
    Run(world, save, 700);
    Check(save.stocks[1][0] == 110,
          "Town connectors go around actual hall and house collision geometry");
    world.buildings.clear();

    save = midway;
    for (auto& tile :
         world.chunks.at(frontier::ChunkAt(save.freight_carts[0].position))
             .tiles) {
      tile.terrain = frontier::Terrain::kDeep;
    }
    Run(world, save, 30);
    Check(
        frontier::Length(save.freight_carts[0].position -
                         midway.freight_carts[0].position) > 100,
        "The cart traverses water only on the existing road bridge footprint");
    Terrain(world);
    save = midway;
    save.roads.clear();
    Run(world, save, 30);
    Check(
        save.freight_carts[0].position.x ==
                midway.freight_carts[0].position.x &&
            save.freight_carts[0].quantity == 10,
        "Missing roads suspend freight instead of inventing an overland route");
    save = ready;
    for (int y = -35; y <= 35; ++y) {
      for (int x = -20; x <= 55; ++x) {
        save.explored.insert({x, y});
      }
    }
    save.relations[2] = {50, frontier::Treaty::kPeace, true};
    save.roads = {
        {0,
         2,
         {frontier::Settlements()[0].pos, frontier::Settlements()[2].pos}},
        {2,
         1,
         {frontier::Settlements()[2].pos, frontier::Settlements()[1].pos}}};
    Check(frontier::ShipGoods(save, 0, 1, 0, 10).ok,
          "Existing roads can connect owned endpoints through a peaceful "
          "foreign transit town");
    save.relations[2].treaty = frontier::Treaty::kSuspended;
    Run(world, save, 30);
    Check(frontier::Length(save.freight_carts[0].position -
                           frontier::FreightDepot(0)) == 0 &&
              save.freight_carts[0].quantity == 10,
          "A restricted transit town suspends the entire selected route");
    save = ready;
    save.explored.clear();
    Check(frontier::ShipGoods(save, 0, 1, 0, 5).ok && save.stocks[0][0] == 75,
          "A working road does not require survey history");
    save = midway;
    auto json = frontier::WriteNation(save);
    json["freight_carts"][0]["route"][3]["position"] = {90000, 90000};
    auto bad = save;
    bad.freight_carts.clear();
    bad.production.clear();
    bad.plots.clear();
    bad.city_tasks.clear();
    bad.shipments.clear();
    bad.travelers.clear();
    bool rejected = false;
    try {
      frontier::ReadNation(json, bad);
    } catch (const std::exception&) {
      rejected = true;
    }
    Check(rejected, "Corrupt persisted off-road freight is rejected");
    frontier::WriteSave(path, ready);
    auto legacy = nlohmann::json::parse(std::ifstream(path));
    legacy["version"] = 12;
    legacy["nation"].erase("freight_carts");
    uint64_t shipment_id = legacy["nation"]["next_entity"].get<uint64_t>();
    legacy["nation"]["next_entity"] = shipment_id + 1;
    legacy["stocks"][0][0] = 75;
    legacy["nation"]["shipments"].push_back({{"id", shipment_id},
                                             {"from", 0},
                                             {"to", 1},
                                             {"good", 0},
                                             {"quantity", 5},
                                             {"due", ready.game_time + 37}});
    {
      std::ofstream output(path);
      output << legacy;
    }
    frontier::testing::ExpectObsoleteSaveRejected(path);
    std::filesystem::remove_all(directory);
    std::cout << "physical road freight, cargo conservation, route access and "
                 "migration passed\n";
  } catch (const std::exception& error) {
    std::filesystem::remove_all(directory);
    std::cerr << error.what() << '\n';
    return 1;
  }
}
