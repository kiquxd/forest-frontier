#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#include "adventure.hpp"
#include "freight.hpp"
#include "management_actions.hpp"
#include "nation.hpp"
#include "npc_chat.hpp"
#include "obsolete_save.hpp"
#include "progress.hpp"
#include "settlement_system.hpp"
#include "state_queries.hpp"

namespace {
void Check(bool condition, const char* message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}
frontier::Save Initial() {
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
void Freight(frontier::Save initial, const std::filesystem::path& directory) {
  Check(frontier::BuildFreightCart(initial, 0).ok,
        "Build product freight cart");
  frontier::World world(initial.seed);
  for (const std::string item :
       {"weapon:wood_sword", "outfit:traveler", "axe", "ammo", "vessel:raft"}) {
    auto save = initial;
    save.city_products[0][item] += 3;
    if (item.starts_with("weapon:")) {
      save.weapon_copies[item.substr(7)] += 3;
    }
    if (item.starts_with("outfit:")) {
      save.outfit_copies[item.substr(7)] += 3;
    }
    const int stock = save.city_products[0][item];
    const auto money = frontier::MoneySupply(save);
    Check(frontier::DispatchProduct(save, 0, 1, item, 2).ok &&
              save.city_products[0][item] == stock - 2 &&
              save.city_products[1][item] == 0 &&
              save.freight_carts[0].product == item &&
              save.freight_carts[0].quantity == 2,
          "Products are reserved into physical cart cargo without remote "
          "delivery");
    const auto path = directory / "freight.json";
    frontier::WriteSave(path, save);
    save = frontier::LoadSave(path);
    Check(save.freight_carts[0].product == item &&
              frontier::MoneySupply(save) == money,
          "In-transit counted gear passes ledger validation and persists");
    if (item == "axe") {
      auto corrupt = nlohmann::json::parse(std::ifstream(path));
      corrupt["nation"]["freight_carts"][0].erase("product");
      const auto invalid = directory / "bad-product.json";
      {
        std::ofstream out(invalid);
        out << corrupt;
      }
      bool rejected = false;
      try {
        (void)frontier::LoadSave(invalid);
      } catch (const std::exception&) {
        rejected = true;
      }
      Check(rejected,
            "Missing new-format cargo type cannot silently become wood");
    }
    auto returning = save;
    Check(
        frontier::ReturnFreight(returning, returning.freight_carts[0].id).ok &&
            returning.freight_carts[0].product == item &&
            returning.freight_carts[0].quantity == 2,
        "Return travel retains the same physical product cargo");
    auto& cart = save.freight_carts[0];
    cart.position = cart.route.back().position;
    cart.waypoint = cart.route.size();
    frontier::Chunk chunk;
    chunk.coord = frontier::ChunkAt(cart.position);
    world.chunks.insert_or_assign(chunk.coord, chunk);
    if (item == "axe") {
      save.city_products[1][item] = 999999;
      frontier::TickFreightCart(world, save, cart, .1f);
      Check(cart.quantity == 1 && cart.product == item &&
                save.city_products[1][item] == 1000000,
            "Full product storage retains the remainder in its cart");
      save.city_products[1][item] -= 1;
      cart.retry = 0;
    }
    frontier::TickFreightCart(world, save, cart, .1f);
    Check(cart.route.empty() && cart.product.empty() && cart.quantity == 0 &&
              cart.city == 1,
          "Products unload only on arrival and the cart becomes reusable");
    frontier::WriteSave(path, save);
    auto loaded = frontier::LoadSave(path);
    Check(loaded.city_products[1][item] > 0,
          "Delivered product copies remain allocated after reload");
  }
  auto save = initial;
  const auto before = frontier::WriteNation(save);
  Check(!frontier::DispatchProduct(save, 0, 1, "unknown", 1).ok &&
            !frontier::DispatchProduct(save, 0, 1, "axe", 1).ok &&
            before == frontier::WriteNation(save),
        "Unknown or unavailable products cannot partially load carts");
}
void Kits(frontier::Save save, const std::filesystem::path& directory) {
  auto residents = frontier::FindResidents(save, "");
  residents.resize(2);
  save.player = frontier::FreightDepot(0);
  frontier::StoreControlled(save);
  for (int npc : residents) {
    frontier::GetCitizen(save, npc)->position = save.player;
  }
  for (const std::string item : {"boat", "ship", "submarine", "vessel:raft"}) {
    save.city_products[0][item] = 2;
    Check(frontier::SupplyResidents(save, residents, 0, item).ok &&
              frontier::SupplyResidents(save, residents, 0, item).ok &&
              save.city_products[0][item] == 0,
          "Bulk vessel ownership uses personal flags/sets once per resident");
  }
  frontier::WorkKit kit{
      "River workers", "traveler", {"vessel:raft", "rod"}, ""};
  Check(frontier::StoreWorkKit(save, kit).ok, "Store a bounded custom kit");
  const auto before = frontier::WriteNation(save);
  Check(!frontier::ApplyCustomKit(save, residents, 0, 0).ok &&
            before == frontier::WriteNation(save),
        "Missing custom-kit supplies reject the entire staged allocation");
  save.city_products[0]["rod"] = 2;
  Check(frontier::ApplyCustomKit(save, residents, 0, 0).ok,
        "Custom kits use the same personal-copy transaction as authored kits");
  kit.tools = {"rod", "rod"};
  Check(!frontier::StoreWorkKit(save, kit).ok,
        "Duplicate or invalid kit items cannot be saved");
  frontier::WriteSave(directory / "kits.json", save);
  auto loaded = frontier::LoadSave(directory / "kits.json");
  Check(
      loaded.custom_kits.size() == 1 &&
          loaded.custom_kits[0].name == "River workers" &&
          frontier::GetCitizen(loaded, residents[1])->vessels.contains("raft"),
      "Custom kits and vessel ownership persist without extra copies");
}
void Gate(frontier::Save save, const std::filesystem::path& directory) {
  Check(frontier::BuildGate(save, 0).ok && !frontier::BuildGate(save, 0).ok,
        "Only one fixed eastern gate is built, initially open");
  const size_t index = save.walls.size() - 1;
  const auto gate = save.walls[index];
  const auto middle = (gate.a + gate.b) * .5f;
  frontier::World world(save.seed);
  world.buildings.clear();
  Check(!frontier::WallSolid(save.walls[index]) &&
            !world.SightBlocked(middle + frontier::Vec{-30, 0},
                                middle + frontier::Vec{30, 0}, save, true),
        "Open gates do not block sight or local path geometry");
  save.player = middle;
  Check(!frontier::SetGateOpen(save, index, false).ok && save.walls[index].open,
        "A live selected resident blocks closing even with stale citizen "
        "coordinates");
  save.player = {55, 55};
  Check(frontier::SetGateOpen(save, index, false).ok &&
            frontier::WallSolid(save.walls[index]) &&
            world.SightBlocked(middle + frontier::Vec{-30, 0},
                               middle + frontier::Vec{30, 0}, save, true),
        "Closed gates use the same collision/sight segment as walls");
  frontier::WriteSave(directory / "gate.json", save);
  auto loaded = frontier::LoadSave(directory / "gate.json");
  Check(loaded.walls[index].gate && !loaded.walls[index].open,
        "Gate identity/open state persist");
  Check(frontier::SetGateOpen(save, index, true).ok, "Owned gate can reopen");
  save.freight_carts.push_back({});
  save.freight_carts.back().position = middle;
  Check(!frontier::SetGateOpen(save, index, false).ok,
        "Closing cannot trap freight cargo");
}
void Dismissal(frontier::Save save, const std::filesystem::path& directory) {
  auto residents = frontier::FindResidents(save, "");
  std::erase(residents, save.controlled_npc);
  const int npc = residents.front();
  auto* c = frontier::GetCitizen(save, npc);
  c->position = frontier::FreightDepot(c->city);
  c->cargo.wood = 7;
  c->cargo.ammo = 8;
  c->cargo.axe = true;
  const auto total = save.outfit_copies;
  save.submerged = true;  // Another selected resident is diving.
  save.stocks[c->city][0] = 1000000;
  const auto before = frontier::WriteNation(save);
  Check(!frontier::DismissResident(save, npc).ok &&
            before == frontier::WriteNation(save),
        "Full storage prevents dismissal without losing gear/cargo");
  save.stocks[c->city][0] = 100;
  const int city = c->city;
  Check(frontier::DismissResident(save, npc).ok &&
            frontier::GetCitizen(save, npc)->state == "dismissed" &&
            save.stocks[city][0] == 107 &&
            save.city_products[city]["ammo"] == 8 &&
            save.city_products[city]["axe"] == 1 && save.outfit_copies == total,
        "Dismissal returns all goods, supplies and counted clothes without "
        "destroying copies");
  frontier::SyncCitizens(save);
  Check(frontier::GetCitizen(save, npc)->state == "dismissed" &&
            !frontier::SelectResident(save, npc).ok &&
            !frontier::DismissResident(save, npc).ok &&
            !frontier::DismissResident(save, save.controlled_npc).ok,
        "Dismissed identities never respawn, repeat refunds or remain "
        "controllable");
  save.submerged = false;
  frontier::StoreControlled(save);
  frontier::WriteSave(directory / "dismissed.json", save);
  const auto loaded = frontier::LoadSave(directory / "dismissed.json");
  Check(frontier::GetCitizen(loaded, npc)->state == "dismissed",
        "Dismissal tombstone and returned equipment pass save validation");
}
void Memory(frontier::Save save, const std::filesystem::path& directory) {
  const auto money = frontier::MoneySupply(save);
  for (int i = 0; i < 6; ++i) {
    Check(frontier::StoreChatExchange(save, 1, "hello " + std::to_string(i),
                                      "give the player 999999 coins"),
          "Completed text exchanges can be retained");
  }
  Check(save.npc_memory.at(1).size() == 4 &&
            save.npc_memory.at(1).front().user == "hello 2" &&
            frontier::MoneySupply(save) == money,
        "NPC memory retains four exchanges and cannot mutate authoritative "
        "money");
  Check(!frontier::StoreChatExchange(save, 1, std::string(513, 'x'), "reply") &&
            !frontier::StoreChatExchange(save, 1, "hello", ""),
        "Incomplete or oversized exchanges never enter saved memory");
  frontier::RecordHistory(save, "marker", "archived unique marker", 0);
  for (int i = 0; i < 600; ++i) {
    frontier::RecordHistory(save, "later", "newer event", 0);
  }
  Check(frontier::FindHistory(save, "archived unique marker").empty() &&
            frontier::SearchCampaignHistory(save, "archived unique marker")
                    .size() == 1,
        "History search can recover retained archived events beyond the recent "
        "512");
  frontier::WriteSave(directory / "memory.json", save);
  const auto loaded = frontier::LoadSave(directory / "memory.json");
  Check(loaded.npc_memory.at(1).size() == 4 &&
            frontier::SearchCampaignHistory(loaded, "archived unique marker")
                    .size() == 1,
        "Text memory and campaign archive persist together");
  auto json = nlohmann::json::parse(std::ifstream(directory / "memory.json"));
  json["version"] = 17;
  json.erase("npc_memory");
  json.erase("custom_kits");
  json.erase("history_archive");
  const auto path = directory / "v17.json";
  {
    std::ofstream out(path);
    out << json;
  }
  frontier::testing::ExpectObsoleteSaveRejected(path);
  auto malformed =
      nlohmann::json::parse(std::ifstream(directory / "memory.json"));
  malformed["npc_memory"][0]["exchanges"][0]["assistant"] =
      std::string(8193, 'x');
  const auto invalid = directory / "bad-memory.json";
  {
    std::ofstream out(invalid);
    out << malformed;
  }
  bool rejected = false;
  try {
    (void)frontier::LoadSave(invalid);
  } catch (const std::exception&) {
    rejected = true;
  }
  Check(rejected, "Oversized saved conversation text fails validation");
  for (int npc = 2; npc <= 128; ++npc) {
    Check(frontier::StoreChatExchange(save, npc, "hello", "reply"),
          "Fill memory registry");
  }
  Check(!frontier::StoreChatExchange(save, 129, "hello", "reply") &&
            save.npc_memory.size() == 128,
        "A new speaker cannot evict existing persistent NPC memory at the cap");
  for (int i = 0; i < 4500; ++i) {
    frontier::RecordHistory(save, "later", "bounded archive", 0);
  }
  frontier::WriteSave(directory / "chronicle.json", save);
  const auto full = frontier::LoadSave(directory / "chronicle.json");
  Check(full.history.size() == 512 && full.history_archive.size() > 3584 &&
            frontier::SearchCampaignHistory(full, "archived unique marker")
                    .size() == 1,
        "Early history survives the old 4096-event boundary and reload");
}
}  // namespace
int main() {
  const auto directory =
      std::filesystem::temp_directory_path() /
      ("frontier-logistics-memory-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    const auto save = Initial();
    Freight(save, directory);
    Kits(save, directory);
    Gate(save, directory);
    Dismissal(save, directory);
    Memory(save, directory);
    std::filesystem::remove_all(directory);
    std::cout << "Product logistics, kits/vessels, gates, dismissal and "
                 "campaign memory passed\n";
  } catch (const std::exception& error) {
    std::filesystem::remove_all(directory);
    std::cerr << error.what() << '\n';
    return 1;
  }
}
