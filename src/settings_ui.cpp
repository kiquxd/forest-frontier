#include "settings_ui.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <vector>

#include "input.hpp"
#include "localization.hpp"
namespace frontier {
namespace {
constexpr Color kBrass{231, 188, 109, 255};
constexpr Color kIvory{249, 236, 202, 255};
constexpr Color kTeal{25, 63, 66, 255};
constexpr Color kInk{12, 31, 36, 255};
struct Section {
  const char* name;
  const char* emblem;
  int first;
  int last;
  Skyline scene;
};
constexpr std::array<Section, 5> kSections = {
    {{"Language", "civic_charter", 0, 0, Skyline::kCastle},
     {"Video", "navigation_school", 1, 5, Skyline::kMill},
     {"Interface", "apprenticeship", 6, 10, Skyline::kNightWatch},
     {"Audio", "sailing", 11, 13, Skyline::kHarbor},
     {"Controls", "engineering", 14, 14, Skyline::kCastle}}};
// Only the view is grouped. Binding conflicts and serialization always use
// the original action index, including older bindings kept for round trips.
const std::array<std::vector<int>, 4>& BindingGroups() {
  static const auto groups = [] {
    using enum InputAction;
    std::array<std::vector<int>, 4> result;
    for (auto action :
         {kUp, kDown, kLeft, kRight, kMap, kManual, kFullscreen, kDebug}) {
      result[0].push_back(static_cast<int>(action));
    }
    for (auto action : {kNation, kResidents, kInventory, kCraft, kHall,
                        kProgress, kQuests, kQuestAction}) {
      result[1].push_back(static_cast<int>(action));
    }
    for (auto action : {kTalk, kGather, kStopOrder}) {
      result[2].push_back(static_cast<int>(action));
    }
    for (int i = 0; i < kInputActions; ++i) {
      if (std::none_of(
              result.begin(), result.begin() + 3, [&](const auto& group) {
                return std::find(group.begin(), group.end(), i) != group.end();
              })) {
        result[3].push_back(i);
      }
    }
    return result;
  }();
  return groups;
}
std::string ActionTitle(int index) {
  const auto& item = InputActions()[index];
  switch (item.action) {
    case InputAction::kGather:
      return "Alt + " + Tr("Work orders");
    case InputAction::kTalk:
      return "Alt + " + Tr("Talk to resident");
    case InputAction::kCraft:
      return Tr("Production");
    case InputAction::kProgress:
      return Tr("Knowledge");
    default:
      return Tr(item.name);
  }
}
bool SettingButton(Renderer& renderer, Rectangle box, const std::string& text,
                   bool selected = false, const std::string& id = {},
                   float inset = 0) {
  bool hover = CheckCollisionPointRec(GetMousePosition(), box);
  const bool key = id.starts_with("key:");
  const bool lit = selected || hover || UiFocused(box);
  if (key) {
    DrawRectangleRounded({box.x, box.y + 4, box.width, box.height}, .32f, 8,
                         lit ? Color{132, 81, 40, 255} : Color{8, 20, 24, 255});
  }
  DrawRectangleRounded(box, .28f, 8,
                       lit ? (key ? kBrass : Color{43, 101, 92, 255}) : kTeal);
  DrawRectangleRoundedLinesEx(box, .28f, 8, 1,
                              lit ? kBrass : Color{104, 132, 119, 255});
  if (key) {
    DrawLine(box.x + 7, box.y + 3, box.x + box.width - 7, box.y + 3,
             {253, 240, 201, 105});
  }
  renderer.LedgerText(
      Tr(text), {box.x + 10, box.y, box.width - 20 - inset, box.height}, 18,
      key && lit ? kInk : kIvory, !id.starts_with("setting:"));
  return UiActivate(box, true,
                    id.empty() ? text.substr(0, text.find(':')) : id);
}
}  // namespace
bool DrawSettingsPanel(Renderer& renderer, SettingsPanel& panel,
                       Settings& settings, const std::filesystem::path& path) {
  float w = static_cast<float>(GetScreenWidth()),
        h = static_cast<float>(GetScreenHeight());
  Rectangle box{40, 110, w - 80, h - 185};
  renderer.PanelFrame(box);
  SetUiNavigationLayer(panel.pending_key < 0 && !panel.capturing);
  renderer.LedgerText(Tr(panel.controls ? "Controls" : "Settings"),
                      {60, 118, w - 530, 44}, 26, {232, 193, 117, 255}, false);
  if (!panel.controls && panel.selection >= 11 && panel.selection <= 13 &&
      SettingButton(renderer, {w - 460, box.y + 8, 200, 44},
                    panel.draft.music_mode == 4 ? "Music: Off" : "Music: On")) {
    panel.draft.music_mode = panel.draft.music_mode == 4 ? 0 : 4;
    panel.notice = "Music changed; Apply to save.";
  }
  bool capture_started = false;
  if (panel.controls) {
    const float rail = std::min(320.f, box.width * .26f);
    const float start = box.x + rail + 36;
    const bool browsing = !panel.capturing && panel.pending_key < 0;
    bool group_changed = false;
    constexpr std::array<const char*, 4> names = {
        "Camera & display", "State", "Alt: keys", "Legacy controls"};
    constexpr std::array<const char*, 4> icons = {
        "navigation_school", "diplomacy", "gathering", "craft_items"};
    for (int group = 0; group < 4; ++group) {
      Rectangle tab{box.x + 16, box.y + 66 + group * 64, rail, 56};
      const bool current = group == panel.binding_group;
      DrawRectangleRounded(tab, .2f, 6,
                           current ? Color{45, 98, 93, 255} : kTeal);
      renderer.Badge(icons[group], {tab.x + 26, tab.y + 28}, 19);
      renderer.LedgerText(Tr(names[group]), {tab.x + 51, tab.y, rail - 57, 56},
                          17, kIvory, false);
      if (browsing &&
          UiActivate(tab, true, "bindings:" + std::to_string(group))) {
        panel.binding_group = group;
        panel.binding_row = 0;
        group_changed = true;
        ClearUiFocus();
      }
    }
    const float art_height = box.height - 344;
    renderer.LandscapePanel({box.x + 16, box.y + 323, rail, art_height},
                            Skyline::kNightWatch);
    const auto& group = BindingGroups()[panel.binding_group];
    auto action = [&]() {
      return static_cast<InputAction>(group.at(panel.binding_row));
    };
    int count = static_cast<int>(group.size());
    const float hint_height =
        std::max(82.f, (Renderer::TextSize(16) + 6) * 3 + 6);
    int rows =
        std::max(1, static_cast<int>((box.height - 90 - hint_height) / 48));
    if (!panel.capturing && panel.pending_key < 0) {
      if (MenuUp()) {
        panel.binding_row = (panel.binding_row + count - 1) % count;
      }
      if (MenuDown()) {
        panel.binding_row = (panel.binding_row + 1) % count;
      }
      if (MenuLeft() || MenuRight()) {
        panel.binding_slot = 1 - panel.binding_slot;
      }
      if (!group_changed && MenuConfirm()) {
        panel.capturing = true;
        capture_started = true;
      }
      if (IsKeyPressed(KEY_DELETE) && panel.binding_slot) {
        SetBinding(panel.draft.bindings, action(), 1, 0, false);
      }
    }
    if (browsing && IsKeyPressed(KEY_PAGE_DOWN)) {
      panel.binding_row = std::min(count - 1, panel.binding_row + rows);
    }
    if (browsing && IsKeyPressed(KEY_PAGE_UP)) {
      panel.binding_row = std::max(0, panel.binding_row - rows);
    }
    int first = panel.binding_row / rows * rows;
    float key_width = std::min(190.f, box.width * .177f);
    const float keys_x = box.x + box.width - 2 * key_width - 20;
    for (int slot = 0; slot < 2; ++slot) {
      renderer.LedgerText(
          Tr(slot ? "Alternate" : "Primary"),
          {keys_x + slot * key_width, box.y + 54, key_width - 8, 30}, 16,
          kBrass);
    }
    renderer.LedgerText(Tr(names[panel.binding_group]) + "   " +
                            std::to_string(first / rows + 1) + " / " +
                            std::to_string((count + rows - 1) / rows),
                        {start, box.y + 54, keys_x - start - 10, 30}, 16,
                        kBrass, false);
    for (int row = first; row < std::min(first + rows, count); ++row) {
      const int i = group[row];
      float y = box.y + 87 + (row - first) * 48;
      DrawRectangleRec(
          {start, y, keys_x - start - 10, 40},
          panel.binding_row == row ? kTeal : Color{25, 54, 57, 160});
      renderer.LedgerText(ActionTitle(i),
                          {start + 12, y, keys_x - start - 30, 40}, 18, kIvory,
                          false);
      const auto& binding = panel.draft.bindings[i];
      for (int slot = 0; slot < 2; ++slot) {
        Rectangle key{box.x + box.width - 2 * key_width - 20 + slot * key_width,
                      y, key_width - 8, 40};
        if (SettingButton(
                renderer, key,
                panel.capturing && panel.binding_row == row &&
                        panel.binding_slot == slot
                    ? "..."
                    : KeyName(slot ? binding.alternative : binding.primary),
                panel.binding_row == row && panel.binding_slot == slot,
                "key:" + InputActions()[i].id + ":" + std::to_string(slot)) &&
            !panel.capturing && panel.pending_key < 0) {
          panel.binding_row = row;
          panel.binding_slot = slot;
          panel.capturing = true;
          capture_started = true;
        }
      }
    }
    if (panel.capturing) {
      renderer.Wrapped(
          Tr("Press a key. Esc cancels. Enter, Esc and paging keys are "
             "reserved for menus."),
          start, box.y + box.height - hint_height, w - start - 60, 16,
          {239, 199, 118, 255}, 3);
      int key = capture_started ? 0 : GetKeyPressed();
      if (key == KEY_ESCAPE || MenuBack()) {
        panel.capturing = false;
        return false;
      } else if (key) {
        if (!ValidBindingKey(key)) {
          panel.notice = "This key is reserved for menus.";
        } else {
          panel.pending_key = key;
          panel.conflict = BindingConflict(panel.draft.bindings, action(),
                                           panel.binding_slot, key);
          if (panel.conflict < 0) {
            SetBinding(panel.draft.bindings, action(), panel.binding_slot, key,
                       false);
            panel.pending_key = -1;
          }
          panel.capturing = false;
        }
      }
    } else {
      renderer.Wrapped(
          Tr(panel.binding_group == 3
                 ? "Kept for key conflicts. These commands are inactive in "
                   "strategy play."
                 : "Up/Down: action · Left/Right: primary/alternate · "
                   "Enter: rebind · "
                   "Del: clear alternate"),
          start, box.y + box.height - hint_height, w - start - 60, 16,
          {165, 187, 157, 255}, 3);
    }
    if (panel.pending_key >= 0) {
      SetUiNavigationLayer(true);
      DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), {0, 0, 0, 190});
      Rectangle dialog{w * .5f - 280, h * .5f - 120, 560, 240};
      DrawRectangleRounded(dialog, .1f, 10, {24, 42, 33, 255});
      renderer.Wrapped(
          KeyName(panel.pending_key) + ": " + ActionTitle(panel.conflict) +
              ". " + Tr("Swap the two bindings?"),
          dialog.x + 20, dialog.y + 20, 520, 20, {237, 223, 181, 255}, 3);
      if (SettingButton(renderer, {dialog.x + 20, dialog.y + 170, 240, 44},
                        "Swap · Enter") ||
          MenuConfirm()) {
        if (!SetBinding(panel.draft.bindings, action(), panel.binding_slot,
                        panel.pending_key, true)) {
          panel.notice =
              "Cannot replace a required primary key with an unbound "
              "alternate.";
        }
        panel.pending_key = -1;
      }
      if (SettingButton(renderer, {dialog.x + 300, dialog.y + 170, 240, 44},
                        "Cancel · Esc") ||
          MenuBack()) {
        panel.pending_key = -1;
        return false;
      }
    }
    if (!panel.capturing && panel.pending_key < 0 &&
        SettingButton(renderer, {w - 420, h - 70, 180, 35}, "Reset controls")) {
      panel.draft.bindings = DefaultBindings();
      panel.notice = "Default controls restored; Apply to save.";
    }
  } else {
    std::vector<std::string> labels = {
        Tr("Fullscreen") + ": " + Tr(panel.draft.fullscreen ? "on" : "off"),
        Tr("Window") + ": " + std::to_string(panel.draft.width) + " x " +
            std::to_string(panel.draft.height),
        Tr("Frame limit") + ": " +
            (panel.draft.fps ? std::to_string(panel.draft.fps)
                             : Tr("uncapped")),
        Tr("Camera zoom") + ": " +
            std::to_string(static_cast<int>(panel.draft.zoom * 100)) + "%",
        Tr("Performance HUD") + ": " + Tr(panel.draft.debug ? "on" : "off"),
        Tr("Text size") + ": " +
            std::to_string(static_cast<int>(panel.draft.text_scale * 100)) +
            "%",
        Tr("Tree contrast") + ": " +
            Tr(panel.draft.high_contrast ? "high" : "standard"),
        Tr("Economy hints") + ": " +
            Tr(panel.draft.economy_hints ? "on" : "off"),
        Tr("Drag sensitivity") + ": " +
            std::to_string(std::lround(panel.draft.drag_sensitivity * 100)) +
            "%",
        Tr("Map inertia") + ": " + Tr(panel.draft.drag_inertia ? "on" : "off"),
        Tr("Background music") + ": " +
            Tr(std::array<const char*, 5>{"Automatic", "Forest", "Harbor",
                                          "Depths",
                                          "off"}[panel.draft.music_mode]),
        Tr("Music volume") + ": " +
            std::to_string(static_cast<int>(panel.draft.music_volume * 100)) +
            "%",
        Tr("Effects volume") + ": " +
            std::to_string(static_cast<int>(panel.draft.effects_volume * 100)) +
            "%"};
    labels.push_back("Keyboard controls");
    const int language = LanguageIndex(panel.draft.language);
    labels.insert(labels.begin(), Tr("Language") + ": " +
                                      std::string(kLanguages[language].name));
    constexpr int count = kSections.size();
    int category = 0;
    for (int i = 0; i < count; ++i) {
      if (panel.selection >= kSections[i].first &&
          panel.selection <= kSections[i].last) {
        category = i;
      }
    }
    const float wheel = CheckCollisionPointRec(GetMousePosition(), box)
                            ? GetMouseWheelMove()
                            : 0;
    const int step = IsKeyPressed(KEY_PAGE_DOWN) || wheel < 0 ? 1
                     : IsKeyPressed(KEY_PAGE_UP) || wheel > 0 ? -1
                                                              : 0;
    if (step) {
      category = (category + step + count) % count;
      panel.selection = kSections[category].first;
    }
    const float tab_width = (box.width - 32) / count;
    for (int i = 0; i < count; ++i) {
      Rectangle tab{box.x + 16 + i * tab_width, box.y + 64, tab_width - 6, 58};
      const auto& section = kSections[i];
      const bool current = i == category;
      DrawRectangleRounded(tab, .2f, 8,
                           current ? Color{48, 108, 97, 255} : kTeal);
      if (current) {
        DrawRectangleRoundedLinesEx(tab, .2f, 8, 1, kBrass);
      }
      renderer.Badge(section.emblem, {tab.x + 29, tab.y + 29}, 22);
      renderer.LedgerText(Tr(section.name),
                          {tab.x + 56, tab.y, tab.width - 60, 58}, 19, kIvory,
                          false);
      if (UiActivate(tab, true, "section:" + std::to_string(i))) {
        category = i;
        panel.selection = section.first;
        panel.notice.clear();
        panel.controls = section.first == 14;
      }
    }
    const auto& section = kSections[category];
    if (MenuDown() || MenuUp()) {
      const int span = section.last - section.first + 1;
      panel.selection = section.first + (panel.selection - section.first +
                                         span + (MenuDown() ? 1 : -1)) %
                                            span;
    }
    const float left = box.x + 20;
    const float width = box.width * .59f;
    const float top = box.y + 143;
    const float available = box.height - 210;
    const float stride = std::min(70.f, available / 5);
    const Rectangle illustration{left + width + 20, top, box.width - width - 60,
                                 available};
    auto scene = section.scene;
    if (category == 3) {
      if (panel.draft.music_mode == 1) {
        scene = Skyline::kMill;
      }
      if (panel.draft.music_mode >= 3) {
        scene = Skyline::kNightWatch;
      }
    }
    renderer.LandscapePanel(illustration, scene);
    DrawRectangleLinesEx(illustration, 1, kBrass);
    const float sample_y = illustration.y + illustration.height * .76f;
    const float emblem_size =
        std::min(illustration.width * .22f, illustration.height * .17f) *
        (category == 1 ? .6f + panel.draft.zoom * .44f : 1.f);
    renderer.Badge(
        section.emblem,
        {illustration.x + illustration.width / 2, sample_y - emblem_size - 9},
        emblem_size);
    const auto sample =
        category == 1   ? std::to_string(panel.draft.width) + " × " +
                              std::to_string(panel.draft.height)
        : category == 3 ? labels[11]
                        : Translate("Forest", language) + "  ·  " +
                              Translate("Turn", language) + " 12";
    renderer.LedgerText(
        sample,
        {illustration.x + 9, sample_y, illustration.width - 18,
         illustration.height * .2f},
        20 * panel.draft.text_scale / ActiveSettings().text_scale,
        panel.draft.high_contrast ? WHITE : kBrass);
    renderer.LedgerText("PgUp/PgDn  ·  " + Tr("Tab: focus · Enter: activate"),
                        {left, box.y + box.height - 58, width, 35}, 16, kBrass,
                        false);
    if (category == 0) {
      for (int i = 0; i < static_cast<int>(kLanguages.size()); ++i) {
        const float gap = std::min(85.f, (available - stride) / 3);
        const Rectangle tile{left + (i % 2) * (width + 10) / 2,
                             top + stride + (i / 2) * gap, (width - 10) / 2,
                             gap - 8};
        if (SettingButton(renderer, tile, std::string(kLanguages[i].name),
                          i == language,
                          "locale:" + std::string(kLanguages[i].code))) {
          panel.draft.language = kLanguages[i].code;
          panel.notice = "Apply to save";
        }
      }
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
      panel.dragging = -1;
    }
    for (int row = section.first; row <= section.last; ++row) {
      Rectangle control{left, top + (row - section.first) * stride, width,
                        stride - 9};
      const bool slider = row == 4 || row == 9 || row == 12 || row == 13;
      const bool toggle =
          row == 1 || row == 5 || row == 7 || row == 8 || row == 10;
      const float rail = std::min(width * .36f, 296.f);
      const float x = control.x + width - rail - 22;
      const float y = control.y + control.height / 2;
      const bool clicked =
          SettingButton(renderer, control, labels[row], panel.selection == row,
                        "setting:" + std::to_string(row),
                        slider   ? rail + 28
                        : toggle ? 78
                                 : 0);
      if (slider) {
        float& value = row == 4    ? panel.draft.zoom
                       : row == 9  ? panel.draft.drag_sensitivity
                       : row == 12 ? panel.draft.music_volume
                                   : panel.draft.effects_volume;
        const float low = row == 4 ? .65f : row == 9 ? .25f : 0.f;
        const float high = row == 4 ? 1.7f : row == 9 ? 2.f : 1.f;
        if (clicked && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
            GetMousePosition().x >= x - 10) {
          panel.dragging = row;
          panel.selection = row;
        }
        if (panel.dragging == row) {
          value = std::clamp(std::round((low + (GetMousePosition().x - x) /
                                                   rail * (high - low)) *
                                        100) /
                                 100,
                             low, high);
        }
        const float fill = rail * (value - low) / (high - low);
        DrawLineEx({x, y}, {x + rail, y}, 6, kInk);
        DrawLineEx({x, y}, {x + fill, y}, 5, kBrass);
        DrawCircleV({x + fill, y}, 10, kInk);
        DrawCircleV({x + fill, y}, 7, kIvory);
      }
      if (toggle) {
        const bool on = row == 1    ? panel.draft.fullscreen
                        : row == 5  ? panel.draft.debug
                        : row == 8  ? panel.draft.economy_hints
                        : row == 10 ? panel.draft.drag_inertia
                                    : panel.draft.high_contrast;
        DrawRectangleRounded({control.x + width - 72, y - 12, 54, 24}, 1, 12,
                             on ? Color{98, 152, 112, 255} : kInk);
        DrawCircleV({control.x + width - (on ? 31 : 59), y}, 9,
                    on ? kIvory : kBrass);
      }
      if (panel.dragging == row) {
        continue;
      }
      if (clicked || (panel.selection == row &&
                      (MenuConfirm() || MenuLeft() || MenuRight()))) {
        panel.selection = row;
        int delta = MenuLeft() ? -1 : 1;
        if (row == 0) {
          const int languages = static_cast<int>(kLanguages.size());
          panel.draft.language =
              kLanguages[(language + delta + languages) % languages].code;
          panel.notice = "Apply to save";
          continue;
        }
        const int i = row - 1;
        if (i == 0) {
          panel.draft.fullscreen = !panel.draft.fullscreen;
        }
        if (i == 1) {
          const std::vector<std::pair<int, int>> sizes = {
              {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}};
          int selected = 0;
          for (int j = 0; j < 4; ++j) {
            if (sizes[j].first == panel.draft.width) {
              selected = j;
            }
          }
          auto size = sizes[(selected + delta + 4) % 4];
          panel.draft.width = size.first;
          panel.draft.height = size.second;
        }
        if (i == 2) {
          const std::vector<int> caps = {30, 60, 120, 144, 0};
          auto it = std::find(caps.begin(), caps.end(), panel.draft.fps);
          int selected =
              it == caps.end() ? 1 : static_cast<int>(it - caps.begin());
          panel.draft.fps = caps[(selected + delta + 5) % 5];
        }
        if (i == 3) {
          panel.draft.zoom =
              std::clamp(panel.draft.zoom + delta * .1f, .65f, 1.7f);
        }
        if (i == 4) {
          panel.draft.debug = !panel.draft.debug;
        }
        if (i == 5) {
          int step =
              static_cast<int>(std::round((panel.draft.text_scale - 1) * 5));
          panel.draft.text_scale = 1 + ((step + delta + 3) % 3) * .2f;
        }
        if (i == 6) {
          panel.draft.high_contrast = !panel.draft.high_contrast;
        }
        if (i == 8) {
          panel.draft.drag_sensitivity = std::clamp(
              panel.draft.drag_sensitivity + delta * .05f, .25f, 2.f);
        }
        if (i == 9) {
          panel.draft.drag_inertia = !panel.draft.drag_inertia;
        }
        if (i == 10) {
          panel.draft.music_mode = (panel.draft.music_mode + delta + 5) % 5;
        }
        if (i == 11) {
          panel.draft.music_volume =
              std::clamp(panel.draft.music_volume + delta * .1f, 0.f, 1.f);
        }
        if (i == 12) {
          panel.draft.effects_volume =
              std::clamp(panel.draft.effects_volume + delta * .1f, 0.f, 1.f);
        }
        if (i == 7) {
          panel.draft.economy_hints = !panel.draft.economy_hints;
        }
        if (i == 13) {
          panel.controls = true;
        }
      }
    }
  }
  if (!panel.capturing && panel.pending_key < 0) {
    if (SettingButton(renderer, {w - 240, box.y + 8, 180, 44}, "Apply", true)) {
      try {
        WriteSettings(path, panel.draft);
        settings = panel.draft;
        ApplyWindowSettings(settings);
        panel.notice = "Settings saved";
      } catch (const std::exception& error) {
        panel.notice = error.what();
      }
    }
    if (SettingButton(renderer, {w - 220, h - 70, 180, 35}, "Back · Esc") ||
        MenuBack()) {
      if (panel.controls) {
        panel.controls = false;
      } else {
        return true;
      }
    }
  }
  if (!panel.notice.empty()) {
    renderer.LedgerText(Tr(panel.notice), {46, h - 70, w - 482, 35}, 16,
                        {232, 198, 126, 255}, false);
  }
  return false;
}
}  // namespace frontier
