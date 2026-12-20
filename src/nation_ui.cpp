#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <ctime>
#include <functional>
#include <iomanip>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "careers.hpp"
#include "conditions.hpp"
#include "construction.hpp"
#include "council.hpp"
#include "exchange.hpp"
#include "freight.hpp"
#include "input.hpp"
#include "management_actions.hpp"
#include "nation.hpp"
#include "politics.hpp"
#include "progress.hpp"
#include "render.hpp"
#include "resident_orders.hpp"
#include "search.hpp"
#include "settlement_system.hpp"
#include "state_queries.hpp"
#include "summary.hpp"
#include "vessels.hpp"

namespace frontier {
namespace {
struct NationRow {
  std::string title{};
  std::string detail{};
  std::string icon = "book";
  std::string first{};
  std::function<void()> primary{};
  std::string second{};
  std::function<void()> secondary{};
  bool enabled{true};
  std::string tooltip{};
  std::vector<ProductionRequirement> requirements{};
  double progress{-1};
  std::string id{};
  int detail_lines{1};
  int material{-1};
  bool headline{};
  bool offer{};
  std::string category{};
  std::array<std::string, 3> forecast{};
  bool blocks_harvest{};
  int model_npc{-1};
  std::vector<std::string> looks{};
  int worn{};
};
struct Topic {
  std::string title;
  std::string summary;
  std::vector<size_t> entries;
  bool warning{};
};
std::string ProjectSummary(const Save& save, const CivicOrder& order) {
  if (order.supplier >= 0) {
    return "Charter " + std::to_string(order.quantity) + " " +
           GoodName(order.good) + " from " +
           Settlements()[order.supplier].name + " · " +
           std::to_string(order.price) +
           " state coins in escrow until arrival.";
  }
  if (!order.building.empty()) {
    const auto& def = *BuildingPlan(order.building);
    return def.name + " at " + std::to_string(std::lround(order.x)) + ", " +
           std::to_string(std::lround(order.y)) + " · " +
           std::to_string(def.wood) + " wood, " + std::to_string(def.stone) +
           " stone, " + std::to_string(order.price) + " state coins · " +
           std::to_string(BuildTurns(order.building)) + " turns.";
  }
  for (const auto& recipe : Recipes()) {
    if (order.recipe != recipe.id) {
      continue;
    }
    std::string text = ResidentName(save, order.artisan) + " · queue 1 × " +
                       recipe.name + " at #" + std::to_string(order.facility);
    for (int g = 0; g < kGoodTypes; ++g) {
      if (recipe.cost[g]) {
        text += " · " + std::to_string(recipe.cost[g]) + " " + GoodName(g);
      }
    }
    return text + " · " + std::to_string(order.price) + " state coins.";
  }
  return "No new project. Set a stock target, choose a staffed recipe or "
         "inspect a building site.";
}
void CivicRows(World& world, Save& save, Ui& ui, int city,
               std::vector<NationRow>& rows) {
  const auto& office = save.cabinets[city];
  auto rules = office.rules;
  const auto prefix = "town-plan:" + std::to_string(city) + ":";
  auto change = [&save, &ui, city](const Directives& next) {
    ui.gov_status = SetDirectives(save, city, next).message;
  };
  const auto* leader = GetCitizen(save, office.governor);
  if (!office.report.empty()) {
    rows.push_back(
        {"Last review · stock changes are net", office.report, "book"});
    rows.back().detail_lines = 6;
  }
  const int good = ui.civic_good;
  rows.push_back({std::string("Stock target · ") + GoodName(good) + " · " +
                      std::to_string(rules.targets[good]),
                  "Warehouse " + std::to_string(save.stocks[city][good]) +
                      " · Protect from municipal use and exports. Buy "
                      "shortages by road when permitted.",
                  "good_" + std::to_string(good), "Material",
                  [&ui] { ui.civic_good = (ui.civic_good + 1) % kGoodTypes; },
                  "+5 / reset",
                  [change, rules, good]() mutable {
                    rules.targets[good] = (rules.targets[good] + 5) % 105;
                    change(rules);
                  }});
  rows.back().id = prefix + "target";
  std::string item = "Regional specialty";
  for (const auto& recipe : Recipes()) {
    if (recipe.id == rules.recipe) {
      item = recipe.name;
    }
  }
  rows.push_back(
      {"Workshop · " + item + " · target " +
           std::to_string(rules.product_target),
       "One new job per turn up to the target, including queued pieces. Zero "
       "pauses orders. Recipe cycles through currently available jobs.",
       "book", "Recipe",
       [&save, &ui, city, change, rules]() mutable {
         bool next = rules.recipe.empty();
         for (int i = 0; i < static_cast<int>(Recipes().size()); ++i) {
           const auto& r = Recipes()[i];
           if (next && CheckProduction(save, i, city).missing.empty()) {
             rules.recipe = r.id;
             change(rules);
             return;
           }
           if (r.id == rules.recipe) {
             next = true;
           }
         }
         if (rules.recipe.empty()) {
           ui.gov_status = "No qualified and supplied workshop available";
           return;
         }
         rules.recipe.clear();
         change(rules);
       },
       "+1 / reset",
       [change, rules]() mutable {
         rules.product_target = (rules.product_target + 1) % 9;
         change(rules);
       }});
  rows.back().id = prefix + "recipe";
  rows.push_back(
      {std::string("Purchases · ") +
           (rules.purchases ? "permitted" : "blocked"),
       "One project per turn: selected site first, then an affordable "
       "shipment, then production. All share the spending ceiling.",
       "coins", rules.purchases ? "Block" : "Permit",
       [change, rules]() mutable {
         rules.purchases = !rules.purchases;
         change(rules);
       }});
  rows.back().id = prefix + "buys";
  static constexpr std::array kKinds{"extension", "house",    "workbench",
                                     "forge",     "school",   "tailor",
                                     "alchemy",   "shipyard", "hospital"};
  const std::string kind = kKinds[ui.civic_building];
  rows.push_back(
      {"Proposed site · " + kind,
       rules.building.empty()
           ? "Find a clear site in the active town. Review before "
             "approval."
           : "Reserved in plan: " + rules.building + " · " +
                 std::to_string(std::lround(rules.x)) + ", " +
                 std::to_string(std::lround(rules.y)) +
                 ". Rechecked before payment.",
       "town", "Building",
       [&ui] { ui.civic_building = (ui.civic_building + 1) % kKinds.size(); },
       rules.building.empty() ? "Find site" : "Remove",
       [&world, &save, &ui, change, rules, city, kind]() mutable {
         if (!rules.building.empty()) {
           rules.building.clear();
           rules.building_allowed = false;
           change(rules);
           return;
         }
         ui.gov_status = ProposeSite(world, save, city, kind).message;
       }});
  rows.back().id = prefix + "site";
  rows.push_back(
      {"Housing · " +
           std::to_string(save.housing[city] - CityPopulation(save, city)) +
           " spare places",
       "With one or fewer spare beds, propose an extension or a house on "
       "active land at turn review.",
       "town", rules.expand_housing ? "Stop plans" : "Plan homes",
       [change, rules]() mutable {
         rules.expand_housing = !rules.expand_housing;
         change(rules);
       }});
  rows.back().id = prefix + "housing";
  static constexpr std::array kScopes{"Labor", "Sales", "Workshop", "Supply",
                                      "Building"};
  const int scope = ui.civic_authority;
  const auto left = std::max<int64_t>(0, rules.until[scope] - save.turn);
  rows.push_back(
      {std::string("Delegate · ") + kScopes[scope] +
           (left ? " · " + std::to_string(left) + " turns" : " · manual"),
       std::string(Delegated(save, city) ? "Covered. " : "Review required. ") +
           "Labor and each proposed action need permission. Shortages and "
           "uncovered actions return to you.",
       "book", "Action",
       [&ui] {
         ui.civic_authority = (ui.civic_authority + 1) % kScopes.size();
       },
       left ? "Revoke" : "20 turns",
       [&save, change, rules, scope, left]() mutable {
         rules.until[scope] = left ? 0 : save.turn + 20;
         change(rules);
       }});
  rows.back().id = prefix + "delegate";
  for (int role = 0; role < 3; ++role) {
    const int id = role == 2 ? office.governor : office.advisers[role].npc;
    const auto since =
        role == 2 ? office.appointed : office.advisers[role].since;
    const std::string title = role == 0   ? "Treasurer"
                              : role == 1 ? "Marshal"
                                          : "Governor";
    rows.push_back(
        {title + " · " +
             (id < 0 ? "Vacant"
                     : ResidentName(save, id) + " · since " +
                           std::to_string(since)),
         role == 2
             ? "Reputation " + std::to_string(leader ? leader->reputation : 0) +
                   " · Appoint the selected resident. Replacement revokes "
                   "delegation."
             : AdviserOpinion(save, city, role),
         "person", "Appoint",
         [&save, &ui, city, role] {
           ui.gov_status =
               StaffOffice(save, city, role, save.controlled_npc).message;
         },
         "Dismiss",
         [&save, &ui, city, role] {
           ui.gov_status = StaffOffice(save, city, role, -1).message;
         }});
    rows.back().id = prefix + "seat:" + std::to_string(role);
  }
}
void CouncilRows(Save& save, Ui& ui, int city, std::vector<NationRow>& rows) {
  auto& c = ui.council;
  const bool owned = OwnsCity(save, city);
  const std::string prefix = "council:" + std::to_string(city) + ":";
  if (ui.council_pending) {
    rows.push_back({"In session · " + Settlements()[c.city].name,
                    "Waiting for a proposal. No orders have been issued.",
                    "town"});
    return;
  }
  if (c.city == city && !c.choice.empty()) {
    const auto selected = std::find_if(
        c.options.begin(), c.options.end(),
        [&](const auto& option) { return option.key == c.choice; });
    if (selected == c.options.end()) {
      return;
    }
    const bool wait = c.choice == "wait";
    const bool ruler = c.role == CouncilRole::kRuler;
    std::string title = c.role == CouncilRole::kGovernor    ? "Governor"
                        : c.role == CouncilRole::kTreasurer ? "Treasurer"
                        : c.role == CouncilRole::kMarshal   ? "Marshal"
                        : wait                              ? "Ruler declines"
                        : c.request == c.choice             ? "Ruler agrees"
                                                            : "Counteroffer";
    if (ruler && c.request == "initiative") {
      title = wait ? "Ruler declines" : "Ruler's offer";
    } else if (ruler) {
      title += " · You proposed: " + c.request;
    }
    rows.push_back({title, c.reason, "person"});
    rows.back().detail_lines = 4;
    const bool expired = c.turn != save.turn;
    rows.push_back({expired ? "Expired proposal" : "Actual terms",
                    selected->terms, "town"});
    auto& decision = rows.back();
    decision.detail_lines = 4;
    decision.id = prefix + "decision:" + c.choice;
    if (wait || expired) {
      decision.first = "Dismiss";
      decision.primary = [&] {
        ui.council = {};
        ui.gov_page = 0;
        ui.gov_status.clear();
      };
    } else {
      decision.first = c.choice == "war" ? "Declare war" : "Approve";
      decision.primary = [&] {
        ui.gov_status = ApproveAdvice(save, ui.council).message;
        ui.council = {};
        ui.gov_page = 0;
      };
      decision.second = "Reject";
      decision.secondary = [&] {
        ui.council = {};
        ui.gov_page = 0;
        ui.gov_status = "Proposal rejected.";
      };
    }
    return;
  }
  if (!ui.chat_enabled || ui.model_busy) {
    rows.push_back(
        {"Council",
         ui.model_busy
             ? "Another conversation is in progress."
             : "Start with a local model for advice and negotiations.",
         "town"});
    return;
  }
  auto ask = [&, city](CouncilRole role) {
    ui.council = Convene(save, city, role);
    ui.gov_page = 0;
    ui.council_send = ui.council.city >= 0;
  };
  if (owned) {
    rows.push_back({"Town council",
                    "The governor favors local needs. The treasurer favors "
                    "state income. Review their advice before acting.",
                    "town", "Governor", [ask] { ask(CouncilRole::kGovernor); },
                    "Treasurer", [ask] { ask(CouncilRole::kTreasurer); }});
  } else if (c.city == city && c.role == CouncilRole::kRuler &&
             c.request.empty()) {
    rows.push_back({"Negotiations",
                    "The ruler can agree, refuse or counter. Only your "
                    "approval executes the final terms.",
                    "town", "Hear offer",
                    [&, city] {
                      ui.council = Convene(save, city, CouncilRole::kRuler);
                      ui.council.request = "initiative";
                      ui.council_send = ui.council.city >= 0;
                      ui.gov_page = 0;
                    },
                    "Back",
                    [&] {
                      ui.council = {};
                      ui.gov_page = 0;
                    }});
    rows.back().detail_lines = 3;
    rows.back().id = prefix + "initiative";
    for (const auto& option : c.options) {
      if (option.key == "wait") {
        continue;
      }
      rows.push_back({"Offer · " + option.key, option.terms, "book", "Propose",
                      [&, key = option.key, city] {
                        auto current = Convene(save, city, CouncilRole::kRuler);
                        if (current.options != ui.council.options ||
                            current.facts != ui.council.facts) {
                          ui.council = {};
                          ui.gov_status =
                              "Terms changed. Open negotiations again.";
                        } else {
                          ui.council.request = key;
                          ui.council_send = true;
                        }
                        ui.gov_page = 0;
                      }});
      rows.back().id = prefix + "offer:" + option.key;
      rows.back().detail_lines = 3;
    }
    if (c.options.size() == 1) {
      rows.push_back(
          {"No offers available",
           "Check Diplomacy, treasury, trust and open trade orders."});
    }
    return;
  } else {
    rows.push_back({"Foreign affairs",
                    "Ask the marshal about war and peace, or propose a deal "
                    "directly to the ruler.",
                    "town", "Marshal", [ask] { ask(CouncilRole::kMarshal); },
                    "Negotiate",
                    [&, city] {
                      ui.council = Convene(save, city, CouncilRole::kRuler);
                      ui.gov_page = 0;
                    }});
  }
  rows.back().id = prefix + (owned ? "local" : "foreign");
  rows.back().detail_lines = 3;
}
std::string Duration(double seconds) {
  const int turns =
      static_cast<int>(std::ceil(std::max(0.0, seconds - 1e-6) / 30));
  return std::to_string(turns) + (turns == 1 ? " turn" : " turns");
}

std::string ProductIcon(const std::string& product) {
  if (ScrapGood(product) >= 0) {
    return "good_" + std::to_string(ScrapGood(product));
  }
  if (product.starts_with("outfit:")) {
    return "outfit_" + product.substr(7);
  }
  for (const auto& recipe : Recipes()) {
    if (recipe.result == product) {
      return RecipeIcon(recipe);
    }
  }
  return "book";
}
NationRow WorkshopReport(const Save& save, const LocalCraft& craft) {
  const auto& item = *craft.recipe;
  std::string detail =
      craft.status + " · Stock " + std::to_string(craft.stock) + "/2";
  if (craft.artisan) {
    detail += " · " + ResidentName(save, craft.artisan->npc) + " · " +
              Profession(item.workshop) + " " +
              std::to_string(Proficiency(*craft.artisan, item.workshop));
  }
  NationRow row{item.name + " · " + RarityName(RecipeRarity(item)), detail,
                RecipeIcon(item)};
  if (craft.job) {
    const auto progress = GetProductionProgress(save, *craft.job);
    row.detail += " · " + Duration(progress.remaining) + " left";
    row.progress = progress.fraction;
  }
  row.detail_lines = 3;
  row.id = "independent:" + item.id;
  return row;
}
std::string ProductName(const std::string& product) {
  if (ScrapGood(product) >= 0) {
    return std::string(GoodName(ScrapGood(product))) + " scrap";
  }
  if (product.starts_with("weapon:")) {
    return Weapon(product.substr(7)).name;
  }
  if (product.starts_with("outfit:")) {
    return Outfit(product.substr(7)).name;
  }
  for (const auto& r : Recipes()) {
    if (r.result == product) {
      return r.name;
    }
  }
  return product;
}
constexpr Color kGold{238, 193, 113, 255};
constexpr Color kParchment{246, 234, 203, 255};
constexpr Color kMist{168, 192, 185, 255};
constexpr Color kNight{12, 29, 34, 255};
constexpr Color kReady{149, 225, 190, 255};
constexpr Color kMissing{255, 171, 138, 255};

// Lay out the whole sheet before clamping its offset: filtering or folding
// can shorten it by several screens in a single frame.
class LedgerSheet {
 public:
  LedgerSheet(Rectangle area, float& offset) : area_(area), offset_(offset) {
  }
  float Width() const {
    return area_.width - 10;
  }
  float Height() const {
    return height_;
  }
  void RevealFrom(float start) {
    // Keep the header and first row together when the new content would
    // otherwise open below the viewport. Draw clamps to the new sheet.
    if (height_ > offset_ + area_.height) {
      offset_ = start;
    }
  }
  void Add(float height, std::function<void(Rectangle, bool)> draw) {
    blocks_.push_back({height, std::move(draw)});
    height_ += height;
  }
  void Paragraph(const Renderer& renderer, const std::string& text, float size,
                 Color tint, float inset = 18) {
    const auto lines = renderer.WrapLines(text, Width() - 2 * inset, size);
    const float step = Renderer::TextSize(size) + 7;
    Add(step * lines.size() + 6, [=, &renderer](Rectangle box, bool) {
      for (const auto& line : lines) {
        renderer.Text(line, box.x + inset, box.y + 3, size, tint);
        box.y += step;
      }
    });
  }
  void Scroll(int direction) {
    offset_ += direction * std::max(40.f, area_.height - 72);
  }
  void Draw(bool keyboard) {
    if (CheckCollisionPointRec(GetMousePosition(), area_)) {
      offset_ -= GetMouseWheelMove() * 52;
    }
    if (keyboard) {
      Scroll(IsKeyPressed(KEY_PAGE_DOWN) - IsKeyPressed(KEY_PAGE_UP));
    }
    const float limit = std::ceil(std::max(0.f, height_ - area_.height));
    offset_ = std::clamp(offset_, 0.f, limit);
    const float bottom = area_.y + area_.height;
    DrawRectangleRec(area_, {17, 39, 43, 255});
    BeginScissorMode(area_.x, area_.y, area_.width, area_.height);
    float y = area_.y - std::round(offset_);
    for (const auto& block : blocks_) {
      const float next = y + block.height;
      if (next > area_.y && y < bottom) {
        // Never register clipped buttons in the global focus or mouse layer.
        block.draw({area_.x, y, Width(), block.height},
                   y >= area_.y && next <= bottom);
      }
      y = next;
    }
    EndScissorMode();
    if (limit > 0) {
      const float thumb = std::max(18.f, area_.height * area_.height / height_);
      DrawRectangleRec(
          {area_.x + area_.width - 6,
           area_.y + (area_.height - thumb) * offset_ / limit, 4, thumb},
          kGold);
    }
  }

 private:
  struct Block {
    float height;
    std::function<void(Rectangle, bool)> draw;
  };
  Rectangle area_;
  float& offset_;
  float height_{};
  std::vector<Block> blocks_;
};
struct LedgerControls {
  const Renderer& renderer;
  std::function<bool(Rectangle, const std::string&, bool, bool,
                     const std::string&)>
      button;
  std::function<void(const std::string&, Rectangle)> icon;

  void Actions(const NationRow& row, Rectangle box, Ui& ui,
               bool visible) const {
    if (!row.primary) {
      return;
    }
    const float width =
        std::min(172.f, row.secondary ? (box.width - 46) / 2 : box.width - 24);
    Rectangle first{box.x + 18, box.y + 4, width, 36};
    Rectangle second{first.x + width + 10, first.y, width, 36};
    const bool decision = row.id.ends_with(":decision");
    if (!visible) {
      renderer.LedgerText(Tr(row.first), first, 17, kMist);
      renderer.LedgerText(Tr(row.second), second, 17, kMist);
      return;
    }
    if (row.id == "build:house") {
      ui.housing_button = first;
    } else if (decision) {
      ui.plan_button = first;
    } else if (row.id.ends_with(":change")) {
      ui.council_button = second;
    } else if (row.id.starts_with("open-council:")) {
      ui.council_button = first;
    }
    const auto& id = row.id.empty() ? row.title : row.id;
    if (button(first, row.first, row.enabled,
               decision || (row.enabled && (row.id.starts_with("recipe:") ||
                                            row.id.starts_with("build:"))),
               id)) {
      row.primary();
    }
    if (row.secondary &&
        button(second, row.second, true, false, id + ":secondary")) {
      row.secondary();
    }
  }
  void Header(LedgerSheet& sheet, const std::string& title,
              const std::string& summary, bool open, bool warning,
              const std::string& id, std::function<void()> toggle) const {
    sheet.Add(50, [=, this](Rectangle box, bool visible) {
      box.height -= 4;
      const bool hover =
          visible &&
          (UiFocused(box) || CheckCollisionPointRec(GetMousePosition(), box));
      DrawRectangleRec(box, hover  ? Color{48, 88, 81, 255}
                            : open ? Color{39, 75, 71, 255}
                                   : Color{29, 56, 59, 255});
      const float split = summary.empty()       ? box.width
                          : summary.size() <= 3 ? box.width - 47
                                                : box.width * .62f;
      renderer.LedgerText(open ? "−" : "+", {box.x + 4, box.y, 32, box.height},
                          23, kGold);
      renderer.LedgerText(Tr(title),
                          {box.x + 39, box.y, split - 45, box.height}, 20,
                          open ? kGold : kParchment, false);
      if (!summary.empty()) {
        renderer.LedgerText(
            (warning ? "!  " : "") + Tr(summary),
            {box.x + split, box.y, box.width - split - 9, box.height}, 17,
            warning ? kMissing : kMist);
      }
      if (visible && UiActivate(box, true, id)) {
        toggle();
      }
    });
  }
  void ScrollButtons(LedgerSheet& sheet, float x, float y,
                     const std::string& id) const {
    if (button({x, y, 56, 34}, "↑", true, false, id + ":up")) {
      sheet.Scroll(-1);
    }
    if (button({x + 62, y, 56, 34}, "↓", true, false, id + ":down")) {
      sheet.Scroll(1);
    }
  }
};

void DrawTownTopics(const LedgerControls& controls, Ui& ui, Rectangle body,
                    const std::vector<Topic>& topics,
                    const std::vector<NationRow>& rows) {
  const auto& renderer = controls.renderer;
  LedgerSheet sheet(body, ui.town_scroll);
  ui.plan_button = ui.council_button = {};
  for (const auto& group : topics) {
    if (group.entries.empty()) {
      continue;
    }
    const bool open =
        ui.town_topics.try_emplace(group.title, group.title == "Turn plan")
            .first->second;
    const float start = sheet.Height();
    controls.Header(sheet, group.title, group.summary, open, group.warning,
                    "topic:" + group.title, [&ui, &group, open] {
                      ui.town_topics[group.title] = !open;
                      if (!open) {
                        ui.reveal_town_topic = group.title;
                      }
                    });
    if (!open) {
      continue;
    }
    for (auto index : group.entries) {
      const auto& row = rows[index];
      sheet.Paragraph(renderer, row.title, 20, kParchment);
      if (!row.forecast.front().empty()) {
        sheet.Add(67, [&](Rectangle box, bool) {
          const float unit = (box.width - 36) / 3;
          constexpr std::array labels{"Food", "Wood", "Reeds"};
          for (int i = 0; i < 3; ++i) {
            const float x = box.x + 18 + i * unit;
            DrawRectangleRec({x, box.y, unit - 6, 62}, kNight);
            renderer.LedgerText(Tr(labels[i]), {x, box.y + 3, unit - 6, 24}, 17,
                                kMist);
            renderer.LedgerText(row.forecast[i], {x, box.y + 28, unit - 6, 31},
                                22, kGold);
          }
        });
      }
      sheet.Paragraph(renderer, row.detail, 18, kMist);
      if (row.primary) {
        sheet.Add(46, [&](Rectangle box, bool visible) {
          controls.Actions(row, box, ui, visible);
        });
      }
      if (ui.reveal_town_topic == group.title) {
        sheet.RevealFrom(start);
        ui.reveal_town_topic.clear();
      }
      sheet.Add(14, [](Rectangle box, bool) {
        DrawRectangleRec({box.x + 18, box.y + 5, box.width - 36, 1},
                         Fade(kMist, .25f));
      });
    }
  }
  sheet.Draw(true);
  controls.ScrollButtons(sheet, body.x, body.y + body.height + 15,
                         "town-scroll");
}
std::string PracticeSource(const std::string& skill) {
  if (skill == "farming") {
    return Tr("Cultivated berry harvests");
  }
  if (skill == "school") {
    return Tr("Completed research");
  }
  if (skill == "reporter" || skill == "press") {
    return Tr("Published issues");
  }
  if (skill == "geology") {
    return Tr("Surveys and mountain outcrops");
  }
  if (skill == "mining") {
    return Tr("Completed mining shifts");
  }
  if (skill == "captain" || skill == "sailor") {
    return Tr("Voyages home");
  }
  if (skill == "docker") {
    return Tr("Completed dock deliveries");
  }
  if (skill == "shipyard") {
    return Tr("Shipyard jobs and repairs");
  }
  if (skill == "climber") {
    return Tr("Summits reached");
  }
  if (skill == "guide") {
    return Tr("New ropes fixed");
  }
  if (skill == "porter") {
    return Tr("Returns with mountain samples");
  }
  if (skill == "weather") {
    return Tr("Turns climbing through storms");
  }
  if (skill == "rescue") {
    return Tr("Mountain rescues");
  }
  if (skill == "naturalist") {
    return Tr("Survey stations and alpine fieldwork");
  }
  if (skill == "cartographer") {
    return Tr("Survey stations and summits");
  }
  if (skill == "ship_doctor") {
    return Tr("Survey stations and mountain first aid");
  }
  if (skill == "navigator" || skill == "ship_carpenter") {
    return Tr("Survey stations reached");
  }
  return Tr("Completed workshop jobs");
}
std::string SkillProgress(const Citizen& resident, const std::string& skill) {
  const int level = Proficiency(resident, skill);
  if (!level) {
    return Tr("Study to qualify.");
  }
  const std::string title = Tr("Level") + " " + std::to_string(level) + " · ";
  if (level == kMasterLevel) {
    return title + Tr("Master");
  }
  return title + Tr("Practice") + " " +
         std::to_string(PracticePoints(resident, skill) % kPracticePerLevel) +
         "/" + std::to_string(kPracticePerLevel);
}
double PracticeFraction(const Citizen& resident, const std::string& skill) {
  if (!Proficiency(resident, skill)) {
    return -1;
  }
  return Proficiency(resident, skill) == kMasterLevel
             ? 1.0
             : double(PracticePoints(resident, skill) % kPracticePerLevel) /
                   kPracticePerLevel;
}
void ShowPractice(NationRow& row, const Citizen& resident,
                  const std::string& skill) {
  row.tooltip = SkillProgress(resident, skill);
  row.progress = PracticeFraction(resident, skill);
  if (row.progress >= 0 && row.progress < 1) {
    row.detail += "\n" + Tr("Practice") + ": " + PracticeSource(skill);
  }
}
std::string BuildingPurpose(const std::string& kind) {
  if (kind == "house") {
    return Tr(
        "Adds four housing places. Select the finished house to add two more.");
  }
  if (kind == "workbench") {
    return Tr("Make axes, fishing rods and basic equipment.");
  }
  if (kind == "forge") {
    return Tr("Make steel, pickaxes and advanced equipment.");
  }
  if (kind == "tailor") {
    return Tr("Make clothes and armor for residents.");
  }
  if (kind == "school") {
    return Tr("Train specialists and support advanced lessons.");
  }
  if (kind == "shipyard") {
    return Tr("Build boats and ship hulls. Commission ships at a pier.");
  }
  if (kind == "alchemy") {
    return Tr("Brew healing potions.");
  }
  if (kind == "infirmary" || kind == "hospital") {
    return Tr("Treat injured residents.");
  }
  if (kind == "press") {
    return Tr("Train correspondents and publish discoveries.");
  }
  return Tr("Building");
}
void AddBuildingCost(NationRow& row, const std::string& icon,
                     const std::string& label, int cost, int available) {
  row.requirements.push_back({icon, label,
                              Tr(label) + ": " + std::to_string(cost) +
                                  "  ·  " + Tr("Available") + ": " +
                                  std::to_string(available),
                              available >= cost});
}
NationRow BuildingCard(const Save& save, int city, const FacilityDef& plan,
                       bool pinned) {
  const auto& kind = plan.id;
  const auto quote = QuoteBuilding(save, city, kind);
  NationRow row{plan.name, BuildingPurpose(kind), "building:" + kind,
                pinned ? "Preview here" : "Choose site"};
  row.category = kind == "house" ? "Housing" : "Buildings";
  row.id = "build:" + kind;
  row.tooltip = Tr("Build time") + ": " + std::to_string(BuildTurns(kind)) +
                " " + Tr("turns");
  if (kind != "house") {
    const auto count = std::count_if(
        save.facilities.begin(), save.facilities.end(),
        [&](const auto& f) { return f.city == city && f.kind == kind; });
    row.title = Tr(plan.name) + "  " + std::to_string(count) + "/" +
                std::to_string(FacilityLimit(save, city, kind));
  }
  if (save.strategy_mode && !quote.ok) {
    row.enabled = false;
    row.requirements.push_back({"book", "", Feedback(quote.message), false});
  }
  AddBuildingCost(row, "good_0", "Wood", plan.wood, save.stocks[city][0]);
  AddBuildingCost(row, "good_1", "Stone", plan.stone, save.stocks[city][1]);
  AddBuildingCost(row, "coins", "State coins", plan.coins, save.coins);
  return row;
}
void DrawCatalogue(const LedgerControls& controls, Ui& ui, Rectangle body,
                   const std::vector<NationRow>& rows) {
  const auto& renderer = controls.renderer;
  const bool building = ui.gov_tab == kConstructionTab;
  const float right = body.x + body.width;
  const float footer = body.y + body.height + 15;
  const std::string filter =
      building
          ? (ui.build_here_city == ui.gov_city ? "site:" : "construction:") +
                std::to_string(ui.gov_city)
          : std::to_string(ui.gov_city) + ":" +
                std::to_string(ui.gov_facility) + ":" +
                (ui.ready_recipes_only ? "ready:" : "all:") +
                ui.production_search;
  if (ui.catalogue_filter != filter) {
    ui.catalogue_filter = filter;
    ui.catalogue_scroll = ui.recipe_scroll = 0;
    ui.catalogue_selection.clear();
  }
  if (!building) {
    const auto& workshop = rows.front();
    renderer.LedgerText(Tr(workshop.title),
                        {body.x, body.y, body.width - 286, 36}, 20, kParchment,
                        false);
    if (controls.button({right - 278, body.y, 102, 36}, "Change", true, false,
                        workshop.id)) {
      workshop.primary();
      return;
    }
    if (controls.button({right - 166, body.y, 166, 36}, "Available only", true,
                        ui.ready_recipes_only, "ready-filter")) {
      ui.ready_recipes_only = !ui.ready_recipes_only;
      return;
    }
    body.y += 46;
    body.height -= 46;
  }
  const float list_width = std::floor(body.width * .37f);
  Rectangle list{body.x, body.y, list_width, body.height};
  Rectangle card{body.x + list_width + 12, body.y, body.width - list_width - 12,
                 body.height};
  LedgerSheet items(list, ui.catalogue_scroll);
  LedgerSheet details(card, ui.recipe_scroll);
  std::vector<Topic> groups;
  const NationRow* selected = nullptr;
  const size_t first_item = building ? 0 : 1;
  for (size_t i = first_item; i < rows.size(); ++i) {
    const auto& row = rows[i];
    auto it = std::find_if(groups.begin(), groups.end(), [&](const auto& g) {
      return g.title == row.category;
    });
    if (it == groups.end()) {
      groups.push_back({row.category, "", {}, false});
      it = std::prev(groups.end());
    }
    it->entries.push_back(i);
    if (row.id == ui.catalogue_selection) {
      selected = &row;
    }
  }
  if (!selected) {
    selected = &rows.at(first_item);
    ui.catalogue_selection = selected->id;
    ui.recipe_scroll = 0;
  }
  for (const auto& group : groups) {
    const bool searching =
        !building && (!ui.production_search.empty() || ui.ready_recipes_only);
    const auto key = (building    ? "build:"
                      : searching ? "filter:"
                                  : "browse:") +
                     group.title;
    const bool open =
        !ui.catalogue_folded
             .try_emplace(key, !building && !searching &&
                                   group.title != selected->category)
             .first->second;
    controls.Header(items, group.title, std::to_string(group.entries.size()),
                    open, false, "category:" + key,
                    [&ui, key, open] { ui.catalogue_folded[key] = open; });
    if (!open) {
      continue;
    }
    for (auto i : group.entries) {
      const auto& row = rows[i];
      const auto name = renderer.WrapLines(row.title, items.Width() - 70, 18);
      const float line_height = Renderer::TextSize(18) + 4;
      items.Add(
          std::max(45.f, line_height * name.size() + 10),
          [&, name, line_height](Rectangle box, bool visible) {
            const bool active = &row == selected;
            if (active ||
                (visible && (UiFocused(box) || CheckCollisionPointRec(
                                                   GetMousePosition(), box)))) {
              DrawRectangleRec(box, active ? Color{56, 78, 65, 255}
                                           : Color{32, 63, 61, 255});
              DrawRectangleRec({box.x, box.y, 3, box.height}, kGold);
            }
            controls.icon(row.icon, {box.x + 10, box.y + 8, 28, 28});
            float y = box.y + (box.height - line_height * name.size()) / 2;
            for (const auto& line : name) {
              renderer.LedgerText(line,
                                  {box.x + 46, y, box.width - 70, line_height},
                                  18, active ? kGold : kParchment, false);
              y += line_height;
            }
            if (row.id.starts_with("recipe:") || row.id.starts_with("build:")) {
              DrawCircleV({box.x + box.width - 12, box.y + 22}, 4,
                          row.enabled ? kReady : kMissing);
            }
            if (visible && UiActivate(box, true, "inspect:" + row.id)) {
              ui.catalogue_selection = row.id;
              ui.recipe_scroll = 0;
            }
          });
    }
  }
  const bool recipe = selected->id.starts_with("recipe:");
  const bool training = selected->category == "Training";
  if (selected->blocks_harvest) {
    details.Paragraph(renderer,
                      Tr("This workshop will leave no workers for food."), 18,
                      kMissing);
  }
  const auto title =
      renderer.WrapLines(selected->title, details.Width() - 122, 23);
  const float title_step = Renderer::TextSize(23) + 5;
  details.Add(std::max(98.f, title.size() * title_step + 52), [&](Rectangle box,
                                                                  bool) {
    DrawCircleV({box.x + 52, box.y + 49}, 40, kNight);
    controls.icon(selected->icon,
                  building ? Rectangle{box.x + 5, box.y + 1, 94, 94}
                           : Rectangle{box.x + 20, box.y + 17, 64, 64});
    float y = box.y + 13;
    for (const auto& line : title) {
      renderer.LedgerText(line, {box.x + 108, y, box.width - 122, title_step},
                          23, kGold, false);
      y += title_step;
    }
    renderer.LedgerText(recipe || building || training ? selected->tooltip
                                                       : Tr(selected->category),
                        {box.x + 108, y + 3, box.width - 122, 30}, 18, kMist,
                        false);
  });
  if (training && selected->progress >= 0) {
    details.Add(18, [&](Rectangle box, bool) {
      const float width = box.width - 36;
      DrawRectangleRec({box.x + 18, box.y, width, 7}, kNight);
      DrawRectangleRec(
          {box.x + 18, box.y, width * float(selected->progress), 7}, kReady);
    });
  }
  details.Paragraph(renderer, selected->detail, 18, kParchment);
  if (recipe || !selected->requirements.empty()) {
    details.Paragraph(renderer, Tr("Requirements"), 20, kGold);
    for (const auto& requirement : selected->requirements) {
      const auto lines =
          renderer.WrapLines(requirement.detail, details.Width() - 80, 17);
      const float step = Renderer::TextSize(17) + 5;
      details.Add(std::max(38.f, lines.size() * step + 10), [&, lines, step](
                                                                Rectangle box,
                                                                bool) {
        const Color color = requirement.met ? kReady : kMissing;
        DrawRectangleRec({box.x + 12, box.y, box.width - 20, box.height - 3},
                         requirement.met ? kNight : Color{67, 43, 38, 255});
        controls.icon(requirement.icon, {box.x + 20, box.y + 5, 24, 24});
        renderer.LedgerText(requirement.met ? "+" : "!",
                            {box.x + 44, box.y, 21, 32}, 18, color);
        for (const auto& line : lines) {
          renderer.Text(line, box.x + 68, box.y + 5, 17, color);
          box.y += step;
        }
      });
    }
  } else if (!building && !training) {
    details.Paragraph(renderer, selected->tooltip, 17, kMist);
  }
  if (!building) {
    details.Paragraph(renderer, rows.front().detail, 16, kMist);
  }
  const bool detail_keys =
      IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  items.Draw(!detail_keys);
  details.Draw(detail_keys);
  controls.ScrollButtons(items, list.x, footer, "catalogue-scroll");
  controls.ScrollButtons(details, card.x, footer, "detail-scroll");
  controls.Actions(*selected, {card.x + 110, footer - 4, card.width - 110, 44},
                   ui, true);
}
constexpr Color kFiligree{163, 132, 81, 255};

void StateFrame(Rectangle box) {
  const auto [x, y, width, h] = box;
  DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), {4, 12, 16, 192});
  DrawRectangleRec({x - 6, y - 5, width + 12, h + 15}, {5, 12, 17, 210});
  DrawRectangleGradientV(x, y, width, h, {27, 52, 54, 255}, kNight);
  DrawRectangleLinesEx({x - 1, y - 1, width + 2, h + 2}, 2, kFiligree);
  DrawRectangleLinesEx({x + 5, y + 5, width - 10, h - 10}, 1,
                       {178, 154, 100, 92});
}
void StateRule(float start, float end, float top) {
  DrawLineEx({start, top}, {end, top}, 1, {190, 157, 98, 126});
  DrawPoly({start, top}, 4, 3, 0, kGold);
  DrawPoly({end, top}, 4, 3, 0, kGold);
}

// Draw in a fixed illustration space so the skyline scales with the panel.
void CouncilSkyline(Rectangle area, bool foreign, double time,
                    Skyline scene = Skyline::kCastle) {
  BeginScissorMode(area.x, area.y, area.width, area.height);
  const float scale = area.width / 320;
  auto point = [&](float x, float y) {
    return Vector2{area.x + x * scale, area.y + y * area.height / 440};
  };
  auto block = [&](float x, float y, float width, float height, Color ink) {
    const auto p = point(x, y);
    DrawRectangleRec({p.x, p.y, width * scale, height * area.height / 440},
                     ink);
  };
  const bool night = scene == Skyline::kNightWatch;
  const bool harbor = scene == Skyline::kHarbor;
  DrawRectangleGradientV(area.x, area.y, area.width + 1, area.height * .56f,
                         night     ? Color{14, 23, 56, 255}
                         : foreign ? Color{56, 57, 88, 255}
                                   : Color{31, 77, 85, 255},
                         night     ? Color{101, 124, 165, 255}
                         : foreign ? Color{233, 143, 108, 255}
                         : harbor  ? Color{159, 212, 190, 255}
                                   : Color{250, 186, 109, 255});
  const auto sun = point(208, 132);
  for (int i = 6; i > 0; --i) {
    DrawCircleV(sun, (43 + 10 * i) * scale, {255, 218, 148, 13});
  }
  DrawCircleV(sun, 43 * scale,
              night ? Color{220, 231, 236, 255} : Color{255, 226, 158, 255});
  if (night) {
    for (int i = 1; i <= 53; ++i) {
      DrawPoly(point(i * 157 % 321, i * i * 47 % 156), 4, scale * (1 + i % 3),
               0, kParchment);
    }
  } else {
    for (int i = 0; i < 18; ++i) {
      block((i * 97) % 320, 48 + i * 8, 24 + (i * 29) % 80, 1 + i % 3,
            {255, 224, 166, 63});
    }
    for (int i = 0; i < 5; ++i) {
      const int x = 52 + i * 14, y = 114 - i * 7 + (i % 2) * 14;
      DrawLineEx(point(x - 5, y - 2), point(x, y + 1), 1.6f, kNight);
      DrawLineEx(point(x, y + 1), point(x + 5, y - 3), 1.6f, kNight);
    }
  }
  const std::array<Color, 3> ridges{
      {{119, 121, 112, 255}, {69, 98, 98, 255}, {37, 73, 78, 255}}};
  for (int layer = 0; layer < 3; ++layer) {
    for (int i = 0; i < 9; ++i) {
      const float x = i * 52 - 48,
                  y = 136 + layer * 42 + (i * 71 + layer * 29) % 65;
      DrawTriangle(point(x, y), point(x - 146, 343), point(x + 167, 343),
                   ridges[layer]);
      DrawTriangle(point(x, y), point(x + 21, y + 60), point(x + 54, y + 57),
                   {255, 218, 153, 42});
    }
  }
  const Color stone{30, 56, 66, 255}, roof{20, 41, 50, 255};
  auto turret = [&](float x, float y, float r) {
    block(x - r, y, r * 2, 315 - y, stone);
    block(x, y, r, 315 - y, {72, 83, 79, 255});
    block(x - r - 2, y, r * 2 + 4, 6, roof);
    DrawTriangle(point(x, y - r * 2), point(x - r - 5, y), point(x + r + 5, y),
                 roof);
    DrawTriangle(point(x, y - r * 2), point(x + 3, y), point(x + r + 5, y),
                 {123, 72, 54, 255});
    for (int i = 0; i < 3; ++i) {
      block(x - r * .55f + i * r * .5f, y + 14, 3, 9, i == 1 ? roof : kGold);
      block(x - r * .55f + i * r * .5f, y + 34, 3, 8, i == 1 ? kGold : roof);
    }
  };
  const float wave = std::sin(time * 2) * 3;
  if (harbor) {
    block(0, 227, 320, 124, {38, 90, 98, 255});
    for (int i = 0; i < 36; ++i) {
      block((i * 97) % 320 + wave, 231 + i * 3, 11 + i % 6 * 5, 2,
            {164, 212, 195, 131});
    }
    block(139, 67, 5, 193, roof);
    block(85, 125, 4, 137, roof);
    DrawTriangle(point(143, 67), point(143, 90), point(190, 77 + wave),
                 {180, 64, 46, 255});
    DrawTriangle(point(149, 100), point(149, 224), point(211, 224), kParchment);
    DrawTriangle(point(134, 94), point(92, 215), point(134, 225), kGold);
    DrawTriangle(point(80, 144), point(45, 221), point(80, 215), kParchment);
    DrawLineEx(point(141, 86), point(236, 227), 1, roof);
    DrawLineEx(point(146, 245), point(248, 216), 3, roof);
    DrawTriangle(point(47, 228), point(84, 276), point(247, 223), roof);
    DrawTriangle(point(84, 276), point(193, 276), point(247, 223), roof);
    for (int i = 0; i < 7; ++i) {
      block(90 + i * 17, 241, 7, 6, kGold);
    }
  } else {
    if (scene == Skyline::kMill) {
      block(109, 171, 56, 122, {185, 136, 92, 255});
      block(109, 171, 24, 122, {99, 71, 57, 255});
      DrawTriangle(point(136, 119), point(94, 177), point(179, 177), roof);
      block(138, 208, 10, 19, roof);
      const auto hub = point(136, 153);
      for (int i = 0; i < 4; ++i) {
        const float angle = time * .36 + i * PI / 2;
        auto blade = [&](float r, float offset) {
          return Vector2{
              hub.x + scale * (r * std::cos(angle) - offset * std::sin(angle)),
              hub.y + scale * (r * std::sin(angle) + offset * std::cos(angle))};
        };
        DrawTriangle(blade(25, 0), blade(25, 13), blade(86, 19), kParchment);
        DrawTriangle(blade(25, 0), blade(86, 19), blade(86, 0), kGold);
        DrawLineEx(hub, blade(88, 0), 3 * scale, roof);
      }
      DrawCircleV(hub, 8 * scale, roof);
      DrawCircleV(hub, 4 * scale, kGold);
    } else {
      block(129, 91, 2, 63, roof);
      DrawTriangle(point(130, 92), point(130, 111), point(171, 100 + wave),
                   {184, 65, 41, 255});
      turret(130, 182, 24);
      turret(171, 212, 16);
      turret(79, 222, 17);
      block(75, 258, 142, 58, stone);
      for (int x = 76; x < 214; x += 12) {
        block(x, 252, 7, 9, stone);
      }
      turret(203, 233, 13);
    }
    for (int i = 0; i < 14; ++i) {
      const int x = (i * 93) % 320, y = 264 + (i * 37) % 42;
      block(x - 14, y, 28, 66, roof);
      DrawTriangle(point(x, y - 17), point(x - 18, y), point(x + 18, y),
                   {84, 59, 53, 255});
      block(x + 4, y + 6, 4, 6, kGold);
    }
  }
  for (int i = 0; i < 36; ++i) {
    const float x = (i * 83) % 340 - 10;
    if (harbor && x > 30 && x < 260) {
      continue;
    }
    const float height = 42 + std::abs(x - 160) * .62f + (i * 79) % 49;
    for (int j = 0; j < 5; ++j) {
      const float y = 354 - height + height * j * .15f,
                  r = height * (.072f + j * .018f);
      DrawTriangle(point(x, y), point(x - r, y + height * .36f),
                   point(x + r, y + height * .36f),
                   i < 18 ? Color{19, 55, 57, 255} : kNight);
    }
  }
  block(0, 350, 321, 90, kNight);
  DrawRectangleGradientV(area.x, point(0, 264).y, area.width + 1,
                         area.height * .21f, {12, 29, 34, 0}, kNight);
  EndScissorMode();
}
}  // namespace

void Renderer::PanelFrame(Rectangle box) {
  StateFrame(box);
}
void Renderer::LandscapePanel(Rectangle box, Skyline scene) {
  CouncilSkyline(box, false, GetTime(), scene);
}
void Renderer::KnowledgeFrame(const Save& save) {
  const float w = GetScreenWidth(), h = GetScreenHeight();
  StateFrame({22, 19, w - 44, h - 38});
  Icon("book", {46, 38, 43, 43});
  LedgerText(Tr("State knowledge"), {100, 33, w - 485, 48}, 31, kParchment,
             false);
  const auto studied = std::count_if(
      Skills().begin(), Skills().end(),
      [&](const auto& skill) { return save.skills.contains(skill.id); });
  LedgerText(Tr("Skills") + "   " + std::to_string(studied) + " / " +
                 std::to_string(Skills().size()),
             {w - 384, 36, 185, 43}, 19, kGold);
  StateRule(43, w - 43, 87);
  auto close = ProgressCloseButton();
  DrawRectangleRounded(close, .18f, 8,
                       CheckCollisionPointRec(GetMousePosition(), close)
                           ? Color{67, 104, 96, 255}
                           : Color{32, 66, 66, 255});
  DrawRectangleRoundedLinesEx(close, .18f, 8, 1, kFiligree);
  LedgerText(Tr("Close · Esc"), close, 17, kParchment);
}
void Renderer::KnowledgeScene(Rectangle area, const ProgressCard& card) {
  const auto& id = card.id;
  const auto scene = id == "sailing" || id == "fishing" || id == "catch_fish" ||
                             id == "shipbuilding" || id == "submarine" ||
                             id == "diving" || id == "navigation_school"
                         ? Skyline::kHarbor
                     : id == "combat" || id == "militia" ||
                             id == "fortification" || id == "ancient"
                         ? Skyline::kNightWatch
                     : card.column < 2 || id == "geology" || id == "mining"
                         ? Skyline::kMill
                         : Skyline::kCastle;
  CouncilSkyline(area, false, 0, scene);
}
void Renderer::DrawPause(const Save& save, const Ui& ui) {
  const auto box = PauseBounds();
  const auto [x, y, width, h] = box;
  const float side = std::round(width * .37f), bottom = y + h;
  const auto first = PauseButton(0);
  const float left = first.x, span = first.width;
  StateFrame(box);
  DrawRectangleRec({x + 6, y + 6, side - 6, h - 12}, kNight);
  CouncilSkyline({x + 7, y + 7, side - 8, h - 152}, false, ui.time,
                 Skyline::kNightWatch);
  DrawLineEx({x + side, y + 6}, {x + side, bottom - 6}, 1, kFiligree);
  const int town = save.home_city;
  LedgerText(Tr("CAPITAL"), {x + 18, bottom - 201, side - 36, 22}, 15, kGold);
  LedgerText(town >= 0 && town < static_cast<int>(Settlements().size())
                 ? Settlements()[town].name
                 : "Frontier",
             {x + 18, bottom - 177, side - 36, 40}, 30, kParchment);
  StateRule(x + 25, x + side - 25, bottom - 126);
  auto stat = [&](int i, const std::string& icon, const std::string& label,
                  int value) {
    const float top = bottom - 116 + i * 33;
    Icon(icon, {x + 24, top + 2, 24, 24});
    LedgerText(Tr(label), {x + 57, top, side - 165, 30}, 17, kMist, false);
    LedgerText(std::to_string(value), {x + side - 105, top, 84, 30}, 19,
               kParchment);
  };
  stat(0, "town", "Towns",
       std::count(save.owners.begin(), save.owners.end(), 0));
  stat(1, "person", "Residents", ActiveResidents(save));
  stat(2, "coins", "State coins", save.coins);
  LedgerText("FOREST FRONTIER     /     " + Tr("TURN") + " " +
                 std::to_string(save.turn),
             {left, y + 26, span, 24}, 16, kGold, false);
  LedgerText(Tr("World paused"), {left, y + 54, span, 49}, 39, kParchment,
             false);
  StateRule(left, left + span, y + 115);
  constexpr std::array marks{MenuMark::kPlay, MenuMark::kSave,
                             MenuMark::kReturn, MenuMark::kSettings};
  const std::array labels{"Resume", "Save world",
                          ui.temporary_session ? "Return to main menu"
                                               : "Save & return to main menu",
                          "Settings"};
  for (int i = 0; i < 4; ++i) {
    DrawMenuEntry(PauseButton(i), marks[i], labels[i], ui.pause_selection == i,
                  i != 1 || !ui.temporary_session);
  }
  StateRule(left, left + span, bottom - 119);
  if (!ui.pause_error.empty()) {
    Wrapped(ui.pause_error, left, bottom - 111, span, 16, kGold, 3);
  } else {
    LedgerText(Tr(ui.temporary_session
                      ? "Temporary world  ·  Saving disabled"
                      : "Save & return writes the world before leaving."),
               {left, bottom - 103, span, 35}, 17, kMist, false);
  }
  LedgerText(
      Tr("Arrows / Tab   Navigate    ·    Enter   Select    ·    Esc   Resume"),
      {left, bottom - 43, span, 26}, 15, kGold);
}

void Renderer::DrawCouncil(Save& save, Ui& ui, const std::vector<int>& cities) {
  const float screen = GetScreenWidth(), height = GetScreenHeight();
  const float width = std::min(screen - 40, 1140.f),
              h = std::min(height - 44, 610.f);
  const float x = std::round((screen - width) / 2),
              y = std::round((height - h) / 2);
  const float right = x + width, bottom = y + h,
              split = x + std::round(width * .303f);
  const float pad = width < 900 ? 18 : 32, left = split + pad,
              span = right - pad - left;
  const int city = ui.gov_city;
  const auto& c = ui.council;
  const bool owned = OwnsCity(save, city);
  const bool proposal = c.city == city && !c.choice.empty();
  std::vector<NationRow> rows;
  CouncilRows(save, ui, city, rows);
  if (rows.empty()) {
    ui.council = {};
    ui.gov_status = "Proposal unavailable. Consult the council again.";
    return;
  }
  const auto& heading = rows.front();
  StateFrame({x, y, width, h});
  auto button = [&](Rectangle box, const std::string& label,
                    const std::string& id, bool primary = false) {
    const bool lit =
        UiFocused(box) || CheckCollisionPointRec(GetMousePosition(), box);
    DrawRectangleRounded(
        box, .22f, 6,
        primary ? (lit ? kParchment : kGold)
                : (lit ? Color{55, 90, 85, 255} : Color{27, 52, 55, 255}));
    DrawRectangleRoundedLinesEx(box, .22f, 6, lit ? 2 : 1,
                                lit       ? kParchment
                                : primary ? kGold
                                          : Color{92, 126, 118, 255});
    LedgerText(label, {box.x + 5, box.y, box.width - 10, box.height}, 17,
               primary ? kNight : kParchment);
    return UiActivate(box, true, "chamber:" + id);
  };
  // Fit the whole paragraph before drawing, including on the compact layout.
  auto paragraph = [&](const std::string& text, Rectangle box, float size,
                       Color ink) {
    size *= ActiveSettings().text_scale;
    std::vector<std::string> lines;
    for (;; size -= 1) {
      lines.clear();
      std::istringstream input(text);
      std::string line;
      const auto& font = GetFont(size);
      for (std::string word; input >> word;) {
        const auto candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() &&
            MeasureTextEx(font, candidate.c_str(), size, 1).x > box.width) {
          lines.push_back(line);
          line = word;
        } else {
          line = candidate;
        }
      }
      lines.push_back(line);
      if (size <= 12 || lines.size() * (size + 4) <= box.height) {
        break;
      }
    }
    const float step = std::min(size + 4, box.height / lines.size());
    for (const auto& line : lines) {
      LedgerText(line, {box.x, box.y, box.width, step},
                 size / ActiveSettings().text_scale, ink, false);
      box.y += step;
    }
  };
  CouncilSkyline({x + 7, y + 7, split - x - 8, h - 164}, !owned, ui.time);
  DrawRectangleRec({x + 7, bottom - 158, split - x - 8, 151}, kNight);
  DrawLineEx({split, y + 6}, {split, bottom - 6}, 1, kFiligree);
  const float side = split - x - 42;
  LedgerText(owned ? "TOWN COUNCIL" : "FOREIGN COURT",
             {x + 21, y + 24, side, 24}, 16, kParchment);
  LedgerText(Settlements()[city].name, {x + 21, bottom - 235, side, 44}, 30,
             kParchment);
  LedgerText(owned ? "Your state" : TreatyName(save.relations[city].treaty),
             {x + 55, bottom - 194, side - 68, 25}, 17, kGold);
  if (!ui.town_hall && !ui.council_pending && cities.size() > 1) {
    const int count = static_cast<int>(cities.size());
    const int index = static_cast<int>(
        std::find(cities.begin(), cities.end(), city) - cities.begin());
    const bool previous =
        button({x + 21, bottom - 199, 32, 32}, "<", "prev-town");
    const bool next =
        button({split - 53, bottom - 199, 32, 32}, ">", "next-town");
    if (previous || next) {
      ui.gov_city = cities[(index + (next ? 1 : count - 1)) % count];
      ui.gov_page = 0;
      ui.gov_status.clear();
      return;
    }
  }
  StateRule(x + 24, split - 24, bottom - 153);
  auto stat = [&](int i, const std::string& name, int value) {
    const float top = bottom - 144 + i * 29;
    LedgerText(name, {x + 23, top, side - 62, 26}, 16, kMist, false);
    LedgerText(std::to_string(value), {split - 80, top, 60, 26}, 18,
               kParchment);
  };
  stat(0, "State coins", save.coins);
  stat(1, "Town coins", save.treasury[city]);
  stat(2, owned ? "Morale" : "Trust",
       owned ? save.city_morale[city] : save.relations[city].opinion);
  if (button({x + 21, bottom - 52, side, 33}, "Town ledger", "ledger")) {
    ui.council_open = false;
    ui.gov_page = 0;
    return;
  }
  LedgerText("COUNCIL   /   TURN " + std::to_string(save.turn),
             {left, y + 22, span - 127, 32}, 16, kGold, false);
  if (button({right - pad - 112, y + 20, 112, 34}, "Close · Esc", "close")) {
    ui.government = false;
    return;
  }
  StateRule(left, right - pad, y + 70);
  const float foot = bottom - 102;
  StateRule(left, right - pad, foot);
  LedgerText(
      "Tab / arrows   Navigate     ·     Enter   Select     ·     Esc   Close",
      {left, bottom - 39, span, 23}, 14, kMist);
  LedgerText(heading.title, {left, y + 86, span, 43}, 34, kParchment, false);
  if (proposal) {
    const auto& decision = rows.back();
    paragraph(heading.detail, {left, y + 139, span, 63}, 22, kMist);
    const float terms = y + 211;
    DrawRectangleRec({left, terms, span, 87}, {13, 33, 38, 255});
    DrawRectangleRec({left, terms, 4, 87}, kGold);
    const Vector2 seal{left + 43, terms + 43};
    DrawPoly(seal, 12, 29, 15, {98, 55, 43, 255});
    DrawCircleV(seal, 24, {133, 65, 47, 255});
    DrawCircleLinesV(seal, 23, kGold);
    DrawCircleLinesV(seal, 20, {187, 114, 70, 255});
    DrawPoly(seal, 4, 13, 0, kGold);
    DrawPoly(seal, 4, 8, 0, {122, 52, 40, 255});
    DrawPoly(seal, 4, 4, 0, kGold);
    LedgerText(decision.title, {left + 85, terms + 7, span - 100, 24}, 16,
               kGold, false);
    paragraph(decision.detail, {left + 85, terms + 34, span - 100, 50}, 22,
              kParchment);
    const float card_y = terms + 104, card_width = (span - 14) / 2,
                card_height = foot - card_y - 16;
    auto argument = [&](float start, bool benefit, const std::string& text) {
      const Color accent =
          benefit ? Color{132, 222, 177, 255} : Color{247, 159, 127, 255};
      DrawRectangleRec(
          {start, card_y, card_width, card_height},
          benefit ? Color{29, 65, 58, 255} : Color{62, 45, 43, 255});
      DrawRectangleLinesEx({start, card_y, card_width, card_height}, 1,
                           Fade(accent, .32f));
      DrawLineEx({start + card_width - 50, card_y + 24},
                 {start + card_width - 17, card_y + 24}, 1, Fade(accent, .5f));
      DrawPoly({start + card_width - 17, card_y + 24}, 4, 3, 0, accent);
      DrawCircleLinesV({start + 24, card_y + 24}, 10, accent);
      DrawLineEx({start + 19, card_y + 24}, {start + 29, card_y + 24}, 2,
                 accent);
      if (benefit) {
        DrawLineEx({start + 24, card_y + 19}, {start + 24, card_y + 29}, 2,
                   accent);
      }
      LedgerText(benefit ? "BENEFIT" : "RISK",
                 {start + 45, card_y + 10, card_width - 53, 28}, 16, accent,
                 false);
      paragraph(text,
                {start + 15, card_y + 47, card_width - 30, card_height - 55},
                20, kParchment);
    };
    argument(left, true, c.benefit);
    argument(left + card_width + 14, false, c.risk);
    if (decision.secondary && button({left, foot + 14, span * .38f, 42},
                                     decision.second, decision.id + ":no")) {
      decision.secondary();
      return;
    }
    if (button({left + span * .42f, foot + 14, span * .58f, 42}, decision.first,
               decision.id, true)) {
      decision.primary();
    }
    return;
  }
  paragraph(heading.detail, {left, y + 137, span, 65}, 19, kMist);
  if (rows.size() > 1) {
    const int count = std::max(1, static_cast<int>((foot - y - 211) / 72));
    const int pages = (static_cast<int>(rows.size()) - 2) / count + 1;
    ui.gov_page = std::clamp(ui.gov_page + IsKeyPressed(KEY_PAGE_DOWN) -
                                 IsKeyPressed(KEY_PAGE_UP) -
                                 static_cast<int>(GetMouseWheelMove()),
                             0, pages - 1);
    for (int i = 0; i < count &&
                    1 + ui.gov_page * count + i < static_cast<int>(rows.size());
         ++i) {
      const auto& offer = rows[1 + ui.gov_page * count + i];
      const float top = y + 209 + i * 72;
      DrawRectangleRec({left, top, span, 66}, kNight);
      LedgerText(offer.title, {left + 12, top + 3, span - 140, 22}, 16, kGold,
                 false);
      paragraph(offer.detail, {left + 12, top + 25, span - 134, 39}, 16,
                kParchment);
      if (offer.primary && button({left + span - 111, top + 14, 100, 37},
                                  offer.first, offer.id)) {
        offer.primary();
        return;
      }
    }
    if (pages > 1) {
      if (button({left + span - 140, foot + 15, 40, 38}, "<", "prev")) {
        ui.gov_page = (ui.gov_page + pages - 1) % pages;
      }
      LedgerText(std::to_string(ui.gov_page + 1) + "/" + std::to_string(pages),
                 {left + span - 99, foot + 15, 58, 38}, 16, kMist);
      if (button({left + span - 40, foot + 15, 40, 38}, ">", "next")) {
        ui.gov_page = (ui.gov_page + 1) % pages;
      }
    }
    if (button({left, foot + 14, span * .34f, 42}, heading.first, heading.id,
               true)) {
      heading.primary();
      return;
    }
    if (button({left + span * .36f, foot + 14, span * .22f, 42}, heading.second,
               heading.id + ":back")) {
      heading.secondary();
    }
    return;
  }
  if (heading.primary) {
    const float step = (foot - y - 226) / 2;
    for (int i = 0; i < 2; ++i) {
      const float top = y + 218 + i * step;
      const Rectangle box{left, top, span, step - 12};
      const bool lit =
          UiFocused(box) || CheckCollisionPointRec(GetMousePosition(), box);
      DrawRectangleRounded(
          box, .12f, 6, lit ? Color{40, 76, 72, 255} : Color{16, 39, 43, 255});
      DrawRectangleRoundedLinesEx(box, .12f, 6, lit ? 2 : 1,
                                  lit ? kGold : Color{85, 119, 111, 255});
      Icon(owned ? (i ? "coins" : "town") : (i ? "book" : "person"),
           {left + 16, top + box.height / 2 - 24, 48, 48});
      LedgerText(i ? heading.second : heading.first,
                 {left + 83, top + box.height / 2 - 31, span - 133, 32}, 24,
                 kParchment, false);
      LedgerText(owned ? (i ? "State finances" : "Local needs and projects")
                       : (i ? "Trade and treaties" : "War and peace"),
                 {left + 83, top + box.height / 2 + 3, span - 133, 25}, 16,
                 kMist, false);
      LedgerText(">", {left + span - 48, top, 36, box.height}, 24, kGold);
      if (UiActivate(box, true, heading.id + std::to_string(i))) {
        (i ? heading.secondary : heading.primary)();
        return;
      }
    }
  } else {
    const float center = left + span / 2, mid = (y + 208 + foot) / 2;
    DrawCircleLinesV({center, mid}, 46, kFiligree);
    DrawCircleLinesV({center, mid}, 40, kFiligree);
    for (int i = 0; i < 8; ++i) {
      const float angle = i * PI / 4 + (ui.council_pending ? ui.time * .7 : 0);
      DrawPoly({center + 46 * std::cos(angle), mid + 46 * std::sin(angle)}, 4,
               5, 0, kGold);
    }
    Icon("book", {center - 24, mid - 24, 48, 48});
  }
  LedgerText(
      ui.gov_status.empty()
          ? (heading.primary ? "Choose a seat at the council"
                             : "Town management is available in the ledger.")
          : ui.gov_status,
      {left, foot + 11, span, 39}, 17, kGold);
}
void Renderer::DrawNationPanel(World& world, Save& save, Ui& ui) {
  if (!save.nation || !ui.government || !ui.discovered_towns.empty()) {
    return;
  }
  const float w = GetScreenWidth(), h = GetScreenHeight();
  std::vector<int> cities;
  for (int city = 0; city < static_cast<int>(save.stocks.size()); ++city) {
    if (save.relations[city].discovered || OwnsCity(save, city)) {
      cities.push_back(city);
    }
  }
  if (std::find(cities.begin(), cities.end(), ui.gov_city) == cities.end()) {
    ui.gov_city = save.home_city;
  }
  if (ui.gov_tab == 5 && ui.council_open) {
    DrawCouncil(save, ui, cities);
    return;
  }
  const bool compact = w < 1000 || h < 680;
  const float margin = compact ? 12 : 28;
  const float x = std::max(margin, std::round((w - 1480) / 2));
  const float top = std::max(margin, std::round((h - 990) / 2));
  const float bottom = h - top, right = w - x;
  const float rail = std::round(std::clamp((right - x) * .213f, 176.f, 310.f));
  const float split = x + rail, gap = compact ? 14 : 24;
  const float left = split + gap, end = right - gap, span = end - left;
  StateFrame({x, top, right - x, bottom - top});
  DrawRectangleRec({x + 6, top + 6, rail - 6, bottom - top - 12}, kNight);
  DrawLineEx({split, top + 6}, {split, bottom - 6}, 1, kFiligree);
  auto button = [&](Rectangle r, const std::string& title, bool enabled = true,
                    bool selected = false, const std::string& id = "") {
    const bool hover =
        UiFocused(r) || CheckCollisionPointRec(GetMousePosition(), r);
    DrawRectangleRounded(r, .22f, 8,
                         !enabled   ? Color{31, 47, 45, 255}
                         : selected ? Color{237, 190, 103, 255}
                         : hover    ? Color{62, 107, 94, 255}
                                    : Color{38, 68, 67, 255});
    DrawRectangleRoundedLinesEx(r, .22f, 8, hover && enabled ? 2 : 1,
                                hover && enabled ? Color{255, 218, 141, 255}
                                                 : Color{116, 155, 138, 88});
    LedgerText(Tr(title), {r.x + 5, r.y, r.width - 10, r.height}, 17,
               !enabled   ? Color{128, 146, 127, 255}
               : selected ? Color{33, 37, 32, 255}
                          : Color{232, 236, 215, 255});
    return UiActivate(r, enabled, id.empty() ? title : id);
  };
  const int city = ui.gov_city;
  const bool owned = OwnsCity(save, city);
  static constexpr std::array tabs = {"Residents", "Resources", "Production",
                                      "Projects",  "Trade",     "Towns",
                                      "Growth",    "History",   "Construction"};
  static constexpr std::array symbols = {"person", "chest", "pickaxe",
                                         "book",   "coins", "town",
                                         "good_0", "book",  "town"};
  // Keep the existing tab IDs for direct shortcuts and contextual links.
  static constexpr std::array groups{"State", "Economy", "Chronicles"};
  static constexpr std::array order{5, 0, 1, 2, kConstructionTab, 6, 4, 3, 7};
  static constexpr std::array group_for{0, 1, 1, 1, 1, 0, 1, 2, 1};
  auto select_tab = [&](int tab) {
    ui.build_here_city = -1;
    ui.gov_tab = tab;
    ui.news_article = -1;
    ui.gov_page = 0;
    ui.gov_status.clear();
    ui.state_search_focus = false;
  };
  if (!ui.state_search_focus && (MenuLeft() || MenuRight())) {
    const int direction = MenuLeft() || IsKeyDown(KEY_LEFT_SHIFT) ? -1 : 1;
    const int index =
        std::find(order.begin(), order.end(), ui.gov_tab) - order.begin();
    select_tab(order[(index + direction + int(order.size())) % order.size()]);
  }
  const int group = group_for.at(ui.gov_tab);
  const float tab_step =
      std::floor(std::clamp((bottom - top) * .081f, 42.f, 62.f));
  const float nav_top =
      bottom - 17 -
      tab_step * (groups.size() +
                  std::count(group_for.begin(), group_for.end(), group));
  static constexpr std::array scenes = {
      Skyline::kMill,   Skyline::kHarbor,     Skyline::kMill,
      Skyline::kCastle, Skyline::kHarbor,     Skyline::kCastle,
      Skyline::kMill,   Skyline::kNightWatch, Skyline::kCastle};
  CouncilSkyline({x + 7, top + 7, rail - 8, nav_top - top - 53}, !owned,
                 ui.time, scenes[ui.gov_tab]);
  LedgerText(Settlements()[city].name, {x + 15, nav_top - 90, rail - 30, 34},
             26, kParchment);
  LedgerText(owned ? Tr("Your state") : TreatyName(save.relations[city].treaty),
             {x + 44, nav_top - 53, rail - 88, 28}, 16, kGold);
  if (!ui.town_hall && cities.size() > 1) {
    const bool prev = button({x + 14, nav_top - 55, 30, 30}, "<", true, false,
                             "state-previous-town");
    const bool next = button({split - 44, nav_top - 55, 30, 30}, ">", true,
                             false, "state-next-town");
    if (prev || next) {
      ui.build_here_city = -1;
      const int count = static_cast<int>(cities.size());
      const int current = static_cast<int>(
          std::find(cities.begin(), cities.end(), city) - cities.begin());
      ui.gov_city = cities[(current + (next ? 1 : count - 1)) % count];
      ui.news_article = -1;
      ui.gov_page = 0;
      ui.gov_status.clear();
      ui.state_search_focus = false;
    }
  }
  StateRule(x + 18, split - 14, nav_top - 12);
  float tab_y = nav_top;
  int heading = -1;
  Rectangle group_box{};
  for (int i : order) {
    if (heading != group_for[i]) {
      heading = group_for[i];
      group_box = {x + 14, tab_y, rail - 24, tab_step - 6};
      tab_y += tab_step;
      if (button(group_box, Tr(groups[heading]), true, heading == group,
                 "ledger-group:" + std::to_string(heading)) &&
          heading != group) {
        select_tab(i);
        ClearUiFocus();
        return;
      }
    }
    if (heading != group) {
      ui.state_tabs[i] = group_box;
      continue;
    }
    const Rectangle tab{x + 23, tab_y, rail - 33, tab_step - 5};
    tab_y += tab_step;
    ui.state_tabs[i] = tab;
    const bool active = ui.gov_tab == i;
    const bool lit =
        UiFocused(tab) || CheckCollisionPointRec(GetMousePosition(), tab);
    if (active || lit) {
      DrawRectangleRounded(
          tab, .18f, 6,
          active ? Color{56, 71, 57, 255} : Color{32, 61, 62, 255});
      DrawRectangleRoundedLinesEx(tab, .18f, 6, lit ? 2 : 1,
                                  lit ? kParchment : kFiligree);
    }
    const float center = tab.y + tab.height / 2;
    Icon(symbols[i], {tab.x + 9, center - 14, 28, 28});
    LedgerText(Tr(tabs[i]), {tab.x + 43, tab.y, tab.width - 56, tab.height}, 19,
               active ? kGold : kParchment, false);
    if (active) {
      DrawPoly({tab.x + tab.width - 9, center}, 4, 4, 0, kGold);
    }
    if (UiActivate(tab, true, "state-tab:" + std::to_string(i))) {
      select_tab(i);
    }
  }
  const float header = top + (compact ? 11 : 18);
  LedgerText(Tr(ui.town_hall ? "TOWN HALL" : groups[group_for[ui.gov_tab]]) +
                 "   /   " + Tr("TURN") + " " + std::to_string(save.turn),
             {left, header, span - 260, 21}, 15, kGold, false);
  LedgerText(Tr(tabs[ui.gov_tab]), {left, header + 21, span - 260, 38}, 32,
             kParchment, false);
  if (button({end - 112, header + 10, 112, 36}, "Close · Esc")) {
    ui.government = false;
    return;
  }
  if (ui.gov_tab != 2 && ui.gov_tab != kConstructionTab &&
      button({end - 250, header + 10, 126, 36},
             Tr("Batch") + ": " + std::to_string(ui.gov_amount), true, false,
             "transfer-batch")) {
    ui.gov_amount = ui.gov_amount == 1    ? 5
                    : ui.gov_amount == 5  ? 10
                    : ui.gov_amount == 10 ? 40
                                          : 1;
  }
  const float metrics = header + 67, column = span / 4;
  StateRule(left, end, metrics - 3);
  DrawRectangleRec({left, metrics + 4, span, 48}, kNight);
  auto account = [&](int i, const std::string& icon, const std::string& title,
                     const std::string& value) {
    const float start = left + column * i;
    if (i) {
      DrawLineEx({start, metrics + 11}, {start, metrics + 45}, 1,
                 {78, 107, 105, 255});
    }
    Icon(icon, {start + 9, metrics + 13, 30, 30});
    LedgerText(Tr(title), {start + 45, metrics + 6, column - 52, 18}, 14, kMist,
               false);
    LedgerText(value, {start + 45, metrics + 23, column - 52, 26}, 19,
               i < 2 ? kGold : kParchment, false);
  };
  account(0, "coins", "State coins", std::to_string(save.coins));
  account(1, "town", "Town coins", std::to_string(save.treasury[city]));
  if (owned) {
    account(2, "person", "Housing",
            std::to_string(CityPopulation(save, city)) + "/" +
                std::to_string(save.housing[city]));
  } else {
    account(2, "person", "Morale", std::to_string(save.city_morale[city]));
  }
  account(
      3, "chest", "Cargo",
      HasControlled(save) ? ResidentName(save, save.controlled_npc) : "none");
  const float body_top = metrics + 64, footer = bottom - 86;
  Rectangle body{left, body_top, span, footer - body_top - 5};
  auto lowercase = [](std::string value) {
    for (char& ch : value) {
      ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
  };
  constexpr int kRegional = static_cast<int>(Desk::kCount);
  constexpr int kOrders = kRegional + 1;
  const bool newspaper = ui.gov_tab == 4 && owned && save.strategy_mode;
  const int article = newspaper ? ui.news_article : -1;
  const bool regional = article == kRegional;
  if (newspaper) {
    if (article < kRegional) {
      ui.state_search_focus = false;
    }
    LedgerText(Tr(article < 0 ? "Select a headline to view terms and trade"
                              : "Select the headline again to collapse"),
               {left, body.y, span - 165, 32}, 17, kMist, false);
    if (article >= 0 && button({end - 155, body.y, 155, 32}, "Collapse", true,
                               false, "trade-collapse")) {
      ui.news_article = -1;
      ui.state_search_focus = false;
      ui.gov_page = 0;
    }
    body.y += 38;
    body.height -= 38;
  }
  if ((!newspaper || article >= kRegional) &&
      ((ui.gov_tab >= 0 && ui.gov_tab <= 4) || ui.gov_tab == 7)) {
    const bool kit_name =
        ui.gov_tab == 0 && ui.kit_name_mode && ui.kit_draft_active;
    std::string& search_text = kit_name          ? ui.kit_draft.name
                               : ui.gov_tab == 0 ? ui.resident_search
                               : ui.gov_tab == 1 ? ui.warehouse_search
                               : ui.gov_tab == 2 ? ui.production_search
                               : ui.gov_tab == 7 ? ui.history_search
                               : regional        ? ui.regional_search
                                                 : ui.board_search;
    const Rectangle search{left + 128, body.y, span - 224, 38};
    const bool inside = CheckCollisionPointRec(GetMousePosition(), search);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      ui.state_search_focus = inside;
    }
    const bool search_activated =
        UiActivate(search, true,
                   kit_name          ? "kit-name"
                   : ui.gov_tab == 0 ? "resident-search"
                   : ui.gov_tab == 1 ? "warehouse-search"
                   : ui.gov_tab == 2 ? "production-search"
                   : ui.gov_tab == 7 ? "history-search"
                                     : "board-search");
    if (search_activated) {
      ui.state_search_focus = true;
      ClearUiFocus();
    }
    const auto before = search_text;
    if (ui.state_search_focus) {
      if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) &&
          IsKeyPressed(KEY_A)) {
        search_text.clear();
      }
      for (int ch = GetCharPressed(); ch; ch = GetCharPressed()) {
        if (ch >= 32 && ch <= 126 && search_text.size() < 64) {
          search_text.push_back(static_cast<char>(ch));
        }
      }
      if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) &&
          !search_text.empty()) {
        search_text.pop_back();
      }
      if (!search_activated && IsKeyPressed(KEY_ENTER)) {
        ui.state_search_focus = false;
      }
    }
    if (button({end - 86, body.y, 86, 38}, "Clear")) {
      search_text.clear();
    }
    if (before != search_text) {
      ui.gov_page = 0;
    }
    DrawRectangleRounded(search, .22f, 6, kNight);
    DrawRectangleRoundedLinesEx(search, .22f, 6, 1,
                                ui.state_search_focus || UiFocused(search)
                                    ? kGold
                                    : Color{73, 104, 101, 255});
    LedgerText(Tr(kit_name          ? "Kit name"
                  : ui.gov_tab == 0 ? "Find residents"
                  : ui.gov_tab == 7 ? "Find events"
                  : regional        ? "Find goods"
                  : ui.gov_tab >= 3 ? "Find tasks"
                                    : "Search items"),
               {left, body.y, 120, 38}, 16, kMist, false);
    BeginScissorMode(
        static_cast<int>(search.x + 10), static_cast<int>(search.y),
        static_cast<int>(search.width - 20), static_cast<int>(search.height));
    Text(search_text.empty() && !ui.state_search_focus
             ? Tr(ui.gov_tab == 0   ? "Name, town, job, state..."
                  : ui.gov_tab == 7 ? "Event, town, description..."
                  : regional        ? "Product name..."
                  : ui.gov_tab >= 3 ? "Town, goods, reward..."
                                    : "Item name...")
             : search_text + (ui.state_search_focus &&
                                      static_cast<int>(GetTime() * 2) % 2 == 0
                                  ? "|"
                                  : ""),
         search.x + 10, search.y + 9, 16, {219, 226, 205, 255});
    EndScissorMode();
    body.y += 49;
    body.height -= 49;
  }
  std::vector<NationRow> rows;
  std::function<void()> deposit_all;
  std::vector<Topic> topics;
  auto topic = [&](const std::string& title, const std::string& summary = "",
                   bool warning = false) -> Topic& {
    topics.push_back({title, summary, {}, warning});
    return topics.back();
  };
  auto include_rows = [&](Topic& group, size_t from) {
    for (size_t i = from; i < rows.size(); ++i) {
      group.entries.push_back(i);
    }
  };
  auto act = [&](const Action& result) { ui.gov_status = result.message; };
  auto place = [&](const std::string& kind) {
    if (!save.strategy_mode) {
      act(kind == "house" ? BuildHousing(save, city)
                          : BuildFacility(save, city, kind));
      return;
    }
    if (save.turn_steps ||
        Length(save.player - Settlements()[city].pos) > 1800) {
      act({false, "Select a resident near this town while planning"});
      return;
    }
    ui.build_city = city;
    ui.build_kind = kind;
    ui.build_pinned = ui.build_here_city == city;
    ui.build_here_city = -1;
    ui.government = false;
    if (!ui.build_pinned) {
      ui.strategy_camera = Settlements()[city].pos;
    }
    ui.build_quote = QuoteConstruction(world, save, city, kind, ui.build_point);
    ui.command_target = {};
    ui.work_picker = false;
    ui.state_search_focus = false;
    ClearUiFocus();
  };
  if (ui.gov_tab == 0) {
    if (const auto* resident = GetCitizen(save, save.controlled_npc)) {
      const int npc = resident->npc;
      auto skins = UnlockedSkins(*resident);
      const auto current =
          std::find(skins.begin(), skins.end(), resident->skin);
      const size_t index = current == skins.end() ? 0 : current - skins.begin();
      const auto change = [&save, &ui, npc](const std::string& skin) {
        ui.gov_status = Tr(ChooseSkin(save, npc, skin).message);
      };
      NationRow look;
      look.model_npc = npc;
      look.worn = index;
      look.id = "appearance:" + std::to_string(npc);
      look.title = Tr("Appearance") + "  ·  " + ResidentName(save, npc) +
                   "   " + std::to_string(index + 1) + " / " +
                   std::to_string(skins.size());
      look.detail =
          Tr(resident->skin.empty() ? "Everyday" : Profession(resident->skin));
      look.tooltip =
          Tr("Personal training unlocks looks. Equipment stays equipped.");
      if (skins.size() > 1 && !save.turn_steps && resident->state == "active") {
        look.first = "Previous";
        look.primary =
            [change, skin = skins[(index + skins.size() - 1) % skins.size()]] {
              change(skin);
            };
        look.second = "Next";
        look.secondary = [change, skin = skins[(index + 1) % skins.size()]] {
          change(skin);
        };
      }
      look.looks = std::move(skins);
      rows.push_back(std::move(look));
      rows.push_back(
          {Tr("Career") + " · " + ResidentName(save, npc),
           Biography(save, npc, ActiveLanguage()), "person", "Life story",
           [&, npc] {
             ui.history_person = npc;
             ui.history_scope = 3;
             ui.history_search.clear();
             ui.gov_page = 0;
             ui.gov_tab = 7;
           },
           "Appoint", [&, npc] { act(AppointGovernor(save, city, npc)); }});
      rows.back().id = "career:" + std::to_string(npc);
      const auto qualifications = Qualifications(*resident);
      if (!qualifications.empty()) {
        rows.push_back(
            {Tr("Professions") + " · " + std::to_string(qualifications.size()),
             "A higher-level specialist can mentor a less experienced "
             "resident.",
             "book", ui.show_professions ? "Collapse" : "Expand",
             [&] { ui.show_professions = !ui.show_professions; }});
        rows.back().id = "professions:" + std::to_string(npc);
        if (ui.show_professions) {
          for (const auto& skill : qualifications) {
            NationRow row{
                Tr(Profession(skill)) + " · " + SkillProgress(*resident, skill),
                PracticeSource(skill), "person"};
            row.id = "qualification:" + std::to_string(npc) + ":" + skill;
            row.progress = PracticeFraction(*resident, skill);
            if (resident->lessons &&
                (resident->studying == skill ||
                 (skill == "reporter" && resident->studying == "press"))) {
              row.detail += " · " + Tr("Training") + " · " + Tr("Turns left") +
                            ": " + std::to_string(resident->lessons);
            }
            rows.push_back(std::move(row));
          }
        }
      }
      if (resident->job == "guard") {
        rows.push_back({"Guard company",
                        "Select armed guards in this town. The current guard "
                        "will command the formation.",
                        "person", "Form unit",
                        [&, npc] {
                          if (ui.selected_residents.empty()) {
                            ui.gov_status = "Select guards first";
                            return;
                          }
                          act(CommissionUnit(save, npc, ui.selected_residents));
                        },
                        "Disband",
                        [&, npc] { act(CommissionUnit(save, npc, {})); }});
        rows.back().id = "unit:" + std::to_string(npc);
      }
    }
    const auto& commands = WorkOrders();
    rows.push_back(
        {Tr("Work order") + ": " + Tr(commands[ui.resident_order_choice].name),
         "Local land only. Work repeats each turn, even "
         "for the selected resident.",
         "book", "Next order",
         [&] {
           ui.resident_order_choice = (ui.resident_order_choice + 1) %
                                      static_cast<int>(commands.size());
         },
         "Previous",
         [&] {
           ui.resident_order_choice = (ui.resident_order_choice +
                                       static_cast<int>(commands.size()) - 1) %
                                      static_cast<int>(commands.size());
         }});
    rows.back().id = "resident-order-choice";
    const auto residents = FindResidents(save, ui.resident_search);
    std::erase_if(ui.selected_residents, [&](int npc) {
      const auto* resident = GetCitizen(save, npc);
      return !resident || resident->state != "active" ||
             !OwnsCity(save, resident->city);
    });
    rows.push_back(
        {Tr("Group selection") + " · " +
             std::to_string(ui.selected_residents.size()),
         "Add all active matches across pages. Keep hidden selections.",
         "person", "Select matching",
         [&, residents] {
           for (int npc : residents) {
             if (GetCitizen(save, npc)->state == "active" &&
                 std::find(ui.selected_residents.begin(),
                           ui.selected_residents.end(),
                           npc) == ui.selected_residents.end()) {
               ui.selected_residents.push_back(npc);
             }
           }
         },
         "Clear", [&] { ui.selected_residents.clear(); }});
    rows.back().id = "group-select-matching";
    rows.push_back(
        {"Group work order",
         "Everyone must qualify. Each resident keeps their own cargo.", "book",
         "Order group",
         [&] {
           const auto& command = WorkOrders()[ui.resident_order_choice];
           act(OrderResidents(save, ui.selected_residents, command.kind,
                              command.good));
         },
         "Cancel group",
         [&] { act(CancelResidentOrders(save, ui.selected_residents)); }});
    rows.back().id = "group-order:" + std::to_string(ui.resident_order_choice);
    const auto& weapons = GetContent().weapons;
    const auto& outfits = GetContent().outfits;
    ui.group_weapon =
        std::clamp(ui.group_weapon, 0, static_cast<int>(weapons.size()));
    ui.group_outfit =
        std::clamp(ui.group_outfit, 0, static_cast<int>(outfits.size()));
    const std::string group_weapon =
        ui.group_weapon ? weapons[ui.group_weapon - 1].id : "";
    const std::string group_outfit =
        ui.group_outfit ? outfits[ui.group_outfit - 1].id : "";
    rows.push_back(
        {"Group equipment choice",
         Tr("Weapon") + ": " +
             Tr(group_weapon.empty() ? "Keep" : Weapon(group_weapon).name) +
             " · " + Tr("Clothes") + ": " +
             Tr(group_outfit.empty() ? "Keep" : Outfit(group_outfit).name),
         "chest", "Next weapon",
         [&] {
           ui.group_weapon =
               (ui.group_weapon + 1) % (GetContent().weapons.size() + 1);
         },
         "Next clothes",
         [&] {
           ui.group_outfit =
               (ui.group_outfit + 1) % (GetContent().outfits.size() + 1);
         }});
    rows.back().id = "group-equipment-choice";
    rows.back().detail_lines = 3;
    rows.push_back(
        {Tr("Equip group") + " · " + Settlements()[city].name,
         "Each resident must visit this warehouse. Reuse personal copies, "
         "then withdraw missing copies atomically; previous gear stays "
         "personal.",
         "chest", "Equip group", [&, group_weapon, group_outfit] {
           act(EquipResidents(save, ui.selected_residents, city, group_weapon,
                              group_outfit));
         }});
    rows.back().id = "equip-group:" + group_weapon + ":" + group_outfit;
    rows.back().detail_lines = 3;
    std::vector<std::string> supplies = {
        "axe",    "pickaxe", "rod",      "sonar", "oxygen", "ammo",
        "potion", "repair",  "campfire", "boat",  "ship",   "submarine"};
    for (const auto& recipe : Recipes()) {
      if (recipe.result.starts_with("vessel:") &&
          !SurveyHull(Vessel(recipe.result.substr(7)).number)) {
        supplies.push_back(recipe.result);
      }
    }
    ui.group_product =
        std::clamp(ui.group_product, 0, static_cast<int>(supplies.size()) - 1);
    const std::string product = supplies[ui.group_product];
    rows.push_back(
        {Tr("Group tools and supplies") + ": " + Tr(ProductName(product)),
         Tr("Everyone must visit this warehouse. One tool each. Supply the "
            "entire group or nobody.") +
             " " + Tr("Top up consumables to") + ": " +
             std::to_string(ui.gov_amount),
         "chest", "Next item",
         [&, count = supplies.size()] {
           ui.group_product = (ui.group_product + 1) % count;
         },
         "Supply group",
         [&, product] {
           act(SupplyResidents(save, ui.selected_residents, city, product,
                               ui.gov_amount));
         }});
    rows.back().id = "supply-group:" + product;
    rows.back().detail_lines = 3;
    rows.push_back(
        {Tr("Work kit") + ": " + Tr(WorkKits()[ui.group_kit].name),
         "Outfit and personal tools from this warehouse. Does not assign "
         "a profession, vessel, ammunition or work order.",
         "chest", "Next kit",
         [&] { ui.group_kit = (ui.group_kit + 1) % WorkKits().size(); },
         "Apply kit",
         [&] {
           act(ApplyWorkKit(save, ui.selected_residents, city, ui.group_kit));
         }});
    rows.back().id = "work-kit:" + std::to_string(ui.group_kit);
    rows.back().detail_lines = 3;
    rows.push_back(
        {"Custom kit editor",
         "Create a draft from chosen weapon, clothes and supply. Edits do not "
         "move gear.",
         "chest", "New draft", [&, group_weapon, group_outfit, product] {
           ui.kit_draft = {
               "Custom kit " + std::to_string(save.custom_kits.size() + 1),
               group_outfit,
               {product},
               group_weapon};
           if (product == "ammo" || product == "potion" ||
               product == "repair" || product == "campfire") {
             ui.kit_draft.quantities[product] = ui.gov_amount;
           }
           ui.kit_edit_index = -1;
           ui.kit_draft_active = true;
           ui.kit_name_mode = false;
         }});
    rows.back().id = "kit-new-draft";
    rows.back().detail_lines = 3;
    if (!save.custom_kits.empty()) {
      ui.custom_kit = std::clamp(ui.custom_kit, 0,
                                 static_cast<int>(save.custom_kits.size()) - 1);
      const auto saved = save.custom_kits[ui.custom_kit];
      rows.push_back(
          {saved.name,
           "Saved gear/tools/vessel ownership and individual supply targets.",
           "chest", "Next saved kit",
           [&] {
             ui.custom_kit = (ui.custom_kit + 1) % save.custom_kits.size();
           },
           "Apply saved kit",
           [&] {
             act(ApplyCustomKit(save, ui.selected_residents, city,
                                ui.custom_kit));
           }});
      rows.back().id =
          "custom-kit:" + std::to_string(ui.custom_kit) + ":" + saved.name;
      const bool confirming = ui.kit_delete_candidate == ui.custom_kit;
      rows.push_back({"Edit or delete " + saved.name,
                      "Deleting removes only the definition; every resident "
                      "keeps their belongings.",
                      "chest", "Edit kit",
                      [&, saved, index = ui.custom_kit] {
                        ui.kit_draft = ui.kit_original = saved;
                        ui.kit_edit_index = index;
                        ui.kit_draft_active = true;
                        ui.kit_name_mode = false;
                      },
                      confirming ? "Confirm delete" : "Delete kit",
                      [&, saved, index = ui.custom_kit, confirming] {
                        if (!confirming) {
                          ui.kit_delete_candidate = index;
                          return;
                        }
                        if (index >=
                                static_cast<int>(save.custom_kits.size()) ||
                            !(save.custom_kits[index] == saved)) {
                          act({false, "Kit changed; select it again"});
                        } else {
                          act(DeleteWorkKit(save, index));
                        }
                        ui.kit_delete_candidate = -1;
                      }});
      rows.back().id = "edit-delete-kit:" + std::to_string(ui.custom_kit) +
                       ":" + saved.name + (confirming ? ":confirm" : ":start");
      rows.back().detail_lines = 3;
    }
    if (ui.kit_draft_active) {
      rows.push_back({"Draft: " + ui.kit_draft.name,
                      "Edit name uses the top text field. Enter finishes "
                      "typing; Finish name restores resident search.",
                      "chest", "Edit name",
                      [&] {
                        ui.kit_name_mode = true;
                        ui.state_search_focus = true;
                        ui.gov_page = 0;
                        ClearUiFocus();
                      },
                      "Finish name",
                      [&] {
                        ui.kit_name_mode = false;
                        ui.state_search_focus = false;
                      }});
      rows.back().id = "kit-edit-name";
      rows.back().detail_lines = 3;
      rows.push_back(
          {"Draft weapon and clothes",
           "Weapon: " +
               (ui.kit_draft.weapon.empty()
                    ? std::string("Keep")
                    : Weapon(ui.kit_draft.weapon).name) +
               " · Clothes: " +
               (ui.kit_draft.outfit.empty() ? std::string("Keep")
                                            : Outfit(ui.kit_draft.outfit).name),
           "chest", "Use chosen gear",
           [&, group_weapon, group_outfit] {
             ui.kit_draft.weapon = group_weapon;
             ui.kit_draft.outfit = group_outfit;
           },
           "Clear gear",
           [&] {
             ui.kit_draft.weapon.clear();
             ui.kit_draft.outfit.clear();
           }});
      rows.back().id = "kit-edit-gear";
      rows.back().detail_lines = 3;
      rows.push_back({"Add/update " + ProductName(product),
                      "Flags use one personal copy. Consumables top up to "
                      "transfer batch " +
                          std::to_string(ui.gov_amount) +
                          ". Up to 32 different items per kit.",
                      "chest", "Add item", [&, product] {
                        if (std::find(ui.kit_draft.tools.begin(),
                                      ui.kit_draft.tools.end(),
                                      product) == ui.kit_draft.tools.end()) {
                          if (ui.kit_draft.tools.size() >= 32) {
                            act({false, "Kit item limit: 32"});
                            return;
                          }
                          ui.kit_draft.tools.push_back(product);
                        }
                        if (product == "ammo" || product == "potion" ||
                            product == "repair" || product == "campfire") {
                          ui.kit_draft.quantities[product] = ui.gov_amount;
                        }
                      }});
      rows.back().id = "kit-add-item:" + product;
      rows.back().detail_lines = 3;
      for (const auto& item : ui.kit_draft.tools) {
        const bool counted = item == "ammo" || item == "potion" ||
                             item == "repair" || item == "campfire";
        const int count = ui.kit_draft.quantities.contains(item)
                              ? ui.kit_draft.quantities.at(item)
                              : 1;
        rows.push_back(
            {ProductName(item) + " · target " + std::to_string(count),
             counted ? "Top up personal cargo. Count +1; hold Shift for -1 "
                       "(1-1000)."
                     : "One ownership copy per resident.",
             "chest", counted ? "Count +1 / Shift -1" : "",
             counted ? std::function<void()>([&, item, count] {
               ui.kit_draft.quantities[item] =
                   std::clamp(count + (IsKeyDown(KEY_LEFT_SHIFT) ||
                                               IsKeyDown(KEY_RIGHT_SHIFT)
                                           ? -1
                                           : 1),
                              1, 1000);
             })
                     : std::function<void()>{},
             "Remove item", [&, item] {
               std::erase(ui.kit_draft.tools, item);
               ui.kit_draft.quantities.erase(item);
             }});
        rows.back().id = "kit-item:" + item;
        rows.back().detail_lines = 3;
      }
      rows.push_back(
          {"Save kit definition",
           "Saving does not issue equipment. Apply saved kit remains a "
           "separate atomic action.",
           "chest", "Save draft",
           [&] {
             Action result;
             if (ui.kit_edit_index < 0) {
               result = StoreWorkKit(save, ui.kit_draft);
             } else if (ui.kit_edit_index >=
                            static_cast<int>(save.custom_kits.size()) ||
                        !(save.custom_kits[ui.kit_edit_index] ==
                          ui.kit_original)) {
               result = {false, "Kit changed; reopen its editor"};
             } else {
               result = UpdateWorkKit(save, ui.kit_edit_index, ui.kit_draft);
             }
             act(result);
             if (result.ok) {
               ui.kit_draft_active = false;
               ui.kit_name_mode = false;
               ui.state_search_focus = false;
             }
           },
           "Discard draft",
           [&] {
             ui.kit_draft_active = false;
             ui.kit_name_mode = false;
             ui.state_search_focus = false;
           }});
      rows.back().id = "kit-save-draft:" + std::to_string(ui.kit_edit_index);
      rows.back().detail_lines = 3;
    }
    const std::array priorities = {Tr("Low"), Tr("Normal"), Tr("High")};
    rows.push_back(
        {Tr("Group work priority") + ": " + priorities[ui.group_priority],
         "Breaks equal-deadline work ties. Does not speed up work, "
         "prioritize movement or overtake older freight/work events.",
         "book", "Next priority",
         [&] { ui.group_priority = (ui.group_priority + 1) % 3; }, "Apply",
         [&] {
           act(SetWorkPriority(save, ui.selected_residents, ui.group_priority));
         }});
    rows.back().id = "group-work-priority:" + std::to_string(ui.group_priority);
    rows.back().detail_lines = 3;
    if (ui.compare_resident >= 0) {
      const auto comparison =
          CompareResidents(save, save.controlled_npc, ui.compare_resident);
      rows.push_back({"Resident comparison",
                      "First: selected resident · Second: comparison target. "
                      "Read-only; no gear or cargo transfer.",
                      "person", "Close", [&] { ui.compare_resident = -1; }});
      rows.back().id = "comparison-close";
      for (const auto& row : comparison) {
        rows.push_back({row.label,
                        Tr("First") + ": " + Tr(row.first) + " · " +
                            Tr("Second") + ": " + Tr(row.second),
                        "person"});
        rows.back().detail_lines = 3;
      }
      if (comparison.empty()) {
        rows.push_back(
            {"Comparison unavailable", "Select an owned resident to compare."});
      }
    }
    if (residents.empty()) {
      rows.push_back({"No matching residents",
                      "Clear the search to show everyone.", "person"});
    }
    for (int npc : residents) {
      const auto& c = *GetCitizen(save, npc);
      rows.push_back(
          {ResidentName(save, npc) +
               (npc == save.controlled_npc ? " · " + Tr("selected") : ""),
           Settlements()[c.city].name + " · " + Tr(c.state) + " · " + Tr("HP") +
               " " +
               std::to_string(npc == save.controlled_npc ? save.health
                                                         : c.health) +
               " · " + Tr(c.job) + " · " +
               Tr(c.weapon.empty() ? "unarmed" : Weapon(c.weapon).name),
           "person", c.state == "active" ? "Select" : "",
           c.state == "active"
               ? std::function<void()>([&, npc] { ui.request_control = npc; })
               : std::function<void()>{},
           c.state == "captive" ? Tr("Ransom") + " " + std::to_string(c.ransom)
                                : "Treat",
           c.state == "captive"  ? std::function<void()>([&, npc] {
             act(RansomResident(save, npc));
           })
           : c.state == "active" ? std::function<void()>([&, npc] {
               act(TreatResident(save, npc));
             })
                                 : std::function<void()>{}});
      rows.back().id = "resident-control:" + std::to_string(npc);
      rows.push_back(
          {ResidentName(save, npc) + " · " + Tr("selection and comparison"),
           "Comparison uses the live selected resident's health, "
           "personal cargo and equipment.",
           "person", "Compare",
           [&, npc] {
             ui.compare_resident = npc;
             ui.gov_page = 0;
           },
           c.state == "active" ? (std::find(ui.selected_residents.begin(),
                                            ui.selected_residents.end(),
                                            npc) != ui.selected_residents.end()
                                      ? "Deselect"
                                      : "Select")
                               : "",
           c.state == "active" ? std::function<void()>([&, npc] {
             auto it = std::find(ui.selected_residents.begin(),
                                 ui.selected_residents.end(), npc);
             if (it == ui.selected_residents.end()) {
               ui.selected_residents.push_back(npc);
             } else {
               ui.selected_residents.erase(it);
             }
           })
                               : std::function<void()>{}});
      rows.back().id = "resident-compare:" + std::to_string(npc);
      if (c.state == "active" && npc != save.controlled_npc) {
        const bool confirming = ui.dismiss_candidate == npc;
        rows.push_back({ResidentName(save, npc) + " · " + Tr("dismissal"),
                        "Permanent departure. Must be at home warehouse; all "
                        "cargo/gear returns "
                        "without coin payments. Clear storage space first.",
                        "person", confirming ? "Confirm dismiss" : "Dismiss",
                        [&, npc, confirming] {
                          if (confirming) {
                            act(DismissResident(save, npc));
                            ui.dismiss_candidate = -1;
                          } else {
                            ui.dismiss_candidate = npc;
                          }
                        },
                        confirming ? "Keep resident" : "",
                        confirming ? std::function<void()>(
                                         [&] { ui.dismiss_candidate = -1; })
                                   : std::function<void()>{}});
        rows.back().id = "dismiss:" + std::to_string(npc) +
                         (confirming ? ":confirm" : ":start");
        rows.back().detail_lines = 3;
      }
      if (c.state == "active") {
        std::string cargo = Tr("Cargo") + ": ";
        for (int good : {4, 6, 0, 1, 2, 3}) {
          if (good != 4) {
            cargo += ", ";
          }
          cargo += Tr(GoodName(good)) + " " +
                   std::to_string(GoodCount(c.cargo, good));
        }
        rows.push_back(
            {ResidentName(save, npc) + " · " +
                 ResidentOrderTitle(c, ActiveLanguage()),
             Feedback(c.order.status) + " · " + Tr("Priority") + ": " +
                 priorities[c.work_priority],
             "person", "Order",
             [&, npc] {
               const auto& command = WorkOrders()[ui.resident_order_choice];
               act(OrderResident(save, npc, command.kind, command.good));
             },
             "Cancel",
             c.order.kind != "idle" ? std::function<void()>([&, npc] {
               act(CancelResidentOrder(save, npc));
             })
                                    : std::function<void()>{}});
        rows.back().tooltip = ResidentOrderLabel(c, ActiveLanguage()) + "\n" +
                              cargo + "\n" + Tr("Work order") + ": " +
                              Tr(commands[ui.resident_order_choice].name);
        rows.back().id = "resident-order:" + std::to_string(npc) + ":" +
                         std::to_string(ui.resident_order_choice);
        rows.push_back({ResidentName(save, npc) + " · " + Tr("Route"),
                        "Plan 1-16 local land points. Movement pauses away "
                        "from the player.",
                        "person", "Plan route", [&, npc] {
                          ui.resident_route_npc = npc;
                          ui.resident_route_points.clear();
                          ui.road_status.clear();
                          ui.road_edit = false;
                          ui.government = false;
                          ui.cartography = true;
                          ui.map_layer_override = 0;
                          ui.map_center = GetCitizen(save, npc)->position;
                          ui.map_range = 900;
                        }});
        rows.back().id = "resident-route:" + std::to_string(npc);
      }
    }
  } else if (ui.gov_tab == 1) {
    deposit_all = [&] {
      if (!HasControlled(save) || !OwnsCity(save, city) ||
          CityAt(save, save.player) != city) {
        act({false, "Visit your town before unloading cargo"});
        return;
      }
      for (int g = 0; g < kGoodTypes; ++g) {
        if (save.stocks[city][g] > 1000000 - GoodCount(save.inventory, g)) {
          act({false, "Warehouse full"});
          return;
        }
      }
      for (int g = 0; g < kGoodTypes; ++g) {
        int amount = GoodCount(save.inventory, g);
        if (amount > 0) {
          TransferGoods(save, city, g, amount, true);
        }
      }
      act({true, "All resource cargo deposited"});
    };
    for (int g = 0; g < kGoodTypes; ++g) {
      if (!MatchesSearch(GoodName(g), ui.warehouse_search)) {
        continue;
      }
      rows.push_back({GoodName(g), "", "good_" + std::to_string(g), "Deposit",
                      owned ? std::function<void()>([&, g] {
                        act(TransferGoods(save, city, g, ui.gov_amount, true));
                      })
                            : std::function<void()>{},
                      "Withdraw",
                      owned ? std::function<void()>([&, g] {
                        act(TransferGoods(save, city, g, ui.gov_amount, false));
                      })
                            : std::function<void()>{}});
      rows.back().id = "warehouse-good:" + std::to_string(g);
      rows.back().material = g;
    }
    std::set<std::string> products;
    for (const auto& [id, count] : save.city_products[city]) {
      if (count > 0) {
        products.insert(id.starts_with("exhibit:") ? id.substr(8)
                        : id.starts_with("issue:") ? id.substr(6)
                                                   : id);
      }
    }
    if (const auto* c = GetCitizen(save, save.controlled_npc)) {
      for (const auto& [id, count] : c->weapons) {
        if (count > 0) {
          products.insert("weapon:" + id);
        }
      }
      for (const auto& [id, count] : c->clothes) {
        if (count > 0) {
          products.insert("outfit:" + id);
        }
      }
      for (const auto& r : Recipes()) {
        if (r.result.starts_with("weapon:") ||
            r.result.starts_with("outfit:") || r.result == "steel") {
          continue;
        }
        int index = static_cast<int>(&r - Recipes().data());
        if (Equipped(save, index)) {
          products.insert(r.result);
        }
      }
      if (save.inventory.potions) {
        products.insert("potion");
      }
      if (save.inventory.campfires) {
        products.insert("campfire");
      }
      if (save.inventory.ammo) {
        products.insert("ammo");
      }
      if (save.inventory.repairs) {
        products.insert("repair");
      }
    }
    for (const auto& id : products) {
      if (!MatchesSearch(ProductName(id), ui.warehouse_search)) {
        continue;
      }
      int stock = save.city_products[city].contains(id)
                      ? save.city_products[city].at(id)
                      : 0;
      if (ScrapGood(id) >= 0) {
        rows.push_back(
            {ProductName(id) + " · " + std::to_string(stock),
             "Recycle in Trade → Credit and exploration or ship by wagon.",
             ProductIcon(id)});
        rows.back().id = "warehouse-product:" + id;
        continue;
      }
      if (const auto* item = Specialty(id)) {
        const auto& store = save.city_products[city];
        const bool shown =
            store.contains("exhibit:" + id) && store.at("exhibit:" + id) > 0;
        const bool reserved =
            store.contains("issue:" + id) && store.at("issue:" + id) > 0;
        const bool can_issue = owned && save.strategy_mode;
        std::string use;
        if (can_issue) {
          const int population = CityPopulation(save, city);
          const int period = HouseholdPeriod(population);
          use = population
                    ? "\nHouseholds: " +
                          std::string(reserved ? "1 reserved" : "issue 1") +
                          " on turn " +
                          std::to_string(save.turn + period -
                                         save.turn % period) +
                          " if fed · +" +
                          std::to_string(HouseholdMorale(*item)) + " morale"
                    : "\nHouseholds: no residents";
        }
        rows.push_back(
            {item->name + " · " + RarityName(RecipeRarity(*item)),
             std::to_string(stock) + " for trade · " +
                 GetContent().towns[TownType(item->origin)].name +
                 (shown ? " · One on public display"
                        : " · Sell in Trade or reserve one for display.") +
                 use,
             RecipeIcon(*item), owned ? (shown ? "Take down" : "Exhibit") : "",
             [&, city, id, shown] {
               act(ExhibitSpecialty(save, city, id, !shown));
             },
             can_issue ? (reserved ? "Cancel issue" : "Issue one") : "",
             [&, city, id, reserved] {
               act(ReserveHouseholdPiece(save, city, id, !reserved));
             }});
        rows.back().detail_lines = can_issue ? 3 : 2;
        rows.back().id = "warehouse-product:" + id;
        continue;
      }
      rows.push_back(
          {ProductName(id),
           "Warehouse copies " + std::to_string(stock) +
               " · equipped copies must be unequipped before depositing",
           ProductIcon(id), "Deposit",
           [&, id] { act(TransferProduct(save, city, id, true)); }, "Withdraw",
           [&, id] { act(TransferProduct(save, city, id, false)); }});
      rows.back().id = "warehouse-product:" + id;
    }
    std::stable_partition(rows.begin(), rows.end(), [](const auto& row) {
      return row.id.starts_with("warehouse-product:specialty:");
    });
    if (rows.empty() && !ui.warehouse_search.empty()) {
      rows.push_back({"No matching items",
                      "Clear the search to show all goods and equipment."});
    }
  } else if (ui.gov_tab == 2 && !owned) {
    const auto craft = InspectLocalCraft(save, city);
    if (craft.recipe) {
      rows.push_back(WorkshopReport(save, craft));
      for (int good = 0; good < kGoodTypes; ++good) {
        const auto cost = craft.recipe->cost[good];
        if (cost) {
          rows.push_back({GoodName(good),
                          std::to_string(save.stocks[city][good]) +
                              " stored · " + std::to_string(cost) +
                              (craft.job ? " reserved" : " per piece"),
                          "good_" + std::to_string(good)});
        }
      }
    }
  } else if (ui.gov_tab == 2) {
    std::vector<const Facility*> workshops;
    for (const auto& f : save.facilities) {
      if (owned && f.city == city && !f.mothballed &&
          (f.kind == "workbench" || f.kind == "forge" || f.kind == "tailor" ||
           f.kind == "shipyard" || f.kind == "alchemy" || f.kind == "school" ||
           f.kind == "press")) {
        workshops.push_back(&f);
      }
    }
    auto selected_workshop =
        std::find_if(workshops.begin(), workshops.end(),
                     [&](const auto* f) { return f->id == ui.gov_facility; });
    if (selected_workshop == workshops.end()) {
      ui.gov_facility = 0;
    }
    std::string label =
        selected_workshop == workshops.end()
            ? "Automatic workshop"
            : Tr(BuildingPlan((*selected_workshop)->kind)->name) + " #" +
                  std::to_string((*selected_workshop)->id) + " · " +
                  Settlements()[(*selected_workshop)->city].name;
    rows.push_back({label,
                    Tr("Input and output") + ": " + Settlements()[city].name +
                        " · " + Tr("8 slots per workshop"),
                    "book", "Change", [&, workshops] {
                      auto it = std::find_if(workshops.begin(), workshops.end(),
                                             [&](const auto* f) {
                                               return f->id == ui.gov_facility;
                                             });
                      ui.gov_facility =
                          it == workshops.end()
                              ? (workshops.empty() ? 0 : workshops.front()->id)
                          : ++it == workshops.end() ? 0
                                                    : (*it)->id;
                      ui.gov_page = 0;
                    }});
    rows.back().id = "workshop-selector";
    if (selected_workshop != workshops.end()) {
      const auto& site = **selected_workshop;
      const auto id = site.id;
      const int npc = save.controlled_npc;
      if (const auto* c = GetCitizen(save, npc)) {
        const bool learning = c->lessons && c->workplace == id;
        const auto& subject = learning ? c->studying : site.kind;
        const auto level = Proficiency(*c, subject);
        std::string detail =
            learning
                ? Tr("Training") + " · " + Tr("Turns left") + ": " +
                      std::to_string(c->lessons)
                : Tr("Approach the site, then study. Advanced lessons need a "
                     "local school or a senior tutor.");
        if (c->workplace == id && !learning) {
          detail = c->order.kind != "idle" ? "On another order or en route"
                   : Length(c->position - site.position) <= 112
                       ? "At the workshop"
                       : "Away from the workshop";
          detail = Tr(detail) + " · " +
                   Tr(level ? "Practice improves proficiency."
                            : "Study to qualify.");
        }
        if (learning && !level) {
          detail += " · " + Tr("Unlocks a look in Residents > Appearance");
        }
        rows.push_back(
            {ResidentName(save, npc) + " · " + Tr(Profession(subject)) + " " +
                 std::to_string(level),
             detail, "person", "Approach",
             [&, npc, id] { act(ReportToWork(world, save, npc, id)); },
             learning ? "End study" : "Study",
             [&, npc, id,
              course = learning && FieldCourse(c->studying)
                           ? c->studying
                           : ""] { act(Study(save, npc, id, course)); }});
        rows.back().id =
            "workplace:" + std::to_string(id) + ":" + std::to_string(npc);
        rows.back().category = "Training";
        ShowPractice(rows.back(), *c, subject);
        if (!learning) {
          for (std::string course :
               {"farming", "geology", "mining", "captain", "sailor", "docker",
                "navigator", "cartographer", "naturalist", "ship_doctor",
                "ship_carpenter", "climber", "reporter", "guide", "porter",
                "weather", "rescue"}) {
            if (!TeachesCourse(site.kind, course)) {
              continue;
            }
            rows.push_back(
                {Tr(Profession(course)) + " · " + Tr("Level") + " " +
                     std::to_string(Proficiency(*c, course)),
                 Tr(course == "farming"   ? "Gather planted berries: 16/20/24 "
                                            "per crop. Bushes regrow."
                    : course == "guide"   ? "Fix ropes on difficult pitches."
                    : course == "porter"  ? "Carry extra food and samples."
                    : course == "weather" ? "Find safe windows in storms."
                    : course == "rescue"  ? "Relieve stranded climbing parties."
                    : course == "reporter"
                        ? "Publish discoveries at a correspondence office."
                    : course == "climber" ? "Lead a roped ascent."
                    : course == "cartographer"
                        ? "Extend the range of a research brig."
                    : course == "naturalist"
                        ? "Study habitats aboard a floating laboratory."
                    : course == "ship_doctor"
                        ? "Protect a barque crew from shortages."
                    : course == "ship_carpenter"
                        ? "Repair a polar schooner at sea."
                    : course == "navigator"
                        ? "Chart routes as a survey captain."
                    : course == "docker" ? "Move cargo between depot and pier."
                    : course == "captain"
                        ? "Command freight and survey voyages."
                    : course == "sailor"  ? "Crew large vessels."
                    : course == "geology" ? "Survey and prospect for seams."
                                          : "Build shafts and haul ore.") +
                     " " + Tr("Requires") + ": " +
                     Tr(SkillName(CourseBranch(course))) + " · " +
                     Tr("Approach"),
                 course == "farming"   ? "good_2"
                 : course == "geology" ? "good_8"
                                       : "pickaxe",
                 "Study",
                 [&, npc, id, course] { act(Study(save, npc, id, course)); }});
            rows.back().id = "study:" + course + ":" + std::to_string(id) +
                             ":" + std::to_string(npc);
            ShowPractice(rows.back(), *c, course);
            rows.back().enabled = Proficiency(*c, course) < kMasterLevel;
          }
        }
      }
    }
    for (const auto& job : save.production) {
      if (ui.gov_facility ? job.facility != ui.gov_facility
                          : job.source != city) {
        continue;
      }
      uint64_t id = job.id;
      const Recipe* recipe = nullptr;
      for (const auto& r : Recipes()) {
        if (r.id == job.recipe) {
          recipe = &r;
        }
      }
      const auto progress = GetProductionProgress(save, job);
      std::string detail = Feedback(progress.state) + " · ";
      if (const int worker = WorkshopArtisan(save, job); worker >= 0) {
        detail += ResidentName(save, worker) + " · ";
      }
      if (progress.ahead > 0) {
        detail += Tr("Starts in") + ": " + Duration(progress.starts_in) + " · ";
      }
      detail += Tr("Time left") + ": " + Duration(progress.remaining) + " · " +
                std::to_string(static_cast<int>(progress.fraction * 100)) +
                "% · " + Tr("Workshop") + " #" + std::to_string(job.facility);
      rows.push_back(
          {recipe ? recipe->name : job.recipe,
           detail,
           recipe ? RecipeIcon(*recipe) : "book",
           "Cancel",
           [&, id] { act(CancelProduction(save, id)); },
           "Make next",
           [&, id] { act(PromoteProduction(save, id)); },
           true,
           "Production advances only when you end a turn. Planning and menus "
           "do not advance it. Inputs are reserved; output returns to city "
           "resources.",
           {},
           progress.fraction});
      rows.back().id = "job:" + std::to_string(job.id);
    }
    for (auto& row : rows) {
      if (row.id.starts_with("study:")) {
        row.category = "Training";
      } else if (row.id.starts_with("job:")) {
        row.category = "Work orders";
      }
    }
    const auto crew = PreviewTown(save, city, CivicPlan::kBalanced).crew;
    int matches = 0;
    std::vector<int> catalogue;
    for (int i = 0; i < static_cast<int>(Recipes().size()); ++i) {
      const auto& origin = Recipes()[i].origin;
      if (!origin.empty() && TownType(origin) == Settlements()[city].type) {
        catalogue.insert(catalogue.begin(), i);
      } else if (origin.empty()) {
        catalogue.push_back(i);
      }
    }
    for (int i : catalogue) {
      const auto& recipe = Recipes()[i];
      if (selected_workshop != workshops.end() &&
          RecipeFacility(recipe) != (*selected_workshop)->kind) {
        continue;
      }
      if (lowercase(recipe.name).find(lowercase(ui.production_search)) ==
          std::string::npos) {
        continue;
      }
      const auto status = CheckProduction(save, i, city, ui.gov_facility);
      const bool ready = status.missing.empty();
      if (ui.ready_recipes_only && !ready) {
        continue;
      }
      ++matches;
      const auto duration = Duration(CraftDelay(recipe));
      const auto title =
          recipe.origin.empty()
              ? recipe.name
              : Tr(recipe.name) + " · " + Tr(RarityName(RecipeRarity(recipe)));
      rows.push_back(
          {title,
           recipe.effect,
           RecipeIcon(recipe),
           "Queue",
           [&, i] { act(QueueProduction(save, i, city, ui.gov_facility)); },
           "",
           {},
           ready,
           duration,
           status.requirements});
      rows.back().id = "recipe:" + recipe.id;
      auto& requirements = rows.back().requirements;
      std::stable_partition(
          requirements.begin(), requirements.end(),
          [](const auto& requirement) { return !requirement.met; });
      rows.back().blocks_harvest =
          ready && save.strategy_mode && ActiveSettings().economy_hints &&
          crew.size() == 1 && crew.front() == status.artisan;
      const auto kind = RecipeFacility(recipe);
      rows.back().category = kind;
      for (const auto& definition : FacilityTypes()) {
        if (definition.id == kind) {
          rows.back().category = definition.name;
          break;
        }
      }
    }
    if (!matches) {
      rows.push_back({"No matching items",
                      "Try another name, workshop or availability filter."});
      rows.back().category = "Production";
      rows.back().id = "no-recipes";
    }
  } else if (ui.gov_tab == 3 || ui.gov_tab == 4) {
    bool trade = ui.gov_tab == 4;
    auto reward_label = [](const std::string& reward) {
      if (reward.starts_with("recipe:")) {
        for (const auto& r : Recipes()) {
          if (r.id == reward.substr(7)) {
            return "Recipe: " + r.name;
          }
        }
      }
      if (reward.starts_with("technology:")) {
        return std::string(TechnologyName(reward.substr(11)));
      }
      return reward == "housing" ? std::string("One housing place")
             : reward == "care"  ? std::string("Town medical supplies")
                                 : std::string("Town trust");
    };
    const std::vector<std::string> filters = {"Open", "Available", "Accepted",
                                              "Closed"};
    ui.board_filter = std::clamp(ui.board_filter, 0, 3);
    const std::vector<std::string> sorts = {"Created", "Distance", "Reward"};
    ui.board_sort = std::clamp(ui.board_sort, 0, 2);
    const float cell = (span - 16) / 3;
    if (!newspaper || article == kOrders) {
      if (button({left, body.y, cell, 33},
                 Tr("Status") + ": " + Tr(filters[ui.board_filter]), true,
                 false, "board-filter")) {
        ui.board_filter = (ui.board_filter + 1) % 4;
        ui.gov_page = 0;
      }
      if (button({left + cell + 8, body.y, cell, 33},
                 Tr("Sort") + ": " + Tr(sorts[ui.board_sort]), true, false,
                 "board-sort")) {
        ui.board_sort = (ui.board_sort + 1) % 3;
        ui.gov_page = 0;
      }
      if (button({end - cell, body.y, cell, 33},
                 ui.town_hall || ui.board_local ? "This town" : "All towns",
                 !ui.town_hall, false, "board-scope")) {
        ui.board_local = !ui.board_local;
        ui.gov_page = 0;
      }
      body.y += 44;
      body.height -= 44;
    }
    auto offer_open = [&](const std::string& id, const std::string& title,
                          const std::string& summary, const std::string& icon) {
      const bool open = ui.expanded_offer == id;
      NationRow heading{title, summary, icon, open ? "Collapse" : "Expand",
                        [&ui, id, open] {
                          ui.expanded_offer = open ? "" : id;
                          ui.offer_anchor = id;
                          ui.state_search_focus = false;
                        }};
      heading.id = id;
      heading.headline = true;
      heading.offer = true;
      rows.push_back(std::move(heading));
      return open;
    };
    std::vector<NationRow> collapsed;
    if (newspaper) {
      const auto news = ExchangeHeadlines(save, city);
      auto add_heading = [&](int index, const std::string& title,
                             const std::string& detail,
                             const std::string& icon) {
        const bool expanded = article == index;
        NationRow heading{title, detail, icon, expanded ? "Collapse" : "Expand",
                          [&, index, expanded] {
                            ui.news_article = expanded ? -1 : index;
                            ui.expanded_offer.clear();
                            ui.state_search_focus = false;
                            ui.gov_page = 0;
                          }};
        heading.headline = true;
        heading.detail_lines = 4;
        heading.id =
            "trade:" + std::to_string(city) + ":" + std::to_string(index);
        (expanded ? rows : collapsed).push_back(std::move(heading));
      };
      constexpr std::array icons{"book", "coins", "pickaxe", "chest", "coins"};
      auto add_desk = [&](Desk desk) {
        const int index = static_cast<int>(desk);
        const auto& item = news[index];
        add_heading(
            index,
            desk == Desk::kTender ? "Tender · " + item.title : item.title,
            item.detail, icons[index]);
      };
      add_desk(Desk::kTender);
      add_heading(kRegional, "Regional goods",
                  "Road market · Food, materials and local specialties",
                  "chest");
      const auto orders = FindCityTasks(
          save, true, (ui.town_hall || ui.board_local) ? city : -1,
          CityTaskFilter::kOpen, "", CityTaskSort::kCreated);
      add_heading(
          kOrders,
          Tr("Supply orders") + " · " + Tr("Available") + ": " +
              std::to_string(orders.size()) + " · " +
              Tr(ui.town_hall || ui.board_local ? "This town" : "All towns"),
          "Accept, locate and deliver orders · Filter by status, "
          "distance or reward",
          "book");
      add_desk(Desk::kTrade);
      add_desk(Desk::kAccounts);
      add_desk(Desk::kWorks);
      add_desk(Desk::kCredit);
      if (article >= 0 && article < kRegional) {
        for (const auto& line : ExchangeReport(save, city)) {
          if (static_cast<int>(line.desk) != article) {
            continue;
          }
          NationRow row{line.title, line.detail, icons[article]};
          std::string action_id = line.action;
          if (line.action.starts_with("import") ||
              line.action == "withdraw-import") {
            const bool pending = line.action == "withdraw-import";
            if (pending) {
              action_id =
                  "import" +
                  std::to_string(save.exchange.accounts[city].import_request);
            }
            const auto summary = (pending ? "Requested · " : "") +
                                 line.detail.substr(0, line.detail.find('\n'));
            if (!offer_open(
                    "offer:port:" + std::to_string(city) + ":" + action_id,
                    line.title, summary, icons[article])) {
              continue;
            }
            row.title = "Port order · " +
                        std::string(pending ? "Request filed" : "Terms");
          }
          if (!line.first.empty()) {
            row.first = line.first;
            row.primary = [&, city, key = line.action] {
              act(ExchangeOrder(save, city, key));
            };
          }
          if (!line.second.empty()) {
            row.second = line.second;
            row.secondary = [&, city, key = line.alternative] {
              act(ExchangeOrder(save, city, key));
            };
          }
          const auto& field = save.exchange.accounts[city].deposit;
          const int claim = line.claim;
          if (claim >= 0 && claim < 3 && field.sites[claim].serviced >= 0) {
            action_id = "claim:" + std::to_string(claim);
            const auto& site = field.sites[claim];
            row.second = "Locate";
            row.secondary = [&, point = Vec{site.x, site.y}] {
              if (Length(save.player - point) > 1800) {
                act({false, "Select a resident near the mine first"});
                return;
              }
              ui.strategy_camera = point;
              ui.government = false;
              ClearUiFocus();
            };
          }
          rows.push_back(std::move(row));
          rows.back().detail_lines = 10;
          rows.back().id = "exchange:" + std::to_string(city) + ":" + action_id;
        }
      }
    }
    if (regional || (!newspaper && trade && owned && ui.board_filter < 2)) {
      std::vector<int> markets;
      for (int other : cities) {
        if (!OwnsCity(save, other) && FreightCityAccess(save, other)) {
          markets.push_back(other);
        }
      }
      if (markets.empty()) {
        rows.push_back({"Regional goods",
                        "Discover a friendly foreign town and build a road to "
                        "trade workshop specialties.",
                        "town"});
      } else {
        const int market = markets[ui.specialty_market % markets.size()];
        const std::string prefix =
            "specialty:" + std::to_string(city) + ":" + std::to_string(market);
        rows.push_back(
            {"Regional goods · " + Settlements()[market].name,
             "Trading and a built road required. Staple buyers pay freight "
             "on dispatch. "
             "State funds cover imports; sales pay your town on arrival.",
             "town", "Next market", [&] {
               ++ui.specialty_market;
               ui.gov_page = 0;
             }});
        rows.back().id = prefix;
        rows.back().detail_lines = 3;
        if (regional) {
          int matches = 0;
          for (bool buying : {true, false}) {
            for (const auto& lot : RoadMarket(save, buying ? market : city,
                                              buying ? city : market)) {
              const std::string label = lot.product.empty()
                                            ? GoodName(lot.good)
                                            : ProductName(lot.product);
              if (!MatchesSearch(label, ui.regional_search)) {
                continue;
              }
              ++matches;
              const std::string id = prefix + (buying ? ":in:" : ":out:") +
                                     std::to_string(lot.good);
              const auto price =
                  std::to_string(lot.payment + (buying ? lot.freight : 0));
              const std::string title = std::string(buying ? "Buy " : "Sell ") +
                                        std::to_string(lot.quantity) + " " +
                                        label;
              if (!offer_open("offer:" + id, title,
                              price + " coins · " + Settlements()[market].name,
                              "good_" + std::to_string(lot.good))) {
                continue;
              }
              rows.push_back({"Road quote · " + Settlements()[lot.from].name +
                                  " to " + Settlements()[lot.to].name,
                              "Uncovered need: " + std::to_string(lot.need) +
                                  " after " + std::to_string(lot.inbound) +
                                  " inbound\nSeller receives " +
                                  std::to_string(lot.payment) +
                                  " coins on delivery\nBuyer pays " +
                                  std::to_string(lot.freight) +
                                  " road fee now\nTotal cost: " +
                                  std::to_string(lot.payment + lot.freight) +
                                  " coins",
                              "coins", (buying ? "Buy " : "Sell ") + price,
                              [&, lot] { act(TradeLot(save, lot)); }});
              rows.back().detail_lines = 8;
              rows.back().id = id;
            }
          }
          if (!matches && ui.regional_search.empty()) {
            rows.push_back(
                {"No staple or scrap lots",
                 MerchantRouteOpen(save, city, market)
                     ? "No matching surplus and funded shortage at current "
                       "prices. Inbound supplies count toward demand."
                     : "No open road. Connect and explore the route before "
                       "trading.",
                 "town"});
          }
        }
        for (const auto& item : Recipes()) {
          if (item.origin.empty() ||
              !MatchesSearch(item.name,
                             regional ? ui.regional_search : ui.board_search)) {
            continue;
          }
          const auto product = item.result;
          const int ask = SpecialtyPrice(save, market, product, true);
          const int bid = SpecialtyPrice(save, market, product, false);
          const auto& store = save.city_products[city];
          const int copies = store.contains(product) ? store.at(product) : 0;
          if (!ask && !copies) {
            continue;
          }
          if (!offer_open("offer:" + prefix + ":" + product,
                          item.name + " · " + RarityName(RecipeRarity(item)),
                          Settlements()[market].name + " · " +
                              (ask ? "Buy for " + std::to_string(ask)
                                   : "Not for sale") +
                              (bid ? " · Sell for " + std::to_string(bid)
                                   : " · No buyer"),
                          RecipeIcon(item))) {
            continue;
          }
          rows.push_back(
              {"Trade terms · " + item.name,
               "Origin: " + GetContent().towns[TownType(item.origin)].name +
                   "\nLocal stock: " + std::to_string(copies) +
                   "\nDelivery: one piece per wagon\n" + item.effect,
               RecipeIcon(item), ask ? "Buy " + std::to_string(ask) : "",
               ask ? std::function<void()>([&, city, market, product] {
                 act(TradeSpecialty(save, city, market, product, true));
               })
                   : std::function<void()>{},
               bid && copies ? "Sell " + std::to_string(bid) : "",
               bid && copies
                   ? std::function<void()>([&, city, market, product] {
                       act(TradeSpecialty(save, city, market, product, false));
                     })
                   : std::function<void()>{}});
          rows.back().id = prefix + ":" + product;
          rows.back().detail_lines = 8;
        }
      }
    }
    if (!newspaper || article == kOrders) {
      if (!trade && OwnsCity(save, city)) {
        const std::vector<std::string> commission_products = {
            "weapon:wood_sword", "outfit:traveler", "axe", "potion", "repair"};
        const std::string product =
            commission_products[ui.commission_product %
                                commission_products.size()];
        rows.push_back(
            {"Equipment project: " + ProductName(product),
             "Post one permanent project per type and town. Deliver two spare "
             "warehouse copies; they are consumed for town trust, without "
             "coins.",
             "book", "Change item",
             [&] { ui.commission_product = (ui.commission_product + 1) % 5; },
             "Post project",
             [&, product] { act(CommissionEquipment(save, city, product)); }});
        rows.back().id = "commission:" + product;
        rows.back().detail_lines = 3;
      }
      const auto tasks = FindCityTasks(
          save, trade, (ui.town_hall || ui.board_local) ? city : -1,
          static_cast<CityTaskFilter>(ui.board_filter), ui.board_search,
          static_cast<CityTaskSort>(ui.board_sort));
      for (uint64_t task_id : tasks) {
        const auto it =
            std::find_if(save.city_tasks.begin(), save.city_tasks.end(),
                         [&](const auto& task) { return task.id == task_id; });
        const auto& task = *it;
        uint64_t id = task.id;
        const std::string goods =
            std::to_string(task.quantity) + " " +
            Tr(task.product.empty() ? std::string(GoodName(task.good))
                                    : ProductName(task.product));
        const std::string status = Tr(task.completed  ? "Closed"
                                      : task.accepted ? "Accepted"
                                                      : "Available");
        if (trade &&
            !offer_open(
                "supply:" + std::to_string(id),
                Settlements()[task.city].name + " · " + goods,
                status + " · " + Tr("Coins") + ": " +
                    std::to_string(task.price) +
                    (!task.completed && task.expires > 0
                         ? (task.expires <= save.game_time
                                ? " · " + Tr("Expired")
                                : " · " + Tr("Time left") + ": " +
                                      Duration(task.expires - save.game_time))
                         : ""),
                "book")) {
          continue;
        }
        std::string detail = trade ? Tr("Requested") + ": " + goods + "\n" +
                                         Tr("Payment") + " · " + Tr("Coins") +
                                         ": " + std::to_string(task.price)
                                   : goods + " · " + Tr("Reward") + ": " +
                                         Tr(reward_label(task.reward));
        if (task.kind == "survey") {
          detail =
              "Discover two new towns after accepting · Reward: Civic charter";
        }
        if (task.kind.starts_with("legacy:")) {
          detail += " · migrated objective";
        }
        detail += std::string(trade ? "\n" : " · ") + Tr("Distance") + ": " +
                  std::to_string(static_cast<int>(
                      Length(Settlements()[task.city].pos - save.player)));
        if (!task.completed && task.expires > 0) {
          detail += trade ? "\n" : " · ";
          detail += task.expires <= save.game_time
                        ? Tr("Expired; refund pending")
                        : Tr(task.accepted ? "Deliver in" : "Offer ends in") +
                              ": " + Duration(task.expires - save.game_time);
        } else if (!task.completed) {
          detail += std::string(trade ? "\n" : " · ") + Tr("No deadline");
        }
        std::string objective = task.kind == "equipment" ? "Equipment project"
                                : task.kind == "survey"  ? "Town survey"
                                : trade ? "Supply order"
                                        : "Town supply project";
        rows.push_back(
            {trade ? Tr("Supply terms") + " · " + Settlements()[task.city].name
                   : Settlements()[task.city].name + " · " + Tr(objective) +
                         " · " + status,
             detail, "book",
             task.completed  ? ""
             : task.accepted ? "Deliver"
                             : "Accept",
             task.completed
                 ? std::function<void()>{}
                 : std::function<void()>([&, id, accepted = task.accepted] {
                     act(accepted ? FinishCityTask(save, id)
                                  : AcceptCityTask(save, id));
                   }),
             task.accepted && !task.completed ? "Abandon" : "",
             task.accepted && !task.completed ? std::function<void()>([&, id] {
               act(CancelCityTask(save, id));
             })
                                              : std::function<void()>{}});
        rows.back().id = "board-task:" + std::to_string(id);
        rows.back().detail_lines = trade ? 8 : 3;
        if (!task.completed) {
          rows.push_back(
              {Tr("Delivery location") + " · " + Settlements()[task.city].name,
               trade ? "Mark the buyer's town on your map."
                     : "Adds or updates one surface journal marker. "
                       "Survey discoveries are not revealed by this marker.",
               "book", "Mark on map", [&, id, target_city = task.city] {
                 auto result = MarkCityTask(save, id);
                 act(result);
                 if (result.ok) {
                   ui.government = false;
                   ui.cartography = true;
                   ui.map_layer_override = 0;
                   ui.map_center = Settlements()[target_city].pos + Vec{55, 55};
                   ui.map_range = 900;
                   ui.pending_notice = result.message;
                 }
               }});
          rows.back().id = "mark-task:" + std::to_string(id);
        }
      }
      if (tasks.empty() && (rows.empty() || article == kOrders)) {
        rows.push_back(
            {"No matching tasks",
             "Boards refresh from actual stock deficits. Accepted "
             "tasks and incoming deliveries reserve the same need."});
      }
    }
    for (auto& heading : collapsed) {
      rows.push_back(std::move(heading));
    }
  } else if (ui.gov_tab == 5) {
    if (owned && save.strategy_mode &&
        city < static_cast<int>(save.cabinets.size())) {
      const auto& office = save.cabinets[city];
      const auto recommendation = GovernorChoice(save, city);
      const bool pending = office.plan == CivicPlan::kReview;
      const auto choice = pending ? recommendation : office.plan;
      const auto plan = PreviewTown(save, city, choice);
      const auto& stock = save.stocks[city];
      const auto food = stock[2] + stock[4];
      const auto prefix = "town-plan:" + std::to_string(city) + ":";
      const auto speaker = office.governor >= 0
                               ? ResidentName(save, office.governor)
                               : Tr("Town clerk");
      auto forecast =
          choice == CivicPlan::kHold
              ? Tr("Continue current orders only. No extra municipal "
                   "production or sales.")
              : Tr(plan.priority) + "  ·  " + Tr("Free crew") + ": " +
                    std::to_string(plan.available) + "\n" + Tr("Cost") + ": " +
                    std::to_string(plan.overhead +
                                   (plan.build_sawmill ? 20 : 0)) +
                    " · " + Tr("Expected sales") + ": " +
                    std::to_string(plan.proceeds);
      if (ActiveSettings().economy_hints) {
        const auto tip = WorkforceHint(save, ForecastMeals(save, city));
        if (!tip.empty()) {
          forecast += "\n" + speaker + ": " + tip;
        }
      }
      if (const int due = MaintenanceDue(save, city)) {
        forecast +=
            "\n" + Tr("Mandatory upkeep") + ": " + std::to_string(due) +
            (save.treasury[city] < due ? " · " + Tr("Shortfall risks -5 morale")
                                       : "");
      }
      rows.push_back(
          {speaker + " · " + Tr("Turn") + " " + std::to_string(save.turn + 1) +
               " · " + Tr(pending ? "Proposal" : "Decision") + ": " +
               Tr(PlanName(choice)),
           forecast, "town", pending ? "Approve" : "Reopen",
           [&, city, pending, recommendation] {
             act(DecideTown(save, city,
                            pending ? recommendation : CivicPlan::kReview));
           },
           "Keep orders",
           [&, city] { act(DecideTown(save, city, CivicPlan::kHold)); }});
      rows.back().detail_lines = 4;
      rows.back().id = prefix + "decision";
      topic("Turn plan",
            plan.unfed ? "Food shortage"
            : pending  ? "Awaiting decision"
                       : PlanName(choice),
            pending || plan.unfed)
          .entries.push_back(0);
      if (choice > CivicPlan::kHold) {
        auto change = [](int before, int after) {
          return std::to_string(before) + " → " + std::to_string(after);
        };
        rows.back().forecast = {
            change(food, plan.stock[2] + plan.stock[4]),
            change(stock[0], plan.stock[0] - (plan.export_good == 0 ? 2 : 0)),
            change(stock[3], plan.stock[3] - (plan.export_good == 3 ? 2 : 0))};
        std::string crew;
        for (int id : plan.crew) {
          if (!crew.empty()) {
            crew += ", ";
          }
          crew += ResidentName(save, id);
        }
        std::string shift =
            plan.harvest
                ? Tr("Food") + " +" + std::to_string(plan.harvest) + " · "
                : "";
        if (plan.material >= 0) {
          shift += Tr(GoodName(plan.material)) + " · ";
        }
        rows.push_back(
            {shift + Tr("Free crew") + ": " + std::to_string(plan.available),
             (crew.empty() ? Tr("No free local crew") : crew) + " · " +
                 Tr("Resting") + ": " +
                 (office.rules.rest < 0
                      ? Tr("none")
                      : ResidentName(save, office.rules.rest)),
             "person", "Rest one",
             [&, city] {
               auto rules = save.cabinets[city].rules;
               bool next = rules.rest < 0;
               for (const auto& c : save.citizens) {
                 if (next && c.state == "active" && c.city == city &&
                     c.job != "guard" && c.order.kind == "idle") {
                   rules.rest = c.npc;
                   act(SetDirectives(save, city, rules));
                   return;
                 }
                 if (c.npc == rules.rest) {
                   next = true;
                 }
               }
               rules.rest = -1;
               act(SetDirectives(save, city, rules));
             },
             "All available",
             [&, city] {
               auto rules = save.cabinets[city].rules;
               rules.rest = -1;
               act(SetDirectives(save, city, rules));
             }});
        rows.back().detail_lines = 4;
        rows.back().id = prefix + "crew";
        topic("Workforce",
              Tr("Free crew") + ": " + std::to_string(plan.available),
              !plan.available)
            .entries.push_back(rows.size() - 1);
        const auto net = plan.proceeds - plan.overhead -
                         (plan.build_sawmill ? 20 : 0) + plan.repairs;
        const int wood =
            plan.stock[0] - stock[0] - (plan.export_good == 0 ? 2 : 0);
        const int reeds =
            plan.stock[3] - stock[3] - (plan.export_good == 3 ? 2 : 0);
        auto delta = [](int n) {
          return (n > 0 ? "+" : "") + std::to_string(n);
        };
        rows.push_back(
            {"Compared with waiting · " + delta(wood) + " wood · " +
                 delta(reeds) + " reeds · " + delta(plan.harvest) + " food · " +
                 delta(net) + " town coins",
             ProjectSummary(save, plan.order) +
                 (plan.repairs
                      ? " Local repairs: " + std::to_string(plan.repairs * 2) +
                            " spare workers use " +
                            std::to_string(plan.repairs * 2) + " wood and " +
                            std::to_string(plan.repairs) +
                            " reeds; upkeep falls by " +
                            std::to_string(plan.repairs) + "."
                      : ""),
             "town"});
        rows.back().detail_lines = 4;
        topic("Project & net changes", plan.order.supplier >= 0 ||
                                               !plan.order.recipe.empty() ||
                                               !plan.order.building.empty()
                                           ? "New project"
                                           : "")
            .entries.push_back(rows.size() - 1);
      }
      std::string conditions = ClimateSummary(save, city);
      if (save.turn || save.turn_steps) {
        conditions += ". Last turn: " + DaySummary(office.day);
        if (office.maintenance) {
          conditions += " · Paid " + std::to_string(office.paid) + "/" +
                        std::to_string(office.maintenance);
        }
      }
      rows.push_back({"Local conditions · forecasts assume clear weather",
                      conditions, "town"});
      topic("Local conditions", conditions.substr(0, conditions.find(" · ")))
          .entries.push_back(rows.size() - 1);
      rows.back().detail_lines = 4;
      const auto next = [](CivicPlan plan) {
        return plan < CivicPlan::kBalanced || plan == CivicPlan::kIndustry
                   ? CivicPlan::kBalanced
                   : static_cast<CivicPlan>(static_cast<int>(plan) + 1);
      };
      const auto suggested = PreviewTown(save, city, recommendation);
      const std::string reason =
          !suggested.available
              ? "No free local workers. Existing jobs take precedence."
          : food < FoodDemand(plan.workers) * office.reserve
              ? "Below the food floor. New harvests arrive after this turn's "
                "meals."
          : suggested.build_sawmill ? "Spend 20 coins, 12 wood and 5 stone for "
                                      "up to 2 extra wood per cutting day. " +
                                          MillOutlook(save, city)
          : suggested.stock[0] > stock[0]
              ? "Cut timber for construction. Reed stocks will fall without "
                "deliveries."
          : suggested.stock[3] > stock[3]
              ? "Replenish reeds for local use. Less timber will be available "
                "for projects."
              : "Rebuild reserves first. Labor spent on food cannot also "
                "produce timber.";
      rows.push_back(
          {Tr(GovernorStyle(save, city)) + " · " + Tr("Recommendation") + ": " +
               Tr(PlanName(recommendation)),
           Tr(reason) + " " + Tr("Change plan applies this turn only."), "book",
           "Change plan",
           [&, city, next, choice] {
             act(DecideTown(save, city, next(choice)));
           },
           "Discuss",
           [&] {
             ui.council_open = true;
             ui.gov_page = 0;
             ui.gov_status.clear();
           }});
      rows.back().id = prefix + "change";
      topics.front().entries.push_back(rows.size() - 1);
      rows.back().detail_lines = 3;
      const int unresolved = PendingTown(save);
      rows.push_back(
          {unresolved < 0 ? "All towns decided" : "Awaiting decisions",
           "Bulk actions apply only to undecided towns.", "book",
           unresolved < 0 ? "End turn" : "Next town",
           [&, city, unresolved] {
             if (unresolved < 0) {
               RequestEndTurn(world, save, ui);
               return;
             }
             const int count = static_cast<int>(save.cabinets.size());
             for (int i = 1; i <= count; ++i) {
               const int other = (city + i) % count;
               if (OwnsCity(save, other) &&
                   save.cabinets[other].plan == CivicPlan::kReview &&
                   CityPopulation(save, other)) {
                 ui.gov_city = other;
                 ui.gov_page = 0;
                 ui.gov_status = other == city
                                     ? "This town still needs your decision"
                                     : "Review the next town";
                 return;
               }
             }
           },
           unresolved < 0 ? "" : "Approve all",
           unresolved < 0 ? std::function<void()>{}
                          : std::function<void()>([&] {
                              ApproveTowns(save, false);
                              ui.gov_status =
                                  "All remaining plans approved · review "
                                  "before ending the turn";
                            })});
      rows.back().id = prefix + (unresolved < 0 ? "resolve" : "pending");
      topic("All towns", rows.back().title).entries.push_back(rows.size() - 1);
      const size_t policy_start = rows.size();
      rows.push_back(
          {"Standing priority · " + PlanName(office.preference),
           "Municipal budget " + std::to_string(office.spending_limit) +
               " coins · Regional exports " +
               (office.allow_exports ? "allowed" : "blocked") +
               " · Sawmill costs 20 coins, 12 wood and 5 stone on investment "
               "turns.",
           "coins", "Priority",
           [&, city, next] {
             const auto& c = save.cabinets[city];
             act(SetTownPolicy(save, city, next(c.preference), c.spending_limit,
                               c.allow_exports));
           },
           "Budget",
           [&, city] {
             const auto& c = save.cabinets[city];
             act(SetTownPolicy(save, city, c.preference,
                               (c.spending_limit + 10) % 110, c.allow_exports));
           }});
      rows.back().id = prefix + "policy";
      rows.back().detail_lines = 3;
      const auto advice = MineralAdvice(save, city);
      if (!advice.empty()) {
        rows.push_back({"Governor · Workshop reserves", advice, "good_6"});
        rows.back().detail_lines = 8;
        rows.back().id = prefix + "mineral-advice";
      }
      rows.push_back(
          {"Regional market",
           "Surplus wood or reeds can be sold in pairs every fourth turn after "
           "expenses. Demand and funds vary.",
           "chest", office.allow_exports ? "Block sales" : "Allow sales",
           [&, city] {
             const auto& c = save.cabinets[city];
             act(SetTownPolicy(save, city, c.preference, c.spending_limit,
                               !c.allow_exports));
           },
           "Keep all",
           [&] {
             ApproveTowns(save, true);
             ui.gov_status = "Undecided towns will keep their orders";
           }});
      rows.back().id = prefix + "exports";
      rows.push_back(
          {"Investment and export limits",
           std::string("Sawmill: ") +
               (office.allow_mill ? "permitted" : "blocked") +
               " · Protected: " +
               (office.protected_good < 0 ? "none"
                                          : GoodName(office.protected_good)),
           "town", office.allow_mill ? "Block mill" : "Allow mill",
           [&, city] {
             const auto& c = save.cabinets[city];
             act(SetTownRestrictions(save, city, !c.allow_mill,
                                     c.protected_good));
           },
           "Protect",
           [&, city] {
             const auto& c = save.cabinets[city];
             act(SetTownRestrictions(save, city, c.allow_mill,
                                     c.protected_good < 0    ? 0
                                     : c.protected_good == 0 ? 3
                                                             : -1));
           }});
      rows.back().id = prefix + "limits";
      include_rows(topic("Town policy", PlanName(office.preference)),
                   policy_start);
      const size_t civic_start = rows.size();
      CivicRows(world, save, ui, city, rows);
      auto& targets = topic("Supply & construction");
      size_t i = civic_start;
      for (; i < rows.size() && rows[i].id != prefix + "delegate"; ++i) {
        targets.entries.push_back(i);
      }
      include_rows(topic("Governor", speaker), i);
    }
    const size_t council_start = rows.size();
    rows.push_back({OwnsCity(save, city) ? "Town council" : "Foreign affairs",
                    OwnsCity(save, city)
                        ? "Consult the governor or the state treasurer."
                        : "Hear the marshal or negotiate with the ruler.",
                    "town", "Council", [&] {
                      ui.council_open = true;
                      ui.gov_page = 0;
                      ui.gov_status.clear();
                    }});
    rows.back().id = "open-council:" + std::to_string(city);
    for (const auto& d : save.dispatches) {
      const auto id = d.id;
      rows.push_back({Settlements()[d.city].name + " · " + d.kind +
                          " · until turn " + std::to_string(d.expires),
                      DispatchTerms(save, d), "book",
                      d.kind == "road"    ? "Plan road"
                      : d.kind == "grant" ? "Grant " + std::to_string(d.price)
                                          : "Accept",
                      [&, id, road = d.kind == "road", town = d.city] {
                        const auto result = AnswerDispatch(save, id, "accept");
                        act(result);
                        if (road && result.ok) {
                          ui.government = false;
                          PlanCapitalRoad(save, ui, town);
                        }
                      },
                      "Decline",
                      [&, id] { act(AnswerDispatch(save, id, "decline")); }});
      rows.back().id = "mail:" + std::to_string(id);
      rows.back().detail_lines = 4;
      if (d.kind == "trade" && d.rounds < 2) {
        rows.push_back({"Request better terms",
                        "Ask for more coins before committing to this order.",
                        "coins", "Counter",
                        [&, id] { act(AnswerDispatch(save, id, "counter")); }});
        rows.back().id = "counter:" + std::to_string(id);
      }
    }
    include_rows(
        topic("Council", std::to_string(save.dispatches.size()) + " messages",
              !save.dispatches.empty()),
        council_start);
    if (owned && city < static_cast<int>(save.cabinets.size())) {
      const size_t mandate_start = rows.size();
      const auto& office = save.cabinets[city];
      rows.push_back(
          {"Governor · " + (office.governor >= 0
                                ? ResidentName(save, office.governor)
                                : std::string("Vacant")),
           "Repair allowance: " + std::to_string(office.allowance) +
               " coins for 12 turns · Food floor: " +
               std::to_string(office.reserve) +
               " turns. Repairs cost 10 coins and 3 wood for 8 morale.",
           "town", office.allowance ? "Revoke" : "Allow 30",
           [&, city] {
             const auto& c = save.cabinets[city];
             act(SetMandate(save, city, c.allowance ? 0 : 30, c.reserve));
           },
           "Food floor",
           [&, city] {
             const auto& c = save.cabinets[city];
             act(SetMandate(save, city, c.allowance, c.reserve % 6 + 1));
           }});
      rows.back().id = "mandate:" + std::to_string(city);
      if (office.memorial >= 0) {
        rows.push_back({ResidentName(save, office.memorial) + " Hall",
                        Tr("Town dedication") + " · " +
                            Biography(save, office.memorial, ActiveLanguage()),
                        "town"});
      }
      auto governor =
          std::find_if(topics.begin(), topics.end(),
                       [](const auto& t) { return t.title == "Governor"; });
      include_rows(governor == topics.end() ? topic("Governor") : *governor,
                   mandate_start);
    }
    const size_t report_start = rows.size();
    const auto natives = MakeNpcs();
    if (!owned) {
      const auto plan = PlanForeignEconomy(save, city, natives);
      const auto& office = save.cabinets[city];
      rows.push_back(
          {"Local conditions",
           ClimateSummary(save, city) +
               (save.turn ? ". Last turn: " + DaySummary(office.day) : ""),
           "town"});
      rows.back().detail_lines = 4;
      if (!office.objective.empty()) {
        rows.push_back(
            {"Ruler's priority · " + office.objective,
             "Review by turn " + std::to_string(office.horizon) + " · " +
                 (office.supplier < 0
                      ? "No supplier booked"
                      : "Last supplier: " +
                            Settlements()[office.supplier].name) +
                 " · Evaluates price, distance, trust and available stock.",
             "book"});
      }
      const auto craft = InspectLocalCraft(save, city);
      if (craft.recipe) {
        rows.push_back(WorkshopReport(save, craft));
      }
      const auto& stock = save.stocks[city];
      std::string detail = "Food " + std::to_string(stock[2] + stock[4]) +
                           " (" + std::to_string(FoodDemand(plan.workers)) +
                           " needed per turn) · Wood " +
                           std::to_string(stock[0]) + " · Reeds " +
                           std::to_string(stock[3]);
      if (plan.unfed) {
        detail += " · At risk of hunger: " + std::to_string(plan.unfed);
      } else if (plan.export_good >= 0) {
        detail += " · Planned export: 2 " +
                  std::string(GoodName(plan.export_good)) + " for " +
                  std::to_string(plan.proceeds) + " coins";
      }
      rows.push_back(
          {"Next turn · " + plan.priority, detail, "town", "Orders", [&] {
             ui.gov_tab = 4;
             ui.gov_page = 0;
             ui.board_local = true;
             ui.board_filter = 0;
             ui.board_search.clear();
           }});
      rows.back().id = "foreign-orders:" + std::to_string(city);
    }
    rows.push_back(
        {"State overview",
         "Owned towns " +
             std::to_string(
                 std::count(save.owners.begin(), save.owners.end(), 0)) +
             " · Active residents " + std::to_string(ActiveResidents(save)) +
             " · Regional market fund " + std::to_string(save.region_fund) +
             " · Pending shipments " +
             std::to_string(
                 save.shipments.size() +
                 std::count_if(
                     save.freight_carts.begin(), save.freight_carts.end(),
                     [](const auto& cart) { return cart.quantity > 0; })),
         "town"});
    auto reports = TownReports(save, natives);
    for (int known : cities) {
      const auto& town = Settlements()[known];
      const auto& type = GetContent().towns[town.type];
      auto report =
          std::find_if(reports.begin(), reports.end(),
                       [&](const auto& r) { return r.city == known; });
      int population = report == reports.end() ? 0 : report->residents;
      rows.push_back({town.name + " · " + type.name,
                      "Residents " + std::to_string(population) + " · rarity " +
                          std::to_string(type.rarity) + " · " +
                          TreatyName(save.relations[known].treaty) + " · " +
                          TechnologyName(type.technology),
                      "town"});
      rows.push_back({town.name + " · infrastructure",
                      TownInfrastructure(save, known) + " · trust " +
                          std::to_string(save.relations[known].opinion),
                      "town", "View", [&, known] {
                        ui.gov_city = known;
                        ui.gov_tab = 1;
                        ui.gov_page = 0;
                      }});
    }
    if (OwnsCity(save, city)) {
      rows.push_back(
          {"City budget / state treasury",
           "Keep 40 coins in the town reserve; transfers stay inside the "
           "state.",
           "coins", "To state 10",
           [&] { act(TransferBudget(save, city, false)); }, "To town 10",
           [&] { act(TransferBudget(save, city, true)); }});
    }
    for (int from : cities) {
      if (from == city || !OwnsCity(save, city)) {
        continue;
      }
      if (OwnsCity(save, from)) {
        rows.push_back(
            {"Transfer from " + Settlements()[from].name,
             "Selected material: " + std::string(GoodName(ui.gov_good)) +
                 " · batch " + std::to_string(ui.gov_amount) +
                 " · source needs a ready cart and a peaceful built road",
             "chest", "Send cart",
             [&, from] {
               act(ShipGoods(save, from, city, ui.gov_good, ui.gov_amount));
             },
             "Material",
             [&] { ui.gov_good = (ui.gov_good + 1) % kGoodTypes; }});
        std::vector<std::string> products;
        for (const auto& [item, count] : save.city_products[from]) {
          if (count > 0 && IsFreightProduct(item)) {
            products.push_back(item);
          }
        }
        std::sort(products.begin(), products.end());
        if (!products.empty()) {
          const std::string item =
              products[ui.freight_product % products.size()];
          rows.push_back(
              {"Product freight from " + Settlements()[from].name,
               ProductName(item) + " ×" + std::to_string(ui.gov_amount) +
                   " · requires a ready cart. Counted equipment stays "
                   "allocated in transit.",
               ProductIcon(item), "Send product",
               [&, from, item] {
                 act(DispatchProduct(save, from, city, item, ui.gov_amount));
               },
               "Next product", [&] { ++ui.freight_product; }});
          rows.back().id =
              "product-freight:" + std::to_string(from) + ":" + item;
          rows.back().detail_lines = 3;
        }
      } else {
        const auto& type = GetContent().towns[Settlements()[from].type];
        for (int good : type.goods) {
          if (good < 6) {
            continue;
          }
          rows.push_back(
              {"Order " + std::string(GoodName(good)) + " from " +
                   Settlements()[from].name,
               "Price " + std::to_string(MarketPrice(save, from, good, true)) +
                   " each · batch " +
                   std::to_string(std::min(ui.gov_amount, 10)) +
                   " · trust 20, specialist knowledge and a road",
               "good_" + std::to_string(good), "Order", [&, from, good] {
                 act(OrderRareGoods(save, from, city, good,
                                    std::min(ui.gov_amount, 10)));
               }});
        }
      }
    }
    include_rows(
        topic("Town reports", std::to_string(cities.size()) + " towns"),
        report_start);
    const size_t freight_start = rows.size();
    if (OwnsCity(save, city)) {
      rows.push_back({"Road freight cart",
                      "Construction branch · city wood 20, stone 5, leather 4 "
                      "· capacity 40 goods",
                      "chest", "Build cart",
                      [&] { act(BuildFreightCart(save, city)); }});
      rows.back().id = "build-freight:" + std::to_string(city);
    }
    for (const auto& cart : save.freight_carts) {
      if (cart.city != city && cart.to != city && cart.from != city) {
        continue;
      }
      const auto id = cart.id;
      rows.push_back(
          {"Cart " + std::to_string(id) +
               (cart.passenger >= 0 ? " · " + ResidentName(save, cart.passenger)
                : cart.quantity
                    ? " · " +
                          (cart.product.empty()
                               ? std::string(GoodName(cart.good))
                               : ProductName(cart.product)) +
                          " ×" + std::to_string(cart.quantity)
                    : " · ready in " + Settlements()[cart.city].name),
           (cart.quantity || cart.passenger >= 0
                ? Settlements()[cart.from].name + " to " +
                      Settlements()[cart.to].name + " · "
                : "") +
               (cart.payment
                    ? std::to_string(cart.payment) + " coins reserved · "
                    : "") +
               cart.status + " · " +
               std::to_string(static_cast<int>(cart.position.x)) + ", " +
               std::to_string(static_cast<int>(cart.position.y)),
           cart.product.empty()
               ? (cart.quantity ? "good_" + std::to_string(cart.good) : "chest")
               : ProductIcon(cart.product),
           cart.charter ? "" : "Return",
           !cart.charter && !cart.route.empty() && !cart.returning
               ? std::function<void()>(
                     [&, id] { act(ReturnFreight(save, id)); })
               : std::function<void()>{}});
      rows.back().id = "return-freight:" + std::to_string(id);
      rows.back().tooltip =
          "Cargo stays in this cart until it reaches a warehouse. Return "
          "carries remaining cargo back; it never refunds remotely.";
    }
    for (const auto& s : save.shipments) {
      rows.push_back({"Incoming: " + std::string(GoodName(s.good)) + " ×" +
                          std::to_string(s.quantity),
                      Settlements()[s.from].name + " → " +
                          Settlements()[s.to].name + " · " +
                          Duration(s.due - save.game_time),
                      "good_" + std::to_string(s.good)});
    }
    if (!OwnsCity(save, city) && save.relations[city].treaty == Treaty::kWar) {
      rows.push_back({"Claim hostile town hall",
                      "Guards remaining: " +
                          std::to_string(RemainingTownGuards(save, city)) +
                          ". Defeat both guards and reach the hall entrance. "
                          "No remote capture or loot.",
                      "town", "Capture",
                      [&, city] { act(CaptureTown(save, city)); }});
      rows.back().id = "capture-town:" + std::to_string(city);
    }
    include_rows(topic("Freight"), freight_start);
    const size_t road_start = rows.size();
    for (size_t index = 0; index < save.roads.size(); ++index) {
      const auto& road = save.roads[index];
      if (road.from != city && road.to != city) {
        continue;
      }
      const std::string key =
          std::to_string(road.from) + ":" + std::to_string(road.to);
      rows.push_back(
          {"Edit road points: " + Settlements()[road.from].name + " to " +
               Settlements()[road.to].name,
           "Move, insert or remove intermediate points. Pays full new "
           "construction cost, no refund. "
           "Active freight or a supported bridge occupant blocks replacement.",
           "town", "Edit route",
           [&, index, from = road.from, to = road.to, points = road.points] {
             ui.road_edit = true;
             ui.road_replacing = static_cast<int>(index);
             ui.road_from = from;
             ui.road_to = to;
             ui.road_points = points;
             ui.road_point_index = 1;
             ui.road_status.clear();
             ui.resident_route_npc = -1;
             ui.planting_good = -1;
             ui.government = false;
             ui.cartography = true;
             ui.map_layer_override = 0;
             ui.map_center = Settlements()[from].pos;
             ui.map_range = 2500;
           }});
      rows.back().id = "edit-road:" + key;
      rows.back().detail_lines = 3;
      const bool confirming = ui.remove_road_candidate == key;
      rows.push_back(
          {"Road: " + Settlements()[road.from].name + " to " +
               Settlements()[road.to].name,
           "No material refund. Active freight must finish or return. "
           "Connected facilities and deliveries lose access immediately.",
           "town", confirming ? "Confirm" : "Dismantle",
           [&, from = road.from, to = road.to, key, confirming] {
             if (confirming) {
               const auto target = std::find_if(
                   save.roads.begin(), save.roads.end(),
                   [&](const auto& current) {
                     return current.from == from && current.to == to;
                   });
               if (target == save.roads.end()) {
                 act({false, "This road is no longer present"});
               } else {
                 act(RemoveRoad(
                     save, static_cast<size_t>(target - save.roads.begin())));
               }
               ui.remove_road_candidate.clear();
             } else {
               ui.remove_road_candidate = key;
             }
           },
           confirming ? "Keep road" : "",
           confirming ? std::function<void()>(
                            [&] { ui.remove_road_candidate.clear(); })
                      : std::function<void()>{}});
      rows.back().id =
          (confirming ? "confirm-remove-road:" : "remove-road:") + key;
    }
    if (OwnsCity(save, city)) {
      rows.push_back({"Eastern gate",
                      "Build open: city wood 8, stone 3. One gate per town; "
                      "fixed ring position.",
                      "town", "Build gate",
                      [&] { act(BuildGate(save, city)); }});
      rows.back().id = "build-gate:" + std::to_string(city);
      rows.back().detail_lines = 3;
    }
    for (const auto& wall : save.walls) {
      if (wall.city != city || !OwnsCity(save, city)) {
        continue;
      }
      const std::string key = std::to_string(city) + ":" +
                              std::to_string(wall.a.x) + ":" +
                              std::to_string(wall.a.y);
      if (wall.gate) {
        rows.push_back(
            {wall.open ? "Gate open" : "Gate closed",
             "Closing checks residents and carts in the opening. Broken gates "
             "must be repaired.",
             "town", wall.open ? "Close gate" : "Open gate",
             [&, a = wall.a, open = wall.open] {
               auto it = std::find_if(save.walls.begin(), save.walls.end(),
                                      [&](const auto& current) {
                                        return current.city == city &&
                                               current.gate &&
                                               Length(current.a - a) < .01f;
                                      });
               act(it == save.walls.end()
                       ? Action{false, "Gate no longer present"}
                       : SetGateOpen(save, it - save.walls.begin(), !open));
             }});
        rows.back().id =
            "toggle-gate:" + key + (wall.open ? ":close" : ":open");
        rows.back().detail_lines = 3;
      }
      rows.push_back(
          {"Repair wall segment · HP " + std::to_string(wall.hp),
           "City materials scale with damage (up to wood 8, stone 3). "
           "Requires the complete Construction branch.",
           "town", "Repair", [&, a = wall.a, b = wall.b] {
             auto it = std::find_if(save.walls.begin(), save.walls.end(),
                                    [&](const auto& current) {
                                      return current.city == city &&
                                             Length(current.a - a) < .01f &&
                                             Length(current.b - b) < .01f;
                                    });
             act(it == save.walls.end()
                     ? Action{false, "Wall no longer present"}
                     : RepairWall(
                           save, static_cast<size_t>(it - save.walls.begin())));
           }});
      rows.back().id = "repair-wall:" + key;
      rows.back().detail_lines = 3;
      const bool confirming = ui.remove_wall_candidate == key;
      rows.push_back(
          {"Wall segment · HP " + std::to_string(wall.hp),
           wall.hp >= 200 ? "Dismantle to recover 4 wood and 1 stone."
                          : "Below 200 HP · too damaged for salvage.",
           "town", confirming ? "Confirm" : "Dismantle",
           [&, key, confirming, a = wall.a, b = wall.b] {
             if (!confirming) {
               ui.remove_wall_candidate = key;
               return;
             }
             auto it = std::find_if(save.walls.begin(), save.walls.end(),
                                    [&](const auto& current) {
                                      return current.city == city &&
                                             Length(current.a - a) < .01f &&
                                             Length(current.b - b) < .01f;
                                    });
             act(it == save.walls.end()
                     ? Action{false, "Wall no longer present"}
                     : RemoveWall(
                           save, static_cast<size_t>(it - save.walls.begin())));
             ui.remove_wall_candidate.clear();
           },
           confirming ? "Keep wall" : "",
           confirming ? std::function<void()>(
                            [&] { ui.remove_wall_candidate.clear(); })
                      : std::function<void()>{}});
      rows.back().id =
          (confirming ? "confirm-remove-wall:" : "remove-wall:") + key;
    }
    include_rows(topic("Roads & infrastructure"), road_start);
    const size_t action_start = rows.size();
    for (int i = 0; i < static_cast<int>(CityActions().size()); ++i) {
      // The Construction tab owns site selection in a strategy campaign.
      const int first_build = 12 + static_cast<int>(Skills().size());
      if (save.strategy_mode && i >= first_build &&
          i < first_build + static_cast<int>(FacilityTypes().size())) {
        continue;
      }
      if ((OwnsCity(save, city) && i < 5) || i == 8 ||
          (i >= 10 && i < 10 + static_cast<int>(Skills().size()))) {
        continue;
      }
      rows.push_back({CityActions()[i],
                      "Town action for " + Settlements()[city].name, "town",
                      "Perform", [&, i] { act(Diplomacy(save, city, i)); }});
    }
    include_rows(topic("Town actions"), action_start);
  } else if (ui.gov_tab == kConstructionTab && owned) {
    auto add_building = [&](const FacilityDef& plan) {
      auto row = BuildingCard(save, city, plan, ui.build_here_city == city);
      row.primary = [&, id = plan.id] { place(id); };
      rows.push_back(std::move(row));
    };
    add_building(*BuildingPlan("house"));
    if (save.strategy_mode && ui.build_here_city != city) {
      const auto quote = QuoteGreenhouse(save, city);
      const bool built = save.cabinets[city].greenhouse;
      NationRow row{
          "Frost-proof greenhouse",
          built ? Tr("All berry plots grow at full speed in winter.")
                : Tr("Construction and a local Farmer 2. Wood 16, stone 8, "
                     "reeds 6. Prevents half-speed winter growth."),
          "building:greenhouse", built ? "Completed" : "Build",
          [&, city] { act(BuildGreenhouse(save, city)); }};
      row.category = "Town upgrades";
      row.id = "build:greenhouse";
      row.tooltip = Tr("Immediate · no site needed");
      row.enabled = quote.ok;
      if (!built) {
        if (!quote.ok) {
          row.requirements.push_back(
              {"book", "", Feedback(quote.message), false});
        }
        AddBuildingCost(row, "good_0", "Wood", 16, save.stocks[city][0]);
        AddBuildingCost(row, "good_1", "Stone", 8, save.stocks[city][1]);
        AddBuildingCost(row, "good_3", "Reeds", 6, save.stocks[city][3]);
      }
      rows.push_back(std::move(row));
    }
    for (const auto& site : save.buildings) {
      if (site.city == city && site.remaining) {
        NationRow row{BuildingPlan(site.kind)->name,
                      Tr("Turns left") + ": " + std::to_string(site.remaining),
                      "building:" + site.kind, "Locate",
                      [&, point = site.position] {
                        ui.strategy_camera = point;
                        ui.government = false;
                      }};
        row.category = "Under construction";
        row.tooltip = Tr(row.category);
        row.id = "site:" + std::to_string(site.position.x) + ":" +
                 std::to_string(site.position.y);
        rows.push_back(std::move(row));
      }
    }
    for (const auto& plan : FacilityTypes()) {
      add_building(plan);
    }
  } else if (ui.gov_tab == 6 || ui.gov_tab == kConstructionTab) {
    if (!OwnsCity(save, city)) {
      rows.push_back({"Choose an owned town", Settlements()[city].name});
    } else {
      rows.push_back({"Construction", "Houses, workshops and town upgrades",
                      "town", "Construction",
                      [&] { select_tab(kConstructionTab); }});
      rows.back().id = "open-construction";
      if (save.strategy_mode) {
        rows.push_back(
            {"Frost-proof greenhouse",
             save.cabinets[city].greenhouse
                 ? "All berry plots grow at full speed in winter."
                 : "Construction and a local Farmer 2. Wood 16, stone 8, reeds "
                   "6. Prevents half-speed winter growth.",
             "building:greenhouse", "Construction", [&, city] {
               select_tab(kConstructionTab);
               ui.catalogue_filter = "construction:" + std::to_string(city);
               ui.catalogue_selection = "build:greenhouse";
               ui.catalogue_folded["build:Town upgrades"] = false;
               ui.catalogue_scroll = 0;
               ui.recipe_scroll = 0;
             }});
        rows.back().id = "open-greenhouse";
        rows.back().detail_lines = 2;
      }
      rows.push_back({"Change selected resident's home",
                      "Send the resident to " + Settlements()[city].name +
                          "; requires a housing place and 5 berries",
                      "person", "Set home", [&] {
                        act(MoveResident(save, save.controlled_npc, city));
                      }});
      rows.push_back({"Hospital technology",
                      "Requires Medical care, school access and 80 state coins",
                      "book", "Research",
                      [&] { act(ResearchHospital(save)); }});
      for (int good : {0, 2, 3}) {
        rows.push_back(
            {"Plant " + std::string(GoodName(good)),
             good == 2
                 ? Tr("2 wood, 2 berries. Use Place on map or a planting order "
                      "for Farmer regrowth.")
                 : "Cost: city wood 2 and berries 2 · trees 10m; reeds 3m",
             "good_" + std::to_string(good), "Plant",
             [&, good] { act(PlantResource(save, city, good)); },
             "Place on map",
             [&, good] {
               if (!HasControlled(save) || save.submerged ||
                   GetCitizen(save, save.controlled_npc)->city != city) {
                 act({false, "Select a surface resident from this town"});
                 return;
               }
               ui.planting_good = good;
               ui.road_edit = false;
               ui.resident_route_npc = -1;
               ui.government = false;
               ui.cartography = true;
               ui.map_layer_override = 0;
               ui.map_center = save.player;
               ui.map_range = 900;
               ui.road_status.clear();
             }});
      }
      for (int i = 0; i < static_cast<int>(save.plots.size()); ++i) {
        const auto& p = save.plots[i];
        if (p.city != city) {
          continue;
        }
        rows.push_back(
            {std::string(GoodName(p.good)) + " plot",
             p.ready
                 ? (p.resource.id
                        ? "Ready on site: gather with F or a resident order"
                        : "Ready to harvest; goods go to city resources")
                 : Tr("Growth left") + ": " + Duration(p.due - save.game_time) +
                       (p.good == 2 && WinterGrowth(save, city)
                            ? " · " + Tr("Winter: half speed")
                            : ""),
             "good_" + std::to_string(p.good), "Harvest",
             p.ready && !p.resource.id
                 ? std::function<void()>([&, i] { act(HarvestPlot(save, i)); })
                 : std::function<void()>{},
             ui.remove_plant_candidate == i ? "Confirm remove" : "Remove",
             [&, i, resource = p.resource.id, due = p.due, good = p.good] {
               if (ui.remove_plant_candidate != i) {
                 ui.remove_plant_candidate = i;
                 return;
               }
               if (i >= static_cast<int>(save.plots.size()) ||
                   save.plots[i].city != city ||
                   save.plots[i].resource.id != resource ||
                   save.plots[i].due != due || save.plots[i].good != good) {
                 act({false, "Plot changed; select it again"});
               } else {
                 act(RemovePlant(save, i));
               }
               ui.remove_plant_candidate = -1;
             }});
        rows.back().id =
            "plot:" + std::to_string(i) + ":" + std::to_string(p.resource.id) +
            (ui.remove_plant_candidate == i ? ":confirm" : ":remove");
      }
      for (const auto& t : save.travelers) {
        if (t.city != city || t.accepted || t.declined) {
          continue;
        }
        rows.push_back(
            {t.name,
             "Wants to settle here · needs one housing place and 5 berries",
             "person", "Accept",
             [&, npc = t.npc] { act(AcceptTraveler(save, npc)); }});
      }
      rows.push_back({"Expand town territory",
                      "Adds 150 radius; costs increase with each expansion",
                      "town", "Expand", [&] { act(ExpandCity(save, city)); }});
    }
  } else if (ui.gov_tab == 7) {
    const int state = ui.history_scope == 2   ? save.owners[city]
                      : ui.history_scope == 4 ? city + 1
                                              : -1;
    const int person = ui.history_scope == 3 ? ui.history_person : -1;
    const std::array<std::string, 5> scopes{"World", "Town", "State", "Person",
                                            "Old crown"};
    rows.push_back(
        {HouseName(save, city),
         person >= 0 ? Biography(save, person, ActiveLanguage())
         : state >= 0
             ? StateName(save, state)
             : "Search names, event types, turn numbers or #event IDs.",
         "book", scopes[ui.history_scope],
         [&] {
           ui.history_scope = (ui.history_scope + 1) % 5;
           ui.history_person = save.controlled_npc;
           ui.gov_page = 0;
         },
         "Legends",
         [&] {
           ui.history_scope = 0;
           ui.history_search = "legend";
           ui.gov_page = 0;
         }});
    rows.back().id = "history-scope:" + std::to_string(ui.history_scope);
    const std::string key = std::to_string(ui.history_scope) + ":" +
                            std::to_string(city) + ":" +
                            std::to_string(person) + ":" + ui.history_search;
    if (ui.history_key != key) {
      ui.history_offset = 0;
      ui.history_key = key;
    }
    constexpr size_t kWindow = 32;
    auto events = SearchCampaignHistory(
        save, ui.history_search, ui.history_scope == 1 ? city : -1, state,
        person, ui.history_offset, kWindow + 1, true);
    const bool older = events.size() > kWindow;
    if (older) {
      events.pop_back();
    }
    if (older || ui.history_offset) {
      rows.push_back(
          {"Chronicle · from " + std::to_string(ui.history_offset + 1),
           "Browse 32 records at a time", "book", older ? "Older" : "",
           [&, older] {
             if (older) {
               ui.history_offset += kWindow;
               ui.gov_page = 0;
             }
           },
           ui.history_offset ? "Newer" : "",
           [&] {
             if (ui.history_offset) {
               ui.history_offset -= kWindow;
               ui.gov_page = 0;
             }
           }});
      rows.back().id = "era:" + std::to_string(ui.history_offset);
    }
    for (const auto& event : events) {
      const auto period = std::max<int64_t>(0, event.turn - 1);
      // Negative dates store pre-charter days, not campaign turns.
      const auto date =
          event.turn < 0
              ? std::to_string(-event.turn / kDaysPerYear) +
                    (event.turn == -kDaysPerYear ? " year before charter"
                                                 : " years before charter")
              : Tr("Turn") + " " + std::to_string(event.turn) + " · " +
                    Tr("Year") + " " + std::to_string(CalendarYear(period)) +
                    " · " + Tr(kSeasons[SeasonIndex(period)]) + " · " +
                    Tr("Day") + " " +
                    std::to_string(event.turn
                                       ? CalendarDay(period) + kDaysPerTurn - 1
                                       : 1);
      rows.push_back(
          {"#" + std::to_string(event.id) + " · " + event.kind + " · " +
               (event.city >= 0 ? Settlements()[event.city].name : "State"),
           date + " · " + StateName(save, event.state) + " · " +
               event.description +
               (event.cause ? " · From #" + std::to_string(event.cause) : ""),
           "book"});
      rows.back().id = "event:" + std::to_string(event.id);
      if (event.cause) {
        rows.back().second = "Cause #" + std::to_string(event.cause);
        rows.back().secondary = [&, cause = event.cause] {
          ui.history_scope = 0;
          ui.history_search = "#" + std::to_string(cause);
          ui.gov_page = 0;
        };
      }
      if (event.person >= 0) {
        const int npc = event.person;
        rows.back().first = "Life story";
        rows.back().primary = [&, npc] {
          ui.history_person = npc;
          ui.history_scope = 3;
          ui.history_search.clear();
          ui.gov_page = 0;
        };
        if (event.kind == "legend" && owned && GetCitizen(save, npc)) {
          rows.back().second = "Honor · 5 stone";
          rows.back().secondary = [&, npc, city] {
            act(Dedicate(save, city, npc));
          };
        }
      }
      rows.back().detail_lines = 3;
    }
    if (events.empty()) {
      rows.push_back({"No matching events",
                      "Clear the search or change the town filter."});
    }
  }
  // Translate before wrapping or measuring. Keep catalogue IDs, command
  // callbacks and serialized statuses independent of the selected locale.
  for (auto& row : rows) {
    row.title = Tr(row.title);
    row.detail = Tr(row.detail);
  }
  if (ui.gov_tab == 5 ||
      ((ui.gov_tab == 2 || ui.gov_tab == kConstructionTab) && owned)) {
    const LedgerControls controls{
        *this, button,
        [this](const std::string& id, Rectangle box) { Icon(id, box); }};
    StateRule(left, end, footer);
    if (ui.gov_tab == 5) {
      if (ui.ledger_city != city) {
        ui.ledger_city = city;
        ui.town_scroll = 0;
        ui.reveal_town_topic.clear();
      }
      DrawTownTopics(controls, ui, body, topics, rows);
      ui.finish_plan_button = {};
      if (owned && save.strategy_mode && ui.plan_button.width &&
          !save.turn_steps) {
        const int pending = PendingTown(save);
        const bool last =
            pending == city &&
            std::none_of(cities.begin(), cities.end(), [&](int other) {
              return other != city && OwnsCity(save, other) &&
                     CityPopulation(save, other) > 0 &&
                     save.cabinets[other].plan == CivicPlan::kReview;
            });
        if (last || pending < 0) {
          ui.finish_plan_button = {end - 215, footer + 10, 215, 34};
          if (button(ui.finish_plan_button,
                     last ? "Approve & end turn" : "End turn", true, false,
                     last ? "approve-and-end" : "finish-approved")) {
            if (last) {
              const auto result =
                  DecideTown(save, city, GovernorChoice(save, city));
              if (!result.ok) {
                act(result);
                return;
              }
            }
            RequestEndTurn(world, save, ui);
          }
        }
      }
    } else {
      DrawCatalogue(controls, ui, body, rows);
    }
    LedgerText(ui.gov_status.empty()
                   ? Tr(ui.gov_tab == 5
                            ? "PgUp/PgDn: scroll · Enter: expand · Esc: close"
                            : "PgUp/PgDn: list · Shift + PgUp/PgDn: details · "
                              "Esc: close")
                   : Feedback(ui.gov_status),
               {left, footer + 48, span, 27}, 16,
               ui.gov_status.empty() ? kMist : kGold, false);
    return;
  }
  const bool stack_actions = body.width < 740;
  const float action_width = stack_actions ? 112 : 120;
  auto action_space = [&](const NationRow& row) {
    if (row.secondary && !stack_actions) {
      return 264.f;
    }
    return row.primary ? action_width + 18 : 0.f;
  };
  const float base_height = std::max(70.f, TextSize(16) * 2 + 28);
  const float detail_size =
      newspaper && (article == static_cast<int>(Desk::kTender) ||
                    article >= kRegional)
          ? 18.f
          : 16.f;
  const float line_step =
      std::round(detail_size * ActiveSettings().text_scale) + 4;
  // Measure wrapped paragraphs once. The general UI wrapper uses larger text
  // than the ledger; allow a little extra room for glyph spacing at this size.
  std::vector<std::vector<std::string>> descriptions(rows.size());
  std::vector<float> heights;
  std::vector<std::vector<int>> page_rows(1);
  float occupied = 0;
  for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
    const float available = body.width - 76 - action_space(rows[i]);
    auto& description = descriptions[i];
    if (!rows[i].detail.empty()) {
      if (MeasureTextEx(GetFont(line_step - 4), rows[i].detail.c_str(),
                        line_step - 4, 1)
                  .x <= available &&
          rows[i].detail.find('\n') == std::string::npos) {
        description.push_back(rows[i].detail);
      } else {
        description =
            WrapLines(rows[i].detail, available * 1.17f, detail_size - 2);
      }
    }
    const int detail_lines = std::min(static_cast<int>(description.size()),
                                      std::max(3, rows[i].detail_lines));
    const float details_height = TextSize(17) + 23 + detail_lines * line_step +
                                 (rows[i].progress >= 0 ? 10 : 0);
    const float minimum = rows[i].model_npc >= 0               ? 128.f
                          : stack_actions && rows[i].secondary ? 88.f
                                                               : 0.f;
    const float height =
        rows[i].material >= 0
            ? std::min(body.height, std::max(63.f, minimum))
            : std::min(body.height,
                       std::max({rows[i].headline && ui.news_article < 0
                                     ? std::max(base_height,
                                                std::floor(body.height / 7))
                                     : base_height,
                                 minimum, details_height}));
    // Keep an expanded offer with its actions when both fit on a page.
    if (!page_rows.back().empty() && occupied + height > body.height &&
        rows[i - 1].offer && rows[i - 1].id == ui.expanded_offer &&
        heights.back() + height <= body.height) {
      page_rows.back().pop_back();
      page_rows.push_back({i - 1});
      occupied = heights.back();
    } else if (!page_rows.back().empty() && occupied + height > body.height) {
      page_rows.emplace_back();
      occupied = 0;
    }
    page_rows.back().push_back(i);
    occupied += height;
    heights.push_back(height);
  }
  const int pages = static_cast<int>(page_rows.size());
  ui.first_offer = {};
  if (!ui.offer_anchor.empty()) {
    for (int page = 0; page < pages; ++page) {
      for (int index : page_rows[page]) {
        if (rows[index].id == ui.offer_anchor) {
          ui.gov_page = page;
        }
      }
    }
    ui.offer_anchor.clear();
  }
  if (IsKeyPressed(KEY_PAGE_DOWN)) {
    ++ui.gov_page;
  }
  if (IsKeyPressed(KEY_PAGE_UP)) {
    --ui.gov_page;
  }
  ui.gov_page = std::clamp(ui.gov_page - static_cast<int>(GetMouseWheelMove()),
                           0, pages - 1);
  std::string tooltip;
  float y = body.y;
  ui.council_button = {};
  ui.plan_button = {};
  ui.housing_button = {};
  for (int i : page_rows[ui.gov_page]) {
    const auto& row = rows[i];
    const float step = heights[i];
    const Rectangle card{body.x, y, body.width, step - 6};
    const float actions = action_space(row);
    const float center = y + card.height / 2;
    const bool stacked = stack_actions && row.secondary;
    const Rectangle first{end - actions, center - (stacked ? 35.f : 18.f),
                          action_width, stacked ? 32.f : 36.f};
    const Rectangle second{end - action_width - (stack_actions ? 18.f : 9.f),
                           center + (stacked ? 3.f : -18.f), action_width,
                           first.height};
    const bool lit = CheckCollisionPointRec(GetMousePosition(), card) ||
                     (row.headline && UiFocused(card)) ||
                     (row.primary && UiFocused(first)) ||
                     (row.secondary && UiFocused(second));
    const Color accent = row.headline   ? kGold
                         : !row.enabled ? Color{199, 128, 98, 255}
                                        : Color{97, 170, 152, 255};
    DrawRectangleRec(card, lit            ? Color{33, 66, 66, 255}
                           : row.headline ? Color{36, 58, 56, 255}
                                          : Color{19, 43, 47, 255});
    if (newspaper) {
      DrawLineEx({card.x, card.y + card.height},
                 {card.x + card.width, card.y + card.height}, 1,
                 Fade(accent, .55f));
      if (lit) {
        DrawRectangleLinesEx(card, 2, kFiligree);
      }
    } else {
      DrawRectangleLinesEx(card, 1, lit ? kFiligree : Fade(accent, .24f));
      DrawRectangleRec({card.x, card.y, 3, card.height},
                       Fade(accent, lit ? 1 : .6f));
    }
    if (!row.tooltip.empty() && lit && row.model_npc < 0) {
      tooltip = row.tooltip;
    }
    if (row.model_npc >= 0) {
      const int npc = row.model_npc;
      const bool wide = body.width - actions > 530;
      const float inset = wide ? 205 : 98;
      if (wide) {
        ResidentPortrait(save, npc, {left + 61, center}, 48);
      }
      const float x = left + inset - 48;
      DrawEllipse(x, center + 49, 24, 5, {9, 24, 28, 180});
      DrawResident(save, npc, {x, center + 49}, 0, false, WHITE, 108);
      const float width = body.width - actions - inset - 8;
      const int count = static_cast<int>(row.looks.size());
      const int shown = std::min(count, std::max(0, int(width / 54)));
      const int start = std::clamp(row.worn - shown / 2, 0, count - shown);
      std::string hint = row.tooltip;
      for (int entry = start; entry < start + shown; ++entry) {
        const auto& skin = row.looks[entry];
        const Rectangle tile{left + inset + 54 * (entry - start), center - 31,
                             49, 64};
        const bool hover =
            UiFocused(tile) || CheckCollisionPointRec(GetMousePosition(), tile);
        const bool worn = entry == row.worn;
        DrawRectangleRounded(tile, .22f, 6,
                             worn ? Color{55, 100, 88, 255} : kNight);
        DrawRectangleRoundedLinesEx(tile, .22f, 6, hover ? 3 : 1,
                                    hover  ? kParchment
                                    : worn ? kGold
                                           : Fade(kMist, .5f));
        DrawTextureEx(LookThumbnail(npc, skin), {tile.x + 3, tile.y + 3}, 0,
                      .9f, WHITE);
        if (hover) {
          hint = skin.empty() ? Tr("Everyday")
                              : Tr(Profession(skin)) + " · " +
                                    SkillProgress(*GetCitizen(save, npc), skin);
        }
        if (UiActivate(tile, bool(row.primary), row.id + ":look:" + skin)) {
          ui.gov_status = Tr(ChooseSkin(save, npc, skin).message);
        }
      }
      LedgerText(row.title + "   ·   " + row.detail,
                 {left + inset, center - 58, width, 24}, 18, kGold, false);
      LedgerText(hint, {left + inset, center + 34, width, 22}, 15, kMist,
                 false);
      if (row.primary && button(first, row.first, true, false, row.id)) {
        row.primary();
      }
      if (row.secondary &&
          button(second, row.second, true, false, row.id + ":secondary")) {
        row.secondary();
      }
      y += step;
      continue;
    }
    const float icon_y = row.material >= 0 || row.headline ? center : y + 31;
    if (!newspaper || row.headline) {
      DrawCircleV({left + 31, icon_y}, 20, kNight);
      DrawCircleLinesV({left + 31, icon_y}, 20, Fade(accent, .48f));
      Icon(row.icon, {left + 15, icon_y - 16, 32, 32},
           row.enabled ? WHITE : Color{164, 169, 157, 255});
    } else {
      LedgerText(std::to_string(i) + ".",
                 {left + 5, y + 5, 45, TextSize(17) + 3}, 17, kGold);
    }
    const float inset =
        row.headline ? std::max(0.f, (card.height - TextSize(17) - 16 -
                                      line_step * descriptions[i].size()) /
                                         2)
                     : 0;
    float detail_y = y + TextSize(17) + 10 + inset;
    if (row.material >= 0) {
      const int g = row.material;
      const float title_width = std::min(231.f, (body.width - actions) * .36f);
      LedgerText(row.title, {body.x + 60, center - 15, title_width - 65, 30},
                 20, {243, 223, 174, 255}, false);
      const float cell = (body.width - actions - title_width - 13) / 3;
      auto amount = [&](int index, const std::string& name, int value,
                        Color color) {
        const float x = body.x + title_width + index * cell;
        DrawLineEx({x, center - 16}, {x, center + 16}, 1, {100, 149, 136, 135});
        LedgerText(name, {x + 3, center - 22, cell - 6, 18}, 14,
                   {169, 197, 188, 255});
        LedgerText(std::to_string(value), {x + 3, center - 3, cell - 6, 25}, 21,
                   value ? color : Color{134, 155, 152, 255});
      };
      amount(0, "In stock", save.stocks[city][g], {255, 207, 118, 255});
      amount(1, "Forecast", ForecastGoods(save, city, g), {122, 227, 181, 255});
      amount(2, "Carried", GoodCount(save.inventory, g), {162, 207, 252, 255});
    } else {
      const float available = span - 76 - actions;
      LedgerText(row.title,
                 {left + 61, y + 5 + inset, available, TextSize(17) + 3},
                 row.headline ? 22 : 20,
                 row.headline  ? kGold
                 : row.enabled ? kParchment
                               : kMist,
                 false);
      const auto& description = descriptions[i];
      const int limit =
          std::min(std::max(3, row.detail_lines),
                   static_cast<int>((y + card.height - detail_y) / line_step));
      for (int line = 0;
           line < std::min(limit, static_cast<int>(description.size()));
           ++line) {
        const bool more =
            line + 1 == limit && static_cast<int>(description.size()) > limit;
        LedgerText(description[line] + (more ? "..." : ""),
                   {left + 61, detail_y, available, line_step}, detail_size,
                   kMist, false);
        detail_y += line_step;
      }
      if (lit && static_cast<int>(description.size()) > limit &&
          tooltip.empty()) {
        tooltip = row.detail;
      }
    }
    if (row.progress >= 0) {
      const float width = body.width - 76 - actions;
      const Rectangle track{body.x + 61, y + step - 15, width, 7};
      DrawRectangleRounded(track, 1, 6, {45, 62, 49, 255});
      if (row.progress > 0) {
        DrawRectangleRounded(
            {track.x, track.y, width * static_cast<float>(row.progress), 7}, 1,
            6, {163, 192, 121, 255});
      }
    }
    if (row.headline) {
      if (row.offer && !ui.first_offer.width) {
        ui.first_offer = card;
      }
      LedgerText((row.first == "Expand" ? "+ " : "- ") + Tr(row.first), first,
                 18, lit ? kParchment : kGold);
      if (UiActivate(card, true, row.id)) {
        row.primary();
      }
    } else if (row.primary &&
               button(first, row.first, row.enabled, false, row.id)) {
      row.primary();
    }
    if (row.secondary && button(second, row.second, true, false,
                                row.id.empty() ? "" : row.id + ":secondary")) {
      row.secondary();
    }
    y += step;
  }
  StateRule(left, end, footer);
  const float controls = footer + 10;
  if (deposit_all) {
    const Rectangle deposit{end - 146, controls, 146, 34};
    if (button(deposit, "Deposit all", true, false, "warehouse-deposit-all")) {
      deposit_all();
    }
    if (UiFocused(deposit) ||
        CheckCollisionPointRec(GetMousePosition(), deposit)) {
      tooltip =
          "Deposit all carried materials for free while in this town. "
          "Equipment stays with the resident.";
    }
  }
  if (button({left, controls, 100, 34}, "Previous", ui.gov_page > 0, false,
             "state-previous-page")) {
    ui.gov_page = std::max(0, ui.gov_page - 1);
  }
  if (button({left + 204, controls, 100, 34}, "Next", ui.gov_page + 1 < pages,
             false, "state-next-page")) {
    ui.gov_page = std::min(pages - 1, ui.gov_page + 1);
  }
  LedgerText(std::to_string(ui.gov_page + 1) + " / " + std::to_string(pages),
             {left + 104, controls, 96, 34}, 17, kGold);
  LedgerText(ui.gov_status.empty()
                 ? Tr("Arrows   Sections    ·    Tab   Focus    ·    Enter   "
                      "Select    ·    PgUp/PgDn   Pages    ·    Esc   Close")
                 : Feedback(ui.gov_status),
             {left, footer + 48, span, 27}, 15,
             ui.gov_status.empty() ? kMist : kGold, false);
  if (!tooltip.empty()) {
    const float width = std::min(760.f, w - 60);
    const float line_height = TextSize(16) + 6;
    std::vector<std::string> lines;
    std::istringstream paragraphs(tooltip);
    for (std::string paragraph; std::getline(paragraphs, paragraph);) {
      std::istringstream words(paragraph);
      std::string line;
      for (std::string word; words >> word;) {
        if (!line.empty() && Measure(line + " " + word, 16) > width - 28) {
          lines.push_back(line);
          line.clear();
        }
        line += (line.empty() ? "" : " ") + word;
      }
      lines.push_back(line);
    }
    const int limit = std::max(1, static_cast<int>((h - 64) / line_height));
    if (static_cast<int>(lines.size()) > limit) {
      lines.resize(limit);
      lines.back() = "...";
    }
    const float height = lines.size() * line_height + 24;
    const auto mouse = UiFocusActive() ? Vector2{body.x, body.y + body.height}
                                       : GetMousePosition();
    const float x = std::clamp(mouse.x + 18, 20.f, w - width - 20);
    const float y = std::clamp(mouse.y + 18, 20.f, h - height - 20);
    DrawRectangleRounded({x, y, width, height}, .05f, 8, {12, 23, 19, 255});
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
      Text(lines[i], x + 14, y + 12 + i * line_height, 16,
           i == 0 ? Color{233, 204, 144, 255} : Color{202, 211, 200, 255});
    }
  }
}
}  // namespace frontier
