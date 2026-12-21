#include <algorithm>
#include <cmath>
#include <cstddef>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "input.hpp"
#include "localization.hpp"
#include "nation.hpp"
#include "progress.hpp"
#include "render.hpp"
#include "settlement_system.hpp"

namespace frontier {
namespace {
constexpr Color kInk{228, 232, 214, 255};
constexpr Color kMuted{151, 174, 150, 255};
constexpr Color kGold{231, 189, 115, 255};
constexpr float kRowHeight = 64;
Rectangle BodyOf(Rectangle box) {
  return {box.x + 4, box.y + 58, box.width - 8, box.height - 58};
}
void ScrollBar(Rectangle box, float scroll, float total) {
  if (total <= box.height) {
    return;
  }
  float height = std::max(22.f, box.height * box.height / total);
  DrawRectangleRounded({box.x + box.width - 5, box.y, 4, box.height}, 1, 6,
                       {43, 63, 48, 255});
  DrawRectangleRounded(
      {box.x + box.width - 5,
       box.y + scroll / (total - box.height) * (box.height - height), 4,
       height},
      1, 6, {116, 153, 96, 255});
}
}  // namespace
void Renderer::LedgerText(const std::string& text, Rectangle box, float size,
                          Color color, bool centered) const {
  if (box.width <= 0 || box.height <= 0 || text.empty()) {
    return;
  }
  size = std::min(size * ActiveSettings().text_scale, box.height);
  const auto& font = GetFont(size);
  auto width = [&] { return MeasureTextEx(font, text.c_str(), size, 1).x; };
  while (size > 11 && width() > box.width) {
    size -= 1;
  }
  if (width() > box.width) {
    std::string shortened = text;
    while (!shortened.empty() &&
           MeasureTextEx(font, (shortened + "...").c_str(), size, 1).x >
               box.width) {
      int bytes = 0;
      GetCodepointPrevious(shortened.c_str() + shortened.size(), &bytes);
      shortened.resize(shortened.size() - std::max(1, bytes));
    }
    DrawTextEx(font, (shortened + "...").c_str(),
               {box.x, box.y + (box.height - size) * .5f}, size, 1, color);
    return;
  }
  const float x = box.x + (centered ? (box.width - width()) * .5f : 0);
  DrawTextEx(font, text.c_str(),
             {std::round(x), std::round(box.y + (box.height - size) * .5f)},
             size, 1, color);
}
namespace {
void DrawGreenhouse(Rectangle box, Color tint) {
  const float unit = std::min(box.width, box.height) / 32;
  auto point = [&](float x, float y) {
    return Vector2{box.x + x * unit, box.y + y * unit};
  };
  const auto frame = ColorTint({240, 199, 124, 255}, tint);
  const auto glass = ColorTint({73, 155, 152, 255}, tint);
  DrawRectangleV(point(2, 13), {28 * unit, 15 * unit},
                 ColorTint({36, 86, 79, 255}, tint));
  DrawTriangle(point(16, 3), point(1, 13), point(31, 13), glass);
  for (int x : {6, 13, 20, 27}) {
    DrawCircleV(point(x, 23), 3 * unit, ColorTint({115, 164, 91, 255}, tint));
    DrawCircleV(point(x - 1, 22), unit, ColorTint({255, 128, 95, 255}, tint));
  }
  for (int x : {2, 9, 16, 23, 30}) {
    DrawLineEx(point(x, 13), point(x, 28), unit, frame);
    DrawLineEx(point(x, 13), point(16, 3), unit, frame);
  }
  for (int y : {13, 28}) {
    DrawLineEx(point(1, y), point(31, y), 2 * unit, frame);
  }
}
}  // namespace
void Renderer::Icon(const std::string& id, Rectangle box, Color tint) const {
  if (id == "building:greenhouse") {
    DrawGreenhouse(box, tint);
    return;
  }
  if (id.starts_with("building:")) {
    const auto kind = id.substr(9);
    const int style =
        kind == "extension"
            ? 5
            : BuildingStyle({{}, 0, false, kind}, kind == "press" ? 3 : 1);
    const auto source =
        sprites_[biome_sprite_start_ - 2 * kBuildingSet + style];
    const auto width = box.height * source.width / source.height;
    DrawTexturePro(atlas_, source,
                   {box.x + (box.width - width) / 2, box.y, width, box.height},
                   {}, 0, tint);
    return;
  }
  auto found = icon_ids_.find(id);
  if (found == icon_ids_.end()) {
    found = icon_ids_.find("book");
  }
  if (found == icon_ids_.end() || !icons_.id) {
    return;
  }
  int n = found->second;
  if ((id.starts_with("good_") || id == "coins" || id == "heart") &&
      box.width >= 22) {
    const Color rim =
        id == "coins"                      ? Color{242, 190, 82, 255}
        : id == "heart" || id == "good_2"  ? Color{215, 126, 102, 255}
        : id == "good_0" || id == "good_3" ? Color{219, 171, 103, 255}
                                           : Color{119, 186, 186, 255};
    const Vector2 center{box.x + box.width * .5f, box.y + box.height * .5f};
    const float r = std::min(box.width, box.height) * .5f;
    DrawCircleV({center.x, center.y + 1.5f}, r + 1, {7, 17, 20, 190});
    DrawCircleV(center, r, ColorTint(rim, tint));
    DrawCircleV(center, r - 1.3f, {12, 32, 37, 255});
    DrawCircleV(center, r - 3, ColorTint(ColorBrightness(rim, -.66f), tint));
    DrawRing(center, r - 4, r - 3, 200, 314, 16, {255, 246, 193, 116});
  }
  DrawTexturePro(icons_,
                 {static_cast<float>(n % 16 * 64),
                  static_cast<float>(n / 16 * 64), 64, 64},
                 box, {0, 0}, 0, tint);
}
void Renderer::DrawSeal(const ProgressCard& card, Vector2 center, float radius,
                        Color tint) const {
  Badge(ProgressSealId(card.id), center, radius, tint, card.icon);
}
void Renderer::Badge(const std::string& id, Vector2 center, float radius,
                     Color tint, const std::string& fallback) const {
  const Rectangle target{center.x - radius, center.y - radius, radius * 2,
                         radius * 2};
  auto entry = seal_ids_.find(id);
  if (entry == seal_ids_.end()) {
    Icon(fallback, target, tint);
    return;
  }
  const float size = knowledge_.width / 6.f;
  const int index = entry->second;
  DrawTexturePro(knowledge_,
                 {size * (index % 6), size * (index / 6), size, size}, target,
                 {0, 0}, 0, tint);
}
void Renderer::Stationery(Rectangle box) const {
  DrawTexturePro(parchment_,
                 {0, 0, float(parchment_.width), float(parchment_.height)}, box,
                 {0, 0}, 0, WHITE);
  DrawRectangleLinesEx(box, 2, kGold);
  DrawRectangleLinesEx({box.x + 7, box.y + 7, box.width - 14, box.height - 14},
                       1, {135, 82, 39, 154});
}
void Renderer::SummaryInput(SummaryView& view, Rectangle box,
                            bool keyboard) const {
  view.keyboard = keyboard;
  if (keyboard && !view.editable && view.tab != 4 &&
      (MenuLeft() || MenuRight())) {
    view.tab =
        (view.tab + (MenuLeft() || IsKeyDown(KEY_LEFT_SHIFT) ? 4 : 1)) % 5;
    view.scroll = 0;
    view.horizontal = 0;
  }
  if (keyboard && IsKeyPressed(KEY_PAGE_DOWN)) {
    view.scroll += box.height * .7f;
  }
  if (keyboard && IsKeyPressed(KEY_PAGE_UP)) {
    view.scroll -= box.height * .7f;
  }
  if (CheckCollisionPointRec(GetMousePosition(), box)) {
    float wheel = GetMouseWheelMove();
    if (view.tab == 4 && IsKeyDown(KEY_LEFT_SHIFT)) {
      view.horizontal -= wheel * 70;
    } else {
      view.scroll -= wheel * 70;
    }
    if (view.tab == 4 && IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
      auto delta = GetMouseDelta();
      view.horizontal -= delta.x;
      view.scroll -= delta.y;
    }
  }
  view.scroll = std::max(0.f, view.scroll);
  view.horizontal = std::max(0.f, view.horizontal);
}
void Renderer::DrawSummary(const Save& save, SummaryView& view, Rectangle box,
                           bool enabled, const std::vector<Npc>* npcs) {
  const bool state_tree = save.nation && view.editable;
  if (state_tree) {
    view.tab = 4;
  }
  const char* tabs[] = {"Overview", "World", "Resources", "Settlements",
                        "Skill tree"};
  float tab_width = box.width / 5;
  for (int i = 0; !state_tree && i < 5; i++) {
    Rectangle tab{box.x + i * tab_width, box.y, tab_width - 5, 44};
    bool hover = enabled && CheckCollisionPointRec(GetMousePosition(), tab);
    DrawRectangleRounded(tab, .55f, 12,
                         view.tab == i ? Color{81, 108, 65, 255}
                         : hover       ? Color{52, 78, 55, 255}
                                       : Color{33, 51, 42, 255});
    Wrapped(tabs[i], tab.x + 10, tab.y + 10, tab.width - 20, 16, kInk, 1);
    if (UiActivate(tab, enabled)) {
      view.tab = i;
      view.scroll = view.horizontal = 0;
    }
  }
  auto body = BodyOf(box);
  if (view.tab == 3) {
    auto generated = npcs ? std::vector<Npc>{} : MakeNpcs();
    DrawSettlements(save, view, body, enabled, npcs ? *npcs : generated);
    return;
  }
  if (view.tab == 4) {
    auto cards = ProgressCards(save);
    if (state_tree) {
      body = box;
    }
    const float panel_width = std::clamp(body.width * .235f, 236.f, 400.f);
    Rectangle panel{body.x + body.width - panel_width, body.y, panel_width,
                    body.height};
    Rectangle canvas{body.x, body.y, panel.x - body.x - 14, body.height};
    DrawTexturePro(parchment_,
                   {0, 0, float(parchment_.width), float(parchment_.height)},
                   canvas, {0, 0}, 0, WHITE);
    DrawRectangleLinesEx(canvas, 2, kGold);
    int columns = 0, rows = 0;
    for (const auto& card : cards) {
      columns = std::max(columns, card.column + 1);
      rows = std::max(rows, card.row + 1);
    }
    const float column_step = std::max(140.f, canvas.width / columns);
    const float row_step = std::max(88.f, canvas.height / rows);
    const float card_height = row_step - 14;
    const float card_width = column_step - 26;
    if (view.selected_node < 0) {
      view.selected_node =
          static_cast<int>(std::find_if(cards.begin(), cards.end(),
                                        [](const auto& card) {
                                          return card.id == "gathering";
                                        }) -
                           cards.begin());
    }
    view.selected_node =
        std::clamp(view.selected_node, 0, static_cast<int>(cards.size()) - 1);
    if (enabled && view.keyboard &&
        (MenuUp() || MenuDown() || (MenuLeft() || MenuRight()))) {
      const int dx = MenuRight() ? 1 : MenuLeft() ? -1 : 0;
      const int dy = MenuDown() ? 1 : MenuUp() ? -1 : 0;
      view.selected_node =
          AdjacentProgressCard(cards, view.selected_node, dx, dy);
      const auto& node = cards[view.selected_node];
      view.scroll =
          std::clamp(view.scroll, (node.row + 1) * row_step - canvas.height,
                     node.row * row_step);
      view.horizontal = std::clamp(
          view.horizontal, (node.column + 1) * column_step - canvas.width,
          node.column * column_step);
    }
    float total_width = columns * column_step, total_height = rows * row_step;
    view.scroll = std::clamp(view.scroll, 0.f,
                             std::max(0.f, total_height - canvas.height));
    view.horizontal = std::clamp(view.horizontal, 0.f,
                                 std::max(0.f, total_width - canvas.width));
    auto position = [&](const ProgressCard& card) {
      return Rectangle{
          canvas.x + 13 + card.column * column_step - view.horizontal,
          canvas.y + 7 + card.row * row_step - view.scroll, card_width,
          card_height};
    };
    BeginScissorMode(static_cast<int>(canvas.x), static_cast<int>(canvas.y),
                     static_cast<int>(canvas.width),
                     static_cast<int>(canvas.height));
    const auto& focus = cards[view.selected_node];
    for (bool highlight : {false, true}) {
      for (const auto& card : cards) {
        for (const auto& dependency : card.dependencies) {
          if ((card.id == focus.id || dependency == focus.id) != highlight) {
            continue;
          }
          auto parent = std::find_if(
              cards.begin(), cards.end(),
              [&](const auto& item) { return item.id == dependency; });
          if (parent == cards.end()) {
            continue;
          }
          auto a = position(*parent), b = position(card);
          const bool same_column = card.column == parent->column;
          const float radius = std::min(49.f, (card_height - 25) / 2);
          Vector2 from{a.x + a.width / 2 + radius, a.y + a.height * .5f - 12},
              to{b.x + b.width / 2 + (same_column ? radius : -radius),
                 b.y + b.height * .5f - 12};
          Color color = highlight         ? Color{153, 51, 24, 255}
                        : parent->learned ? Color{34, 104, 75, 255}
                                          : Color{110, 75, 39, 132};
          const float stroke = highlight ? 4.f : 2.f;
          if (same_column) {
            // A vertical dependency must not run through unrelated cells
            // between its endpoints and imply that those cells are
            // prerequisites too.
            const float gutter = a.x + a.width + 10;
            DrawLineEx(from, {gutter, from.y}, stroke, color);
            DrawLineEx({gutter, from.y}, {gutter, to.y}, stroke, color);
            DrawLineEx({gutter, to.y}, to, stroke, color);
          } else if (card.column - parent->column > 1) {
            // Route long edges through row/column gutters instead of behind
            // unrelated cells.
            float gutter = b.y + b.height + 6;
            const Vector2 points[] = {from,
                                      {a.x + a.width + 10, from.y},
                                      {a.x + a.width + 10, gutter},
                                      {b.x - 10, gutter},
                                      {b.x - 10, to.y},
                                      to};
            for (int p = 0; p < 5; p++) {
              DrawLineEx(points[p], points[p + 1], stroke, color);
            }
          } else {
            float middle = (from.x + to.x) * .5f;
            DrawLineEx(from, {middle, from.y}, stroke, color);
            DrawLineEx({middle, from.y}, {middle, to.y}, stroke, color);
            DrawLineEx({middle, to.y}, to, stroke, color);
            DrawPoly({middle, to.y}, 4, highlight ? 6 : 4, 0, color);
          }
          const float arrow_x = to.x + (same_column ? 6 : -6);
          DrawLineEx({arrow_x, to.y - 4}, to, 2, color);
          DrawLineEx({arrow_x, to.y + 4}, to, 2, color);
        }
      }
    }
    for (int i = 0; i < static_cast<int>(cards.size()); i++) {
      const auto& card = cards[i];
      auto cell = position(card);
      if (cell.y + cell.height < canvas.y ||
          cell.y > canvas.y + canvas.height || cell.x + cell.width < canvas.x ||
          cell.x > canvas.x + canvas.width) {
        continue;
      }
      const auto hit = GetCollisionRec(cell, canvas);
      const bool chosen = i == view.selected_node;
      const bool lit =
          UiFocused(hit) || CheckCollisionPointRec(GetMousePosition(), hit);
      const Vector2 center{cell.x + cell.width / 2,
                           cell.y + cell.height / 2 - 12};
      const float radius = std::min(49.f, (card_height - 25) / 2);
      const Color plate = chosen         ? Color{131, 49, 26, 255}
                          : card.learned ? Color{22, 89, 67, 255}
                          : card.ready   ? Color{126, 77, 18, 255}
                                         : Color{32, 52, 55, 255};
      DrawCircleV({center.x + 2, center.y + 3}, radius + 1, {62, 29, 9, 97});
      if (chosen || lit) {
        DrawRing(center, radius + 1, radius + 5, 0, 360, 60,
                 lit ? BLACK : plate);
      }
      DrawSeal(
          card, center, radius,
          chosen || card.ready || card.learned || ActiveSettings().high_contrast
              ? WHITE
              : Color{192, 184, 164, 255});
      Rectangle name{cell.x, center.y + radius, card_width, 24};
      DrawRectangleRounded(name, .45f, 6, plate);
      DrawRectangleRoundedLinesEx(name, .45f, 6, lit ? 3 : 1,
                                  lit ? BLACK : kGold);
      LedgerText(Tr(card.name), {name.x + 5, name.y, name.width - 10, 24}, 17,
                 WHITE);
      Vector2 badge{center.x + radius * .79f, center.y - radius * .64f};
      DrawCircleV(badge, 11, kGold);
      DrawCircleV(badge, 10, plate);
      if (card.activity || card.learned || card.ready) {
        LedgerText(card.activity  ? std::to_string(card.amount)
                   : card.learned ? "OK"
                                  : "+",
                   {badge.x - 10, badge.y - 9, 20, 18}, 14, WHITE);
      } else {
        DrawRing({badge.x, badge.y - 1}, 3, 4.5f, 180, 360, 12, kGold);
        DrawRectangle(badge.x - 5, badge.y - 1, 10, 7, kGold);
      }
      if (UiActivate(hit, enabled, card.id)) {
        view.selected_node = i;
      }
    }
    EndScissorMode();
    ScrollBar(canvas, view.scroll, total_height);
    if (total_width > canvas.width) {
      float length = canvas.width * canvas.width / total_width;
      DrawRectangle(static_cast<int>(canvas.x),
                    static_cast<int>(canvas.y + canvas.height - 4),
                    static_cast<int>(canvas.width), 4, {43, 63, 48, 255});
      DrawRectangle(
          static_cast<int>(canvas.x + view.horizontal /
                                          (total_width - canvas.width) *
                                          (canvas.width - length)),
          static_cast<int>(canvas.y + canvas.height - 4),
          static_cast<int>(length), 4, kGold);
    }
    const auto& selected = cards[view.selected_node];
    DrawRectangleRec(panel, {16, 43, 46, 255});
    const float scene_height =
        std::min(235.f, panel.height * (panel.height < 530 ? .23f : .32f));
    KnowledgeScene({panel.x, panel.y, panel.width, scene_height}, selected);
    DrawRectangleLinesEx(panel, 1, kGold);
    const float mid = panel.x + panel.width / 2;
    const float top = panel.y + scene_height;
    DrawLine(panel.x, top, panel.x + panel.width, top, kGold);
    DrawSeal(selected, {mid, top - 18}, std::min(69.f, scene_height * .42f),
             WHITE);
    const float title_y = top + std::min(69.f, scene_height * .42f) - 12;
    LedgerText(Tr(selected.name), {panel.x + 10, title_y, panel.width - 20, 32},
               25, kInk);
    LedgerText(Tr(selected.activity
                      ? (selected.amount > 0 ? "recorded" : "not started")
                  : selected.learned ? "learned"
                  : selected.ready   ? "ready"
                                     : "locked"),
               {panel.x + 10, title_y + 33, panel.width - 20, 24}, 18, kGold);
    auto detail = selected.detail;
    if (ActiveSettings().language != "en") {
      if (selected.id == "civic_charter") {
        detail =
            Tr("Accept the town survey, discover two new towns and return.");
      } else if (selected.id == "medical_care") {
        detail = Tr("Complete a medical supplies project.");
      } else if (selected.id == "hospitals") {
        detail = Tr("Growth") + ": " + Tr("Medical care") + " · " +
                 Tr("School") + " · " + Tr("Coins") + ": 80";
      } else if (std::any_of(GetContent().towns.begin(),
                             GetContent().towns.end(), [&](const auto& town) {
                               return town.technology == selected.id;
                             })) {
        detail =
            Tr("Town master: peace, trust 20, Craftsmanship and 20 coins.");
      }
      for (const auto& node : ResearchNodes()) {
        if (node.id == selected.id) {
          detail = ResearchRequirements(
              save, node, LanguageIndex(ActiveSettings().language));
          break;
        }
      }
      if (selected.activity) {
        detail = Tr("recorded") + ": " + std::to_string(selected.amount);
      }
      for (int i = 0; i < static_cast<int>(Skills().size()); ++i) {
        const auto& skill = Skills()[i];
        if (skill.id != selected.id) {
          continue;
        }
        const auto lesson = GetLessonState(save, i);
        detail = Tr(skill.requirement);
        if (lesson.target > 1) {
          detail += " · " + std::to_string(lesson.progress) + "/" +
                    std::to_string(lesson.target);
        }
        auto missing = MissingSkillPrerequisites(save, skill.id);
        if (!missing.empty()) {
          detail += " · " + Tr("Requires") + ": ";
          for (const auto& id : missing) {
            if (id != missing.front()) {
              detail += ", ";
            }
            detail += Tr(SkillName(id));
          }
        }
      }
    }
    const float bottom = panel.y + panel.height;
    const float text_y = title_y + 70;
    const float limit =
        bottom - (view.editable ? 62 : 8) - (view.status.empty() ? 0 : 52);
    const float leading = TextSize(16) + 6;
    Wrapped(detail, panel.x + 16, text_y, panel.width - 32, 16, kInk,
            std::max(1, int((limit - text_y) / leading)));
    float next =
        text_y + WrapLines(detail, panel.width - 32, 16).size() * leading + 12;
    // Name the endpoints explicitly where multiple branches share a gutter.
    for (bool parents : {true, false}) {
      std::vector<const ProgressCard*> links;
      for (const auto& other : cards) {
        const auto& dependencies =
            parents ? selected.dependencies : other.dependencies;
        const auto& id = parents ? other.id : selected.id;
        if (std::find(dependencies.begin(), dependencies.end(), id) !=
            dependencies.end()) {
          links.push_back(&other);
        }
      }
      if (links.empty() || next + 32 + 36 * links.size() > limit) {
        continue;
      }
      DrawLine(panel.x + 16, next, panel.x + panel.width - 16, next,
               {140, 116, 75, 255});
      LedgerText(Tr(parents ? "Requires" : "Leads to"),
                 {panel.x + 16, next + 3, panel.width - 32, 25}, 16, kGold,
                 false);
      next += 32;
      for (const auto* link : links) {
        DrawSeal(*link, {panel.x + 32, next + 16}, 16, WHITE);
        LedgerText(Tr(link->name), {panel.x + 58, next, panel.width - 74, 32},
                   17, kInk, false);
        next += 36;
      }
      next += 10;
    }
    if (view.editable) {
      bool can_unlock =
          !selected.activity && !selected.learned && selected.ready;
      bool direct =
          std::any_of(
              Skills().begin(), Skills().end(),
              [&](const auto& skill) { return skill.id == selected.id; }) ||
          std::any_of(
              ResearchNodes().begin(), ResearchNodes().end(),
              [&](const auto& research) { return research.id == selected.id; });
      Rectangle action{panel.x + 12, bottom - 52, panel.width - 24, 40};
      DrawRectangleRounded(action, .24f, 10,
                           can_unlock && direct ? Color{38, 104, 91, 255}
                                                : Color{30, 58, 60, 255});
      DrawRectangleRoundedLinesEx(action, .24f, 10, UiFocused(action) ? 3 : 1,
                                  UiFocused(action) ? WHITE : kGold);
      LedgerText(selected.activity
                     ? Tr("recorded") + ": " + std::to_string(selected.amount)
                     : Tr(selected.learned ? "Already learned"
                          : direct         ? "Learn / research · Enter"
                                           : "Visit teacher / complete quest"),
                 {action.x + 10, action.y, action.width - 20, action.height},
                 17, kInk);
      if (enabled && can_unlock && direct &&
          (UiActivate(action, true, "study:" + selected.id) || MenuConfirm())) {
        view.requested_node = selected.id;
      }
      if (!view.status.empty()) {
        Wrapped(view.status, action.x, action.y - 51, action.width, 16, kGold,
                2);
      }
    }
    return;
  }
  std::vector<SummaryEntry> entries;
  if (view.tab == 0 && view.history) {
    entries.push_back({"book", "Recent campaign history",
                       "Last 512 events; older saves start recording now."});
    for (auto it = save.history.rbegin(); it != save.history.rend(); ++it) {
      std::time_t stamp = static_cast<std::time_t>(it->timestamp);
      std::tm local{};
      localtime_r(&stamp, &local);
      std::ostringstream time;
      time << std::put_time(&local, "%Y-%m-%d %H:%M");
      entries.push_back(
          {"book", it->description, it->kind + " · " + time.str()});
    }
  } else if (view.tab == 0) {
    int discovered = 0, owned = 0, done = 0;
    for (size_t i = 0; i < save.relations.size(); i++) {
      discovered += save.relations[i].discovered;
      owned += OwnsCity(save, static_cast<int>(i));
    }
    for (const auto& [id, q] : save.quests) {
      done += q.completed;
    }
    if (save.nation) {
      done = std::count_if(
          save.city_tasks.begin(), save.city_tasks.end(),
          [](const auto& t) { return t.completed && t.accepted; });
    }
    entries = {
        {"town",
         "Known towns: " + std::to_string(discovered) + " / " +
             std::to_string(Settlements().size()),
         "Owned towns: " + std::to_string(owned)},
        {"town", "Home: " + Settlements().at(save.home_city).name,
         "Position: " + std::to_string(static_cast<int>(save.player.x)) + ", " +
             std::to_string(static_cast<int>(save.player.y))},
        {"heart", "Health", "", save.health},
        {"coins", "Coins", "", save.coins},
        {"map", "Explored map",
         "Surface cells: " + std::to_string(save.explored.size()) +
             " · seafloor: " + std::to_string(save.explored_underwater.size())},
        {"book",
         "Learned skills: " + std::to_string(save.skills.size()) + " / " +
             std::to_string(Skills().size()),
         "Technologies: " + std::to_string(save.technologies.size())},
        {"person",
         (save.nation
              ? "Selected resident: " +
                    ResidentName(save, save.controlled_npc) + " · State trait: "
              : "Background: ") +
             PlayerCharacter(save).name,
         "Residents: " + std::to_string(save.citizens.size())},
        {"book", "Completed quests: " + std::to_string(done),
         save.nation
             ? "Town projects and orders are managed in the state / town hall "
               "menu"
             : "Accepted quests: " + std::to_string(save.quests.size())},
        {"gather_sites", "Gathered sites: " + std::to_string(save.gathered),
         "Crafted items: " + std::to_string(save.crafted) +
             " · fish caught: " + std::to_string(save.caught)},
        {"town_orders", "Town orders: " + std::to_string(save.orders),
         "Walls: " + std::to_string(save.walls.size()) +
             " · campfires: " + std::to_string(save.campfires.size())},
        {"map", "World seed: " + std::to_string(save.seed),
         save.submerged ? "Current layer: underwater"
                        : "Current layer: surface"}};
    entries.push_back(
        {"book", "Recent history", "Click this row to view recorded events"});
    if (!view.caption.empty()) {
      entries.push_back({"book", view.caption, ""});
    }
  } else if (view.tab == 1) {
    Rectangle layer{body.x, body.y, std::min(300.f, body.width - 8), 36};
    DrawRectangleRounded(layer, .5f, 10, {52, 78, 55, 255});
    Text(view.underwater ? "Seafloor · switch layer" : "Surface · switch layer",
         layer.x + 10, layer.y + 7, 16, kInk);
    if (UiActivate(layer, enabled)) {
      view.underwater = !view.underwater;
      view.scroll = 0;
    }
    float size = std::min({270.f, body.width - 12, body.height * .45f});
    DrawSavedMap(save, {body.x, body.y + 45, size, size},
                 view.underwater ? 1 : 0);
    body.y += size + 58;
    body.height -= size + 58;
    for (size_t city = 0; city < Settlements().size(); city++) {
      if (city < save.relations.size() && save.relations[city].discovered) {
        const auto& town = Settlements()[city];
        const auto& relation = save.relations[city];
        entries.push_back(
            {"town",
             town.name +
                 (OwnsCity(save, static_cast<int>(city))
                      ? " · owned"
                      : " · " + std::string(TreatyName(relation.treaty))),
             "Position: " + std::to_string(static_cast<int>(town.pos.x)) +
                 ", " + std::to_string(static_cast<int>(town.pos.y)) +
                 " · trust " + std::to_string(relation.opinion)});
      }
    }
  } else if (view.tab == 2) {
    entries = ResourceCatalog(save);
    for (const auto& item : InventorySummary(save)) {
      if (!item.icon.starts_with("good_")) {
        entries.push_back(item);
      }
    }
  }
  float total = entries.size() * kRowHeight;
  view.scroll =
      std::clamp(view.scroll, 0.f, std::max(0.f, total - body.height));
  BeginScissorMode(static_cast<int>(body.x), static_cast<int>(body.y),
                   static_cast<int>(body.width), static_cast<int>(body.height));
  for (int i = 0; i < static_cast<int>(entries.size()); i++) {
    float y = body.y + i * kRowHeight - view.scroll;
    if (y + kRowHeight < body.y || y > body.y + body.height) {
      continue;
    }
    const auto& entry = entries[i];
    if (view.tab == 0 &&
        (entry.name == "Recent history" ||
         entry.name == "Recent campaign history") &&
        UiActivate({body.x, y, body.width - 12, kRowHeight - 5}, enabled)) {
      view.history = !view.history;
      view.scroll = 0;
    }
    DrawRectangleRounded(
        {body.x, y, body.width - 12, kRowHeight - 5}, .12f, 8,
        i % 2 ? Color{25, 43, 34, 255} : Color{29, 47, 37, 255});
    Icon(entry.icon, {body.x + 6, y + 9, 40, 40});
    float count_width = entry.count >= 0 ? 112 : 0;
    Wrapped(entry.name, body.x + 52, y + 7, body.width - 72 - count_width, 18,
            kInk, 1);
    if (entry.count >= 0) {
      Rectangle amount{body.x + body.width - 125, y + 4, 102, 28};
      DrawRectangleRounded(amount, 1, 8, {12, 29, 32, 255});
      DrawRectangleRoundedLinesEx(amount, 1, 8, 1, {163, 139, 84, 180});
      LedgerText(std::to_string(entry.count), amount, 19,
                 entry.count ? kGold : kMuted);
    }
    if (!entry.detail.empty()) {
      Wrapped(entry.detail, body.x + 52, y + 34, body.width - 72, 16, kMuted,
              1);
    }
  }
  EndScissorMode();
  ScrollBar(body, view.scroll, total);
}
void Renderer::DrawSettlements(const Save& save, SummaryView& view,
                               Rectangle body, bool enabled,
                               const std::vector<Npc>& npcs) {
  auto reports = TownReports(save, npcs);
  if (reports.empty()) {
    Wrapped("Explore to discover settlements.", body.x, body.y, body.width, 20,
            kInk, 2);
    return;
  }
  view.selected_city =
      std::clamp(view.selected_city, 0, static_cast<int>(reports.size()) - 1);
  if (enabled && view.keyboard && (MenuUp() || MenuDown())) {
    view.selected_city =
        (view.selected_city + static_cast<int>(reports.size()) +
         (MenuUp() ? -1 : 1)) %
        static_cast<int>(reports.size());
    view.selected_resident = -1;
    view.resident_page = 0;
  }
  float list_width = std::min(220.f, body.width * .32f);
  int shown = std::max(1, static_cast<int>(body.height / 64));
  int first = view.selected_city / shown * shown;
  for (int i = first;
       i < std::min(first + shown, static_cast<int>(reports.size())); ++i) {
    Rectangle row{body.x, body.y + (i - first) * 64.f, list_width - 8, 58};
    DrawRectangleRounded(row, .18f, 8,
                         i == view.selected_city ? Color{76, 100, 61, 255}
                                                 : Color{28, 48, 37, 255});
    Icon("town", {row.x + 8, row.y + 9, 32, 32});
    Wrapped(reports[i].name, row.x + 46, row.y + 7, row.width - 52, 17, kInk,
            1);
    Wrapped(reports[i].owned
                ? "Your town"
                : TreatyName(save.relations[reports[i].city].treaty),
            row.x + 46, row.y + 32, row.width - 52, 16, kMuted, 1);
    if (UiActivate(row, enabled)) {
      view.selected_city = i;
      view.selected_resident = -1;
      view.resident_page = 0;
    }
  }
  const auto& report = reports[view.selected_city];
  int city = report.city;
  float x = body.x + list_width + 8, width = body.width - list_width - 14;
  const auto& town = Settlements()[city];
  const auto& type = GetContent().towns[town.type];
  Wrapped(
      report.name + " · " + report.specialty + " · " + RarityName(town.rarity),
      x, body.y, width, 20, kGold, 2);
  Wrapped(std::string(report.owned ? "Owned by you" : "Independent ruler") +
              " · residents " + std::to_string(report.residents) +
              " · visitors " + std::to_string(report.visitors),
          x, body.y + 58, width, 16, kInk, 2);
  Wrapped("Trust " + std::to_string(save.relations[city].opinion) + " · " +
              TreatyName(save.relations[city].treaty) + " · walls " +
              std::to_string(report.walls) + " (HP " +
              std::to_string(report.wall_health) + ")",
          x, body.y + 105, width, 16, kInk, 2);
  std::string goods = "Specialty goods: ";
  for (int good : type.goods) {
    goods += std::string(GoodName(good)) + " · ";
  }
  Wrapped(goods + " Knowledge: " + report.technology, x, body.y + 152, width,
          16, kMuted, 3);
  Wrapped(TownInfrastructure(save, city), x, body.y + 219, width, 15, kMuted,
          2);
  if (!report.owned) {
    Wrapped(
        "Visit the ruler for diplomacy and the town master for lessons. Jobs "
        "and equipment belong to this independent town.",
        x, body.y + 266, width, 17, kInk, 4);
    return;
  }
  std::vector<const Citizen*> residents;
  for (const auto& citizen : save.citizens) {
    if (citizen.city == city) {
      residents.push_back(&citizen);
    }
  }
  std::sort(residents.begin(), residents.end(),
            [](const auto* a, const auto* b) { return a->npc < b->npc; });
  if (residents.empty()) {
    return;
  }
  const float resident_step = std::max(46.f, TextSize(16) * 2 + 12);
  int roster_rows =
      std::max(1, static_cast<int>((body.height - 375) / resident_step));
  int pages =
      (static_cast<int>(residents.size()) + roster_rows - 1) / roster_rows;
  view.resident_page = std::clamp(view.resident_page, 0, pages - 1);
  Rectangle prev{x, body.y + 263, 90, TextSize(16) + 10},
      next{x + 100, body.y + 263, 90, TextSize(16) + 10};
  auto button = [&](Rectangle box, const std::string& title) {
    DrawRectangleRounded(box, .4f, 8, {49, 76, 52, 255});
    Wrapped(title, box.x + 6, box.y + 5, box.width - 12, 16, kInk, 1);
    return UiActivate(box, enabled);
  };
  if (button(prev, "Previous")) {
    view.resident_page = std::max(0, view.resident_page - 1);
  }
  if (button(next, "Next")) {
    view.resident_page = std::min(pages - 1, view.resident_page + 1);
  }
  for (int i = view.resident_page * roster_rows;
       i < std::min((view.resident_page + 1) * roster_rows,
                    static_cast<int>(residents.size()));
       ++i) {
    const auto& resident = *residents[i];
    auto npc = std::find_if(npcs.begin(), npcs.end(), [&](const auto& n) {
      return n.id == resident.npc;
    });
    float y =
        body.y + 301 + (i - view.resident_page * roster_rows) * resident_step;
    Rectangle row{x, y, width, resident_step - 4};
    DrawRectangleRounded(row, .12f, 8,
                         view.selected_resident == resident.npc
                             ? Color{71, 96, 57, 255}
                             : Color{29, 48, 37, 255});
    Wrapped((npc == npcs.end() ? "Resident " + std::to_string(resident.npc)
                               : npc->name) +
                " · " + resident.state + " · " + resident.job,
            x + 8, y + 3, width - 16, 16, kInk, 1);
    Wrapped(
        (resident.weapon.empty() ? "No weapon" : Weapon(resident.weapon).name) +
            " · " +
            (resident.outfit.empty() ? "No work clothes"
                                     : Outfit(resident.outfit).name),
        x + 8, y + TextSize(16) + 5, width - 16, 16, kMuted, 1);
    if (UiActivate(row, enabled)) {
      view.selected_resident = resident.npc;
      auto weapons = OwnedWeapons(save), outfits = OwnedOutfits(save);
      outfits.insert(outfits.begin(), "");
      view.resident_job =
          static_cast<int>(std::find(ResidentJobs().begin(),
                                     ResidentJobs().end(), resident.job) -
                           ResidentJobs().begin());
      view.resident_weapon = static_cast<int>(
          std::find(weapons.begin(), weapons.end(), resident.weapon) -
          weapons.begin());
      view.resident_outfit = static_cast<int>(
          std::find(outfits.begin(), outfits.end(), resident.outfit) -
          outfits.begin());
    }
  }
  if (view.editable && view.selected_resident >= 0 &&
      GetCitizen(save, view.selected_resident) &&
      GetCitizen(save, view.selected_resident)->city == city) {
    const auto* selected = GetCitizen(save, view.selected_resident);
    if (selected->state != "active") {
      float y = body.y + body.height - 70;
      if (selected->state == "captive") {
        if (button({x, y, width, 42}, "Ransom · " +
                                          std::to_string(selected->ransom) +
                                          " coins · gear returns")) {
          view.requested_ransom = selected->npc;
        }
      } else {
        Wrapped(
            "This resident died. Assigned gear was destroyed; they cannot be "
            "reassigned.",
            x, y, width, 16, kMuted, 2);
      }
      return;
    }
    auto weapons = OwnedWeapons(save), outfits = OwnedOutfits(save);
    outfits.insert(outfits.begin(), "");
    view.resident_job = std::clamp(view.resident_job, 0,
                                   static_cast<int>(ResidentJobs().size()) - 1);
    view.resident_weapon = std::clamp(view.resident_weapon, 0,
                                      static_cast<int>(weapons.size()) - 1);
    view.resident_outfit = std::clamp(view.resident_outfit, 0,
                                      static_cast<int>(outfits.size()) - 1);
    float y = body.y + body.height - 76;
    if (button({x, y, width * .32f - 4, 32},
               ResidentJobs()[view.resident_job]) ||
        (enabled && ActionPressed(InputAction::kResidentJob))) {
      view.resident_job =
          (view.resident_job + 1) % static_cast<int>(ResidentJobs().size());
    }
    if (button({x + width * .32f, y, width * .34f - 4, 32},
               weapons[view.resident_weapon].empty()
                   ? "No weapon"
                   : Weapon(weapons[view.resident_weapon]).name) ||
        (enabled && ActionPressed(InputAction::kResidentWeapon))) {
      view.resident_weapon =
          (view.resident_weapon + 1) % static_cast<int>(weapons.size());
    }
    if (button({x + width * .66f, y, width * .34f - 4, 32},
               outfits[view.resident_outfit].empty()
                   ? "No clothes"
                   : Outfit(outfits[view.resident_outfit]).name) ||
        (enabled && ActionPressed(InputAction::kResidentOutfit))) {
      view.resident_outfit =
          (view.resident_outfit + 1) % static_cast<int>(outfits.size());
    }
    if (button({x, y + 40, std::min(220.f, width), 32}, "Assign · Enter") ||
        (enabled && MenuConfirm())) {
      view.requested_assignment = true;
    }
    if (!view.status.empty()) {
      Wrapped(view.status, x + 230, y + 42, std::max(0.f, width - 230), 16,
              kGold, 1);
    }
  }
}
}  // namespace frontier
