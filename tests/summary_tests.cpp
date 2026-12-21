#include <algorithm>
#include <exception>
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

#include "json.hpp"
#include "progress.hpp"
#include "summary.hpp"

namespace {
void Check(bool ok, const char* why) {
  if (!ok) {
    throw std::runtime_error(why);
  }
}

}  // namespace

int main() {
  try {
    frontier::ConfigureWorld(742019);
    frontier::Save save;
    frontier::InitializeCampaign(save);
    frontier::InitializeAdventure(save);
    auto visitor_save = save;
    visitor_save.relations[0].discovered = true;
    frontier::Npc visitor;
    visitor.id = 90000;
    visitor.settlement = 0;
    visitor.origin_city = 1;
    frontier::Citizen absent;
    absent.npc = visitor.id;
    absent.city = 0;
    absent.state = "dead";
    visitor_save.citizens.push_back(absent);
    Check(frontier::TownReports(visitor_save, {visitor}).front().visitors == 0,
          "Dead visitors are excluded from town summaries");
    visitor_save.citizens.back().state = "captive";
    Check(frontier::TownReports(visitor_save, {visitor}).front().visitors == 0,
          "Captive visitors are excluded from town summaries");
    visitor_save.citizens.back().state = "active";
    Check(frontier::TownReports(visitor_save, {visitor}).front().visitors == 1,
          "Living visitors remain in town summaries");
    save.inventory.wood = 17;
    save.coins = 123;
    save.inventory.weapons.insert("wood_sword");
    save.weapon_copies["wood_sword"] = 3;
    save.inventory.weapon_id = "wood_sword";
    save.outfit_copies["forager"] = 2;
    auto rows = frontier::InventorySummary(save);
    auto find = [&](const std::string& id) -> const frontier::SummaryEntry& {
      for (const auto& row : rows) {
        if (row.icon == id) {
          return row;
        }
      }
      throw std::runtime_error("Missing inventory row: " + id);
    };
    Check(find("good_0").count == 17 && find("coins").count == 123,
          "Inventory summary reports real counts");
    Check(find("weapon_wood_sword").count == 3 &&
              find("outfit_forager").count == 2,
          "Every equipment kind gets a counted row");
    std::ifstream manifest(std::string(FRONTIER_ROOT) +
                           "/assets/ui/icons.json");
    auto icons = nlohmann::json::parse(manifest).get<std::set<std::string>>();
    std::set<std::string> craft_icons;
    for (const auto& recipe : frontier::Recipes()) {
      Check(craft_icons.insert(frontier::RecipeIcon(recipe)).second,
            "Each recipe has a distinct atlas icon");
      Check(icons.contains(frontier::RecipeIcon(recipe)),
            "Every craft item resolves to an actual PNG atlas entry");
    }
    auto cards = frontier::ProgressCards(save);
    auto state = save;
    state.nation = true;
    std::ifstream seals(std::string(FRONTIER_ROOT) +
                        "/assets/ui/knowledge.json");
    const auto atlas = nlohmann::json::parse(seals);
    const auto keys = atlas.get<std::set<std::string>>();
    std::set<std::string> state_ids;
    std::set<std::pair<int, int>> state_cells;
    for (const auto& node : frontier::ProgressCards(state)) {
      Check(state_ids.insert(frontier::ProgressSealId(node.id)).second,
            "Two state nodes share a seal");
      Check(state_cells.emplace(node.column, node.row).second,
            "State knowledge nodes must not overlap");
    }
    Check(keys == state_ids && keys.size() == atlas.size() && keys.size() <= 42,
          "Each state node needs a distinct seal in the 6x7 atlas");
    const auto find_card = [&](const std::string& id) {
      return static_cast<int>(
          std::find_if(cards.begin(), cards.end(),
                       [&](const auto& c) { return c.id == id; }) -
          cards.begin());
    };
    const int gathering = find_card("gathering");
    Check(
        cards[frontier::AdjacentProgressCard(cards, gathering, 1, 0)].id ==
                "trading" &&
            cards[frontier::AdjacentProgressCard(cards, gathering, 0, 1)].id ==
                "gather_sites" &&
            frontier::AdjacentProgressCard(cards, gathering, -1, 0) ==
                gathering,
        "Tree arrows follow nearby grid nodes and stop at an edge");
    std::set<int> reached{gathering};
    std::vector<int> pending{gathering};
    for (size_t index = 0; index < pending.size(); ++index) {
      for (auto [dx, dy] :
           std::vector<std::pair<int, int>>{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
        const int next =
            frontier::AdjacentProgressCard(cards, pending[index], dx, dy);
        if (reached.insert(next).second) {
          pending.push_back(next);
        }
      }
    }
    Check(reached.size() == cards.size(),
          "Every knowledge/activity node is reachable with arrows");
    Check(std::find(cards[find_card("tools")].dependencies.begin(),
                    cards[find_card("tools")].dependencies.end(),
                    "craft_items") ==
              cards[find_card("tools")].dependencies.end(),
          "Tools tree does not imply a previous-crafting activity requirement");
    std::set<std::string> ids;
    std::set<std::pair<int, int>> cells;
    for (const auto& card : cards) {
      Check(ids.insert(card.id).second, "Unique progress IDs");
      Check(cells.insert({card.column, card.row}).second,
            "Tree cells do not overlap");
      Check(icons.contains(card.icon), "Tree has a PNG icon for every node");
    }
    for (const auto& row : rows) {
      Check(icons.contains(row.icon),
            "Inventory has a PNG icon for every item");
    }
    std::set<std::string> visiting, finished;
    std::function<void(const std::string&)> walk = [&](const auto& id) {
      Check(ids.contains(id), "Dependency resolves to a visible node");
      if (finished.contains(id)) {
        return;
      }
      Check(visiting.insert(id).second, "Dependency graph is acyclic");
      for (const auto& card : cards) {
        if (card.id == id) {
          for (const auto& parent : card.dependencies) {
            walk(parent);
          }
        }
      }
      visiting.erase(id);
      finished.insert(id);
    };
    for (const auto& card : cards) {
      walk(card.id);
    }
    auto node = [&](const std::string& id) -> const frontier::ProgressCard& {
      for (const auto& card : cards) {
        if (card.id == id) {
          return card;
        }
      }
      throw std::runtime_error("Missing progress node");
    };
    for (const auto& skill : frontier::Skills()) {
      for (const auto& parent : skill.prerequisites) {
        const auto& dependencies = node(skill.id).dependencies;
        Check(std::find(dependencies.begin(), dependencies.end(), parent) !=
                  dependencies.end(),
              "Tree edges match authoritative skill prerequisites");
      }
    }
    Check(node("gathering").ready && !node("gathering").learned &&
              !node("trading").ready,
          "Fresh tree reflects locked skills");
    frontier::TrainSkill(save, 0);
    cards = frontier::ProgressCards(save);
    Check(node("gathering").learned && node("trading").ready,
          "Learning refreshes completion and dependent readiness");
    save.gathered = 4;
    cards = frontier::ProgressCards(save);
    Check(node("crafting").detail.find("4 / 5") != std::string::npos &&
              !node("crafting").ready,
          "Activity requirement remains a real counter");
    save.gathered = 5;
    cards = frontier::ProgressCards(save);
    Check(node("crafting").ready,
          "Tree readiness matches the lesson operation");
    frontier::TrainSkill(save, 2);
    cards = frontier::ProgressCards(save);
    const auto& town_tech =
        frontier::GetContent()
            .towns[frontier::Settlements()[save.home_city].type]
            .technology;
    Check(node(town_tech).ready,
          "Known peaceful teacher shows town knowledge ready when its actual "
          "gates pass");
    frontier::Save probe = save;
    Check(frontier::LearnTechnology(probe, save.home_city).ok,
          "Town-node readiness matches authoritative teaching");
    save.relations[save.home_city].treaty = frontier::Treaty::kSuspended;
    cards = frontier::ProgressCards(save);
    Check(!node(town_tech).ready,
          "Suspension blocks town teaching in the tree");
    Check(save.coins == 123 && save.weapon_copies.at("wood_sword") == 3 &&
              save.outfit_copies.at("forager") == 2,
          "Summary and research readiness cannot spend resources");
    std::cout << "Summary inventory, PNG coverage, graph validity and live "
                 "prerequisites passed\n";
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
