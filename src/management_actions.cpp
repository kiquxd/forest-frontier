#include "management_actions.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

#include "adventure.hpp"
#include "exchange.hpp"
#include "freight.hpp"
#include "geometry.hpp"
#include "nation.hpp"
#include "progress.hpp"
#include "settlement_system.hpp"
#include "vessels.hpp"

namespace frontier {
namespace {
bool* Tool(Inventory& cargo, const std::string& product) {
  return product == "axe"       ? &cargo.axe
         : product == "pickaxe" ? &cargo.pickaxe
         : product == "rod"     ? &cargo.rod
         : product == "sonar"   ? &cargo.sonar
         : product == "oxygen"  ? &cargo.oxygen
                                : nullptr;
}
int* Supply(Inventory& cargo, const std::string& product) {
  return product == "ammo"       ? &cargo.ammo
         : product == "potion"   ? &cargo.potions
         : product == "repair"   ? &cargo.repairs
         : product == "campfire" ? &cargo.campfires
                                 : nullptr;
}
bool LocalGroup(const Save& save, const std::vector<int>& residents, int city) {
  if (!save.nation || !OwnsCity(save, city) || residents.empty() ||
      residents.size() > 512) {
    return false;
  }
  std::set<int> seen;
  for (int npc : residents) {
    const auto* c = GetCitizen(save, npc);
    const bool selected = npc == save.controlled_npc;
    if (!seen.insert(npc).second || !c || c->state != "active" ||
        !OwnsCity(save, c->city) ||
        (selected ? save.submerged : c->underwater) ||
        SurfaceCityAt(save, selected ? save.player : c->position) != city) {
      return false;
    }
  }
  return true;
}
void SyncCargo(Save& save) {
  if (HasControlled(save)) {
    save.inventory = GetCitizen(save, save.controlled_npc)->cargo;
    save.vessels = GetCitizen(save, save.controlled_npc)->vessels;
  }
}
}  // namespace
Action SupplyResidents(Save& save, const std::vector<int>& residents, int city,
                       const std::string& product, int target) {
  Inventory probe;
  if (!LocalGroup(save, residents, city) || target < 1 || target > 1000 ||
      (!Tool(probe, product) && !Supply(probe, product) && product != "boat" &&
       product != "ship" && product != "submarine" &&
       !product.starts_with("vessel:"))) {
    return {
        false,
        "Choose local owned residents and a tool or supply target (1-1000)"};
  }
  if (!IsFreightProduct(product)) {
    return {false, "Unknown supply or vessel"};
  }
  Save staged = save;
  StoreControlled(staged);
  for (int npc : residents) {
    auto& cargo = GetCitizen(staged, npc)->cargo;
    auto& stock = staged.city_products[city][product];
    auto* c = GetCitizen(staged, npc);
    bool* flag = product == "boat"        ? &cargo.boat
                 : product == "ship"      ? &cargo.ship
                 : product == "submarine" ? &cargo.submarine
                                          : Tool(cargo, product);
    if (product.starts_with("vessel:")) {
      const std::string id = product.substr(7);
      if (SurveyHull(Vessel(id).number)) {
        return {false, "Commission research vessels at a pier"};
      }
      if (!c->vessels.contains(id)) {
        if (stock < 1) {
          return {false, "Not enough vessels for the entire group"};
        }
        --stock;
        c->vessels.insert(id);
      }
    } else if (auto* tool = flag) {
      if (!*tool) {
        if (stock < 1) {
          return {false, "Not enough tools for the entire group"};
        }
        --stock;
        *tool = true;
      }
    } else {
      auto* supply = Supply(cargo, product);
      const int needed = std::max(0, target - *supply);
      if (stock < needed) {
        return {false, "Not enough supplies for the entire group"};
      }
      stock -= needed;
      *supply += needed;
    }
  }
  SyncCargo(staged);
  RecordHistory(staged, "equipment", "Supplied resident group: " + product,
                city);
  save = std::move(staged);
  return {true, "Group supplied; existing personal supplies were reused"};
}
const std::vector<WorkKit>& WorkKits() {
  static const std::vector<WorkKit> kKits = {
      {"Forester", "forager", {"axe"}},
      {"Miner", "artisan", {"pickaxe"}},
      {"Fisher", "sailor", {"rod"}},
      {"Diver", "diver", {"sonar", "oxygen"}}};
  return kKits;
}
namespace {
Action ApplyKit(Save& save, const std::vector<int>& residents, int city,
                const WorkKit& definition) {
  if (!LocalGroup(save, residents, city)) {
    return {false, "Choose residents at this warehouse"};
  }
  Save staged = save;
  if (!definition.outfit.empty() || !definition.weapon.empty()) {
    auto result = EquipResidents(staged, residents, city, definition.weapon,
                                 definition.outfit);
    if (!result.ok) {
      return result;
    }
  }
  for (const auto& tool : definition.tools) {
    auto result = SupplyResidents(staged, residents, city, tool,
                                  definition.quantities.contains(tool)
                                      ? definition.quantities.at(tool)
                                      : 1);
    if (!result.ok) {
      return result;
    }
  }
  save = std::move(staged);
  return {true,
          definition.name + " kit equipped; profession and orders unchanged"};
}
}  // namespace
bool ValidWorkKit(const WorkKit& kit) {
  if (kit.name.empty() || kit.name.size() > 64 || kit.tools.size() > 32 ||
      (kit.tools.empty() && kit.weapon.empty() && kit.outfit.empty())) {
    return false;
  }
  if ((!kit.weapon.empty() &&
       std::none_of(GetContent().weapons.begin(), GetContent().weapons.end(),
                    [&](const auto& item) { return item.id == kit.weapon; })) ||
      (!kit.outfit.empty() &&
       std::none_of(GetContent().outfits.begin(), GetContent().outfits.end(),
                    [&](const auto& item) { return item.id == kit.outfit; }))) {
    return false;
  }
  std::set<std::string> seen;
  if (kit.quantities.size() > kit.tools.size()) {
    return false;
  }
  for (const auto& [item, count] : kit.quantities) {
    Inventory probe;
    if (std::find(kit.tools.begin(), kit.tools.end(), item) ==
            kit.tools.end() ||
        !Supply(probe, item) || count < 1 || count > 1000) {
      return false;
    }
  }
  for (const auto& item : kit.tools) {
    Inventory probe;
    if (!seen.insert(item).second || !IsFreightProduct(item) ||
        (!Tool(probe, item) && !Supply(probe, item) && item != "boat" &&
         item != "ship" && item != "submarine" &&
         !item.starts_with("vessel:"))) {
      return false;
    }
  }
  return true;
}
Action UpdateWorkKit(Save& save, size_t index, const WorkKit& kit) {
  if (!save.nation || index >= save.custom_kits.size() || !ValidWorkKit(kit)) {
    return {false, "Choose a valid saved kit and definition"};
  }
  save.custom_kits[index] = kit;
  return {true, "Kit changes saved; no equipment moved"};
}
Action DeleteWorkKit(Save& save, size_t index) {
  if (!save.nation || index >= save.custom_kits.size()) {
    return {false, "Unknown saved kit"};
  }
  save.custom_kits.erase(save.custom_kits.begin() + index);
  return {true, "Kit definition deleted; personal gear and cargo unchanged"};
}
Action StoreWorkKit(Save& save, const WorkKit& kit) {
  if (!save.nation || save.custom_kits.size() >= 16 || !ValidWorkKit(kit)) {
    return {false,
            "Choose valid gear/tools and a kit name; limit 16 saved kits"};
  }
  save.custom_kits.push_back(kit);
  return {true, "Custom work kit saved in this world"};
}
Action ApplyCustomKit(Save& save, const std::vector<int>& residents, int city,
                      size_t kit) {
  if (kit >= save.custom_kits.size()) {
    return {false, "Unknown custom kit"};
  }
  const auto definition = save.custom_kits[kit];
  return ApplyKit(save, residents, city, definition);
}
Action ApplyWorkKit(Save& save, const std::vector<int>& residents, int city,
                    size_t kit) {
  if (kit >= WorkKits().size()) {
    return {false, "Unknown work kit"};
  }
  return ApplyKit(save, residents, city, WorkKits()[kit]);
}
Action DismissResident(Save& save, int npc) {
  const auto* actor = GetCitizen(save, npc);
  if (actor && FieldWorker(save, actor->city, npc)) {
    return {false, "Recall the field worker first"};
  }
  if (!save.nation || !actor || actor->state != "active" ||
      !OwnsCity(save, actor->city) || npc == save.controlled_npc ||
      actor->underwater ||
      SurfaceCityAt(save, actor->position) != actor->city) {
    return {
        false,
        "Switch away, then dismiss an active resident at their home warehouse"};
  }
  Save staged = save;
  StoreControlled(staged);
  auto* c = GetCitizen(staged, npc);
  const int city = c->city;
  for (int good = 0; good < kGoodTypes; ++good) {
    const int count = GoodCount(c->cargo, good);
    if (staged.stocks[city][good] > 1000000 - count) {
      return {false, "Clear warehouse space before dismissal"};
    }
    staged.stocks[city][good] += count;
  }
  auto deposit = [&](const std::string& product, int count) {
    if (count == 0) {
      return true;
    }
    auto& stock = staged.city_products[city][product];
    if (stock > 1000000 - count) {
      return false;
    }
    stock += count;
    return true;
  };
  for (const auto& [id, count] : c->weapons) {
    if (!deposit("weapon:" + id, count)) {
      return {false, "Weapon storage full"};
    }
  }
  for (const auto& [id, count] : c->clothes) {
    if (!deposit("outfit:" + id, count)) {
      return {false, "Clothing storage full"};
    }
  }
  for (const auto& id : c->vessels) {
    if (!deposit("vessel:" + id, 1)) {
      return {false, "Vessel storage full"};
    }
  }
  for (const std::string item :
       {"axe", "pickaxe", "rod", "sonar", "oxygen", "boat", "ship", "submarine",
        "ammo", "potion", "repair", "campfire"}) {
    const bool* flag = item == "boat"        ? &c->cargo.boat
                       : item == "ship"      ? &c->cargo.ship
                       : item == "submarine" ? &c->cargo.submarine
                                             : Tool(c->cargo, item);
    const int count = flag ? static_cast<int>(*flag) : *Supply(c->cargo, item);
    if (!deposit(item, count)) {
      return {false, "Tool/supply storage full"};
    }
  }
  c->weapons.clear();
  c->clothes.clear();
  c->vessels.clear();
  c->cargo = {};
  c->weapon.clear();
  c->outfit.clear();
  c->order = {};
  c->job = "idle";
  c->trained = false;
  c->health = 0;
  c->state = "dismissed";
  RecordHistory(staged, "dismissal",
                "Resident dismissed; cargo returned to home warehouse", city,
                npc);
  save = std::move(staged);
  return {true, "Resident dismissed permanently; all gear and cargo returned"};
}
Action BuildGate(Save& save, int city) {
  if (!save.nation || !OwnsCity(save, city) ||
      !HasSkill(save, "construction") ||
      !MissingSkillPrerequisites(save, "construction").empty()) {
    return {false, "Owned town and complete Construction branch required"};
  }
  if (std::any_of(
          save.walls.begin(), save.walls.end(),
          [&](const auto& wall) { return wall.city == city && wall.gate; }) ||
      save.stocks[city][0] < 8 || save.stocks[city][1] < 3) {
    return {false, "One gate per town; needs city wood 8 and stone 3"};
  }
  const auto center = Settlements()[city].pos;
  const float angle = 6.2831853f / 12;
  save.walls.push_back(
      {city, center + Vec{355, 0},
       center + Vec{std::cos(angle) * 355, std::sin(angle) * 355},
       save.technologies.contains("fortification") ? 400 : 200, true, true});
  save.stocks[city][0] -= 8;
  save.stocks[city][1] -= 3;
  return {true, "Eastern gate built open"};
}
Action SetGateOpen(Save& save, size_t index, bool open) {
  if (!save.nation || index >= save.walls.size() || !save.walls[index].gate ||
      !OwnsCity(save, save.walls[index].city) || save.walls[index].hp <= 0) {
    return {false, "Choose an intact owned gate"};
  }
  auto& gate = save.walls[index];
  if (!open) {
    for (const auto& c : save.citizens) {
      const bool selected = c.npc == save.controlled_npc;
      if (c.state == "active" && !(selected ? save.submerged : c.underwater) &&
          SegmentDistance(selected ? save.player : c.position, gate.a, gate.b) <
              24) {
        return {false, "Move residents away before closing the gate"};
      }
    }
    for (const auto& cart : save.freight_carts) {
      if (SegmentDistance(cart.position, gate.a, gate.b) < 28) {
        return {false, "Move carts away before closing the gate"};
      }
    }
  }
  gate.open = open;
  return {true, open ? "Gate opened" : "Gate closed"};
}
Action PromoteProduction(Save& save, uint64_t id) {
  auto chosen = std::find_if(save.production.begin(), save.production.end(),
                             [&](const auto& job) { return job.id == id; });
  if (!save.nation || chosen == save.production.end() ||
      !OwnsCity(save, chosen->source)) {
    return {false, "Choose an owned production job"};
  }
  std::vector<size_t> slots;
  std::vector<WorkshopJob> queue;
  for (size_t i = 0; i < save.production.size(); ++i) {
    if (save.production[i].facility == chosen->facility) {
      slots.push_back(i);
      queue.push_back(save.production[i]);
    }
  }
  std::sort(queue.begin(), queue.end(), [](const auto& a, const auto& b) {
    return a.due != b.due ? a.due < b.due : a.id < b.id;
  });
  auto target = std::find_if(queue.begin(), queue.end(),
                             [&](const auto& job) { return job.id == id; });
  if (target - queue.begin() < 2) {
    return {false, "The running job stays first; this job is already next"};
  }
  std::rotate(queue.begin() + 1, target, target + 1);
  double due = std::max(save.production_time, queue[0].due);
  for (size_t i = 1; i < queue.size(); ++i) {
    const auto recipe =
        std::find_if(Recipes().begin(), Recipes().end(),
                     [&](const auto& r) { return r.id == queue[i].recipe; });
    due += CraftDelay(*recipe);
    queue[i].due = due;
  }
  for (size_t i = 0; i < slots.size(); ++i) {
    save.production[slots[i]] = queue[i];
  }
  return {true, "Job moved next; active progress, inputs and fees preserved"};
}
Action RemovePlant(Save& save, size_t index) {
  if (!save.nation || index >= save.plots.size() ||
      !OwnsCity(save, save.plots[index].city)) {
    return {false, "Choose a plot in your town"};
  }
  const auto plot = save.plots[index];
  if (plot.resource.id) {
    for (auto& c : save.citizens) {
      if (c.order.target == plot.resource.id) {
        c.order.target = 0;
        c.order.phase = "seek";
        c.order.progress = 0;
        c.order.route.clear();
      }
    }
  }
  save.plots.erase(save.plots.begin() + index);
  RecordHistory(save, "planting", "Removed a planting plot without refund",
                plot.city);
  return {true, "Plot removed; no supplies or harvest refunded"};
}
Action RepairWall(Save& save, size_t index) {
  if (!save.nation || index >= save.walls.size() ||
      !OwnsCity(save, save.walls[index].city) ||
      !HasSkill(save, "construction") ||
      !MissingSkillPrerequisites(save, "construction").empty()) {
    return {false, "Owned wall and the complete Construction branch required"};
  }
  auto& wall = save.walls[index];
  const int maximum = save.technologies.contains("fortification") ? 400 : 200;
  if (wall.hp >= maximum) {
    return {false, "Wall intact"};
  }
  const int wood = (8 * (maximum - wall.hp) + maximum - 1) / maximum;
  const int stone = (3 * (maximum - wall.hp) + maximum - 1) / maximum;
  if (save.stocks[wall.city][0] < wood || save.stocks[wall.city][1] < stone) {
    return {false, "Repair needs city wood " + std::to_string(wood) +
                       " and stone " + std::to_string(stone)};
  }
  save.stocks[wall.city][0] -= wood;
  save.stocks[wall.city][1] -= stone;
  wall.hp = maximum;
  return {true, "Wall repaired from city materials"};
}
bool IsCommissionProduct(const std::string& product) {
  return product == "weapon:wood_sword" || product == "outfit:traveler" ||
         product == "axe" || product == "potion" || product == "repair";
}
Action CommissionEquipment(Save& save, int city, const std::string& product) {
  if (!save.nation || !OwnsCity(save, city) || save.city_tasks.size() >= 2048 ||
      !IsCommissionProduct(product)) {
    return {false, "Choose a supported spare-item commission in your town"};
  }
  if (std::any_of(save.city_tasks.begin(), save.city_tasks.end(),
                  [&](const auto& task) {
                    return task.city == city && task.product == product &&
                           (!task.completed || task.accepted);
                  })) {
    return {false, "This commission is already open or fulfilled"};
  }
  CityTask task{
      save.next_entity++, city, "equipment", 0, 2, 0, 0, false, false, "trust"};
  task.product = product;
  save.city_tasks.push_back(std::move(task));
  return {
      true,
      "Equipment project posted: deposit two spare copies in this warehouse"};
}
}  // namespace frontier
