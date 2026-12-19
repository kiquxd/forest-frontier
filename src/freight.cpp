#include "freight.hpp"

#include <algorithm>
#include <cmath>
#include <queue>
#include <tuple>
#include <utility>
#include <vector>

#include "adventure.hpp"
#include "conditions.hpp"
#include "exchange.hpp"
#include "geometry.hpp"
#include "nation.hpp"
#include "progress.hpp"
#include "settlement_system.hpp"

namespace frontier {
namespace {
constexpr float kCartRadius = 12;
constexpr float kCartSpeed = 95;
constexpr float kRoadSample = 24;

bool OnRoad(const Road& road, Vec position, float width = 2) {
  for (size_t i = 1; i < road.points.size(); ++i) {
    if (SegmentDistance(position, road.points[i - 1], road.points[i]) <=
        width) {
      return true;
    }
  }
  return false;
}
bool InConnector(const Save& save, int city, Vec position) {
  return FreightCityAccess(save, city) &&
         Length(position - Settlements()[city].pos) <=
             CityRadius(save, city) + 50;
}
bool LocalAccess(const Save& save, Vec point) {
  int city = SurfaceCityAt(save, point);
  return (city < 0 || FreightCityAccess(save, city)) &&
         ExploredAt(save.explored, point);
}
bool LoadedAt(const World& world, Vec point) {
  for (float x : {-kCartRadius, kCartRadius}) {
    for (float y : {-kCartRadius, kCartRadius}) {
      if (!world.chunks.contains(ChunkAt(point + Vec{x, y}))) {
        return false;
      }
    }
  }
  return true;
}
bool Danger(const World& world, const Save& save, Vec position) {
  for (const auto& [coord, chunk] : world.chunks) {
    for (const auto& enemy : chunk.enemies) {
      if (world.ActiveAt(enemy.pos) && !save.defeated.contains(enemy.id) &&
          (!enemy.kind ||
           save.relations.at(enemy.city).treaty == Treaty::kWar) &&
          Length(enemy.pos - position) < 200) {
        return true;
      }
    }
  }
  return false;
}
std::vector<Vec> RoadSamples(const Road& road, bool reverse) {
  std::vector<Vec> samples;
  if (road.points.size() < 2) {
    return samples;
  }
  samples.push_back(road.points.front());
  for (size_t i = 1; i < road.points.size(); ++i) {
    Vec start = road.points[i - 1];
    Vec delta = road.points[i] - start;
    int steps =
        std::max(1, static_cast<int>(std::ceil(Length(delta) / kRoadSample)));
    for (int step = 1; step <= steps; ++step) {
      samples.push_back(start + delta * (static_cast<float>(step) / steps));
    }
  }
  if (reverse) {
    std::reverse(samples.begin(), samples.end());
  }
  return samples;
}
bool RoadAccess(const Save& save, const Road& road) {
  if (!FreightCityAccess(save, road.from) ||
      !FreightCityAccess(save, road.to)) {
    return false;
  }
  // A plotted road can also cross a third town between its graph endpoints.
  for (auto point : RoadSamples(road, false)) {
    if (!LocalAccess(save, point)) {
      return false;
    }
  }
  return true;
}
void Pause(FreightCart& cart, const std::string& status) {
  cart.status = status;
  cart.local_route.clear();
  cart.retry = 1;
}
bool PlanConnector(World& world, const Save& save, FreightCart& cart,
                   const FreightWaypoint& target) {
  auto route = world.Path(cart.position, target.position, save, true);
  if (route.empty() && Length(cart.position - target.position) > kTileSize) {
    return false;
  }
  for (auto point : route) {
    if (!InConnector(save, target.city, point) || !LocalAccess(save, point)) {
      return false;
    }
  }
  // The bounded local planner may return a partial route for a long connector.
  if (Length(cart.position - target.position) <= kTileSize ||
      (!route.empty() && Length(route.back() - target.position) <= 35)) {
    route.push_back(target.position);
  }
  cart.local_route = std::move(route);
  return !cart.local_route.empty();
}
bool MoveCart(World& world, const Save& save, FreightCart& cart,
              const FreightWaypoint& target, float dt) {
  if (Length(cart.position - target.position) < .1f) {
    return true;
  }
  Vec goal = target.position;
  if (target.city >= 0) {
    if (cart.local_route.empty() && !PlanConnector(world, save, cart, target)) {
      Pause(cart, "Town connector blocked; cargo retained");
      return false;
    }
    while (!cart.local_route.empty() &&
           Length(cart.local_route.front() - cart.position) < .1f) {
      cart.local_route.erase(cart.local_route.begin());
    }
    if (cart.local_route.empty()) {
      return Length(cart.position - target.position) < .1f;
    }
    goal = cart.local_route.front();
  }
  Vec delta = goal - cart.position;
  float distance = std::min(Length(delta), kCartSpeed * dt);
  Vec direction = Normalized(delta);
  int steps = std::max(1, static_cast<int>(std::ceil(distance / 3)));
  Vec point = cart.position;
  for (int i = 0; i < steps; ++i) {
    Vec next = point + direction * (distance / steps);
    if (!LoadedAt(world, next)) {
      Pause(cart, "Waiting for loaded road terrain");
      return false;
    }
    FreightWaypoint step{next, target.road, target.city};
    if (!FreightSegmentValid(save, point, step) || !LocalAccess(save, next)) {
      Pause(cart, "Route access suspended; cargo retained");
      return false;
    }
    if (Danger(world, save, next)) {
      Pause(cart, "Danger ahead; freight paused");
      return false;
    }
    auto terrain = TerrainAt(next, save.seed);
    const bool water =
        terrain == Terrain::kShallow || terrain == Terrain::kDeep;
    if ((water && !BridgeAt(save, next, kCartRadius)) ||
        !world.Clear(next, save, kCartRadius, false, true)) {
      Pause(cart, "Road obstructed; cargo retained");
      return false;
    }
    point = next;
  }
  cart.facing = Length(delta) > .001f ? direction : cart.facing;
  cart.position = point;
  return Length(cart.position - target.position) < .1f;
}
void UnloadCart(Save& save, FreightCart& cart) {
  int& stock = cart.product.empty() ? save.stocks[cart.to][cart.good]
                                    : save.city_products[cart.to][cart.product];
  if (cart.charter) {
    if (stock > 1000000 - cart.quantity ||
        save.treasury[cart.from] > 10000000 - cart.payment) {
      Pause(cart, "Waiting for warehouse or treasury space");
      return;
    }
    save.treasury[cart.from] += cart.payment;
    RecordHistory(save, "merchant",
                  "Received " + std::to_string(cart.payment) + " coins from " +
                      Settlements()[cart.to].name + " on delivery",
                  cart.from, -1, save.owners[cart.to], 0, cart.payment,
                  cart.to);
    cart.payment = 0;
  }
  const int moved = std::min(cart.quantity, 1000000 - stock);
  stock += moved;
  cart.quantity -= moved;
  if (cart.product.empty() && OwnsCity(save, cart.to)) {
    save.known_goods[cart.good] = true;
  }
  if (cart.quantity) {
    Pause(cart, "Destination warehouse full; cargo retained");
    return;
  }
  cart.city = cart.to;
  cart.product.clear();
  cart.route.clear();
  cart.local_route.clear();
  cart.waypoint = 0;
  cart.returning = false;
  cart.status = "Ready";
  cart.next_update = -1;
  RecordHistory(save, "freight", "Freight cart unloaded at warehouse",
                cart.city, -1, save.owners[cart.from], 0, moved, cart.from);
}
}  // namespace

Vec FreightDepot(int city) {
  return Settlements()[city].pos + Vec{55, 55};
}
bool FreightCityAccess(const Save& save, int city) {
  return city >= 0 && city < static_cast<int>(save.stocks.size()) &&
         save.relations[city].treaty != Treaty::kWar &&
         (OwnsCity(save, city) || save.relations[city].opinion >= 0);
}
bool FreightSegmentValid(const Save& save, Vec start,
                         const FreightWaypoint& end, bool geometry_only) {
  if (end.city >= 0) {
    return end.road == -1 && end.city < static_cast<int>(save.stocks.size()) &&
           (geometry_only || FreightCityAccess(save, end.city)) &&
           Length(start - Settlements()[end.city].pos) <=
               CityRadius(save, end.city) + 50 &&
           Length(end.position - Settlements()[end.city].pos) <=
               CityRadius(save, end.city) + 50;
  }
  if (end.road < 0 || end.road >= static_cast<int>(save.roads.size()) ||
      Length(end.position - start) > kRoadSample + 8) {
    return false;
  }
  const auto& road = save.roads[end.road];
  if (!geometry_only && (!FreightCityAccess(save, road.from) ||
                         !FreightCityAccess(save, road.to))) {
    return false;
  }
  int steps = std::max(
      1, static_cast<int>(std::ceil(Length(end.position - start) / 6)));
  for (int i = 0; i <= steps; ++i) {
    Vec point =
        start + (end.position - start) * (static_cast<float>(i) / steps);
    if (!OnRoad(road, point) || (!geometry_only && !LocalAccess(save, point))) {
      return false;
    }
  }
  return true;
}
static std::vector<FreightWaypoint> RoadRoute(const Save& save, int from,
                                              int to) {
  if (from == to || !FreightCityAccess(save, from) ||
      !FreightCityAccess(save, to)) {
    return {};
  }
  const int count = static_cast<int>(save.stocks.size());
  std::vector<int> parent(count, -1), via(count, -1);
  std::queue<int> queue;
  parent[from] = from;
  queue.push(from);
  while (!queue.empty() && parent[to] < 0) {
    int city = queue.front();
    queue.pop();
    for (int i = 0; i < static_cast<int>(save.roads.size()); ++i) {
      const auto& road = save.roads[i];
      int next = road.from == city ? road.to : road.to == city ? road.from : -1;
      if (next >= 0 && parent[next] < 0 && RoadAccess(save, road)) {
        parent[next] = city;
        via[next] = i;
        queue.push(next);
      }
    }
  }
  if (parent[to] < 0) {
    return {};
  }
  std::vector<int> cities;
  for (int city = to; city != from; city = parent[city]) {
    cities.push_back(city);
  }
  std::reverse(cities.begin(), cities.end());
  std::vector<FreightWaypoint> route{{FreightDepot(from), -1, from}};
  for (int city : cities) {
    int previous = parent[city];
    int index = via[city];
    auto points =
        RoadSamples(save.roads[index], save.roads[index].from != previous);
    size_t begin = 0, end = points.size();
    while (begin < end && Length(points[begin] - Settlements()[previous].pos) <=
                              CityRadius(save, previous)) {
      ++begin;
    }
    while (end > begin && Length(points[end - 1] - Settlements()[city].pos) <=
                              CityRadius(save, city)) {
      --end;
    }
    if (begin >= end) {
      return {};
    }
    // Town-centre road endpoints overlap halls. Connect to the first road
    // point outside town using local collision-aware routing instead.
    route.push_back({points[begin], -1, previous});
    for (size_t i = begin + 1; i < end; ++i) {
      route.push_back({points[i], index, -1});
    }
    if (route.size() > kMaxFreightWaypoints - 1) {
      return {};
    }
  }
  route.push_back({FreightDepot(to), -1, to});
  return route;
}
std::vector<FreightWaypoint> PlanRoadFreight(const Save& save, int from,
                                             int to) {
  if (!OwnsCity(save, from) || !OwnsCity(save, to)) {
    return {};
  }
  return RoadRoute(save, from, to);
}
namespace {
int Copies(const Save& save, int city, const std::string& product) {
  const auto& store = save.city_products.at(city);
  const auto it = store.find(product);
  return it == store.end() ? 0 : it->second;
}
Action Charter(Save& save, int from, int to, int good, int quantity,
               int payment, const std::string& product) {
  if (!save.nation || save.turn_steps || !FreightCityAccess(save, from) ||
      !FreightCityAccess(save, to) || from == to ||
      !save.relations[from].discovered || !save.relations[to].discovered ||
      good < 0 || good >= kGoodTypes || quantity < 1 || quantity > 10 ||
      payment <= 0 || payment > 1000000 || save.freight_carts.size() >= 64 ||
      (product.empty() ? save.stocks[from][good]
                       : Copies(save, from, product)) < quantity ||
      save.treasury[from] > 10000000 - payment) {
    return {false,
            "Merchant needs available goods, access and a free wagon slot"};
  }
  const bool player = OwnsCity(save, to);
  int& funds = player ? save.coins : save.treasury[to];
  if (funds - payment < (player ? 0 : 40)) {
    return {false, "Buyer reserve protected"};
  }
  auto route = RoadRoute(save, from, to);
  if (route.empty()) {
    return {false, "Build and explore a peaceful road to the supplier"};
  }
  FreightCart cart;
  cart.id = save.next_entity++;
  cart.city = cart.from = from;
  cart.to = to;
  cart.position = cart.previous = FreightDepot(from);
  cart.good = good;
  cart.product = product;
  cart.quantity = quantity;
  cart.payment = payment;
  cart.charter = true;
  cart.route = std::move(route);
  cart.waypoint = 1;
  cart.status = "Chartered; payment reserved";
  funds -= payment;
  if (product.empty()) {
    save.stocks[from][good] -= quantity;
  } else {
    save.city_products[from].at(product) -= quantity;
  }
  save.freight_carts.push_back(std::move(cart));
  RecordHistory(
      save, "merchant",
      "Shipped " + std::to_string(quantity) + " " +
          (product.empty()           ? GoodName(good)
           : ScrapGood(product) >= 0 ? std::string(GoodName(good)) + " scrap"
                                     : Specialty(product)->name) +
          " for " + std::to_string(payment) + " coins",
      from, -1, save.owners[to], 0, quantity, to);
  return {true, "Chartered wagon dispatched; payment held until arrival"};
}
}  // namespace
bool MerchantRouteOpen(const Save& save, int from, int to) {
  return !RoadRoute(save, from, to).empty();
}
Action HireMerchant(Save& save, int from, int to, int good, int quantity,
                    int payment) {
  if (OwnsCity(save, from)) {
    return {false, "Choose an independent supplier"};
  }
  return Charter(save, from, to, good, quantity, payment, {});
}
int SpecialtyPrice(const Save& save, int market, const std::string& product,
                   bool buy) {
  const auto* item = Specialty(product);
  if (!item || !save.nation || !FreightCityAccess(save, market) ||
      OwnsCity(save, market) || !save.relations[market].discovered) {
    return 0;
  }
  const int stock = Copies(save, market, product);
  int supply = stock;
  for (const auto& cart : save.freight_carts) {
    if (cart.to == market && cart.product == product) {
      supply += cart.quantity;
    }
  }
  const int origin = TownType(item->origin);
  const bool local = Settlements()[market].type == origin;
  const auto season =
      Hash(save.seed + market * 7919 + origin * 353 + save.turn / 12);
  const int demand = local ? 1 : 1 + static_cast<int>(season % 3);
  const int base = 12 + 8 * RecipeRarity(*item);
  // The spread covers the price change caused by moving one copy.
  const int value = base + static_cast<int>((season >> 8) % 9) +
                    4 * (demand - std::min(supply, 4));
  if (buy) {
    return stock > 0 ? value + 6 : 0;
  }
  return supply < demand && save.treasury[market] >= 40 + value ? value : 0;
}
namespace {
int RoadFee(const Save& save, int from, int to) {
  const auto route = RoadRoute(save, from, to);
  if (route.empty()) {
    return 0;
  }
  float length = 0;
  for (size_t i = 1; i < route.size(); ++i) {
    length += Length(route[i].position - route[i - 1].position);
  }
  return std::max(1, static_cast<int>(std::ceil(length / 3000.f)));
}
int OnWay(const Save& save, int city, int good,
          const std::string& product = {}) {
  int count = 0;
  for (const auto& cart : save.freight_carts) {
    if (cart.to != city || cart.product != product) {
      continue;
    }
    if (!product.empty() || cart.good == good ||
        ((good == 2 || good == 4) && (cart.good == 2 || cart.good == 4))) {
      count += cart.quantity;
    }
  }
  return count;
}
// Protect several days of actual household consumption before offering stock.
int Cover(const Save& save, int city, int good, int workers) {
  const auto& office = save.cabinets[city];
  if (good == 2 || good == 4) {
    return std::max({12, workers * office.reserve,
                     office.rules.targets[2] + office.rules.targets[4]});
  }
  const int daily = good == 0 ? 1 + std::max(0, workers - 4) / 3 : 1;
  return std::max(4 * daily, office.rules.targets[good]);
}
int InventoryAt(const Save& save, int city, int good) {
  const auto& stock = save.stocks[city];
  return good == 2 || good == 4 ? stock[2] + stock[4] : stock[good];
}
int MarketBudget(const Save& save, int city) {
  if (OwnsCity(save, city)) {
    return save.coins;
  }
  const auto& account = save.exchange.accounts[city];
  const auto& office = save.cabinets[city];
  const int reserve = office.objective == "Timber investment" ? 70 : 40;
  return save.treasury[city] -
         std::max(reserve,
                  BuildingCost(save, city) +
                      std::min(account.loan.balance, account.loan.installment));
}
std::vector<MarketLot> QuoteLots(const Save& save, int from, int to,
                                 int sellers, int buyers) {
  std::vector<MarketLot> lots;
  const bool player_buy = OwnsCity(save, to);
  const bool player_sell = OwnsCity(save, from);
  if ((player_sell && player_buy) || !save.relations[from].discovered ||
      !save.relations[to].discovered ||
      (!player_buy && !player_sell &&
       (save.city_opinions[to][from] < 0 ||
        save.city_opinions[from][to] < 0)) ||
      !save.cabinets[from].allow_exports || save.freight_carts.size() >= 64) {
    return lots;
  }
  const int budget = MarketBudget(save, to);
  if (budget <= 0) {
    return lots;
  }
  int fee = -1;
  auto connected = [&] {
    if (fee < 0) {
      fee = RoadFee(save, from, to);
    }
    return fee > 0 && budget > fee;
  };
  for (int good : {2, 4, 0, 3}) {
    if (save.cabinets[from].protected_good == good) {
      continue;
    }
    const int inbound = OnWay(save, to, good);
    const int target = Cover(save, to, good, buyers);
    const int need = target - InventoryAt(save, to, good) - inbound;
    const int surplus =
        InventoryAt(save, from, good) - Cover(save, from, good, sellers);
    const int available =
        save.stocks[from][good] - save.cabinets[from].rules.targets[good];
    if (need <= 0 || surplus <= 0 || available <= 0) {
      continue;
    }
    const int ask = MarketPrice(save, from, good, true);
    const int bid =
        MarketPrice(save, to, good, false) + (2 * need >= target ? 1 : 0);
    if (bid <= ask || !connected()) {
      continue;
    }
    const int spending = !player_buy && (good == 0 || good == 3)
                             ? std::min(budget, save.treasury[to] - 70)
                             : budget;
    // Split the surplus after freight, rounding the odd coin to the buyer.
    // A smaller load can fit even when the full quoted lot is unaffordable.
    for (int quantity = std::min({10, need, surplus, available}); quantity > 0;
         --quantity) {
      const int margin = (bid - ask) * quantity - fee;
      if (margin < 0) {
        break;
      }
      const int payment = ask * quantity + margin / 2;
      if (payment + fee > spending) {
        continue;
      }
      lots.push_back(
          {from, to, good, {}, quantity, payment, fee, need, inbound, margin});
      break;
    }
  }
  // Buy only enough to finish one batch. Scrap is useful only with an
  // attending smith, and its landed cost must beat usable replacement stock.
  for (int good : kSalvageGoods) {
    const auto key = ScrapKey(good);
    const int available = Copies(save, from, key);
    if (!available || save.stocks[to][good] + OnWay(save, to, good) >= 4) {
      continue;
    }
    const int batch = RecyclingBatch(save, to);
    const int inbound = OnWay(save, to, good, key);
    const int need = batch - Copies(save, to, key) - inbound;
    if (need <= 0 || available < need || !connected()) {
      continue;
    }
    const int payment = need * (available >= 2 * batch ? 1 : 2);
    const int margin = MarketPrice(save, to, good, true) * (batch - 1) -
                       payment - fee - 2 * MarketPrice(save, to, 0, true);
    if (margin < 0 || budget < payment + fee ||
        (!player_buy &&
         save.treasury[to] - payment - fee < 70 + 3 * BuildingCost(save, to))) {
      continue;
    }
    lots.push_back(
        {from, to, good, key, need, payment, fee, need, inbound, margin});
  }
  // Independent collectors compete only for surplus native work. Keep one
  // local copy and never resell an import as the town's own production.
  // Collectors must be earning a surplus or hold more than founding cash.
  // After paying, retain the investment threshold and three upkeep bills.
  const auto& last = save.exchange.accounts[to].latest;
  if (!player_buy && !player_sell && save.turn % 12 == 0 &&
      (last.sales > last.running + last.billed || save.treasury[to] > 150) &&
      InventoryAt(save, to, 2) >= Cover(save, to, 2, buyers)) {
    const auto& type = GetContent().towns[Settlements()[from].type];
    const auto product = "specialty:" + type.id;
    if (Copies(save, from, product) > 1 &&
        Settlements()[from].type != Settlements()[to].type) {
      const int ask = SpecialtyPrice(save, from, product, true);
      const int bid = SpecialtyPrice(save, to, product, false);
      if (bid <= ask || !connected()) {
        return lots;
      }
      const int margin = bid - ask - fee;
      if (ask > 0 && margin >= 0 && budget >= bid + BuildingCost(save, to) &&
          save.treasury[to] - ask - margin / 2 - fee >=
              70 + 3 * BuildingCost(save, to)) {
        lots.push_back({from, to, 0, product, 1, ask + margin / 2, fee, 1,
                        OnWay(save, to, 0, product), margin});
      }
    }
  }
  return lots;
}
Action ShipLot(Save& save, const MarketLot& lot) {
  auto result = Charter(save, lot.from, lot.to, lot.good, lot.quantity,
                        lot.payment, lot.product);
  if (result.ok) {
    int& funds = OwnsCity(save, lot.to) ? save.coins : save.treasury[lot.to];
    funds -= lot.freight;
    save.region_fund += lot.freight;
    RecordHistory(save, "market",
                  "Ordered from " + Settlements()[lot.from].name + ": " +
                      std::to_string(lot.payment) + " in escrow, " +
                      std::to_string(lot.freight) + " road fee",
                  lot.to, -1, save.owners[lot.from], 0,
                  -lot.payment - lot.freight, lot.from);
  }
  return result;
}
}  // namespace
std::vector<MarketLot> RoadMarket(const Save& save, int from, int to) {
  if (!save.strategy_mode || save.turn_steps || from == to ||
      !FreightCityAccess(save, from) || !FreightCityAccess(save, to)) {
    return {};
  }
  const auto natives = MakeNpcs();
  auto population = [&](int city) {
    return OwnsCity(save, city)
               ? CityPopulation(save, city)
               : PlanForeignEconomy(save, city, natives).workers;
  };
  return QuoteLots(save, from, to, population(from), population(to));
}
Action TradeLot(Save& save, const MarketLot& lot) {
  if (OwnsCity(save, lot.from) == OwnsCity(save, lot.to) ||
      !HasSkill(save, "trading") ||
      !MissingSkillPrerequisites(save, "trading").empty()) {
    return {false, "Choose one owned town and learn Trading"};
  }
  const auto quotes = RoadMarket(save, lot.from, lot.to);
  if (std::find(quotes.begin(), quotes.end(), lot) == quotes.end()) {
    return {false, "Market terms changed"};
  }
  auto result = ShipLot(save, lot);
  if (result.ok) {
    MarkTownOrder(save, OwnsCity(save, lot.from) ? lot.from : lot.to);
  }
  return result;
}
void MatchRoadMarket(Save& save) {
  if (!save.strategy_mode || save.turn_steps || !save.turn || save.turn % 4 ||
      save.roads.empty()) {
    return;
  }
  std::vector<int> cities;
  for (int i = 0; i < static_cast<int>(save.stocks.size()); ++i) {
    if (!OwnsCity(save, i) && save.relations[i].discovered &&
        FreightCityAccess(save, i) &&
        std::any_of(
            save.roads.begin(), save.roads.end(),
            [i](const auto& road) { return road.from == i || road.to == i; })) {
      cities.push_back(i);
    }
  }
  if (cities.size() < 2) {
    return;
  }
  const auto natives = MakeNpcs();
  std::vector<int> workers(save.stocks.size());
  for (int city : cities) {
    workers[city] = PlanForeignEconomy(save, city, natives).workers;
  }
  std::vector<MarketLot> offers;
  for (int buyer : cities) {
    for (int seller : cities) {
      if (buyer == seller) {
        continue;
      }
      const auto quotes =
          QuoteLots(save, seller, buyer, workers[seller], workers[buyer]);
      offers.insert(offers.end(), quotes.begin(), quotes.end());
    }
  }
  // Freeze independent valuations before matching. One new purchase and
  // one sale per town per clearing; commitments cannot spend future receipts.
  auto rank = [&](const MarketLot& lot) {
    const int priority = lot.product.starts_with("specialty:") ? 0
                         : (lot.good == 2 || lot.good == 4)    ? 2
                                                               : 1;
    return std::tuple(priority, lot.margin, lot.need,
                      save.city_opinions[lot.to][lot.from],
                      Hash(save.seed + save.turn + lot.from * 7919 +
                           lot.to * 353 + lot.good));
  };
  std::stable_sort(
      offers.begin(), offers.end(),
      [&](const auto& a, const auto& b) { return rank(a) > rank(b); });
  std::vector<bool> bought(workers.size()), sold(workers.size());
  for (const auto& lot : offers) {
    if (!sold[lot.from] && !bought[lot.to] && ShipLot(save, lot).ok) {
      sold[lot.from] = true;
      bought[lot.to] = true;
    }
  }
}
int MigrationCandidate(const Save& save, int city) {
  if (!save.strategy_mode || OwnsCity(save, city) ||
      !FreightCityAccess(save, city) || !save.relations[city].discovered ||
      save.turn < 2 * kMaintenancePeriod) {
    return -1;
  }
  const auto& a = save.exchange.accounts[city];
  if (a.latest.upkeep >= a.latest.billed || a.prior.upkeep >= a.prior.billed ||
      save.treasury[city] >= BuildingCost(save, city)) {
    return -1;
  }
  const int home = save.home_city;
  const auto pending =
      std::count_if(save.freight_carts.begin(), save.freight_carts.end(),
                    [home](const auto& cart) {
                      return cart.passenger >= 0 && cart.to == home;
                    });
  if (!OwnsCity(save, home) ||
      CityPopulation(save, home) + pending >= save.housing[home] ||
      save.stocks[home][2] < 5 * (pending + 1) ||
      !MerchantRouteOpen(save, city, home)) {
    return -1;
  }
  int candidate = -1;
  int residents = 0;
  for (const auto& person : MakeNpcs()) {
    if (person.settlement != city || person.origin_city >= 0 || person.ruler ||
        GetCitizen(save, person.id) || !ResidentActive(save, person.id)) {
      continue;
    }
    ++residents;
    if (std::none_of(
            save.local_artisans.begin(), save.local_artisans.end(),
            [&](const auto& master) { return master.npc == person.id; })) {
      candidate = person.id;
    }
  }
  return residents > 2 ? candidate : -1;
}
Action SponsorMigration(Save& save, int city, int npc) {
  constexpr int kFare = 5;
  if (save.turn_steps || npc < 0 || MigrationCandidate(save, city) != npc ||
      save.freight_carts.size() >= 64 || save.coins < kFare) {
    return {false,
            "Need an open route, a free wagon slot, housing, 5 berries and 5 "
            "state coins"};
  }
  FreightCart cart;
  cart.id = save.next_entity++;
  cart.from = cart.city = city;
  cart.to = save.home_city;
  cart.charter = true;
  cart.passenger = npc;
  cart.position = cart.previous = FreightDepot(city);
  cart.route = RoadRoute(save, city, cart.to);
  cart.waypoint = 1;
  cart.status = "Passenger charter";
  save.coins -= kFare;
  save.region_fund += kFare;
  save.freight_carts.push_back(std::move(cart));
  RecordHistory(save, "migration",
                "Departed for " + Settlements()[save.home_city].name, city, npc,
                0, 0, -kFare, save.home_city);
  return {true, "Passenger departed for the capital"};
}
// Scheduler entries hold pointers into the resident roster. Admit arrivals
// only at the turn boundary, never from a cart callback.
void ReceiveMigrants(Save& save) {
  if (save.turn_steps) {
    return;
  }
  for (auto& cart : save.freight_carts) {
    if (cart.passenger < 0 || cart.route.empty() ||
        cart.waypoint != cart.route.size() ||
        Length(cart.position - FreightDepot(cart.to)) > 8) {
      continue;
    }
    if (!OwnsCity(save, cart.to) ||
        CityPopulation(save, cart.to) >= save.housing[cart.to] ||
        save.stocks[cart.to][2] < 5) {
      cart.status = "Waiting for housing and 5 berries";
      continue;
    }
    Citizen resident;
    resident.npc = cart.passenger;
    resident.city = cart.to;
    resident.origin = cart.from;
    resident.position = cart.position;
    resident.outfit = "traveler";
    resident.clothes["traveler"] = 1;
    ++save.outfit_copies["traveler"];
    save.stocks[cart.to][2] -= 5;
    save.citizens.push_back(std::move(resident));
    RecordHistory(save, "migration",
                  "Settled from " + Settlements()[cart.from].name, cart.to,
                  cart.passenger, -1, 0, 0, cart.from);
    cart.passenger = -1;
    cart.route.clear();
    cart.waypoint = 0;
    cart.city = cart.to;
  }
}
Action TradeSpecialty(Save& save, int home, int market,
                      const std::string& product, bool buy) {
  if (!OwnsCity(save, home) || !HasSkill(save, "trading") ||
      !MissingSkillPrerequisites(save, "trading").empty()) {
    return {false, "Choose an owned warehouse and learn Trading"};
  }
  const int price = SpecialtyPrice(save, market, product, buy);
  if (!price) {
    return {false, "No current offer for this piece"};
  }
  const auto result = Charter(save, buy ? market : home, buy ? home : market, 0,
                              1, price, product);
  if (result.ok) {
    MarkTownOrder(save, home);
  }
  return result;
}
Action BuildFreightCart(Save& save, int city) {
  if (!save.nation || !OwnsCity(save, city) ||
      !HasSkill(save, "construction") ||
      !MissingSkillPrerequisites(save, "construction").empty()) {
    return {false,
            "Build a cart in your town after learning the full Construction "
            "branch"};
  }
  if (save.freight_carts.size() >= 64 || save.stocks[city][0] < 20 ||
      save.stocks[city][1] < 5 || save.stocks[city][5] < 4) {
    return {false,
            "Cart costs city wood 20, stone 5, leather 4; maximum 64 carts"};
  }
  FreightCart cart;
  cart.id = save.next_entity;
  cart.city = cart.from = cart.to = city;
  cart.position = cart.previous = FreightDepot(city);
  save.freight_carts.push_back(cart);
  ++save.next_entity;
  save.stocks[city][0] -= 20;
  save.stocks[city][1] -= 5;
  save.stocks[city][5] -= 4;
  RecordHistory(save, "freight", "Built a road freight cart", city);
  return {true, "Freight cart ready; capacity 40 goods"};
}
bool IsFreightProduct(const std::string& product) {
  if (ScrapGood(product) >= 0) {
    return true;
  }
  if (product == "outfit:traveler") {
    return true;
  }
  return std::any_of(
      Recipes().begin(), Recipes().end(), [&](const auto& recipe) {
        return product != "steel" &&
               product == (recipe.result == "armor" ? "outfit:leather_armor"
                                                    : recipe.result);
      });
}
namespace {
Action DispatchCargo(Save& save, int from, int to, int good, int quantity,
                     const std::string& product) {
  if (good < 0 || good >= kGoodTypes || quantity < 1 ||
      quantity > kFreightCapacity) {
    return {false, "Choose 1–40 goods for one cart"};
  }
  auto route = PlanRoadFreight(save, from, to);
  if (route.empty()) {
    return {false,
            "Freight needs owned endpoints and an explored peaceful built-road "
            "route"};
  }
  auto cart = std::find_if(save.freight_carts.begin(), save.freight_carts.end(),
                           [&](const auto& c) {
                             return !c.charter && c.city == from &&
                                    c.route.empty() && c.quantity == 0;
                           });
  const auto stock = save.city_products[from].find(product);
  const int available = product.empty() ? save.stocks[from][good]
                        : stock == save.city_products[from].end()
                            ? 0
                            : stock->second;
  if (cart == save.freight_carts.end() || available < quantity) {
    return {false, "Source town needs a ready cart and sufficient goods"};
  }
  route.front().position = cart->position;
  cart->route = std::move(route);
  cart->from = from;
  cart->to = to;
  cart->good = good;
  cart->product = product;
  cart->quantity = quantity;
  cart->returning = false;
  cart->waypoint = 1;
  cart->local_route.clear();
  cart->retry = 0;
  cart->next_update = -1;
  cart->status = "Loaded; departing";
  if (product.empty()) {
    save.stocks[from][good] -= quantity;
  } else {
    save.city_products[from][product] -= quantity;
  }
  RecordHistory(save, "freight",
                "Dispatched " + std::to_string(quantity) + " " +
                    (product.empty() ? GoodName(good) : product),
                from, -1, save.owners[to], 0, quantity, to);
  return {true,
          "Loaded a freight cart; cargo arrives only after physical delivery"};
}
}  // namespace
Action DispatchFreight(Save& save, int from, int to, int good, int quantity) {
  return DispatchCargo(save, from, to, good, quantity, "");
}
Action DispatchProduct(Save& save, int from, int to, const std::string& product,
                       int quantity) {
  if (!IsFreightProduct(product)) {
    return {false, "Choose a known warehouse product"};
  }
  return DispatchCargo(save, from, to, 0, quantity, product);
}
Action ReturnFreight(Save& save, uint64_t id) {
  auto cart = std::find_if(save.freight_carts.begin(), save.freight_carts.end(),
                           [&](const auto& c) { return c.id == id; });
  if (cart == save.freight_carts.end() || cart->route.empty() ||
      cart->returning || cart->charter || !OwnsCity(save, cart->from)) {
    return {false, "Choose an outbound cart with an owned source town"};
  }
  std::vector<FreightWaypoint> route{{cart->position, -1, -1}};
  // Each reversed segment inherits the original segment's access mode.
  size_t next = std::min(cart->waypoint, cart->route.size() - 1);
  for (size_t i = next; i > 0; --i) {
    auto point = cart->route[i - 1];
    point.road = cart->route[i].road;
    point.city = cart->route[i].city;
    route.push_back(point);
  }
  cart->route = std::move(route);
  cart->to = cart->from;
  cart->waypoint = 1;
  cart->returning = true;
  cart->local_route.clear();
  cart->retry = 0;
  cart->next_update = -1;
  cart->status = "Returning with remaining cargo";
  return {true, "Cart returning along its travelled route; no remote refund"};
}
void TickFreightCart(World& world, Save& save, FreightCart& cart, float dt) {
  if (!save.nation || !std::isfinite(dt) || dt <= 0) {
    return;
  }
  dt = std::min(dt, .25f);
  cart.previous = cart.position;
  if (cart.route.empty()) {
    return;
  }
  if (Interrupted(save, cart.from, Hazard::kFlood) ||
      Interrupted(save, cart.to, Hazard::kFlood)) {
    cart.status = "Flood · delivery delayed, cargo retained";
    return;
  }
  cart.retry = std::max(0.f, cart.retry - dt);
  if (cart.retry > 0) {
    return;
  }
  if ((!cart.charter && !OwnsCity(save, cart.to)) ||
      !FreightCityAccess(save, cart.from) ||
      !FreightCityAccess(save, cart.to)) {
    Pause(cart, "Endpoint access suspended; cargo retained");
    return;
  }
  bool access = true;
  for (size_t i = 1; i < cart.route.size(); ++i) {
    const auto& point = cart.route[i];
    if (point.city >= 0
            ? !FreightCityAccess(save, point.city)
            : point.road < 0 ||
                  point.road >= static_cast<int>(save.roads.size()) ||
                  !FreightCityAccess(save, save.roads[point.road].from) ||
                  !FreightCityAccess(save, save.roads[point.road].to)) {
      access = false;
      break;
    }
  }
  if (!access) {
    Pause(cart, "Hostile or missing transit route; cargo retained");
    return;
  }
  if (!world.chunks.contains(ChunkAt(cart.position))) {
    Pause(cart, "Waiting for loaded road terrain");
    return;
  }
  if (Danger(world, save, cart.position)) {
    Pause(cart, "Danger nearby; freight paused");
    return;
  }
  if (cart.waypoint >= cart.route.size()) {
    if (cart.passenger >= 0) {
      return;
    }
    UnloadCart(save, cart);
    return;
  }
  cart.status =
      cart.returning ? "Returning on built roads" : "Travelling on built roads";
  if (MoveCart(world, save, cart, cart.route[cart.waypoint], dt)) {
    ++cart.waypoint;
    cart.local_route.clear();
  }
}
void TickFreight(World& world, Save& save, float dt) {
  for (auto& cart : save.freight_carts) {
    TickFreightCart(world, save, cart, dt);
  }
}
}  // namespace frontier
