#include "nation.hpp"

#include <algorithm>
#include <cmath>
#include <queue>
#include <stdexcept>
#include <unordered_set>
#include <utility>

#include "adventure.hpp"
#include "careers.hpp"
#include "conditions.hpp"
#include "construction.hpp"
#include "exchange.hpp"
#include "freight.hpp"
#include "ocean.hpp"
#include "politics.hpp"
#include "progress.hpp"
#include "resident_orders.hpp"
#include "search.hpp"
#include "settlement_system.hpp"
#include "vessels.hpp"

namespace frontier {
namespace {
bool ValidCity(const Save& save, int city) {
  return city >= 0 && city < static_cast<int>(save.stocks.size());
}
bool PeacefulCity(const Save& save, int city) {
  return ValidCity(save, city) && save.relations[city].treaty != Treaty::kWar &&
         (OwnsCity(save, city) || save.relations[city].opinion >= 0);
}
int RecipeIndex(const std::string& id) {
  for (int i = 0; i < static_cast<int>(Recipes().size()); ++i) {
    if (Recipes()[i].id == id) {
      return i;
    }
  }
  return -1;
}
bool ReachableFacility(const Save& save, int source, int city) {
  return PeacefulCity(save, source) && PeacefulCity(save, city) &&
         (source == city || ConnectedCities(save, source, city));
}
void LoadControlled(Save& save, Citizen& c) {
  save.controlled_npc = c.npc;
  save.player = c.position;
  save.inventory = c.cargo;
  save.inventory.weapons.clear();
  for (const auto& [id, count] : c.weapons) {
    if (count > 0) {
      save.inventory.weapons.insert(id);
    }
  }
  save.inventory.weapon_id = c.weapon;
  save.inventory.sword = !c.weapon.empty();
  save.outfit_id = c.outfit.empty() ? "traveler" : c.outfit;
  save.character_id = c.background;
  save.health = std::max(1, c.health);
  save.submerged = c.underwater;
  save.oxygen = c.air;
  save.sonar_ready = c.sonar_ready;
  save.hull = c.hull;
  save.vehicle = c.vehicle;
  save.vessels = c.vessels;
}
std::string CanonicalProduct(const std::string& result) {
  return result == "armor" ? "outfit:leather_armor" : result;
}
int Incoming(const Save& save, int city, int good) {
  int amount = IncomingImport(save, city, good);
  for (const auto& port : save.ports) {
    if (port.city == city && port.works.good == good) {
      if (port.works.trip == "fetch") {
        amount += port.works.stored;
      }
      if (port.works.trip == "receive") {
        amount += port.works.load;
      }
    }
    if (port.freight.rounds) {
      const auto& job = port.freight;
      if (port.cargo && port.good == good &&
          (job.returning ? job.terms.source : job.terms.buyer) == city) {
        amount += port.cargo;
      }
      continue;
    }
    const bool returning = port.phase == "return" || port.phase == "ashore" ||
                           port.phase == "recall";
    if (!port.works.to_store && !(returning && port.contract.pickup) &&
        port.good == good &&
        (returning ? port.city : port.destination) == city) {
      amount += port.cargo;
    }
  }
  for (const auto& shipment : save.shipments) {
    if (shipment.to == city && shipment.good == good) {
      amount += shipment.quantity;
    }
  }
  for (const auto& cart : save.freight_carts) {
    if (cart.quantity > 0 && cart.product.empty() && cart.to == city &&
        cart.good == good) {
      amount += cart.quantity;
    }
  }
  for (const auto& task : save.city_tasks) {
    if (!task.completed && task.kind == "trade" && task.city == city &&
        task.good == good) {
      amount += task.quantity;
    }
  }
  return amount;
}
void UnlockTaskReward(Save& save, const std::string& reward) {
  if (reward.starts_with("recipe:")) {
    save.known_recipes.insert(reward.substr(7));
  } else if (reward.starts_with("technology:")) {
    save.technologies.insert(reward.substr(11));
  }
}
}  // namespace

bool HasControlled(const Save& save) {
  const auto* c = GetCitizen(save, save.controlled_npc);
  return !save.nation || (c && c->state == "active" && OwnsCity(save, c->city));
}
int64_t MoneySupply(const Save& save) {
  int64_t total = save.coins + static_cast<int64_t>(save.region_fund);
  total += OutsideCash(save);
  for (const auto& port : save.ports) {
    total += port.contract.escrow;
    total += port.freight.escrow;
  }
  for (int coins : save.treasury) {
    total += coins;
  }
  for (const auto& task : save.city_tasks) {
    total += task.escrow;
  }
  for (const auto& job : save.production) {
    total += job.fee;
  }
  for (const auto& cart : save.freight_carts) {
    total += cart.payment;
  }
  return total;
}
std::string ResidentName(const Save& save, int npc) {
  for (const auto& t : save.travelers) {
    if (t.npc == npc) {
      return t.name;
    }
  }
  static uint64_t cached_seed = 0;
  static std::vector<Npc> people;
  if (people.empty() || cached_seed != save.seed) {
    people = MakeNpcs();
    cached_seed = save.seed;
  }
  return npc >= 0 && npc < static_cast<int>(people.size())
             ? people[npc].name
             : "Resident " + std::to_string(npc);
}
std::vector<int> FindResidents(const Save& save, const std::string& query) {
  std::vector<int> matches;
  for (const auto& resident : save.citizens) {
    if (!OwnsCity(save, resident.city)) {
      continue;
    }
    if (MatchesSearch(ResidentName(save, resident.npc) + " " +
                          Settlements()[resident.city].name + " " +
                          resident.job + " " + resident.state,
                      query)) {
      matches.push_back(resident.npc);
    }
  }
  return matches;
}
void StoreControlled(Save& save) {
  if (!save.nation) {
    return;
  }
  auto* c = GetCitizen(save, save.controlled_npc);
  if (!c || c->state != "active") {
    return;
  }
  c->position = save.player;
  c->cargo = save.inventory;
  c->weapon = save.inventory.weapon_id;
  c->outfit = save.outfit_id;
  c->background = save.character_id;
  c->health = save.health;
  c->underwater = save.submerged;
  c->air = save.oxygen;
  c->sonar_ready = save.sonar_ready;
  c->hull = save.hull;
  c->vehicle = save.vehicle;
  c->vessels = save.vessels;
}
void RefreshControlled(Save& save) {
  if (auto* resident = GetCitizen(save, save.controlled_npc);
      save.nation && resident && resident->state == "active") {
    LoadControlled(save, *resident);
  }
}
void InitializeNation(Save& save) {
  if (!save.campaign || save.nation) {
    return;
  }
  InitializeAdventure(save);
  save.state_trait = save.character_id;
  auto npcs = MakeNpcs();
  save.city_products.resize(Settlements().size());
  // A single inherited piece per town. Replenishment requires real crafting.
  for (size_t city = 0; city < Settlements().size(); ++city) {
    const auto& type = GetContent().towns[Settlements()[city].type];
    save.city_products[city]["specialty:" + type.id] = 1;
  }
  save.housing.resize(Settlements().size(), 8);
  save.city_morale.assign(Settlements().size(), 70);
  int first = -1;
  for (auto& c : save.citizens) {
    c.position = npcs[c.npc].pos;
    c.origin = c.city;
    c.practice["workbench"] = 0;
    c.background = "traveler";
    if (first < 0 && c.state == "active" && c.city == save.home_city) {
      first = c.npc;
    }
    if (!c.weapon.empty()) {
      c.weapons[c.weapon] = 1;
      c.cargo.weapons.insert(c.weapon);
      c.cargo.weapon_id = c.weapon;
    }
    if (!c.outfit.empty()) {
      c.clothes[c.outfit] = 1;
    } else if (c.state != "dead") {
      c.outfit = "traveler";
      c.clothes["traveler"] = 1;
      ++save.outfit_copies["traveler"];
    }
    save.housing[c.city] =
        std::max(save.housing[c.city], CityPopulation(save, c.city));
  }
  if (first < 0) {
    throw std::runtime_error("No living resident in the starting town");
  }
  auto* c = GetCitizen(save, first);
  // Starting loose goods belong to the town; gear follows the first resident.
  for (int g = 0; g < kGoodTypes; ++g) {
    int moved = std::min(GoodCount(save.inventory, g),
                         1000000 - save.stocks[save.home_city][g]);
    save.stocks[save.home_city][g] += moved;
    GoodCount(save.inventory, g) -= moved;
  }
  if (c->outfit == "traveler" && save.outfit_id == "traveler") {
    --save.outfit_copies["traveler"];  // Reuse the starting loadout copy.
  }
  c->cargo = save.inventory;
  c->position = save.player;
  c->health = save.health;
  c->background = save.character_id;
  c->outfit = save.outfit_id;
  c->clothes[c->outfit] = std::max(1, c->clothes[c->outfit]);
  c->weapon = save.inventory.weapon_id;
  c->vessels = save.vessels;
  c->underwater = save.submerged;
  c->air = save.oxygen;
  c->sonar_ready = save.sonar_ready;
  c->hull = save.hull;
  c->vehicle = save.vehicle;
  // Allocate starting gear copies once, including any personal spares.
  for (const auto& [id, total] : save.weapon_copies) {
    int assigned = 0;
    for (const auto& resident : save.citizens) {
      if (resident.npc != first && resident.state != "dead" &&
          resident.weapon == id) {
        ++assigned;
      }
    }
    if (total > assigned) {
      c->weapons[id] = total - assigned;
    }
  }
  for (const auto& [id, total] : save.outfit_copies) {
    int assigned = 0;
    for (const auto& resident : save.citizens) {
      if (resident.npc != first && resident.state != "dead" &&
          resident.outfit == id) {
        ++assigned;
      }
    }
    if (total > assigned) {
      c->clothes[id] = total - assigned;
    }
  }
  save.region_fund = 5000;
  int grant = std::min(100, std::max(0, save.treasury[save.home_city] - 40));
  save.treasury[save.home_city] -= grant;
  save.coins += grant;
  save.nation = true;
  save.production_time = save.game_time;
  save.craft_ready_at = 0;
  LoadControlled(save, *c);
  uint64_t next = 1;
  for (auto& f : save.facilities) {
    f.id = next++;
    if (f.kind == "workbench") {
      for (auto& c : save.citizens) {
        if (c.city == f.city) {
          c.workplace = f.id;
        }
      }
    }
  }
  save.next_entity = next;
  SeedWorkshopTeachers(save, Settlements(), npcs, true);
  RefreshCityTasks(save);
  for (int city = 0; city < static_cast<int>(save.stocks.size()); ++city) {
    if (OwnsCity(save, city)) {
      for (int g = 0; g < kGoodTypes; ++g) {
        save.known_goods[g] = save.known_goods[g] || save.stocks[city][g] > 0;
      }
    }
  }
  OpenExchange(save);
  save.money_supply = MoneySupply(save);
  InitializeRealms(save);
  RecordHistory(save, "government",
                "Established resident control and city warehouses",
                save.home_city);
}
void SeedWorkshopTeachers(Save& save, const std::vector<Settlement>& locations,
                          const std::vector<Npc>& npcs, bool founding) {
  // The town's founding teacher knows its native craft. Only generated
  // independents start at their bench; never move a controlled resident.
  for (int city = 0; city < static_cast<int>(locations.size()); ++city) {
    const auto& type = GetContent().towns[locations[city].type];
    const auto* recipe = Specialty("specialty:" + type.id);
    auto teacher = std::find_if(npcs.begin(), npcs.end(), [&](const auto& n) {
      return n.settlement == city && !n.ruler && n.origin_city < 0;
    });
    if (!recipe || teacher == npcs.end()) {
      continue;
    }
    const auto& steel = Recipes()[RecipeIndex("steel")];
    const int level =
        type.technology == steel.technology
            ? std::max(RequiredLevel(*recipe), RequiredLevel(steel))
            : RequiredLevel(*recipe);
    const int practice = 4 * (level - 1);
    if (auto* c = GetCitizen(save, teacher->id)) {
      if (founding && c->state == "active" && c->city == city) {
        c->practice[recipe->workshop] = practice;
        c->practice.try_emplace("geology", 0);
        c->practice.try_emplace("mining", 0);
      }
      continue;
    }
    if (OwnsCity(save, city) ||
        std::any_of(save.local_artisans.begin(), save.local_artisans.end(),
                    [&](const auto& c) { return c.city == city; })) {
      continue;
    }
    const auto site = std::find_if(
        save.facilities.begin(), save.facilities.end(), [&](const auto& f) {
          return f.city == city && f.kind == recipe->workshop;
        });
    if (site == save.facilities.end()) {
      continue;
    }
    Citizen master;
    master.npc = teacher->id;
    master.origin = master.city = city;
    master.workplace = site->id;
    master.position = site->position + Vec{0, 55};
    master.practice[site->kind] = practice;
    if (site->kind == "shipyard") {
      master.practice["captain"] = 0;
    }
    master.practice["geology"] = 0;
    master.practice["mining"] = 0;
    save.local_artisans.push_back(std::move(master));
  }
}
Action SelectResident(Save& save, int npc) {
  if (!save.nation) {
    return {false, "Resident control is not enabled"};
  }
  StoreControlled(save);
  auto* c = GetCitizen(save, npc);
  if (!c || c->state != "active" || !OwnsCity(save, c->city)) {
    return {false, "Choose a living, free resident of your state"};
  }
  if (!save.strategy_mode) {
    c->order = {};
  }
  LoadControlled(save, *c);
  save.visible_surface.clear();
  save.visible_underwater.clear();
  return {true, "Controlling " + ResidentName(save, npc)};
}
void SyncNationActors(World& world, const Save& save) {
  if (!save.nation) {
    return;
  }
  for (const auto& t : save.travelers) {
    if (t.npc == static_cast<int>(world.npcs.size())) {
      Npc npc;
      npc.id = t.npc;
      npc.name = t.name;
      npc.role = "Wanderer";
      npc.personality = "I am looking for a town to call home.";
      npc.settlement = t.city;
      npc.pos = npc.previous = npc.home =
          Settlements()[t.city].pos + Vec{140, 80};
      npc.type = NpcType("forester");
      world.npcs.push_back(npc);
    }
  }
  for (const auto& master : save.local_artisans) {
    if (master.npc >= 0 && master.npc < static_cast<int>(world.npcs.size()) &&
        !GetCitizen(save, master.npc)) {
      auto& npc = world.npcs[master.npc];
      npc.previous = npc.pos;
      npc.walk += Length(master.position - npc.pos) / 10;
      npc.home = npc.pos = master.position;
    }
  }
  for (const auto& c : save.citizens) {
    if (c.npc >= 0 && c.npc < static_cast<int>(world.npcs.size())) {
      auto& npc = world.npcs[c.npc];
      npc.settlement = c.city;
      Vec next = c.npc == save.controlled_npc ? save.player : c.position;
      npc.previous = npc.pos;
      npc.walk += Length(next - npc.pos) / 10;
      npc.pos = next;
      npc.home = c.position;
    }
  }
}
int ConsumeMeals(std::array<int, kGoodTypes>& stock, int population) {
  for (int good : {2, 4}) {
    const int used = std::min(stock[good], FoodDemand(population));
    stock[good] -= used;
    population -= used;
  }
  return population;
}
int CityPopulation(const Save& save, int city) {
  return static_cast<int>(std::count_if(
      save.citizens.begin(), save.citizens.end(), [&](const auto& c) {
        return c.city == city && c.state == "active" &&
               !SettledAbroad(save, c.npc);
      }));
}
int FacilityLimit(const Save& save, int city, const std::string& kind) {
  return kind == "forge" ? std::max(1, CityPopulation(save, city) / 6) : 1;
}
bool ConnectedCities(const Save& save, int from, int to) {
  if (!PeacefulCity(save, from) || !PeacefulCity(save, to)) {
    return false;
  }
  std::vector<bool> seen(save.stocks.size());
  std::queue<int> todo;
  seen[from] = true;
  todo.push(from);
  while (!todo.empty()) {
    int city = todo.front();
    todo.pop();
    if (city == to) {
      return true;
    }
    for (const auto& road : save.roads) {
      int next = road.from == city ? road.to : road.to == city ? road.from : -1;
      if (next >= 0 && !seen[next] && PeacefulCity(save, next)) {
        seen[next] = true;
        todo.push(next);
      }
    }
  }
  return false;
}
Action TransferGoods(Save& save, int city, int good, int amount, bool deposit) {
  if (!HasControlled(save) || !OwnsCity(save, city) ||
      CityAt(save, save.player) != city || good < 0 || good >= kGoodTypes ||
      amount < 1 || amount > 1000000) {
    return {false, "Visit your town territory to transfer cargo"};
  }
  int& carried = GoodCount(save.inventory, good);
  int& stock = save.stocks[city][good];
  int& source = deposit ? carried : stock;
  int& destination = deposit ? stock : carried;
  if (source < amount || destination > 1000000 - amount) {
    return {false, "Insufficient stock or storage full"};
  }
  source -= amount;
  destination += amount;
  StoreControlled(save);
  RememberResources(save);
  return {true, deposit ? "Cargo deposited" : "Cargo withdrawn"};
}
int HouseholdPeriod(int population) {
  // One piece per 450 resident-days at a stable population, bounded for
  // small outposts and large capitals. The calendar survives turn reloads.
  return std::clamp(450 / std::max(1, population), 36, 180);
}
int HouseholdMorale(const Recipe& item) {
  return 4 + 2 * RecipeRarity(item);
}
namespace {
HouseholdUse QuoteHouseholdUse(const Save& save, int city, int population) {
  if (!save.strategy_mode || population <= 0 ||
      (save.turn + 1) % HouseholdPeriod(population) != 0) {
    return {};
  }
  const bool owned = OwnsCity(save, city);
  HouseholdUse use;
  int best = 0;
  for (const auto& [key, count] : save.city_products[city]) {
    const bool reserved = key.starts_with("issue:");
    if (count < 1 || (!reserved && owned)) {
      continue;
    }
    const auto* item = Specialty(reserved ? key.substr(6) : key);
    if (!item ||
        (!reserved && TownType(item->origin) == Settlements()[city].type)) {
      continue;
    }
    const auto& store = save.city_products[city];
    if (std::any_of(kSalvageGoods.begin(), kSalvageGoods.end(), [&](int good) {
          const auto it = store.find(ScrapKey(good));
          return it != store.end() && it->second > 1000000 - item->cost[good];
        })) {
      continue;
    }
    // Distribute the most plentiful import first, independent of hash order.
    if (reserved || count > best || (count == best && key < use.slot)) {
      best = count;
      use = {key, HouseholdMorale(*item)};
      if (reserved) {
        break;
      }
    }
  }
  return use;
}
int ApplyHouseholdUse(Save& save, int city, const HouseholdUse& use) {
  if (save.turn_steps != 1 || use.slot.empty()) {
    return 0;
  }
  auto& count = save.city_products[city].at(use.slot);
  const auto product =
      use.slot.starts_with("issue:") ? use.slot.substr(6) : use.slot;
  --count;
  const auto* item = Specialty(product);
  for (int good : kSalvageGoods) {
    if (item->cost[good]) {
      save.city_products[city][ScrapKey(good)] += item->cost[good];
    }
  }
  RecordHistory(save, "consumption", "Households received one " + item->name,
                city);
  return use.morale;
}
}  // namespace
int IssueHouseholdPiece(Save& save, int city, int population) {
  return ApplyHouseholdUse(save, city,
                           QuoteHouseholdUse(save, city, population));
}
Action ReserveHouseholdPiece(Save& save, int city, const std::string& product,
                             bool reserve) {
  if (!save.strategy_mode || save.turn_steps || !OwnsCity(save, city) ||
      !Specialty(product)) {
    return {false, "Choose a regional piece in an owned town during planning"};
  }
  auto& store = save.city_products[city];
  if (reserve && std::any_of(store.begin(), store.end(), [](const auto& entry) {
        return entry.first.starts_with("issue:") && entry.second > 0;
      })) {
    return {false, "Cancel the current household allocation first"};
  }
  const std::string slot = "issue:" + product;
  const auto& from = reserve ? product : slot;
  const auto& to = reserve ? slot : product;
  if (!store.contains(from) || store.at(from) < 1 ||
      (store.contains(to) && store.at(to) >= 1000000)) {
    return {false, "No available piece or warehouse space"};
  }
  --store.at(from);
  ++store[to];
  MarkTownOrder(save, city);
  return {true, reserve ? "One piece reserved for households"
                        : "Returned to trade stock"};
}
Action ExhibitSpecialty(Save& save, int city, const std::string& product,
                        bool display) {
  const auto* item = Specialty(product);
  if (!save.nation || save.turn_steps || !OwnsCity(save, city) || !item) {
    return {false, "Select an owned town and a regional piece during planning"};
  }
  // Display slots are counted warehouse allocations, never freight products.
  auto& store = save.city_products[city];
  const std::string slot = "exhibit:" + product;
  const auto& from = display ? product : slot;
  const auto& to = display ? slot : product;
  if (!store.contains(from) || store.at(from) < 1 ||
      (store.contains(to) && store.at(to) >= (display ? 1 : 1000000))) {
    return {false, "No spare piece or available display space"};
  }
  --store.at(from);
  ++store[to];
  MarkTownOrder(save, city);
  const auto message = item->name + (display ? " placed on public display"
                                             : " returned to trade stock");
  RecordHistory(save, "exhibition", message, city);
  return {true, message};
}
Action TransferProduct(Save& save, int city, const std::string& raw,
                       bool deposit) {
  if (!HasControlled(save) || !OwnsCity(save, city) ||
      CityAt(save, save.player) != city) {
    return {false, "Visit your town to transfer equipment"};
  }
  StoreControlled(save);
  auto* c = GetCitizen(save, save.controlled_npc);
  std::string product = CanonicalProduct(raw);
  if (Specialty(product) || ScrapGood(product) >= 0 ||
      product.starts_with("exhibit:") || product.starts_with("issue:")) {
    return {false, "Use warehouse freight for regional goods"};
  }
  if (deposit && save.strategy_mode &&
      (OpenWater(save, save.player) || c->order.phase == "sail" ||
       c->order.phase == "survey") &&
      (product == "ship" || product == "boat" || product == "submarine" ||
       product.starts_with("vessel:"))) {
    return {false, "Finish the voyage on shore before returning a vessel"};
  }
  auto& stock = save.city_products[city][product];
  if (!deposit && stock < 1) {
    return {false, "No copy in this warehouse"};
  }
  auto exchange = [&](int& count) {
    if ((deposit && count < 1) || (!deposit && count >= 1000000)) {
      return false;
    }
    count += deposit ? -1 : 1;
    return true;
  };
  bool ok = false;
  if (product.starts_with("weapon:")) {
    auto id = product.substr(7);
    (void)Weapon(id);
    if (deposit && c->weapon == id && c->weapons[id] <= 1) {
      return {false, "Unequip this weapon before depositing it"};
    }
    ok = exchange(c->weapons[id]);
    if (ok && c->weapons[id] == 0) {
      save.inventory.weapons.erase(id);
    } else if (ok) {
      save.inventory.weapons.insert(id);
    }
  } else if (product.starts_with("outfit:")) {
    auto id = product.substr(7);
    (void)Outfit(id);
    if (deposit && save.outfit_id == id && c->clothes[id] <= 1) {
      return {false, "Change clothes before depositing this outfit"};
    }
    ok = exchange(c->clothes[id]);
  } else {
    bool* flag = product == "axe"         ? &save.inventory.axe
                 : product == "pickaxe"   ? &save.inventory.pickaxe
                 : product == "rod"       ? &save.inventory.rod
                 : product == "boat"      ? &save.inventory.boat
                 : product == "ship"      ? &save.inventory.ship
                 : product == "submarine" ? &save.inventory.submarine
                 : product == "sonar"     ? &save.inventory.sonar
                 : product == "oxygen"    ? &save.inventory.oxygen
                                          : nullptr;
    if (flag) {
      if (*flag == deposit) {
        *flag = !deposit;
        ok = true;
      }
    } else if (product.starts_with("vessel:")) {
      std::string id = product.substr(7);
      if (SurveyHull(Vessel(id).number)) {
        return {false, "Commission research vessels at a pier"};
      }
      if (save.vessels.contains(id) == deposit) {
        if (deposit) {
          save.vessels.erase(id);
        } else {
          save.vessels.insert(id);
        }
        ok = true;
      }
    } else if (product == "potion") {
      ok = exchange(save.inventory.potions);
    } else if (product == "campfire") {
      ok = exchange(save.inventory.campfires);
    } else if (product == "ammo") {
      ok = exchange(save.inventory.ammo);
    } else if (product == "repair") {
      ok = exchange(save.inventory.repairs);
    }
  }
  if (!ok) {
    return {false, "No transferable copy, or already carrying this tool"};
  }
  stock += deposit ? 1 : -1;
  StoreControlled(save);
  return {true, "Equipment transferred"};
}
namespace {
std::array<int, kGoodTypes> ProductionInputs(const Save& save, int city,
                                             const Recipe& recipe) {
  auto cost = recipe.cost;
  const auto& stock = save.stocks[city];
  // A second charcoal firing recovers the otherwise lost iron. Use it
  // only when the ordinary charge is short by one, never to skip a branch.
  if (save.strategy_mode && recipe.id == "steel" && stock[6] == cost[6] - 1 &&
      stock[0] >= 2 + save.cabinets[city].rules.targets[0] &&
      (OwnsCity(save, city)
           ? ResearchBranchKnown(save, recipe.technology)
           : GetContent().towns[Settlements()[city].type].technology ==
                 recipe.technology)) {
    --cost[6];
    cost[0] += 2;
  }
  return cost;
}
}  // namespace
ProductionStatus CheckProduction(const Save& save, int recipe, int source,
                                 uint64_t facility) {
  ProductionStatus status;
  auto require = [&](const std::string& icon, const std::string& label,
                     const std::string& detail, bool met) {
    status.requirements.push_back({icon, label, detail, met});
    if (!met) {
      status.missing.push_back(detail);
    }
  };
  if (!save.nation || recipe < 0 ||
      recipe >= static_cast<int>(Recipes().size())) {
    status.missing.push_back("Unknown production recipe");
    return status;
  }
  if (source < 0) {
    source = CityAt(save, save.player);
  }
  if (!OwnsCity(save, source)) {
    status.missing.push_back("Resources must come from an owned town");
    return status;
  }
  const auto& recipe_def = Recipes()[recipe];
  const auto cost = ProductionInputs(save, source, recipe_def);
  if (!recipe_def.origin.empty()) {
    const int origin = TownType(recipe_def.origin);
    const auto& type = GetContent().towns[origin];
    require("town", type.name, "Regional workshop: " + type.name,
            save.strategy_mode && Settlements()[source].type == origin);
  }
  require("skill_crafting", SkillName("crafting"),
          "Skill: " + SkillName("crafting"),
          HasSkill(save, "crafting") &&
              MissingSkillPrerequisites(save, "crafting").empty());
  const auto skill = RecipeSkill(recipe_def);
  if (skill != "crafting") {
    require("skill_" + skill, SkillName(skill), "Skill: " + SkillName(skill),
            HasSkill(save, skill) &&
                MissingSkillPrerequisites(save, skill).empty());
  }
  if (recipe_def.quest_only ||
      (recipe_def.result.starts_with("outfit:") &&
       Outfit(recipe_def.result.substr(7)).quest_only)) {
    require("book", "Recipe", "Recipe knowledge: complete a town project",
            RecipeKnown(save, recipe_def));
  }
  auto technology = [&](const std::string& id) {
    if (id.empty() ||
        std::any_of(status.requirements.begin(), status.requirements.end(),
                    [&](const auto& r) { return r.icon == "tech_" + id; })) {
      return;
    }
    require("tech_" + id, TechnologyName(id),
            "Technology: " + std::string(TechnologyName(id)),
            ResearchBranchKnown(save, id));
  };
  technology(recipe_def.technology);
  if (recipe_def.result.starts_with("vessel:")) {
    const auto vessel = Vessel(recipe_def.result.substr(7));
    status.fee = vessel.coins;
    if (vessel.prestige >= 6) {
      technology("shipbuilding");
    }
    if (vessel.id == "flagship") {
      technology("navigation_school");
    }
  }
  const std::string kind = RecipeFacility(recipe_def);
  std::string building = kind;
  for (const auto& definition : FacilityTypes()) {
    if (definition.id == kind) {
      building = definition.name;
      break;
    }
  }
  bool accessible = false;
  bool staffed = false;
  double earliest = 1e30;
  for (const auto& workshop : save.facilities) {
    if (workshop.mothballed || workshop.kind != kind ||
        (facility && workshop.id != facility) ||
        (save.strategy_mode && source != workshop.city) ||
        !ReachableFacility(save, source, workshop.city)) {
      continue;
    }
    accessible = true;
    const auto* worker =
        save.strategy_mode ? Artisan(save, workshop, recipe_def) : nullptr;
    if (save.strategy_mode && !worker) {
      continue;
    }
    staffed = true;
    int queued = 0;
    double ready = save.production_time;
    for (const auto& job : save.production) {
      if (job.facility == workshop.id) {
        ++queued;
        ready = std::max(ready, job.due);
      }
    }
    if (queued < 8 && ready < earliest) {
      status.facility = workshop.id;
      status.artisan = worker ? worker->npc : -1;
      earliest = ready;
      status.due = ready + CraftDelay(recipe_def);
    }
  }
  require("town", building,
          status.facility || (accessible && !staffed)
              ? "Building: " + building + " (accessible workshop)"
          : accessible
              ? "Queue full: " + building + " (8 jobs per workshop)"
              : "Building: " + building +
                    (facility ? " (choose Automatic or a matching workshop)"
                              : " (local workshop required)"),
          status.facility != 0 || (accessible && !staffed));
  if (save.strategy_mode) {
    const auto qualification =
        Profession(kind) + " " + std::to_string(RequiredLevel(recipe_def));
    require("person", qualification,
            status.artisan >= 0
                ? qualification + " · " + ResidentName(save, status.artisan)
                : qualification +
                      " on site · choose a workshop, then Approach or Study",
            staffed);
  }
  for (int good = 0; good < kGoodTypes; ++good) {
    if (cost[good] <= 0) {
      continue;
    }
    const std::string quantity = std::to_string(save.stocks[source][good]) +
                                 "/" + std::to_string(cost[good]);
    require("good_" + std::to_string(good), quantity,
            std::string(GoodName(good)) + ": " + quantity + " city resources",
            save.stocks[source][good] >= cost[good]);
  }
  if (status.fee) {
    const std::string quantity =
        std::to_string(save.coins) + "/" + std::to_string(status.fee);
    require("coins", quantity, "State coins: " + quantity,
            save.coins >= status.fee);
  }
  return status;
}
namespace {
void ReserveJob(Save& save, const Recipe& definition, int source,
                const ProductionStatus& status, int artisan) {
  const auto cost = ProductionInputs(save, source, definition);
  for (int good = 0; good < kGoodTypes; ++good) {
    save.stocks[source][good] -= cost[good];
  }
  save.coins -= status.fee;
  save.production.push_back({save.next_entity++, status.facility, source,
                             source, definition.id, status.due, cost,
                             status.fee, artisan});
  RecordHistory(save, "production", "Queued " + definition.name, source,
                artisan);
}
}  // namespace
Action QueueProduction(Save& save, int recipe, int source, uint64_t facility) {
  if (source < 0) {
    source = CityAt(save, save.player);
  }
  const auto status = CheckProduction(save, recipe, source, facility);
  if (!status.missing.empty()) {
    return {false, status.missing.front()};
  }
  const auto& definition = Recipes()[recipe];
  ReserveJob(save, definition, source, status, status.artisan);
  MarkTownOrder(save, source);
  return {true, "Queued; output returns to " + Settlements()[source].name +
                    " resources"};
}

Action CancelProduction(Save& save, uint64_t id) {
  auto it = std::find_if(save.production.begin(), save.production.end(),
                         [&](const auto& j) { return j.id == id; });
  if (it == save.production.end() || !OwnsCity(save, it->source)) {
    return {false, "Production job unavailable"};
  }
  for (int g = 0; g < kGoodTypes; ++g) {
    if (save.stocks[it->source][g] > 1000000 - it->materials[g]) {
      return {false, "Source warehouse is full; clear space before cancelling"};
    }
  }
  if (save.coins > 10000000 - it->fee) {
    return {false, "Treasury full"};
  }
  const double duration = CraftDelay(Recipes()[RecipeIndex(it->recipe)]);
  const double remaining = std::max(
      0.0, it->due - std::max(save.production_time, it->due - duration));
  auto facility = it->facility;
  const int source = it->source;
  auto due = it->due;
  for (int g = 0; g < kGoodTypes; ++g) {
    save.stocks[it->source][g] += it->materials[g];
  }
  save.coins += it->fee;
  save.production.erase(it);
  for (auto& job : save.production) {
    if (job.facility == facility && job.due > due) {
      job.due = std::max(save.production_time, job.due - remaining);
    }
  }
  MarkTownOrder(save, source);
  return {true, "Job cancelled; reserved materials and fee returned"};
}
bool WinterGrowth(const Save& save, int city) {
  return save.strategy_mode && SeasonIndex(save.turn) == 3 &&
         !save.cabinets.at(city).greenhouse;
}
Action QuoteGreenhouse(const Save& save, int city) {
  if (!save.strategy_mode || save.turn_steps || !ValidCity(save, city) ||
      !OwnsCity(save, city) || save.cabinets.at(city).greenhouse) {
    return {false, "Choose an owned town without a greenhouse during planning"};
  }
  if (!HasSkill(save, "construction") ||
      !MissingSkillPrerequisites(save, "construction").empty()) {
    return {false, "Learn the full Construction branch first"};
  }
  if (std::none_of(
          save.citizens.begin(), save.citizens.end(), [&](const auto& c) {
            return c.city == city && c.state == "active" && !c.underwater &&
                   c.health > 0 && SurfaceCityAt(save, c.position) == city &&
                   Proficiency(c, "farming") >= 2;
          })) {
    return {false, "Bring a level 2 Farmer home first"};
  }
  const auto& stock = save.stocks[city];
  if (stock[0] < 16 || stock[1] < 8 || stock[3] < 6) {
    return {false, "Greenhouse needs 16 wood, 8 stone and 6 reeds"};
  }
  return {true, "Ready"};
}
Action BuildGreenhouse(Save& save, int city) {
  const auto quote = QuoteGreenhouse(save, city);
  if (!quote.ok) {
    return quote;
  }
  auto& stock = save.stocks[city];
  stock[0] -= 16;
  stock[1] -= 8;
  stock[3] -= 6;
  save.cabinets[city].greenhouse = true;
  MarkTownOrder(save, city);
  RecordHistory(save, "construction", "Built frost-proof greenhouses", city);
  return {true, "Berry plots now grow at full speed in winter"};
}
Action CheckPlantResource(const Save& save, int city, int good) {
  if (!OwnsCity(save, city) || (good != 0 && good != 2 && good != 3)) {
    return {false, "Choose a forest, food or reed plot in your town"};
  }
  int plots = static_cast<int>(
      std::count_if(save.plots.begin(), save.plots.end(),
                    [&](const auto& p) { return p.city == city; }));
  int limit = 3 + static_cast<int>((CityRadius(save, city) - 350) / 150) * 2;
  if (plots >= limit) {
    return {false, "Expand town territory to grow more plots"};
  }
  return {true, "Planting site available"};
}
Action PlantResource(Save& save, int city, int good) {
  auto quote = CheckPlantResource(save, city, good);
  if (!quote.ok) {
    return quote;
  }
  if (save.stocks[city][0] < 2 || save.stocks[city][2] < 2) {
    return {false, "Planting needs 2 wood and 2 berries from the warehouse"};
  }
  save.stocks[city][0] -= 2;
  save.stocks[city][2] -= 2;
  save.plots.push_back(
      {city, good, save.game_time + (good == 0 ? 600 : 180), false});
  RecordHistory(save, "planting", "Planted " + std::string(GoodName(good)),
                city);
  return {true, good == 0 ? "Trees planted; mature in 10 game minutes"
                          : "Plot planted; growth depends on the season"};
}
Action HarvestPlot(Save& save, int index) {
  if (index < 0 || index >= static_cast<int>(save.plots.size()) ||
      !save.plots[index].ready) {
    return {false, "Plot is not ready"};
  }
  auto p = save.plots[index];
  if (p.resource.id) {
    return {false,
            "Gather planted resources on site with F or a resident order"};
  }
  int amount = p.good == 0 ? 20 : 12;
  if (save.stocks[p.city][p.good] > 1000000 - amount) {
    return {false, "Warehouse full"};
  }
  save.stocks[p.city][p.good] += amount;
  save.known_goods[p.good] = true;
  save.plots.erase(save.plots.begin() + index);
  return {true,
          "Harvest delivered to the city warehouse; replant to grow more"};
}
namespace {
int SpecialistCapacity(const Save& save, int from, int good) {
  int pending = 0;
  for (const auto& cart : save.freight_carts) {
    if (cart.charter && cart.from == from && cart.good == good) {
      pending += cart.quantity;
    }
  }
  for (const auto& s : save.shipments) {
    if (s.from == from && s.good == good) {
      pending += s.quantity;
    }
  }
  return std::max(0, 10 - pending);
}
}  // namespace
Action OrderRareGoods(Save& save, int from, int to, int good, int quantity) {
  if (!ValidCity(save, from) || !OwnsCity(save, to) || OwnsCity(save, from) ||
      !save.relations[from].discovered || !PeacefulCity(save, from) ||
      good < 6 || good >= kGoodTypes || quantity < 1 || quantity > 10 ||
      save.shipments.size() >= 256) {
    return {false,
            "Choose a discovered peaceful specialist and a destination town"};
  }
  const auto& type = GetContent().towns[Settlements()[from].type];
  if (std::find(type.goods.begin(), type.goods.end(), good) ==
          type.goods.end() ||
      save.relations[from].opinion < 20 ||
      !save.technologies.contains(type.technology)) {
    return {false, "Specialty knowledge and trust 20 are required"};
  }
  if (quantity > SpecialistCapacity(save, from, good)) {
    return {false, "Specialist already has its maximum pending order"};
  }
  int price = MarketPrice(save, from, good, true) * quantity;
  if (save.coins < price || save.treasury[from] > 10000000 - price) {
    return {false, "Insufficient state funds"};
  }
  return HireMerchant(save, from, to, good, quantity, price);
}
Action ShipGoods(Save& save, int from, int to, int good, int quantity) {
  return DispatchFreight(save, from, to, good, quantity);
}

int ForecastGoods(const Save& save, int city, int good) {
  if (!ValidCity(save, city) || good < 0 || good >= kGoodTypes) {
    return 0;
  }
  int amount = 0;
  if (good == 10) {
    for (const auto& job : save.production) {
      const auto facility = std::find_if(
          save.facilities.begin(), save.facilities.end(),
          [&](const auto& item) { return item.id == job.facility; });
      if (job.destination == city && job.recipe == "steel" &&
          facility != save.facilities.end() &&
          ReachableFacility(save, job.source, facility->city)) {
        amount += 3;
      }
    }
  }
  for (const auto& plot : save.plots) {
    if (plot.city == city && plot.good == good && !plot.resource.id) {
      amount += good == 0 ? 20 : 12;
    }
  }
  return amount;
}
namespace {
constexpr int kTimberReserve = 50;
constexpr int kFoodReserve = 30;
constexpr int kReedReserve = 30;

int ForeignNeed(const std::array<int, kGoodTypes>& stock, int good) {
  if (good == 2) {
    return kFoodReserve - stock[2] - stock[4];
  }
  return (good == 0 ? kTimberReserve : kReedReserve) - stock[good];
}

enum class BoardScope { kAll, kOwned, kForeign };

void RefreshBoards(Save& save, BoardScope scope) {
  // Keep one-time project/survey completion records: they prevent re-awarding
  // introductions. Only disposable history without escrow can be recycled.
  if (save.city_tasks.size() > 1536) {
    size_t remaining = save.city_tasks.size();
    std::erase_if(save.city_tasks, [&](const CityTask& task) {
      if (remaining > 1024 && task.completed && task.escrow == 0 &&
          (task.expires > 0 || !task.accepted)) {
        --remaining;
        return true;
      }
      return false;
    });
  }
  for (int city = 0; city < static_cast<int>(save.stocks.size()); ++city) {
    if (!save.relations[city].discovered ||
        (scope == BoardScope::kForeign && OwnsCity(save, city)) ||
        (scope == BoardScope::kOwned && !OwnsCity(save, city))) {
      continue;
    }
    int active = 0;
    for (const auto& t : save.city_tasks) {
      if (t.city == city && !t.completed) {
        ++active;
      }
    }
    if (active >= 4 || save.city_tasks.size() >= 2048) {
      continue;
    }
    // Every town provides an introductory project, then responds to deficits.
    bool intro = std::any_of(
        save.city_tasks.begin(), save.city_tasks.end(), [&](const auto& t) {
          return t.city == city && t.reward == "recipe:outfit_forager" &&
                 (!t.completed || t.accepted);
        });
    if (!intro) {
      if (save.city_tasks.size() >= 2048) {
        return;
      }
      save.city_tasks.push_back({save.next_entity++, city, "project", 0, 6, 0,
                                 0, false, false, "recipe:outfit_forager", 0,
                                 0});
      ++active;
    }
    bool survey = std::any_of(
        save.city_tasks.begin(), save.city_tasks.end(), [](const auto& t) {
          return t.kind == "survey" && (!t.completed || t.accepted);
        });
    if (city == save.home_city && !survey &&
        !save.technologies.contains("civic_charter") && active < 4) {
      if (save.city_tasks.size() >= 2048) {
        return;
      }
      save.city_tasks.push_back({save.next_entity++, city, "survey", 0, 2, 0, 0,
                                 false, false, "technology:civic_charter", 0,
                                 0});
      ++active;
    }
    int offset = static_cast<int>(
        Hash(save.seed ^ city ^
             static_cast<uint64_t>(std::max<int64_t>(0, save.economy_cycle))) %
        3);
    std::vector<int> goods = {0, 2, 3};
    if (!OwnsCity(save, city) && ForeignNeed(save.stocks[city], 2) > 0) {
      offset = 1;  // Give food first claim on limited board space.
    }
    if (OwnsCity(save, city) && save.technologies.contains("steelworking")) {
      goods.push_back(10);
    }
    for (int j = 0; j < static_cast<int>(goods.size()) && active < 3; ++j) {
      int good = goods[(j + offset) % goods.size()];
      const bool trade = !OwnsCity(save, city);
      const int target = good == 0 ? kTimberReserve : good == 10 ? 12 : 30;
      const int need = trade ? ForeignNeed(save.stocks[city], good)
                             : target - save.stocks[city][good];
      const int expected =
          Incoming(save, city, good) + ForecastGoods(save, city, good);
      if (expected >= need) {
        continue;
      }
      bool existing = std::any_of(
          save.city_tasks.begin(), save.city_tasks.end(), [&](const auto& t) {
            return t.city == city && !t.completed && t.kind != "survey" &&
                   t.kind != "equipment" && t.good == good;
          });
      if (existing) {
        continue;
      }
      int amount = std::min(12, need - expected);
      int price = trade ? MarketPrice(save, city, good, false) * amount : 0;
      if (trade && save.treasury[city] - price < 40) {
        continue;
      }
      std::string reward = trade ? "" : "trust";
      if (!trade) {
        if (good == 2) {
          reward = save.technologies.contains("medical_care")
                       ? "care"
                       : "technology:medical_care";
        } else if (good == 0) {
          reward = "housing";
        } else if (good == 3) {
          for (const auto& outfit : GetContent().outfits) {
            if (outfit.quest_only &&
                !save.known_recipes.contains("outfit_" + outfit.id)) {
              reward = "recipe:outfit_" + outfit.id;
              break;
            }
          }
        }
      }
      if (save.city_tasks.size() >= 2048) {
        return;
      }
      save.city_tasks.push_back(
          {save.next_entity++, city, trade ? "trade" : "project", good, amount,
           price, 0, false, false, reward, 0, save.game_time + 600});
      ++active;
    }
    const auto& type = GetContent().towns[Settlements()[city].type];
    bool lesson = std::any_of(
        save.city_tasks.begin(), save.city_tasks.end(), [&](const auto& t) {
          return t.city == city &&
                 t.reward == "technology:" + type.technology &&
                 (!t.completed || t.accepted);
        });
    if (!lesson && active < 4) {
      if (save.city_tasks.size() >= 2048) {
        return;
      }
      save.city_tasks.push_back({save.next_entity++, city, "project", 1, 8, 0,
                                 0, false, false,
                                 "technology:" + type.technology, 0, 0});
    }
  }
}
}  // namespace

void RefreshCityTasks(Save& save) {
  RefreshBoards(save, BoardScope::kAll);
}

int MarketPrice(const Save& save, int city, int good, bool buy) {
  if (!ValidCity(save, city) || good < 0 || good >= kGoodTypes) {
    return 0;
  }
  if (!save.strategy_mode) {
    return buy ? BuyPrice(city, good) : SellPrice(city, good);
  }
  const int base = BuyPrice(0, good);
  const int target = good == 0                ? kTimberReserve
                     : good == 3              ? kReedReserve
                     : good == 2 || good == 4 ? kFoodReserve
                     : good >= 6              ? 12
                                              : 20;
  const auto& stock = save.stocks[city];
  int supply = good == 2 || good == 4 ? stock[2] + stock[4] : stock[good];
  for (const auto& cart : save.freight_carts) {
    if (cart.to == city && cart.product.empty() &&
        (cart.good == good ||
         ((good == 2 || good == 4) && (cart.good == 2 || cart.good == 4)))) {
      supply += cart.quantity / 2;
    }
  }
  const int season =
      static_cast<int>(
          Hash(save.seed + save.turn / 8 + good * 127 + city * 7919) % 31) -
      15;
  const int percent = std::clamp(
      100 + season + (target - std::min(supply, 3 * target)) * 55 / target, 55,
      175);
  const int ask = std::max(2, (base * percent + 50) / 100);
  return buy ? ask : std::max(1, ask - std::max(1, ask / 3));
}
std::string PlanName(CivicPlan plan) {
  static constexpr std::array names{"Review", "Keep orders", "Balanced", "Food",
                                    "Timber", "Reeds",       "Industry"};
  return names.at(static_cast<size_t>(plan));
}
std::string GovernorStyle(const Save& save, int city) {
  static constexpr std::array kStyles{"Cautious", "Ambitious",
                                      "Local interests", "Pragmatic"};
  return kStyles[Hash(save.seed + save.cabinets.at(city).governor) %
                 kStyles.size()];
}
namespace {
CivicPlan Recommend(const Save& save, int city, int population) {
  const auto& office = save.cabinets.at(city);
  const auto& stock = save.stocks[city];
  const auto style = GovernorStyle(save, city);
  const auto judgment = Hash(save.seed + office.governor + save.turn / 6);
  const int error = Hash(save.seed + office.governor + 113) % 4 == 0
                        ? static_cast<int>(judgment % 5) - 2
                        : 0;
  if (stock[2] + stock[4] + error <
      FoodDemand(population) * (office.reserve + (style == "Cautious"))) {
    return CivicPlan::kFood;
  }
  if (office.preference != CivicPlan::kBalanced) {
    return office.preference;
  }
  // Cover household inputs before building speculative food or export
  // buffers. This is a recommendation, never an override of a manual plan.
  if (stock[3] < 3 && stock[3] <= stock[0]) {
    return CivicPlan::kReeds;
  }
  if (stock[0] < 3) {
    return CivicPlan::kTimber;
  }
  if (office.objective == "Food security" && stock[2] + stock[4] < 36) {
    return CivicPlan::kFood;
  }
  if (office.objective == "Workshop supply") {
    const auto* recipe = Specialty(
        "specialty:" + GetContent().towns[Settlements()[city].type].id);
    if (recipe && stock[0] < recipe->cost[0] + 2) {
      return CivicPlan::kTimber;
    }
    if (recipe && stock[3] < recipe->cost[3] + 1) {
      return CivicPlan::kReeds;
    }
  }
  if (office.objective == "Timber investment" && !office.sawmill) {
    return stock[0] < 33 ? CivicPlan::kTimber : CivicPlan::kIndustry;
  }
  if (office.objective == "Trade surplus" && stock[3] < 32) {
    return CivicPlan::kReeds;
  }
  if (stock[0] < office.rules.targets[0]) {
    return CivicPlan::kTimber;
  }
  if (stock[3] < office.rules.targets[3]) {
    return CivicPlan::kReeds;
  }
  if (office.allow_mill && !office.sawmill && (save.turn + 1) % 8 == 0 &&
      office.spending_limit >= 20 &&
      stock[0] >= (style == "Ambitious" ? 29 : 33) && stock[1] >= 5 &&
      save.treasury[city] >= 70) {
    return CivicPlan::kIndustry;
  }
  if (style == "Local interests" && stock[0] < 32 && stock[3] > 8) {
    return CivicPlan::kTimber;
  }
  return CivicPlan::kBalanced;
}
TownQuote TownTerms(const Save& save, int city, CivicPlan policy) {
  const auto plan = PreviewTown(save, city, policy);
  TownQuote terms{save.turn,        plan.available, plan.workers,
                  plan.stock[0],    plan.stock[2],  plan.stock[3],
                  plan.stock[4],    plan.morale,    plan.overhead,
                  plan.export_good, plan.proceeds,  plan.build_sawmill,
                  plan.order,       plan.crew,      save.stocks[city],
                  plan.stock,       plan.harvest,   plan.material};
  if (plan.export_good >= 0) {
    terms.projected[plan.export_good] -= 2;
  }
  terms.repairs = plan.repairs;
  return terms;
}
bool ReopenChangedPlan(Save& save, int city) {
  auto& office = save.cabinets[city];
  if (office.plan <= CivicPlan::kHold ||
      office.approved_terms == TownTerms(save, city, office.plan)) {
    return false;
  }
  office.plan = CivicPlan::kReview;
  office.approved_terms = {};
  return true;
}
}  // namespace
CivicPlan GovernorChoice(const Save& save, int city) {
  return Recommend(save, city, CityPopulation(save, city));
}
bool RefreshTownDecisions(Save& save) {
  bool changed = false;
  for (int city = 0; city < static_cast<int>(save.cabinets.size()); ++city) {
    if (OwnsCity(save, city) && ReopenChangedPlan(save, city)) {
      changed = true;
    }
  }
  return changed;
}
Action SetDirectives(Save& save, int city, const Directives& rules) {
  if (!OwnsCity(save, city) || city >= static_cast<int>(save.cabinets.size()) ||
      save.turn_steps || !save.strategy_mode) {
    return {false, "Town unavailable"};
  }
  const auto* rest = GetCitizen(save, rules.rest);
  if (rules.product_target < 0 || rules.product_target > 8 ||
      (!rules.recipe.empty() && RecipeIndex(rules.recipe) < 0) ||
      (rules.rest != -1 &&
       (!rest || rest->city != city || rest->state != "active")) ||
      std::any_of(rules.targets.begin(), rules.targets.end(),
                  [](int n) { return n < 0 || n > 100; }) ||
      std::any_of(rules.until.begin(), rules.until.end(),
                  [&](auto n) {
                    return n < 0 || n > save.turn + 20 ||
                           (n > save.turn && save.cabinets[city].governor < 0);
                  }) ||
      !std::isfinite(rules.x) || !std::isfinite(rules.y) ||
      (!rules.building.empty() &&
       (!rules.building_allowed || !BuildingPlan(rules.building) ||
        Length(Vec{rules.x, rules.y} - Settlements()[city].pos) >
            CityRadius(save, city)))) {
    return {false, "Choose valid local targets, a governor and limits"};
  }
  auto& office = save.cabinets[city];
  office.rules = rules;
  office.plan = CivicPlan::kReview;
  office.approved_terms = {};
  return {true, "Directives changed · check the revised plan"};
}
bool Delegated(const Save& save, int city) {
  if (save.turn_steps || !OwnsCity(save, city) ||
      city >= static_cast<int>(save.cabinets.size())) {
    return false;
  }
  const auto& office = save.cabinets[city];
  const auto* leader = GetCitizen(save, office.governor);
  auto allowed = [&](Authority action) {
    return office.rules.until[static_cast<int>(action)] > save.turn;
  };
  if (office.plan != CivicPlan::kReview || !leader || leader->city != city ||
      leader->state != "active" || !allowed(Authority::kLabor)) {
    return false;
  }
  const auto plan = PreviewTown(save, city, GovernorChoice(save, city));
  if (plan.unfed ||
      plan.stock[2] + plan.stock[4] <
          office.reserve * FoodDemand(plan.workers) ||
      (plan.export_good >= 0 && !allowed(Authority::kSales)) ||
      (!plan.order.recipe.empty() && !allowed(Authority::kWorkshop)) ||
      (plan.order.supplier >= 0 && !allowed(Authority::kSupply)) ||
      ((plan.build_sawmill || !plan.order.building.empty()) &&
       !allowed(Authority::kBuilding)) ||
      (!office.rules.building.empty() && plan.order.building.empty())) {
    return false;
  }
  for (int g = 0; g < kGoodTypes; ++g) {
    if (plan.stock[g] - (plan.export_good == g ? 2 : 0) <
            office.rules.targets[g] &&
        plan.order.good != g && Incoming(save, city, g) == 0) {
      return false;
    }
  }
  return true;
}
void ApplyMandates(Save& save) {
  for (int city = 0; city < static_cast<int>(save.cabinets.size()); ++city) {
    if (Delegated(save, city)) {
      DecideTown(save, city, GovernorChoice(save, city));
    }
  }
}
Action CommitCivicOrders(Save& save, World* world) {
  auto extra = [](const Cabinet& c) {
    const auto& o = c.approved_terms.order;
    return c.plan > CivicPlan::kHold &&
           (!o.recipe.empty() || o.supplier >= 0 || !o.building.empty());
  };
  if (std::none_of(save.cabinets.begin(), save.cabinets.end(), extra)) {
    return {true, "No reservations"};
  }
  // Several towns can compete for the same supplier, wagon slot or state
  // funds. Commit the entire batch or expose the conflict before time moves.
  Save staged = save;
  bool construction = false;
  for (int city = 0; city < static_cast<int>(staged.cabinets.size()); ++city) {
    auto& office = staged.cabinets[city];
    if (!OwnsCity(staged, city) || !extra(office)) {
      continue;
    }
    const auto& order = office.approved_terms.order;
    const auto policy = office.plan;
    // Applying an approved reservation must not invalidate its own quote.
    // Keep the frozen crew and terms until the batch commits.
    office.plan = CivicPlan::kReview;
    Action result{false, "Site needs an active map"};
    if (!order.recipe.empty()) {
      result = QueueProduction(staged, RecipeIndex(order.recipe), city,
                               order.facility);
      if (result.ok && staged.production.back().artisan != order.artisan) {
        result = {false, "Workshop staffing changed"};
      }
    } else if (order.supplier >= 0 &&
               MarketPrice(staged, order.supplier, order.good, true) *
                       order.quantity !=
                   order.price) {
      result = {false, "Supplier price changed"};
    } else if (order.supplier >= 0) {
      result = order.good >= 6
                   ? OrderRareGoods(staged, order.supplier, city, order.good,
                                    order.quantity)
                   : HireMerchant(staged, order.supplier, city, order.good,
                                  order.quantity, order.price);
    } else if (world) {
      result = ReserveConstruction(*world, staged, city, order.building,
                                   {order.x, order.y});
      construction = true;
      office.rules.building.clear();
    }
    if (!result.ok) {
      auto& failed = save.cabinets[city];
      failed.plan = CivicPlan::kReview;
      failed.rules.until.fill(0);
      return {false, Settlements()[city].name + ": " + result.message +
                         " · review project"};
    }
    office.plan = policy;
  }
  save = std::move(staged);
  if (construction) {
    world->SyncInfrastructure(save);
  }
  return {true, "Municipal reservations confirmed"};
}
void MarkTownOrder(Save& save, int city) {
  if (save.strategy_mode && !save.turn_steps && OwnsCity(save, city) &&
      city < static_cast<int>(save.cabinets.size())) {
    ReopenChangedPlan(save, city);
  }
}
int PendingTown(const Save& save) {
  for (int city = 0; city < static_cast<int>(save.cabinets.size()); ++city) {
    if (OwnsCity(save, city) &&
        save.cabinets[city].plan == CivicPlan::kReview &&
        CityPopulation(save, city) > 0) {
      return city;
    }
  }
  return -1;
}
Action DecideTown(Save& save, int city, CivicPlan plan) {
  if (save.turn_steps || !save.strategy_mode || !OwnsCity(save, city) ||
      city >= static_cast<int>(save.cabinets.size()) ||
      plan < CivicPlan::kReview || plan > CivicPlan::kIndustry) {
    return {false, "Town plan unavailable"};
  }
  save.cabinets[city].plan = plan;
  save.cabinets[city].approved_terms =
      plan > CivicPlan::kHold ? TownTerms(save, city, plan) : TownQuote{};
  return {true, Settlements()[city].name + " · " + PlanName(plan)};
}
void ApproveTowns(Save& save, bool keep_orders) {
  if (save.turn_steps || !save.strategy_mode) {
    return;
  }
  for (int city = 0; city < static_cast<int>(save.cabinets.size()); ++city) {
    if (OwnsCity(save, city) &&
        save.cabinets[city].plan == CivicPlan::kReview) {
      DecideTown(save, city,
                 keep_orders ? CivicPlan::kHold : GovernorChoice(save, city));
    }
  }
}
Action SetTownRestrictions(Save& save, int city, bool mill,
                           int protected_good) {
  if (protected_good != -1 && protected_good != 0 && protected_good != 3) {
    return {false, "Invalid protected export"};
  }
  const auto decision = DecideTown(save, city, CivicPlan::kReview);
  if (!decision.ok) {
    return decision;
  }
  auto& office = save.cabinets[city];
  office.allow_mill = mill;
  office.protected_good = protected_good;
  return {true, "Restrictions updated · review the new forecast"};
}
Action SetTownPolicy(Save& save, int city, CivicPlan preference, int budget,
                     bool exports) {
  if (preference < CivicPlan::kBalanced || preference > CivicPlan::kIndustry ||
      budget < 0 || budget > 100) {
    return {false,
            "Choose a standing production priority and a budget of 0–100"};
  }
  const auto decision = DecideTown(save, city, CivicPlan::kReview);
  if (!decision.ok) {
    return decision;
  }
  auto& office = save.cabinets[city];
  office.preference = preference;
  office.spending_limit = budget;
  office.allow_exports = exports;
  return {true, "Standing instructions updated · review the new forecast"};
}
int WorkshopArtisan(const Save& save, const WorkshopJob& job) {
  if (!save.strategy_mode || !OwnsCity(save, job.source) || save.turn_steps) {
    return job.artisan;
  }
  const auto site = std::find_if(
      save.facilities.begin(), save.facilities.end(), [&](const auto& f) {
        return f.id == job.facility && f.city == job.source;
      });
  const int recipe = RecipeIndex(job.recipe);
  if (site == save.facilities.end() || recipe < 0) {
    return -1;
  }
  const auto* worker = Artisan(save, *site, Recipes()[recipe], job.artisan);
  return worker ? worker->npc : -1;
}
void AssignWorkshopShifts(Save& save) {
  // Use the same replacements as the forecast, before the crew is frozen.
  for (auto& job : save.production) {
    job.artisan = WorkshopArtisan(save, job);
  }
}
namespace {
std::vector<int> FreeWorkers(const Save& save, int city) {
  std::vector<int> crew;
  const auto& office = save.cabinets[city];
  std::vector<int> reserved;
  for (const auto& job : save.production) {
    if (job.source == city) {
      reserved.push_back(WorkshopArtisan(save, job));
    }
  }
  for (const auto& c : save.citizens) {
    if (c.city != city || FieldWorker(save, city, c.npc) ||
        c.state != "active" || c.job == "guard" || c.order.kind != "idle" ||
        c.lessons || c.underwater || c.health <= 0 ||
        CityAt(save, c.position) != city) {
      continue;
    }
    if (std::any_of(save.citizens.begin(), save.citizens.end(),
                    [&](const auto& pupil) {
                      return pupil.lessons && pupil.teacher == c.npc;
                    }) ||
        std::find(reserved.begin(), reserved.end(), c.npc) != reserved.end() ||
        (save.research_left && Proficiency(c, "school"))) {
      continue;
    }
    if (OwnsCity(save, city)) {
      if (c.npc == office.rules.rest) {
        continue;
      }
      const auto& approved = office.approved_terms.crew;
      if (save.turn_steps && std::find(approved.begin(), approved.end(),
                                       c.npc) == approved.end()) {
        continue;
      }
    }
    crew.push_back(c.npc);
  }
  return crew;
}
// Quote at most one new project per town. Existing queues and individual
// orders always take precedence over a new municipal assignment.
CivicOrder NextProject(const Save& save, int city) {
  const auto& office = save.cabinets[city];
  const auto& rules = office.rules;
  const auto& stock = save.stocks[city];
  const int budget = std::min(save.coins, office.spending_limit);
  if (rules.building_allowed && !rules.building.empty()) {
    const auto* def = BuildingPlan(rules.building);
    if (def && budget >= def->coins &&
        stock[0] >= def->wood + rules.targets[0] &&
        stock[1] >= def->stone + rules.targets[1]) {
      CivicOrder order;
      order.building = rules.building;
      order.x = rules.x;
      order.y = rules.y;
      order.price = def->coins;
      return order;
    }
  }
  if (rules.purchases) {
    for (int good = 0; good < kGoodTypes; ++good) {
      int gap = rules.targets[good] - stock[good];
      if (gap <= 0) {
        continue;
      }
      auto offer = FindSupplier(save, city, good, gap, budget);
      if (offer.supplier >= 0) {
        return offer;
      }
    }
  }
  if (!rules.product_target ||
      stock[2] + stock[4] <
          office.reserve * FoodDemand(CityPopulation(save, city)) ||
      save.city_morale[city] < 30) {
    return {};
  }
  const auto& type = GetContent().towns[Settlements()[city].type];
  const int index =
      RecipeIndex(rules.recipe.empty() ? "specialty_" + type.id : rules.recipe);
  if (index < 0) {
    return {};
  }
  const auto& recipe = Recipes()[index];
  const auto& products = save.city_products[city];
  const auto key = CanonicalProduct(recipe.result);
  int copies = products.contains(key) ? products.at(key) : 0;
  if (key == "steel") {
    copies = stock[10];
  }
  for (const auto& cart : save.freight_carts) {
    if (cart.to == city &&
        (cart.product == key ||
         (key == "steel" && cart.product.empty() && cart.good == 10))) {
      copies += cart.quantity;
    }
  }
  for (const auto& job : save.production) {
    if (job.source == city &&
        CanonicalProduct(Recipes()[RecipeIndex(job.recipe)].result) == key) {
      copies += key == "ammo" ? 10 : key == "steel" ? 3 : 1;
    }
  }
  if (copies >= rules.product_target ||
      (rules.recipe.empty() && copies > 0 && (save.turn + 1) % 4 != 0)) {
    return {};
  }
  const auto status = CheckProduction(save, index, city, 0);
  const auto cost = ProductionInputs(save, city, recipe);
  if (status.fee > budget || save.production.size() >= 2048) {
    return {};
  }
  if (!status.missing.empty()) {
    // Only propose inputs for an otherwise legal job. A purchase must not
    // bypass a locked branch, personal qualification or missing workshop.
    if (!rules.purchases ||
        std::any_of(status.requirements.begin(), status.requirements.end(),
                    [](const auto& requirement) {
                      return !requirement.met &&
                             !requirement.icon.starts_with("good_");
                    })) {
      return {};
    }
    for (int g = 0; g < kGoodTypes; ++g) {
      if (cost[g] > stock[g]) {
        return FindSupplier(save, city, g,
                            cost[g] + rules.targets[g] - stock[g], budget);
      }
    }
    return {};
  }
  for (int g = 0; g < kGoodTypes; ++g) {
    if (cost[g] && stock[g] - cost[g] < rules.targets[g]) {
      return {};
    }
  }
  if (status.artisan < 0) {
    return {};
  }
  CivicOrder order;
  order.recipe = recipe.id;
  order.facility = status.facility;
  order.artisan = status.artisan;
  order.price = status.fee;
  return order;
}
ForeignPlan PlanEconomy(const Save& save, int city,
                        const std::vector<Npc>& natives, CivicPlan policy) {
  ForeignPlan plan;
  if (!ValidCity(save, city)) {
    return plan;
  }
  auto& stock = plan.stock;
  stock = save.stocks[city];
  plan.morale = save.city_morale[city];
  // Generated locals have no Citizen until annexation. After a change of
  // ownership the persistent roster overrides birthplace, including tombstones.
  plan.workers = CityPopulation(save, city);
  plan.crew = FreeWorkers(save, city);
  const bool owned = OwnsCity(save, city);
  const auto& office = save.cabinets.at(city);
  if (owned && !save.turn_steps && policy > CivicPlan::kHold) {
    plan.order = NextProject(save, city);
    if (!plan.order.recipe.empty()) {
      const auto cost = ProductionInputs(
          save, city, Recipes()[RecipeIndex(plan.order.recipe)]);
      for (int g = 0; g < kGoodTypes; ++g) {
        stock[g] -= cost[g];
      }
      std::erase(plan.crew, plan.order.artisan);
    } else if (!plan.order.building.empty()) {
      const auto* def = BuildingPlan(plan.order.building);
      stock[0] -= def->wood;
      stock[1] -= def->stone;
    }
  }
  plan.available = static_cast<int>(plan.crew.size());
  for (const auto& npc : natives) {
    if (!OwnsCity(save, city) && npc.settlement == city && !npc.ruler &&
        npc.origin_city < 0 && !GetCitizen(save, npc.id) &&
        ResidentActive(save, npc.id)) {
      ++plan.workers;
      if (!FieldWorker(save, city, npc.id) &&
          std::none_of(
              save.production.begin(), save.production.end(),
              [&](const auto& job) { return job.artisan == npc.id; })) {
        ++plan.available;
      }
    }
  }
  if (!plan.workers) {
    plan.priority = "No workforce";
    return plan;
  }
  const bool war = save.relations[city].treaty == Treaty::kWar;
  if (!OwnsCity(save, city)) {
    policy = Recommend(save, city, plan.workers);
  }
  if (save.turn_steps) {
    plan.available = std::min(plan.available, office.workforce);
  }
  const auto climate = TownClimate(save, city);
  const bool coastal = climate.fishing;
  plan.unfed = ConsumeMeals(stock, plan.workers);
  // Households and wartime repairs consume actual materials. Hungry towns
  // can still forage enough to recover without a player bailout.
  // Suspend fortification work when civilian supplies run short. Otherwise
  // the loss of morale can leave a small town unable to recover indefinitely.
  const bool fortifying =
      war && stock[0] >= 12 && stock[3] >= 6 && plan.morale >= 30;
  const int timber = (fortifying ? 3 : 1) + std::max(0, plan.workers - 4) / 3;
  const bool supplied = stock[0] >= timber && stock[3] >= 1;
  stock[0] = std::max(0, stock[0] - timber);
  stock[3] = std::max(0, stock[3] - 1);
  if (!plan.unfed) {
    plan.household = QuoteHouseholdUse(save, city, plan.workers);
  }
  plan.morale = std::clamp(plan.morale + plan.household.morale +
                               (plan.unfed ? -10
                                : supplied ? 3
                                           : -2),
                           0, 100);
  if (!plan.available) {
    plan.priority = "No idle local workers";
    return plan;
  }
  // Fed households can still repair a shortage. Stacking the full hunger
  // and climate penalties on a fed crew can permanently zero its reed yield.
  const int labor =
      std::max(1, plan.available - (fortifying ? 2 : 0) -
                      (plan.morale < 30 ? (plan.unfed ? 2 : 1) : 0));
  const int food = coastal ? 4 : 2;
  const int reserve = stock[2] + stock[4];
  const int demand = FoodDemand(plan.workers);
  const int goal =
      std::max({kFoodReserve, office.reserve * demand,
                office.rules.targets[2] + office.rules.targets[4]});
  const int capacity = std::max(1, plan.available + labor + climate.food);
  const bool repairing = (policy == CivicPlan::kReeds && stock[3] < 3) ||
                         (policy == CivicPlan::kTimber && stock[0] < 3);
  const int protected_labor =
      repairing
          ? std::min(labor, std::max(0, reserve - office.reserve * demand))
          : 0;
  plan.food_capacity = std::max(0, capacity - protected_labor);
  const int planned =
      std::clamp(goal + (policy == CivicPlan::kFood ? demand * 2 : 0) - reserve,
                 0, plan.food_capacity);
  // Spoiled harvests still consume labor; no second assignment that day.
  const bool broken = Interrupted(save, city, Hazard::kBreakdown);
  const bool lost =
      broken ||
      Interrupted(save, city, coastal ? Hazard::kGale : Hazard::kCropFailure);
  plan.harvest = lost ? 0 : planned;
  stock[food] += plan.harvest;
  const int remaining = std::min(labor, capacity - planned);
  int spare = 0;
  if (!remaining) {
    plan.priority = coastal ? "Fishing for food" : "Gathering food";
  } else {
    // Cover the largest shortfall first. Surplus labor builds a small buffer
    // for the regional market instead of accumulating unlimited stock.
    const int wood_gap = ForeignNeed(stock, 0);
    const int reed_gap = ForeignNeed(stock, 3);
    const int good =
        owned && save.turn_steps && office.approved_terms.material >= 0
            ? office.approved_terms.material
        : policy == CivicPlan::kTimber ? 0
        : policy == CivicPlan::kReeds  ? 3
        : wood_gap == reed_gap         ? (coastal ? 3 : 0)
                                       : (wood_gap > reed_gap ? 0 : 3);
    const int room = std::max({0, ForeignNeed(stock, good) + 8,
                               office.rules.targets[good] - stock[good]});
    const bool flooded = Interrupted(save, city, Hazard::kFlood);
    const auto yield = [&](int hands, bool mill) {
      if (broken || !hands) {
        return 0;
      }
      const int amount =
          std::max(1, hands + (good == 0 ? climate.wood : climate.reeds) +
                          (good == 0 && mill ? 2 : 0));
      return std::min(room, flooded ? amount / 2 : amount);
    };
    const int output = yield(remaining, office.sawmill);
    // Attribute only the extra wood that fit in the warehouse.
    plan.potential = yield(remaining, true) - yield(remaining, false);
    plan.mill_wood = office.sawmill ? plan.potential : 0;
    if (!broken && !flooded && (save.turn + 1) % kMaintenancePeriod == 0) {
      while (spare < remaining &&
             yield(remaining - spare - 1, office.sawmill) == output) {
        ++spare;
      }
    }
    if (output) {
      plan.material = good;
    }
    stock[good] += output;
    plan.priority = !output     ? "Reserves full"
                    : good == 0 ? "Cutting timber"
                                : "Harvesting reeds";
  }
  const bool committed = OwnsCity(save, city) && save.turn_steps;
  const int liquid = std::max(
      0, save.treasury[city] - (save.turn_steps ? office.maintenance
                                                : MaintenanceDue(save, city)));
  const int budget =
      office.spending_limit -
      (committed ? office.approved_terms.order.price : plan.order.price);
  const bool authorized = !committed || office.approved_terms.build_sawmill;
  if (authorized && !broken && office.allow_mill && !war && remaining &&
      budget >= 20 && stock[0] >= office.rules.targets[0] + 12 &&
      stock[1] >= office.rules.targets[1] + 5 &&
      (policy == CivicPlan::kIndustry || policy == CivicPlan::kBalanced) &&
      (save.turn + 1) % 8 == 0 &&
      city < static_cast<int>(save.cabinets.size()) &&
      !save.cabinets[city].sawmill && stock[0] >= 32 && stock[1] >= 5 &&
      stock[2] + stock[4] >= std::max(20, office.reserve * demand) &&
      liquid >= 70) {
    stock[0] -= 12;
    stock[1] -= 5;
    plan.build_sawmill = true;
    plan.priority = "Building sawmill";
  }
  if (!war && office.allow_exports && budget > 0 && !plan.unfed &&
      (save.turn + 1) % 4 == 0 && save.treasury[city] <= 9999990) {
    for (int good : {0, 3}) {
      // Regional demand varies by market and season, not by settlement tier.
      if (good == office.protected_good ||
          stock[good] < office.rules.targets[good] + 2 ||
          (committed && good != office.approved_terms.export_good)) {
        continue;
      }
      const int demand =
          2 +
          static_cast<int>(
              Hash(save.seed + city * 7919 + good * 131 + save.turn / 24) % 5) -
          (save.region_fund < 1000 ? 1 : 0);
      if (demand < 2) {
        continue;
      }
      if (save.region_fund < demand) {
        continue;
      }
      if (ForeignNeed(stock, good) <= -2 && demand > plan.proceeds) {
        plan.export_good = good;
        plan.proceeds = demand;
      }
    }
  }
  if (!war && (save.turn + 1) % 4 == 0 && liquid > 40) {
    const int ordinary = 1 + plan.workers / 4 + (plan.proceeds ? 1 : 0);
    const int limit =
        committed ? office.approved_terms.overhead : office.spending_limit;
    plan.overhead = std::min(
        {limit, budget - (plan.build_sawmill ? 20 : 0), liquid - 40, ordinary});
    if (plan.overhead < ordinary) {
      plan.proceeds = 0;
      plan.export_good = -1;
    }
  }
  // Only release workers who add no further output. Never draw on a
  // promised sale or the council's material floors for local repairs.
  if (spare && !plan.unfed && !war && !plan.build_sawmill &&
      plan.order.building.empty()) {
    const int bill =
        save.turn_steps ? office.maintenance : MaintenanceDue(save, city);
    // Keep a second market lot when exports are enabled. Replacing a
    // sale worth 2-6 coins with a one-coin repair can make bills harder to pay.
    const int buffer = office.allow_exports ? 2 : 0;
    const int shortfall =
        bill - save.treasury[city] - plan.proceeds + plan.overhead;
    const int need = office.allow_exports ? shortfall : bill;
    const int wood = stock[0] -
                     std::max(kTimberReserve, office.rules.targets[0]) -
                     buffer - (plan.export_good == 0 ? 2 : 0);
    const int reeds = stock[3] -
                      std::max(kReedReserve, office.rules.targets[3]) - buffer -
                      (plan.export_good == 3 ? 2 : 0);
    plan.repairs = std::max(
        0, std::min({need, spare / 2, bill - 1, wood / 2, reeds,
                     committed ? office.approved_terms.repairs : spare}));
    stock[0] -= 2 * plan.repairs;
    stock[3] -= plan.repairs;
  }
  return plan;
}
}  // namespace
ForeignPlan PreviewTown(const Save& save, int city, CivicPlan plan) {
  if (!OwnsCity(save, city)) {
    return {};
  }
  return PlanEconomy(save, city, {}, plan);
}
MealForecast ForecastMeals(const Save& save, int city) {
  const auto policy = save.cabinets.at(city).plan;
  const auto plan = PreviewTown(
      save, city,
      policy == CivicPlan::kReview ? GovernorChoice(save, city) : policy);
  const auto& stock = save.stocks.at(city);
  const int food = stock[2] + stock[4];
  const int morale = save.city_morale.at(city);
  MealForecast result{
      plan.workers, plan.available, plan.harvest, plan.morale, {}};
  // Keep orders uses ResolveStrategyUpkeep, not the municipal simulation.
  const bool hold = policy == CivicPlan::kHold;
  const int demand = FoodDemand(plan.workers);
  // A full warehouse can cap today's harvest even with plenty of labor.
  result.short_staffed = !hold && plan.food_capacity < demand;
  // Advice only. A waiting order still belongs to the resident. In particular,
  // never suggest interrupting a delivery or a Farmer waiting for regrowth.
  for (const auto& worker : save.citizens) {
    const auto& order = worker.order;
    if (worker.city != city || worker.state != "active" || worker.underwater ||
        order.kind != "gather" || order.exact || order.phase == "deliver" ||
        CityAt(save, worker.position) != city ||
        FieldWorker(save, city, worker.npc)) {
      continue;
    }
    if (order.status == kNoReachableResource) {
      result.stalled = worker.npc;
      break;
    }
    if (!hold && food < 3 * demand && order.good != 2 && order.good != 4 &&
        result.relief < 0) {
      result.relief = worker.npc;
    }
  }
  if (!hold && food < 3 * demand && result.stalled >= 0) {
    result.relief = result.stalled;
  }
  if (hold) {
    result.harvest = 0;
    result.morale = morale;
    if (plan.workers) {
      const int change =
          food < demand
              ? -10
              : 3 + QuoteHouseholdUse(save, city, plan.workers).morale;
      result.morale = std::clamp(morale + change, 0, 100);
    }
  }
  if (hold ? food < demand : plan.unfed > 0) {
    result.advice =
        "Deliver berries or fish before meals. Harvest comes later.";
  } else if (hold) {
    result.advice = "Keep orders: no town harvest. Reopen in Towns.";
  } else if (!plan.available) {
    result.advice = "No free workers. Stop personal orders in town.";
  } else if (plan.morale < morale) {
    result.advice = "Check timber and reeds for household upkeep.";
  } else if (food < 5 * demand && plan.harvest < demand) {
    result.advice = "Free local workers and approve Food in Towns.";
  } else {
    result.advice =
        "The town eats before harvesting. Weather can reduce yields.";
  }
  return result;
}
ForeignPlan PlanForeignEconomy(const Save& save, int city,
                               const std::vector<Npc>& natives) {
  if (OwnsCity(save, city)) {
    return {};
  }
  return PlanEconomy(save, city, natives, CivicPlan::kBalanced);
}

LocalCraft InspectLocalCraft(const Save& save, int city) {
  LocalCraft quote;
  if (!save.nation || !ValidCity(save, city) || OwnsCity(save, city)) {
    return quote;
  }
  const auto& type = GetContent().towns[Settlements()[city].type];
  const auto* recipe = Specialty("specialty:" + type.id);
  if (!recipe ||
      (!recipe->technology.empty() && recipe->technology != type.technology)) {
    return quote;
  }
  quote.recipe = recipe;
  const auto& store = save.city_products[city];
  quote.stock = store.contains(recipe->result) ? store.at(recipe->result) : 0;
  int pieces = quote.stock;
  for (const auto& cart : save.freight_carts) {
    if (cart.to == city && cart.product == recipe->result) {
      pieces += cart.quantity;
    }
  }
  for (const auto& job : save.production) {
    if (job.source == city &&
        (job.recipe == recipe->id || job.recipe == "steel")) {
      quote.job = &job;
      break;
    }
  }
  const auto& stock = save.stocks[city];
  for (const auto& f : save.facilities) {
    if (f.city == city && f.kind == recipe->workshop &&
        (!quote.job || quote.job->facility == f.id)) {
      quote.artisan = Artisan(save, f, *recipe);
      if (quote.artisan) {
        break;
      }
    }
  }
  if (quote.job) {
    quote.status = (quote.job->recipe == "steel" ? "Smelting steel · " : "") +
                   GetProductionProgress(save, *quote.job).state;
  } else if (save.relations[city].treaty == Treaty::kWar) {
    quote.status = "Suspended during war";
  } else if (!quote.artisan) {
    quote.status =
        "Needs a qualified " + Profession(recipe->workshop) + " on site";
  } else if (pieces >= 2) {
    quote.status = "Stock target met";
  } else if (stock[2] + stock[4] < 12 || save.city_morale[city] < 30) {
    quote.status = "Recovering food and morale";
  } else if (std::any_of(save.production.begin(), save.production.end(),
                         [&](const auto& job) { return job.source == city; }) ||
             save.production.size() >= 2048) {
    quote.status = "Workshop busy";
  } else {
    const auto& steel = Recipes()[RecipeIndex("steel")];
    if (recipe->cost[10] > stock[10] + Incoming(save, city, 10) &&
        type.technology == steel.technology && recipe->workshop == "forge") {
      const auto site = std::find_if(
          save.facilities.begin(), save.facilities.end(),
          [&](const auto& f) { return f.id == quote.artisan->workplace; });
      if (site != save.facilities.end() && Artisan(save, *site, steel)) {
        quote.intermediate = &steel;
        recipe = &steel;
      }
    }
    const auto cost = ProductionInputs(save, city, *recipe);
    for (int good = 0; good < kGoodTypes; ++good) {
      if (stock[good] < cost[good]) {
        quote.missing = good;
        quote.status =
            std::string(quote.intermediate ? "Steel needs " : "Needs ") +
            std::to_string(cost[good] - stock[good]) + " " + GoodName(good);
        return quote;
      }
    }
    quote.ready = true;
    quote.status = quote.intermediate ? "Ready to smelt steel"
                   : pieces           ? "Next market day"
                                      : "Ready to replenish";
  }
  return quote;
}
CivicOrder FindSupplier(const Save& save, int city, int good, int quantity,
                        int limit) {
  CivicOrder best;
  if (!ValidCity(save, city) || good < 0 || good >= kGoodTypes ||
      !save.relations[city].discovered || save.freight_carts.size() >= 64) {
    return best;
  }
  quantity = std::min(10, quantity - Incoming(save, city, good));
  if (quantity <= 0) {
    return best;
  }
  const bool owned = OwnsCity(save, city);
  int best_score = 1000000000;
  for (const auto& road : save.roads) {
    const int from = road.from == city ? road.to
                     : road.to == city ? road.from
                                       : -1;
    if (from < 0 || OwnsCity(save, from) || !save.relations[from].discovered ||
        !FreightCityAccess(save, from)) {
      continue;
    }
    const int opinion =
        owned ? save.relations[from].opinion : save.city_opinions[city][from];
    if (opinion < 0) {
      continue;
    }
    int capacity = 10;
    if (owned && good >= 6) {
      if (save.shipments.size() >= 256) {
        continue;
      }
      capacity = SpecialistCapacity(save, from, good);
      const auto& type = GetContent().towns[Settlements()[from].type];
      if (opinion < 20 || !save.technologies.contains(type.technology) ||
          std::find(type.goods.begin(), type.goods.end(), good) ==
              type.goods.end()) {
        continue;
      }
    }
    const int unit = MarketPrice(save, from, good, true);
    if (unit <= 0) {
      continue;
    }
    const int surplus =
        save.stocks[from][good] - std::max((good == 2 || good == 4) ? 12 : 2,
                                           MineralFloor(save, from, good));
    const int count = std::min({quantity, surplus, limit / unit, capacity});
    if (count <= 0 || save.treasury[from] > 10000000 - count * unit) {
      continue;
    }
    const int score =
        unit * 100 +
        static_cast<int>(
            Length(Settlements()[city].pos - Settlements()[from].pos) / 100) -
        opinion - count * 5;
    if (score >= best_score || !MerchantRouteOpen(save, from, city)) {
      continue;
    }
    best_score = score;
    best.supplier = from;
    best.good = good;
    best.quantity = count;
    best.price = count * unit;
  }
  return best;
}
void UpdateObjective(Save& save, int city) {
  auto& office = save.cabinets[city];
  const auto& stock = save.stocks[city];
  const auto craft = InspectLocalCraft(save, city);
  const bool crisis = stock[2] + stock[4] < 12 || save.city_morale[city] < 30;
  if (save.turn < office.horizon && !crisis &&
      !(office.objective == "Timber investment" && office.sawmill) &&
      !(office.objective == "Workshop supply" && craft.stock >= 2)) {
    return;
  }
  const std::string next =
      crisis                             ? "Food security"
      : craft.recipe && craft.stock == 0 ? "Workshop supply"
      : !office.sawmill && stock[1] >= 5 && save.treasury[city] >= 60
          ? "Timber investment"
      : craft.missing >= 0 && save.treasury[city] > 60 ? "Workshop supply"
                                                       : "Trade surplus";
  if (next != office.objective) {
    office.objective = next;
    office.supplier = -1;
    RecordHistory(save, "objective", next, city, office.governor);
  }
  office.horizon = save.turn + 16;
}
void PlanIndependentWorkshops(Save& save) {
  if (!save.strategy_mode || save.turn_steps || save.turn == 0) {
    return;
  }
  for (int city = 0; city < static_cast<int>(save.stocks.size()); ++city) {
    const auto quote = InspectLocalCraft(save, city);
    if (!quote.recipe) {
      continue;
    }
    const auto* recipe = quote.intermediate ? quote.intermediate : quote.recipe;
    const int missing = quote.missing;
    if (quote.ready && (!quote.stock || save.turn % 4 == 0)) {
      ProductionStatus order;
      order.facility = quote.artisan->workplace;
      order.due = save.production_time + CraftDelay(*recipe);
      ReserveJob(save, *recipe, city, order, quote.artisan->npc);
    } else if (missing >= 1 &&
               (save.turn % 4 == 0 ||
                save.cabinets[city].objective == "Workshop supply") &&
               save.relations[city].discovered &&
               Incoming(save, city, missing) == 0) {
      const int quantity = recipe->cost[missing] - save.stocks[city][missing];
      auto& office = save.cabinets[city];
      const auto offer =
          FindSupplier(save, city, missing, quantity,
                       save.treasury[city] -
                           (office.objective == "Timber investment" ? 70 : 40));
      if (offer.supplier >= 0 &&
          HireMerchant(save, offer.supplier, city, missing, offer.quantity,
                       offer.price)
              .ok) {
        office.supplier = offer.supplier;
      }
    }
  }
}
namespace {
void ReviewTown(Save& save, int city, const ForeignPlan& plan) {
  auto& office = save.cabinets[city];
  const auto& quote = office.approved_terms;
  const auto& actual = save.stocks[city];
  auto pair = [](int forecast, int result) {
    return std::to_string(forecast) + "/" + std::to_string(result);
  };
  const int expected =
      quote.overhead + (quote.build_sawmill ? 20 : 0) + quote.order.price;
  const int paid =
      plan.overhead + (plan.build_sawmill ? 20 : 0) + quote.order.price;
  std::string report = "Forecast/actual · Crew " +
                       pair(quote.available, plan.available) + " · Cost " +
                       pair(expected, paid) + " · Sales " +
                       pair(quote.proceeds, plan.proceeds);
  bool changed = false;
  for (int g = 0; g < kGoodTypes; ++g) {
    if (quote.projected[g] == quote.opening[g] &&
        actual[g] == quote.opening[g]) {
      continue;
    }
    report += " · " + std::string(GoodName(g)) + " " +
              pair(quote.projected[g] - quote.opening[g],
                   actual[g] - quote.opening[g]);
    changed |= quote.projected[g] != actual[g];
  }
  if (plan.available != quote.available) {
    report += ". Approved workers became unavailable.";
  }
  if (quote.proceeds != plan.proceeds) {
    report += ". Market funds, price or eligible surplus changed.";
  }
  if (quote.repairs || plan.repairs) {
    report += ". Local repairs " + pair(quote.repairs, plan.repairs) +
              " coins saved.";
  }
  if (paid != expected) {
    report += ". Investment or operating conditions changed.";
  }
  if (changed) {
    report +=
        ". Net stock includes work, consumption and freight during resolution.";
  }
  if (office.day.hit) {
    report += ". " + DaySummary(office.day);
  }
  const bool accurate = !changed && paid == expected &&
                        plan.available == quote.available &&
                        plan.proceeds == quote.proceeds;
  if (accurate) {
    report += ". On forecast.";
  }
  if (auto* governor = GetCitizen(save, office.governor);
      governor && !office.day.hit) {
    governor->reputation = std::clamp(governor->reputation + (plan.unfed ? -2
                                                              : accurate ? 1
                                                                         : -1),
                                      -100, 100);
  }
  office.report = report;
  while (!report.empty()) {
    const auto end =
        report.size() > 512 ? report.rfind(' ', 510) : report.size();
    RecordHistory(save, "review", report.substr(0, end), city, office.governor);
    report.erase(0, end + 1);
  }
}
}  // namespace
void FinishForeignEconomies(Save& save) {
  const auto natives = MakeNpcs();
  const int count = static_cast<int>(save.stocks.size());
  if (!count || save.cabinets.size() != save.stocks.size()) {
    return;
  }
  const int start = Hash(save.seed + save.turn) % count;
  for (int i = 0; i < count; ++i) {
    const int city = (start + i) % count;
    const auto policy = save.cabinets.at(city).plan;
    if (OwnsCity(save, city) &&
        (!save.turn_steps || policy <= CivicPlan::kHold)) {
      continue;
    }
    const auto plan = OwnsCity(save, city)
                          ? PreviewTown(save, city, policy)
                          : PlanForeignEconomy(save, city, natives);
    save.stocks[city] = plan.stock;
    ApplyHouseholdUse(save, city, plan.household);
    save.city_morale[city] = plan.morale;
    if (plan.build_sawmill) {
      save.treasury[city] -= 20;
      save.region_fund += 20;
      save.cabinets[city].sawmill = true;
      RecordHistory(save, "industry",
                    "Built a sawmill: 12 wood, 5 stone and 20 coins", city,
                    save.cabinets[city].governor, -1, 0, -20);
    }
    if (plan.export_good >= 0) {
      save.stocks[city][plan.export_good] -= 2;
      save.region_fund -= plan.proceeds;
      save.treasury[city] += plan.proceeds;
    }
    save.treasury[city] -= plan.overhead;
    auto& account = save.exchange.accounts.at(city);
    if (plan.repairs) {
      save.cabinets[city].maintenance -= plan.repairs;
      account.repairs += plan.repairs;
    }
    account.mill_wood += plan.mill_wood;
    account.potential += plan.potential;
    if (plan.export_good == 0) {
      account.timber_sales += plan.proceeds;
      ++account.timber_lots;
    }
    if (plan.build_sawmill) {
      account.mill_cost += 20;
    }
    account.sales += plan.proceeds;
    account.operations += plan.overhead + (plan.build_sawmill ? 20 : 0);
    save.region_fund += plan.overhead;
    if (OwnsCity(save, city)) {
      ReviewTown(save, city, plan);
      RecordHistory(save, "town_plan",
                    PlanName(policy) + ": " + plan.priority + " · " +
                        std::to_string(plan.available) + " workers, market +" +
                        std::to_string(plan.proceeds) + ", upkeep " +
                        std::to_string(plan.overhead),
                    city, save.cabinets[city].governor);
    }
    if (plan.unfed) {
      RecordHistory(save, "food_shortage",
                    Settlements()[city].name + ": " +
                        std::to_string(plan.unfed) +
                        " unfed; food production prioritized",
                    city, -1, -1, 0, plan.unfed);
    }
  }
  // Withdraw obsolete offers only. An accepted contract retains its identity,
  // terms and escrow even if the town later covers the deficit itself.
  for (auto& task : save.city_tasks) {
    if (task.kind == "trade" && !task.completed && !task.accepted &&
        !task.escrow && !OwnsCity(save, task.city) &&
        (task.good == 0 || task.good == 2 || task.good == 3) &&
        ForeignNeed(save.stocks[task.city], task.good) <= 0) {
      task.completed = true;
    }
  }
  RefreshBoards(save, BoardScope::kForeign);
}

Action AcceptCityTask(Save& save, uint64_t id) {
  auto it = std::find_if(save.city_tasks.begin(), save.city_tasks.end(),
                         [&](const auto& t) { return t.id == id; });
  if (it == save.city_tasks.end() || it->completed || it->accepted ||
      !PeacefulCity(save, it->city)) {
    return {false, "Task is unavailable or already accepted"};
  }
  if (it->kind == "trade" && OwnsCity(save, it->city)) {
    return {false, "Owned-town requests cannot reserve trade payments"};
  }
  if (it->expires > 0 && it->expires <= save.game_time) {
    return {false, "This request has expired"};
  }
  if (it->kind == "trade") {
    if (save.treasury[it->city] - it->price < 40) {
      return {false, "The buyer must keep its protected reserve"};
    }
    save.treasury[it->city] -= it->price;
    it->escrow = it->price;
  }
  if (it->kind == "survey") {
    it->baseline = std::count_if(save.relations.begin(), save.relations.end(),
                                 [](const auto& r) { return r.discovered; });
  }
  it->accepted = true;
  if (it->expires > 0) {
    it->expires = save.game_time + 900;
  }
  RememberDeal(save, *it, "Accepted");
  return {true, it->kind == "trade"
                    ? "Trade order accepted; payment reserved by the buyer"
                    : "Town project accepted; no coin reward"};
}
Action FinishCityTask(Save& save, uint64_t id) {
  auto it = std::find_if(save.city_tasks.begin(), save.city_tasks.end(),
                         [&](const auto& t) { return t.id == id; });
  if (it == save.city_tasks.end() || it->completed || !it->accepted ||
      !PeacefulCity(save, it->city)) {
    return {false, "No accepted task to complete"};
  }
  if (it->kind == "trade" && OwnsCity(save, it->city)) {
    return {false,
            "This town joined your state; the buyer payment will be refunded"};
  }
  if (it->expires > 0 && it->expires <= save.game_time) {
    return {false,
            "Delivery deadline missed; reserved payment will be refunded"};
  }
  if (it->reward.starts_with("technology:")) {
    const auto knowledge = it->reward.substr(11);
    bool specialist =
        std::any_of(GetContent().towns.begin(), GetContent().towns.end(),
                    [&](const auto& t) { return t.technology == knowledge; });
    if (specialist && (!save.skills.contains("crafting") ||
                       !MissingSkillPrerequisites(save, "crafting").empty())) {
      return {false,
              "Learn Gathering and Craftsmanship before specialist knowledge"};
    }
  }
  int city = it->city;
  if (CityAt(save, save.player) != city || !HasControlled(save)) {
    return {false,
            "Bring a resident to the requesting town to complete delivery"};
  }
  if (save.coins > 10000000 - it->escrow) {
    return {false, "State treasury full"};
  }
  bool delivery = it->kind != "survey" && it->kind != "equipment";
  if (it->kind == "survey") {
    int known = std::count_if(save.relations.begin(), save.relations.end(),
                              [](const auto& r) { return r.discovered; });
    if (known - it->baseline < it->quantity) {
      return {false, "Discover two more towns after accepting the survey"};
    }
  }
  if (it->kind == "equipment") {
    if (!OwnsCity(save, city)) {
      return {false, "The commissioning town must still belong to your state"};
    }
    const auto stock = save.city_products[city].find(it->product);
    if (stock == save.city_products[city].end() ||
        stock->second < it->quantity) {
      return {false, "Deposit two spare copies at this town's warehouse first"};
    }
    if (it->product.starts_with("weapon:") ||
        it->product.starts_with("outfit:")) {
      auto& copies = it->product.starts_with("weapon:") ? save.weapon_copies
                                                        : save.outfit_copies;
      const std::string item = it->product.substr(7);
      const auto total = copies.find(item);
      if (total == copies.end() || total->second < it->quantity) {
        return {false, "Equipment accounting unavailable"};
      }
      total->second -= it->quantity;
    }
    stock->second -= it->quantity;
  }
  if (delivery) {
    if (OwnsCity(save, city)) {
      if (save.stocks[city][it->good] < it->quantity) {
        return {false, "Deposit the required goods in this town's warehouse"};
      }
      save.stocks[city][it->good] -= it->quantity;
    } else {
      if (GoodCount(save.inventory, it->good) < it->quantity ||
          save.stocks[city][it->good] > 1000000 - it->quantity) {
        return {false, "The selected resident must carry the requested goods"};
      }
      GoodCount(save.inventory, it->good) -= it->quantity;
      save.stocks[city][it->good] += it->quantity;
    }
  }
  if (save.coins > 10000000 - it->escrow) {
    return {false, "State treasury full"};
  }
  save.coins += it->escrow;
  it->escrow = 0;
  it->completed = true;
  save.completed_commissions =
      std::min(1000000000, save.completed_commissions + 1);
  UnlockTaskReward(save, it->reward);
  if (it->reward == "housing") {
    save.housing[city] = std::min(104, save.housing[city] + 1);
  } else if (it->reward == "care") {
    for (auto& c : save.citizens) {
      if (c.city == city && c.state == "active") {
        c.health = std::min(100, c.health + 20);
        if (c.npc == save.controlled_npc) {
          save.health = c.health;
        }
      }
    }
  }
  save.relations[city].opinion =
      std::min(100, save.relations[city].opinion + 5);
  if (it->kind == "trade") {
    ++save.orders;
    RememberDeal(save, *it, "Delivered");
    CreditDeed(save, save.controlled_npc, "Completed a foreign delivery", 1);
  }
  StoreControlled(save);
  RecordHistory(save, "city_task",
                it->kind == "trade" ? "Completed a trade order"
                                    : "Completed a town project",
                city);
  return {true,
          it->kind == "trade"
              ? "Delivery accepted; escrow paid to the state treasury"
              : "Town project complete; knowledge/trust awarded without coins"};
}
Action CancelCityTask(Save& save, uint64_t id) {
  auto it = std::find_if(save.city_tasks.begin(), save.city_tasks.end(),
                         [&](const auto& t) { return t.id == id; });
  if (it == save.city_tasks.end() || !it->accepted || it->completed) {
    return {false, "No accepted task to abandon"};
  }
  if (save.treasury[it->city] > 10000000 - it->escrow) {
    return {false, "Buyer treasury full"};
  }
  save.treasury[it->city] += it->escrow;
  RememberDeal(save, *it, "Defaulted");
  it->escrow = 0;
  it->accepted = false;
  it->completed = true;
  return {true, "Task abandoned; reserved payment returned to the buyer"};
}
Action AcceptTraveler(Save& save, int npc) {
  auto it = std::find_if(save.travelers.begin(), save.travelers.end(),
                         [&](const auto& t) { return t.npc == npc; });
  if (it == save.travelers.end() || it->accepted || it->declined ||
      !OwnsCity(save, it->city)) {
    return {false, "Wanderer unavailable"};
  }
  int city = it->city;
  if (CityPopulation(save, city) >= save.housing[city] ||
      save.stocks[city][2] < 5) {
    return {false, "A new resident needs a housing place and 5 berries"};
  }
  save.stocks[city][2] -= 5;
  Citizen c;
  c.npc = npc;
  c.city = city;
  c.position = Settlements()[city].pos + Vec{140, 80};
  c.outfit = "traveler";
  c.clothes["traveler"] = 1;
  ++save.outfit_copies["traveler"];
  save.citizens.push_back(c);
  it->accepted = true;
  GetCitizen(save, npc)->origin = city;
  RecordHistory(save, "immigration", "Welcomed " + it->name, city, npc);
  return {true, "Wanderer joined the town and can be selected"};
}
Action MoveResident(Save& save, int npc, int city) {
  StoreControlled(save);
  auto* c = GetCitizen(save, npc);
  if (c && FieldWorker(save, c->city, npc)) {
    return {false, "Recall the field worker first"};
  }
  if (!c || c->state != "active" || !OwnsCity(save, c->city) ||
      !OwnsCity(save, city) || city == c->city ||
      CityAt(save, c->npc == save.controlled_npc ? save.player : c->position) !=
          city) {
    return {
        false,
        "Send this resident to the destination town before changing residence"};
  }
  if (CityPopulation(save, city) >= save.housing[city] ||
      save.stocks[city][2] < 5) {
    return {false, "Destination needs housing space and 5 berries"};
  }
  save.stocks[city][2] -= 5;
  const int previous_city = c->city;
  c->city = city;
  c->order = {};
  c->workplace = 0;
  c->teacher = -1;
  c->lessons = 0;
  c->studying.clear();
  c->commander = -1;
  RecordHistory(save, "migration",
                ResidentName(save, npc) + " moved from " +
                    Settlements()[previous_city].name,
                city, npc, -1, 0, 0, previous_city);
  return {true, "Home town changed without teleporting the resident"};
}
Action BuildHousing(Save& save, int city) {
  if (save.strategy_mode) {
    return {false, "Choose a housing site in State / Growth"};
  }
  if (!OwnsCity(save, city) || !HasSkill(save, "construction") ||
      save.housing[city] >= 100) {
    return {false,
            "Housing requires your town and Construction; maximum 100 places"};
  }
  if (save.stocks[city][0] < 20 || save.stocks[city][1] < 10 ||
      save.coins < 10) {
    return {false,
            "Housing needs warehouse wood 20, stone 10 and state coins 10"};
  }
  save.stocks[city][0] -= 20;
  save.stocks[city][1] -= 10;
  save.coins -= 10;
  save.region_fund += 10;
  save.housing[city] += 4;
  return {true, "Housing capacity increased by four places"};
}
Action TreatResident(Save& save, int npc) {
  StoreControlled(save);
  auto* c = GetCitizen(save, npc);
  if (!c || c->state != "active" || c->health >= 100 ||
      !OwnsCity(save, c->city) ||
      CityAt(save, c->npc == save.controlled_npc ? save.player : c->position) !=
          c->city) {
    return {false, "Bring an injured resident to their home town"};
  }
  bool hospital = FacilityAccess(save, c->city, "hospital");
  if (!hospital && !FacilityAccess(save, c->city, "infirmary")) {
    return {false, "A local or road-connected infirmary is required"};
  }
  int cost = hospital ? 3 : 5;
  if (save.stocks[c->city][2] < cost || save.coins < cost) {
    return {false,
            "Treatment needs berries and coins: " + std::to_string(cost)};
  }
  save.stocks[c->city][2] -= cost;
  save.coins -= cost;
  save.region_fund += cost;
  c->health = std::min(100, c->health + (hospital ? 100 : 40));
  if (c->npc == save.controlled_npc) {
    save.health = c->health;
  }
  return {true, "Resident treated"};
}
Action ResearchHospital(Save& save) {
  if (save.technologies.contains("hospitals")) {
    return {false, "Hospital technology already known"};
  }
  if (!save.technologies.contains("medical_care") ||
      !FacilityAccess(save, CityAt(save, save.player), "school") ||
      save.coins < 80) {
    return {
        false,
        "Hospital research needs Medical care, a school and 80 state coins"};
  }
  save.coins -= 80;
  save.region_fund += 80;
  save.technologies.insert("hospitals");
  return {true, "Hospital technology learned by the state"};
}
Action EquipResidents(Save& save, const std::vector<int>& residents, int city,
                      const std::string& weapon, const std::string& outfit) {
  if (!save.nation || !OwnsCity(save, city) || residents.empty() ||
      residents.size() > 512 || (weapon.empty() && outfit.empty())) {
    return {false, "Select residents, an owned warehouse and equipment"};
  }
  if ((!weapon.empty() &&
       std::none_of(GetContent().weapons.begin(), GetContent().weapons.end(),
                    [&](const auto& item) { return item.id == weapon; })) ||
      (!outfit.empty() &&
       std::none_of(GetContent().outfits.begin(), GetContent().outfits.end(),
                    [&](const auto& item) { return item.id == outfit; }))) {
    return {false, "Unknown equipment"};
  }
  // Validate and stage on a copy: no warehouse/citizen allocation changes can
  // escape if any member is missing a copy or has not arrived at this town.
  Save staged = save;
  StoreControlled(staged);
  std::unordered_set<int> seen;
  for (int npc : residents) {
    auto* c = GetCitizen(staged, npc);
    if (!seen.insert(npc).second || !c || c->state != "active" ||
        !OwnsCity(staged, c->city) || c->underwater ||
        SurfaceCityAt(staged, c->position) != city) {
      return {false,
              "Every distinct active resident must visit this warehouse"};
    }
    if (c->job == "guard" && !weapon.empty() && Weapon(weapon).kind == "bow" &&
        !ResearchBranchKnown(staged, "militia")) {
      return {false, "Ranged defenders require the complete Militia branch"};
    }
    auto take = [&](auto& personal, const std::string& id,
                    const std::string& prefix) {
      if (id.empty() || personal[id] > 0) {
        return true;
      }
      auto& stock = staged.city_products[city][prefix + id];
      if (stock < 1) {
        return false;
      }
      --stock;
      ++personal[id];
      return true;
    };
    if (!take(c->weapons, weapon, "weapon:") ||
        !take(c->clothes, outfit, "outfit:")) {
      return {false, "Not enough warehouse copies for the entire group"};
    }
    if (!weapon.empty()) {
      c->weapon = weapon;
      c->cargo.weapon_id = weapon;
      c->cargo.sword = true;
      c->cargo.weapons.insert(weapon);
    }
    if (!outfit.empty()) {
      c->outfit = outfit;
      c->cargo.armor = Outfit(outfit).taken < 1;
    }
  }
  if (auto* controlled = GetCitizen(staged, staged.controlled_npc);
      controlled && controlled->state == "active") {
    LoadControlled(staged, *controlled);
  }
  RecordHistory(staged, "equipment", "Equipped a resident group", city);
  save = std::move(staged);
  return {true, "Group equipped; previous gear stays in each resident's cargo"};
}
Action AssignNationCitizen(Save& save, int npc, const std::string& job,
                           const std::string& weapon,
                           const std::string& outfit) {
  StoreControlled(save);
  auto* c = GetCitizen(save, npc);
  if (c && FieldWorker(save, c->city, npc)) {
    return {false, "Recall the field worker first"};
  }
  if (!c || c->state != "active" || !OwnsCity(save, c->city)) {
    return {false, "Resident unavailable"};
  }
  if (std::find(ResidentJobs().begin(), ResidentJobs().end(), job) ==
      ResidentJobs().end()) {
    return {false, "Unknown role"};
  }
  std::string tech = job == "gatherer" || job == "crafter" ? "apprenticeship"
                     : job == "guard"                      ? "militia"
                     : job == "trader"                     ? "commerce_school"
                     : job == "fisher"                     ? "navigation_school"
                     : job == "scholar" || job == "engineer"
                         ? "citizen_engineering"
                     : job == "ambassador" ? "diplomatic_corps"
                                           : "";
  if (!tech.empty() && (!save.technologies.contains(tech) ||
                        !FacilityAccess(save, c->city, "school"))) {
    return {false, "State training and a school are required"};
  }
  if ((!weapon.empty() && c->weapons[weapon] < 1) ||
      (!outfit.empty() && c->clothes[outfit] < 1)) {
    return {false,
            "Select this resident and withdraw the equipment from a warehouse "
            "first"};
  }
  if (job != "idle" && (outfit.empty() || Outfit(outfit).job != job)) {
    return {false, "Matching work clothes required"};
  }
  if (job == "guard" && weapon.empty()) {
    return {false,
            "Defender requires a personal weapon; bows need personal ammo"};
  }
  if (job == "guard" && !weapon.empty() && Weapon(weapon).kind == "bow" &&
      !ResearchBranchKnown(save, "militia")) {
    return {false, "Ranged defenders require the complete Militia branch"};
  }
  c->job = job;
  c->trained = job != "idle";
  c->weapon = weapon;
  if (!outfit.empty()) {
    c->outfit = outfit;
  }
  if (npc == save.controlled_npc) {
    LoadControlled(save, *c);
  }
  return {true, "Role and carried equipment assigned; no autonomous orders"};
}
namespace {
bool WorkshopAccess(const Save& save, const WorkshopJob& job,
                    const Facility& site) {
  if (!OwnsCity(save, job.source) && job.source == site.city &&
      job.destination == site.city) {
    // The local guild does not need the player's trade permission.
    return save.relations[site.city].treaty != Treaty::kWar;
  }
  return ReachableFacility(save, job.source, site.city);
}
}  // namespace
ProductionProgress GetProductionProgress(const Save& save,
                                         const WorkshopJob& job) {
  ProductionProgress progress;
  const int recipe = RecipeIndex(job.recipe);
  if (recipe < 0) {
    progress.state = "Unknown recipe";
    return progress;
  }
  const double duration = CraftDelay(Recipes()[recipe]);
  progress.remaining = std::max(0.0, job.due - save.production_time);
  progress.starts_in = std::max(0.0, job.due - duration - save.production_time);
  for (const auto& other : save.production) {
    if (other.facility == job.facility &&
        (other.due < job.due || (other.due == job.due && other.id < job.id))) {
      ++progress.ahead;
    }
  }
  progress.fraction =
      progress.ahead > 0
          ? 0.0
          : std::clamp(1 - progress.remaining / duration, 0.0, 1.0);
  const auto workshop =
      std::find_if(save.facilities.begin(), save.facilities.end(),
                   [&](const auto& f) { return f.id == job.facility; });
  if (Interrupted(save, job.source, Hazard::kBreakdown)) {
    progress.state = "Paused: equipment failure";
  } else if (workshop == save.facilities.end() ||
             !WorkshopAccess(save, job, *workshop)) {
    progress.state = "Paused: workshop access blocked";
  } else if (progress.ahead > 0) {
    progress.state = "Waiting #" + std::to_string(progress.ahead + 1);
  } else if (save.strategy_mode &&
             !Artisan(save, *workshop, Recipes()[recipe])) {
    progress.state = "Paused: needs " + Profession(workshop->kind) + " on site";
  } else if (progress.remaining <= 0) {
    progress.state = "Waiting for resource space";
  } else {
    progress.state = "Crafting";
  }
  return progress;
}
int TickProduction(Save& save, double elapsed_seconds) {
  if (!save.nation || !std::isfinite(elapsed_seconds) || elapsed_seconds <= 0) {
    return 0;
  }
  save.production_time += elapsed_seconds;
  int completed = 0;
  std::unordered_set<uint64_t> blocked;
  std::unordered_set<uint64_t> unstaffed;
  for (auto it = save.production.begin(); it != save.production.end();) {
    if (Interrupted(save, it->source, Hazard::kBreakdown)) {
      it->due += elapsed_seconds;
      ++it;
      continue;
    }
    if (blocked.contains(it->facility)) {
      ++it;
      continue;
    }
    auto f =
        std::find_if(save.facilities.begin(), save.facilities.end(),
                     [&](const auto& site) { return site.id == it->facility; });
    const auto& recipe = Recipes()[RecipeIndex(it->recipe)];
    if (save.strategy_mode && f != save.facilities.end()) {
      const auto* worker = Artisan(save, *f, recipe, it->artisan);
      // A replacement may already be on the approved harvesting crew. Wait
      // for the next planning phase instead of giving them both shifts.
      const bool changed = save.turn_steps && OwnsCity(save, it->source) &&
                           worker && worker->npc != it->artisan;
      if (unstaffed.contains(f->id) || !worker || changed ||
          it->source != f->city || it->destination != f->city ||
          RecipeFacility(recipe) != f->kind) {
        unstaffed.insert(f->id);
        it->due += elapsed_seconds;
        ++it;
        continue;
      }
      it->artisan = worker->npc;
    }
    if (f == save.facilities.end() || !WorkshopAccess(save, *it, *f)) {
      // Shift the full queue while access is blocked; materials stay reserved.
      it->due += elapsed_seconds;
      ++it;
      continue;
    }
    if (it->due > save.production_time + 1e-6) {
      if (save.strategy_mode && save.turn_steps &&
          f->active_turn != save.turn) {
        f->active_turn = save.turn;
        ++f->shifts;
      }
      ++it;
      continue;
    }
    std::string product = CanonicalProduct(recipe.result);
    int amount = product == "ammo" ? 10 : 1;
    const auto stock = save.city_products[it->destination].find(product);
    const int stored =
        stock == save.city_products[it->destination].end() ? 0 : stock->second;
    const bool full = product == "steel"
                          ? save.stocks[it->destination][10] > 999997
                          : stored > 1000000 - amount;
    if (full) {
      // Finished work waits for storage. Later jobs cannot run past this head;
      // reanchor the queue only by the actual time it has been blocked.
      const double delay = std::max(0.0, save.production_time - it->due);
      for (auto& later : save.production) {
        if (later.facility == it->facility && later.id != it->id &&
            later.due >= it->due) {
          later.due += delay;
        }
      }
      it->due = save.production_time;
      blocked.insert(it->facility);
      ++it;
      continue;
    }
    if (save.strategy_mode && save.turn_steps) {
      if (f->active_turn != save.turn) {
        f->active_turn = save.turn;
        ++f->shifts;
      }
      ++f->completed;
    }
    if (product == "steel") {
      save.stocks[it->destination][10] += 3;
    } else {
      auto& count = save.city_products[it->destination][product];
      count += amount;
      if (product.starts_with("weapon:")) {
        ++save.weapon_copies[product.substr(7)];
      } else if (product.starts_with("outfit:")) {
        ++save.outfit_copies[product.substr(7)];
      }
    }
    if (save.strategy_mode) {
      auto& field = save.exchange.accounts[it->source].deposit;
      for (int good : kSalvageGoods) {
        field.used[good == 10 ? 3 : good - 6] += it->materials[good];
      }
    }
    save.region_fund += it->fee;
    if (OwnsCity(save, it->source)) {
      ++save.crafted;
      ++completed;
    }
    if (auto* worker = GetCitizen(save, it->artisan)) {
      CreditPractice(*worker, f->kind);
      CreditDeed(save, worker->npc, "Crafted " + recipe.name,
                 product == "steel" ? 5 : 1);
    } else {
      for (auto& local : save.local_artisans) {
        if (local.npc == it->artisan) {
          CreditPractice(local, f->kind);
          break;
        }
      }
    }
    RecordHistory(save, "production", "Finished " + recipe.name,
                  it->destination, it->artisan, -1, 0,
                  product == "steel" ? 3 : amount);
    it = save.production.erase(it);
  }
  if (MoneySupply(save) != save.money_supply) {
    throw std::runtime_error("Production payment changed the money supply");
  }
  return completed;
}
void TickNation(Save& save, float dt) {
  if (!save.nation || !std::isfinite(dt) || dt <= 0) {
    return;
  }
  StoreControlled(save);
  for (auto& task : save.city_tasks) {
    if (task.completed) {
      continue;
    }
    const bool expired = task.expires > 0 && task.expires <= save.game_time;
    const bool own_trade = task.kind == "trade" && OwnsCity(save, task.city);
    if (!expired && !own_trade) {
      continue;
    }
    // A full buyer retains the escrow until a later tick can refund it. The
    // expired task cannot be delivered during that wait; no money disappears.
    if (save.treasury[task.city] > 10000000 - task.escrow) {
      continue;
    }
    save.treasury[task.city] += task.escrow;
    task.escrow = 0;
    task.completed = true;
    if (expired && task.accepted && !own_trade) {
      RememberDeal(save, task, "Defaulted");
      task.accepted = false;
      RecordHistory(save, "task_expired", "Missed a delivery deadline",
                    task.city);
    }
  }
  for (auto& plot : save.plots) {
    if (plot.good == 2 && !plot.ready) {
      // due stores remaining growth at normal speed. Never reset a crop
      // at a season boundary or charge both penalties for the same step.
      if (Interrupted(save, plot.city, Hazard::kCropFailure)) {
        plot.due += dt;
      } else if (WinterGrowth(save, plot.city)) {
        plot.due += dt * .5;
      }
    }
    plot.ready = save.game_time >= plot.due;
  }
  for (auto it = save.shipments.begin(); it != save.shipments.end();) {
    bool access = OwnsCity(save, it->from)
                      ? ConnectedCities(save, it->from, it->to)
                      : PeacefulCity(save, it->from);
    if (!access || Interrupted(save, it->from, Hazard::kFlood) ||
        Interrupted(save, it->to, Hazard::kFlood)) {
      it->due += dt;
      ++it;
    } else if (save.game_time >= it->due &&
               save.stocks[it->to][it->good] <= 1000000 - it->quantity) {
      save.stocks[it->to][it->good] += it->quantity;
      save.known_goods[it->good] = true;
      RecordHistory(save, "shipment", "Received scheduled cargo", it->to);
      it = save.shipments.erase(it);
    } else {
      ++it;
    }
  }
  int64_t cycle = static_cast<int64_t>(save.game_time / 120);
  if (cycle != save.economy_cycle) {
    save.economy_cycle = cycle;
    // Strategy sales settle exclusively through the reviewed municipal plan.
    for (int city = 0; city < static_cast<int>(save.stocks.size()); ++city) {
      if (save.strategy_mode || !OwnsCity(save, city)) {
        continue;
      }
      int good = static_cast<int>(
          Hash(save.seed ^ city ^ static_cast<uint64_t>(cycle)) % 3);
      good = good == 0 ? 0 : good == 1 ? 2 : 3;
      if (save.stocks[city][good] > 30 && save.region_fund >= 4 &&
          save.treasury[city] <= 9999996) {
        save.stocks[city][good] -= 2;
        save.region_fund -= 4;
        save.treasury[city] += 4;
      }
    }
    RefreshBoards(save,
                  save.strategy_mode ? BoardScope::kOwned : BoardScope::kAll);
    if (cycle % 3 == 0) {
      for (int city = 0; city < static_cast<int>(save.stocks.size()); ++city) {
        bool waiting = std::any_of(
            save.travelers.begin(), save.travelers.end(), [&](const auto& t) {
              return t.city == city && !t.accepted && !t.declined;
            });
        if (OwnsCity(save, city) && !waiting) {
          auto reusable = std::find_if(
              save.travelers.begin(), save.travelers.end(), [&](const auto& t) {
                return t.declined && !t.accepted && !GetCitizen(save, t.npc);
              });
          if (reusable != save.travelers.end()) {
            // A declined visitor can return; never reuse an accepted identity,
            // including a captive or a persistent dead-resident tombstone.
            reusable->city = city;
            reusable->declined = false;
          } else if (save.travelers.size() < 128) {
            int npc =
                static_cast<int>(MakeNpcs().size() + save.travelers.size());
            save.travelers.push_back(
                {npc, "Wanderer " + std::to_string(save.travelers.size() + 1),
                 city, false, false});
          }
        }
      }
    }
  }
  if (MoneySupply(save) != save.money_supply) {
    throw std::runtime_error(
        "Money ledger mismatch: a payment created or destroyed coins");
  }
}
}  // namespace frontier
