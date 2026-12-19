#include "council.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "conditions.hpp"
#include "json.hpp"
#include "nation.hpp"
#include "politics.hpp"
#include "progress.hpp"
#include "settlement_system.hpp"

namespace frontier {
namespace {
constexpr std::array kTreaties{"gift", "truce", "war", "alliance", "union"};
bool CanTransfer(const Save& save, int city, bool to_town) {
  return to_town ? save.coins >= 10 && save.treasury[city] <= 9999990
                 : save.treasury[city] >= 50 && save.coins <= 9999990;
}
}  // namespace
Action TransferBudget(Save& save, int city, bool to_town) {
  if (city < 0 || city >= static_cast<int>(save.treasury.size()) ||
      !OwnsCity(save, city) || save.turn_steps ||
      !CanTransfer(save, city, to_town)) {
    return {false, "Check ownership, funds and the town's 40 coin reserve"};
  }
  const int change = to_town ? 10 : -10;
  save.treasury[city] += change;
  save.coins -= change;
  RecordHistory(
      save, "budget",
      to_town ? "Transfer to town treasury" : "Transfer to state treasury",
      city, -1, 0, 0, change);
  return {true, to_town ? "Transferred 10 coins to town treasury"
                        : "Transferred 10 coins to state treasury"};
}

Council Convene(const Save& save, int city, CouncilRole role) {
  Council c;
  if (save.turn_steps || city < 0 ||
      city >= static_cast<int>(save.relations.size()) ||
      city >= static_cast<int>(save.stocks.size()) ||
      city >= static_cast<int>(Settlements().size())) {
    return c;
  }
  const bool owned = OwnsCity(save, city);
  const auto& relation = save.relations[city];
  if ((!owned && !relation.discovered) ||
      owned !=
          (role == CouncilRole::kGovernor || role == CouncilRole::kTreasurer)) {
    return c;
  }
  c.city = city;
  c.role = role;
  c.turn = save.turn;
  nlohmann::json facts = {{"town", Settlements()[city].name},
                          {"turn", save.turn},
                          {"town_coins", save.treasury[city]},
                          {"state_coins", save.coins},
                          {"trust", relation.opinion},
                          {"treaty", TreatyName(relation.treaty)}};
  c.options.push_back(
      {"wait", owned ? "Keep the current policy" : "No agreement or change"});
  if (city < static_cast<int>(save.cabinets.size())) {
    const auto& office = save.cabinets[city];
    facts["house"] = HouseName(save, city);
    facts["delivered"] = office.fulfilled;
    facts["broken_promises"] = office.broken;
    if (owned && office.governor >= 0) {
      facts["governor"] = ResidentName(save, office.governor);
      facts["repair_budget"] = office.allowance;
      facts["food_floor_turns"] = office.reserve;
    }
    if (owned) {
      for (int role = 0; role < 2; ++role) {
        const auto id = office.advisers[role].npc;
        if (id >= 0) {
          facts[role ? "marshal" : "treasurer"] =
              ResidentName(save, id) + ": " + AdviserOpinion(save, city, role);
        }
      }
      facts["last_review"] = office.report;
    }
  }
  if (owned) {
    facts["people"] = CityPopulation(save, city);
    facts["housing"] = save.housing[city];
    facts["building_upkeep_due"] = MaintenanceDue(save, city);
    facts["local_conditions"] = ClimateSummary(save, city);
    if (city < static_cast<int>(save.cabinets.size())) {
      const auto choice = GovernorChoice(save, city);
      const auto preview = PreviewTown(save, city, choice);
      facts["governor_plan"] = PlanName(choice);
      facts["priority"] = preview.priority;
      facts["idle_workers"] = preview.available;
      facts["estimated_sales"] = preview.proceeds;
      facts["estimated_cost"] = preview.overhead +
                                (preview.build_sawmill ? 20 : 0) +
                                preview.order.price;
      facts["planned_recipe"] = preview.order.recipe;
      facts["planned_building"] = preview.order.building;
      if (preview.order.supplier >= 0) {
        facts["supplier"] = Settlements()[preview.order.supplier].name;
        facts["quantity"] = preview.order.quantity;
        facts["material"] = GoodName(preview.order.good);
      }
      facts["food_after"] = preview.stock[2] + preview.stock[4];
    }
    facts["food"] = save.stocks[city][2] + save.stocks[city][4];
    facts["morale"] = save.city_morale[city];
    if (CanTransfer(save, city, true)) {
      c.options.push_back({"fund", "State pays town 10 coins"});
    }
    if (CanTransfer(save, city, false)) {
      c.options.push_back({"levy", "Town pays state 10 coins"});
    }
    int projects = 0;
    for (const auto& task : save.city_tasks) {
      if (task.city == city && task.kind == "project" && !task.accepted &&
          !task.completed &&
          (task.expires <= 0 || task.expires > save.game_time) &&
          task.product.empty()) {
        ++projects;
        const std::string key =
            projects == 1 ? "project" : "project" + std::to_string(projects);
        facts[key + "_stock"] = save.stocks[city][task.good];
        c.options.push_back({key,
                             "Accept project for 0 coins. Deliver " +
                                 std::to_string(task.quantity) + " " +
                                 GoodName(task.good) +
                                 " from this warehouse later.",
                             task.id});
        if (projects == 4) {
          break;
        }
      }
    }
  } else {
    facts["state_active_guards"] = std::count_if(
        save.citizens.begin(), save.citizens.end(), [](const auto& citizen) {
          return citizen.state == "active" && citizen.job == "guard";
        });
    const auto natives = MakeNpcs();
    const auto plan = PlanForeignEconomy(save, city, natives);
    facts["people"] = plan.workers;
    facts["food"] = save.stocks[city][2] + save.stocks[city][4];
    facts["wood"] = save.stocks[city][0];
    facts["reeds"] = save.stocks[city][3];
    facts["morale"] = save.city_morale[city];
    facts["next_priority"] = plan.priority;
    facts["at_risk_of_hunger"] = plan.unfed;
    for (const auto& npc : natives) {
      if (npc.settlement == city && npc.ruler) {
        facts["ruler"] = npc.name;
        facts["temperament"] = npc.personality;
        break;
      }
    }
    const bool war = relation.treaty == Treaty::kWar;
    const bool allied = relation.treaty == Treaty::kAlliance;
    if (HasSkill(save, "diplomacy") &&
        MissingSkillPrerequisites(save, "diplomacy").empty()) {
      if (war && save.coins >= 25) {
        c.options.push_back({"truce", "Pay 25 coins to end hostilities"});
      }
      if (!war) {
        if (save.coins >= 20 && relation.opinion < 100) {
          c.options.push_back({"gift", "Pay 20 coins for up to 15 trust"});
        }
        if (!allied && relation.treaty != Treaty::kUnion &&
            relation.opinion >= 30 && save.coins >= 10) {
          c.options.push_back({"alliance", "Pay 10 coins to form an alliance"});
        }
        if (allied && relation.opinion >= 70 && save.coins >= 40) {
          c.options.push_back(
              {"union", "Pay 40 coins to bring this town into your state"});
        }
        if (role == CouncilRole::kMarshal) {
          c.options.push_back(
              {"war", "Declare war: trust -80, hostile guards, trade blocked"});
        }
      }
    }
    if (!war) {
      int orders = 0;
      for (const auto& task : save.city_tasks) {
        if (task.city == city && task.kind == "trade" && !task.accepted &&
            !task.completed &&
            (task.expires <= 0 || task.expires > save.game_time) &&
            task.product.empty() && save.treasury[city] - task.price >= 40) {
          ++orders;
          const std::string key =
              orders == 1 ? "trade" : "trade" + std::to_string(orders);
          c.options.push_back({key,
                               "Buyer reserves " + std::to_string(task.price) +
                                   " coins now. Deliver " +
                                   std::to_string(task.quantity) + " " +
                                   GoodName(task.good) + " to collect.",
                               task.id});
          if (orders == 4) {
            break;
          }
        }
      }
    }
  }
  c.facts = facts.dump();
  return c;
}

std::string CouncilPrompt(const Council& c) {
  std::string role;
  switch (c.role) {
    case CouncilRole::kGovernor:
      role =
          "Governor: favor local projects, food security and town reserves "
          "over state wealth.";
      break;
    case CouncilRole::kTreasurer:
      role =
          "Treasurer: prioritize state revenue, even at some cost to the town.";
      break;
    case CouncilRole::kMarshal:
      role =
          "Marshal: favor strategic leverage. Weigh military escalation "
          "against lost trade and alliances.";
      break;
    case CouncilRole::kRuler:
      role =
          "Foreign ruler: defend your town's interests and independence. "
          "Follow your temperament. The player pays the treaty costs, your "
          "town "
          "pays for deliveries. Make your own offer if invited. Otherwise "
          "accept "
          "the player's request, counter with another option or refuse with "
          "wait.";
      break;
  }
  std::string prompt =
      "Forest Frontier. Choose one listed key. Reply only in English JSON: "
      "choice (key), reason (your motive), benefit (upside), risk (downside). "
      "Each explanation under 12 words. Use only supplied facts. No action has "
      "happened. " +
      role + "\nFacts: " + c.facts;
  for (const auto& option : c.options) {
    prompt += "\n" + option.key + ": " + option.terms;
  }
  return prompt;
}

bool ReadAdvice(Council& c, const std::string& text) {
  c.choice.clear();
  if (text.size() > 2048) {
    return false;
  }
  const auto data = nlohmann::json::parse(text, nullptr, false);
  if (!data.is_object() || data.size() != 4) {
    return false;
  }
  for (const auto* field : {"choice", "reason", "benefit", "risk"}) {
    if (!data.contains(field) || !data[field].is_string()) {
      return false;
    }
    const auto& value = data[field].get_ref<const std::string&>();
    if (value.size() > 160 ||
        value.find_first_not_of(' ') == std::string::npos ||
        std::any_of(value.begin(), value.end(),
                    [](unsigned char ch) { return ch < 32; })) {
      return false;
    }
  }
  if (std::none_of(c.options.begin(), c.options.end(), [&](const auto& option) {
        return option.key == data["choice"].get_ref<const std::string&>();
      })) {
    return false;
  }
  c.choice = data["choice"].get<std::string>();
  c.reason = data["reason"].get<std::string>();
  c.benefit = data["benefit"].get<std::string>();
  c.risk = data["risk"].get<std::string>();
  return true;
}

Action ApproveAdvice(Save& save, Council& c) {
  // Consume the human approval once. Never dispatch arguments from generated
  // text.
  const auto key = std::exchange(c.choice, std::string{});
  const auto fresh = Convene(save, c.city, c.role);
  if (key.empty() || c.city < 0 || fresh.city != c.city ||
      c.turn != fresh.turn || fresh.facts != c.facts ||
      fresh.options != c.options) {
    return {false, "Terms changed. Consult the council again."};
  }
  for (const auto& option : fresh.options) {
    if (option.key != key) {
      continue;
    }
    if (key == "fund" || key == "levy") {
      return TransferBudget(save, c.city, key == "fund");
    }
    if (option.task != 0) {
      return AcceptCityTask(save, option.task);
    }
    for (int i = 0; i < static_cast<int>(kTreaties.size()); ++i) {
      if (key == kTreaties[i]) {
        return Diplomacy(save, c.city, i);
      }
    }
  }
  return {false, "No policy change"};
}
}  // namespace frontier
