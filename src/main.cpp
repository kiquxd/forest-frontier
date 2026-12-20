#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <random>
#include <ratio>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifdef __APPLE__
#include <sys/sysctl.h>
#endif
#ifdef FRONTIER_BUNDLED_COCOA
#include <GLFW/glfw3.h>
#endif

#include "adventure.hpp"
#include "alpine.hpp"
#include "atlas_notes.hpp"
#include "construction.hpp"
#include "dialogue.hpp"
#include "discoveries.hpp"
#include "exchange.hpp"
#include "freight.hpp"
#include "gameplay.hpp"
#include "input.hpp"
#include "json.hpp"
#include "maritime.hpp"
#include "menu.hpp"
#include "nation.hpp"
#include "npc_chat.hpp"
#include "ocean.hpp"
#include "perf.hpp"
#include "progress.hpp"
#include "raylib.h"
#include "render.hpp"
#include "resident_orders.hpp"
#include "rlgl.h"
#include "settings_ui.hpp"
#include "settlement_system.hpp"
#include "strategy.hpp"
#include "vessels.hpp"
#include "world.hpp"

namespace {

static std::vector<std::string> graphics_info;
void ToggleGameFullscreen() {
  static Vector2 windowed{1600, 900};
  if (!IsWindowFullscreen()) {
    windowed = {static_cast<float>(GetScreenWidth()),
                static_cast<float>(GetScreenHeight())};
    int monitor = GetCurrentMonitor();
    // raylib keeps the requested logical size during fullscreen; match the
    // native mode.
    SetWindowSize(GetMonitorWidth(monitor), GetMonitorHeight(monitor));
    ToggleFullscreen();
  } else {
    ToggleFullscreen();
    SetWindowSize(static_cast<int>(windowed.x), static_cast<int>(windowed.y));
  }
}
void StartupTrace(int level, const char* format, va_list args) {
  char line[2048];
  std::vsnprintf(line, sizeof(line), format, args);
  std::string message = line;
  if (message.find("Vendor:") != std::string::npos ||
      message.find("Renderer:") != std::string::npos ||
      message.find("Version:") != std::string::npos) {
    graphics_info.push_back(message);
  }
  if (level >= LOG_WARNING) {
    std::cerr << message << '\n';
  }
}
struct Options {
  int width = 1600;
  int height = 900;
  int port = 8080;
  int frames = 0;
  bool uncapped = false;
  bool benchmark_llm = false;
  bool benchmark_gameplay = false;
  bool no_save = false;
  bool benchmark_expedition = false;
  bool benchmark_community = false;
  bool save_explicit = false;
  bool port_explicit = false;
  bool fullscreen = false;
  bool hidden = false;
  bool strategy_smoke = false;
  bool battle_smoke = false;
  int panel_smoke = 0;
  std::string panel_preview;
  int state_tab_smoke = -1;
  bool exchange_smoke = false;
  bool imports_smoke = false;
  bool tender_smoke = false;
  bool priority_smoke = false;
  std::string news_smoke;
  std::string town_smoke;
  bool direct = false;
  bool debug = true;
  bool dialogues = true;
  int fps = 60;
  float zoom = .8f;
  std::optional<frontier::Vec> spawn;
  std::string preview;
  double benchmark_seconds = 0;
  uint64_t seed = 742019;
  bool seed_explicit{};
  std::filesystem::path settings_path =
      std::string(FRONTIER_ROOT) + "/settings.json";
  std::filesystem::path log_dir = std::string(FRONTIER_ROOT) + "/logs";
  std::filesystem::path save_path =
      std::string(FRONTIER_ROOT) + "/saves/world.json";
  std::filesystem::path screenshot;
};
Options Parse(int argc, char** argv) {
  Options options;
  for (int i = 1; i < argc; i++) {
    std::string arg = argv[i];
    auto value = [&]() -> std::string {
      if (i + 1 >= argc) {
        throw std::runtime_error("Missing value for " + arg);
      }
      return argv[++i];
    };
    if (arg == "--play") {
      options.direct = true;
    } else if (arg == "--hidden") {
      options.hidden = true;
    } else if (arg == "--strategy-smoke") {
      options.hidden = true;
      options.strategy_smoke = true;
    } else if (arg == "--town-smoke") {
      options.hidden = true;
      options.town_smoke = value();
      if (options.town_smoke != "preview" && options.town_smoke != "site" &&
          options.town_smoke != "mine" && options.town_smoke != "quarry") {
        throw std::runtime_error("Choose preview, site, quarry or mine");
      }
    } else if (arg == "--panel-smoke") {
      const auto panel = value();
      const std::vector<std::string> tabs = {
          "residents", "resources", "production", "projects",    "orders",
          "towns",     "growth",    "history",    "construction"};
      auto tab = std::find(tabs.begin(), tabs.end(), panel);
      if (tab != tabs.end()) {
        options.state_tab_smoke = static_cast<int>(tab - tabs.begin());
      } else if (panel == "wardrobe" || panel == "professions") {
        options.state_tab_smoke = 0;
        options.panel_preview = panel;
      } else if (panel == "exchange" || panel == "imports" ||
                 panel == "tender" || panel == "priority" ||
                 panel == "gazette" || panel == "industry" ||
                 panel == "ledger" || panel == "award" || panel == "supply" ||
                 panel == "market" || panel == "mining") {
        options.exchange_smoke = true;
        options.news_smoke = panel;
        options.imports_smoke = panel == "imports";
        options.tender_smoke = panel == "tender";
        options.priority_smoke = panel == "priority";
        options.state_tab_smoke = 4;
      } else if (panel == "foreign" || panel == "directives") {
        options.state_tab_smoke = 5;
      } else if (panel == "chat" || panel == "turning" ||
                 panel == "settings-flow" || panel == "fleet" ||
                 panel == "fleet-map" || panel == "submarine" ||
                 panel == "science-fleet" || panel == "science-map" ||
                 panel == "island" || panel == "island-union" ||
                 panel == "berths" || panel == "port-works" ||
                 panel == "carrier" || panel == "carrier-signed" ||
                 panel == "merchant-line" || panel.starts_with("freight-job") ||
                 panel == "survey-sail" || panel == "survey-map" ||
                 panel == "survey-camp" || panel == "survey-log" ||
                 panel == "survey-report" || panel == "survey-raft" ||
                 panel == "survey-world" || panel == "survey-partners" ||
                 panel == "survey-evacuate" || panel == "survey-globe" ||
                 panel == "survey-city" || panel == "survey-region" ||
                 panel == "survey-ascent" || panel == "survey-summit" ||
                 panel == "ridge" || panel == "ridge-camp" ||
                 panel == "ridge-base" || panel == "discoveries" ||
                 panel == "newspapers" || panel == "opening" ||
                 panel == "staffing" || panel == "navigation" ||
                 panel == "ledger-flow") {
        options.panel_preview = panel;
      } else if (panel != "cover" && panel != "knowledge" &&
                 panel != "manual" && panel != "shortcuts" &&
                 panel != "council" && panel != "home" && panel != "continue" &&
                 panel != "pause" && panel != "language") {
        throw std::runtime_error(
            "Choose a State tab, exchange, gazette, award, ledger, industry, "
            "imports, tender, supply, market, mining, priority, foreign, "
            "directives, manual, turning, cover, knowledge, language, "
            "settings-flow, chat, fleet, fleet-map, science-fleet, "
            "science-map, submarine, island, "
            "island-union, berths, port-works, carrier, carrier-signed, "
            "merchant-line, "
            "freight-job, freight-job-terms, freight-job-signed, survey-sail, "
            "survey-map, survey-camp, survey-log, survey-report, survey-raft, "
            "survey-world, survey-partners, survey-evacuate, survey-ascent, "
            "survey-summit, survey-globe, ridge, ridge-camp, ridge-base, "
            "discoveries, "
            "newspapers, "
            "survey-city, survey-region, "
            "home, "
            "continue, pause, "
            "council or "
            "shortcuts");
      }
      options.hidden = true;
      options.panel_smoke =
          panel == "resources" ? 1
          : panel == "ridge" || panel == "ridge-camp" ||
                  panel == "ridge-base" || panel == "discoveries" ||
                  panel == "newspapers"
              ? 17
          : panel == "fleet" || panel == "fleet-map" || panel == "submarine" ||
                  panel == "science-fleet" || panel == "science-map"
              ? 16
          : panel == "production"                     ? 2
          : panel == "council"                        ? 5
          : panel == "shortcuts" || panel == "chat"   ? 3
          : panel == "pause"                          ? 6
          : panel == "home"                           ? 7
          : panel == "continue"                       ? 8
          : panel == "foreign"                        ? 9
          : panel == "directives"                     ? 10
          : panel == "manual" || panel == "turning"   ? 11
          : panel == "ledger-flow"                    ? 20
          : panel == "navigation"                     ? 19
          : panel == "opening" || panel == "staffing" ? 18
          : panel == "knowledge"                      ? 12
          : panel == "cover"                          ? 13
          : panel == "island" || panel == "island-union" || panel == "berths" ||
                  panel == "port-works" || panel == "carrier" ||
                  panel == "carrier-signed" || panel == "merchant-line" ||
                  panel.starts_with("freight-job") || panel == "survey-sail" ||
                  panel == "survey-map" || panel == "survey-camp" ||
                  panel == "survey-log" || panel == "survey-report" ||
                  panel == "survey-raft" || panel == "survey-world" ||
                  panel == "survey-partners" || panel == "survey-evacuate" ||
                  panel == "survey-globe" || panel == "survey-city" ||
                  panel == "survey-region" || panel == "survey-ascent" ||
                  panel == "survey-summit"
              ? 15
          : panel == "language" || panel == "settings-flow" ? 14
                                                            : 4;
    } else if (arg == "--battle-smoke") {
      options.hidden = true;
      options.battle_smoke = true;
    } else if (arg == "--uncapped") {
      options.uncapped = true;
    } else if (arg == "--fullscreen") {
      options.fullscreen = true;
    } else if (arg == "--benchmark") {
      options.benchmark_seconds = std::stod(value());
      options.no_save = true;
    } else if (arg == "--benchmark-llm") {
      options.benchmark_llm = true;
    } else if (arg == "--benchmark-gameplay") {
      options.benchmark_gameplay = true;
    } else if (arg == "--benchmark-community") {
      options.benchmark_community = true;
      options.benchmark_expedition = true;
      options.benchmark_gameplay = true;
    } else if (arg == "--benchmark-expedition") {
      options.benchmark_expedition = true;
      options.benchmark_gameplay = true;
    } else if (arg == "--spawn") {
      float x = std::stof(value()), y = std::stof(value());
      options.spawn = frontier::Vec{x, y};
      options.no_save = true;
    } else if (arg == "--preview") {
      options.preview = value();
      options.no_save = true;
    } else if (arg == "--no-save") {
      options.no_save = true;
    } else if (arg == "--width") {
      options.width = std::stoi(value());
    } else if (arg == "--height") {
      options.height = std::stoi(value());
    } else if (arg == "--no-llm") {
      options.dialogues = false;
    } else if (arg == "--llm-port") {
      options.port = std::stoi(value());
      options.port_explicit = true;
    } else if (arg == "--frames") {
      options.frames = std::stoi(value());
    } else if (arg == "--seed") {
      options.seed = std::stoull(value());
      options.seed_explicit = true;
    } else if (arg == "--settings") {
      options.settings_path = value();
    } else if (arg == "--log-dir") {
      options.log_dir = value();
    } else if (arg == "--save") {
      options.save_path = value();
      options.save_explicit = true;
    } else if (arg == "--screenshot") {
      options.screenshot = value();
    } else if (arg == "--help") {
      std::cout
          << "forest_frontier [--play] [--seed N] [--save FILE]\n"
             "  [--width N --height N] [--fullscreen] [--uncapped]\n"
             "  [--no-save] [--no-llm] [--llm-port N] [--settings FILE]\n"
             "  [--frames N] [--hidden] [--log-dir DIR] [--screenshot FILE]\n"
             "  [--strategy-smoke] (hidden first order and turn)\n"
             "  [--town-smoke preview|site] (hidden town building workflow)\n"
             "  [--panel-smoke "
             "residents|resources|production|projects|orders|towns|growth|"
             "history|construction|shortcuts|chat|manual|turning|cover|"
             "knowledge|language|"
             "council|pause|"
             "settings-flow|fleet|fleet-map|submarine|island|island-union|"
             "berths|port-works|carrier|carrier-signed|merchant-line|freight-"
             "job|freight-job-terms|freight-job-signed|home|"
             "continue|"
             "foreign] "
             "(hidden "
             "panel)\n"
             "  [--battle-smoke] (hidden guard and wolf encounter)\n"
             "  [--benchmark SECONDS] (temporary strategy render sample)\n";
      std::exit(0);
    } else {
      throw std::runtime_error("Unknown option: " + arg);
    }
  }
  if (options.width < 800 || options.width > 7680 || options.height < 600 ||
      options.height > 4320 || options.port < 1 || options.port > 65535 ||
      options.frames < 0 || !std::isfinite(options.benchmark_seconds) ||
      options.benchmark_seconds < 0) {
    throw std::runtime_error(
        "Invalid window size, port, frames or benchmark duration");
  }
  const int scenarios = options.strategy_smoke + options.battle_smoke +
                        (options.panel_smoke != 0) +
                        !options.town_smoke.empty();
  if (scenarios) {
    options.frames =
        !options.town_smoke.empty()
            ? (options.town_smoke == "preview" ? 60 : 135)
        : options.panel_preview == "ledger-flow"                          ? 80
        : options.panel_preview == "opening"                              ? 58
        : options.panel_preview == "chat"                                 ? 26
        : options.panel_preview == "survey-globe"                         ? 310
        : options.panel_preview == "discoveries"                          ? 310
        : options.panel_preview == "survey-city"                          ? 310
        : options.panel_preview == "settings-flow"                        ? 78
        : options.panel_smoke == 11 && options.panel_preview != "turning" ? 64
        : options.panel_smoke == 3                                        ? 74
        : options.panel_smoke                                             ? 40
        : options.battle_smoke                                            ? 360
                                                                          : 174;
    options.seed = options.town_smoke == "mine" || options.panel_smoke == 15
                       ? 503
                       : 742019;
    options.seed_explicit = true;
    if (options.benchmark_seconds > 0 || scenarios > 1) {
      throw std::runtime_error(
          "Run each hidden smoke separately from other scenarios");
    }
  }
  if (options.hidden) {
    if (options.fullscreen || options.frames <= 0 ||
        (scenarios && !options.preview.empty())) {
      throw std::runtime_error(
          "--hidden requires --frames N and windowed gameplay");
    }
    options.no_save = true;
    options.dialogues = false;
  }
  if (options.benchmark_llm && options.benchmark_seconds <= 0) {
    throw std::runtime_error("--benchmark-llm requires --benchmark SECONDS");
  }
  if (options.benchmark_gameplay && options.benchmark_seconds <= 0) {
    throw std::runtime_error(
        "--benchmark-gameplay requires --benchmark SECONDS");
  }
  if (options.spawn &&
      (!std::isfinite(options.spawn->x) || !std::isfinite(options.spawn->y) ||
       frontier::Length(*options.spawn) > 1e6)) {
    throw std::runtime_error("Invalid spawn");
  }
  const std::vector<std::string> previews = {
      "menu",       "newgame", "saves",     "settings", "controls", "quests",
      "skills",     "clothes", "residents", "houses",   "craft",    "trade",
      "city",       "map",     "talk",      "ruler",    "ship",     "submarine",
      "weapons",    "combat",  "raft",      "canoe",    "skiff",    "cutter",
      "brigantine", "flagship"};
  if (!options.preview.empty() &&
      std::find(previews.begin(), previews.end(), options.preview) ==
          previews.end()) {
    throw std::runtime_error("Unknown preview");
  }
  return options;
}
std::string CpuName() {
#ifdef __APPLE__
  std::array<char, 256> name{};
  size_t size = name.size();
  if (sysctlbyname("machdep.cpu.brand_string", name.data(), &size, nullptr,
                   0) == 0) {
    return name.data();
  }
#else
  std::ifstream f("/proc/cpuinfo");
  std::string line;
  while (std::getline(f, line)) {
    if (line.starts_with("model name")) {
      return line.substr(line.find(':') + 2);
    }
  }
#endif
  return "unknown";
}
// raylib 5 automation IDs update the process-local input state only. Never
// synthesize system events or move the desktop pointer for background tests.
void ClickWidget(int frame, int start, const std::string& id) {
  if (frame == start) {
    const auto box = frontier::UiTargetBounds(id);
    if (!box.width) {
      throw std::runtime_error("Unreachable widget: " + id);
    }
    PlayAutomationEvent(
        {0, 7, {int(box.x + box.width / 2), int(box.y + box.height / 2)}});
    PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
  } else if (frame == start + 1) {
    PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
  }
}
void LedgerSmokeInput(int frame, const frontier::Ui& ui,
                      const frontier::Save& save) {
  auto click = [&](int start, const std::string& id) {
    ClickWidget(frame, start, id);
  };
  auto key = [&](int start, int code) {
    if (frame == start || frame == start + 1) {
      PlayAutomationEvent({0, frame == start ? 2u : 1u, {code}});
    }
  };
  click(5, "strategy:opening-guide");
  click(8, "section:Economy");
  click(11, "destination:Production");
  click(14, "inspect:recipe:axe");
  if (frame == 17 &&
      (ui.catalogue_selection != "recipe:axe" || !save.production.empty())) {
    throw std::runtime_error("Inspection changed production");
  }
  click(17, "recipe:axe");
  key(20, KEY_N);
  // Collapse the plan before expanding Workforce on compact screens.
  click(23, "topic:Turn plan");
  click(26, "topic:Workforce");
  click(29, "topic:Town policy");
  if (frame == 32 &&
      (!ui.town_topics.at("Workforce") || !ui.town_topics.at("Town policy") ||
       ui.town_topics.at("Turn plan") || save.production.size() != 1)) {
    throw std::runtime_error("Independent town topics or queue failed");
  }
  key(32, KEY_PAGE_DOWN);
  key(35, KEY_PAGE_UP);
  key(38, KEY_Y);
  if (frame == 41 && (!ui.government || ui.gov_tab != 1)) {
    throw std::runtime_error("Warehouse hotkey failed");
  }
  key(41, KEY_C);
  if (frame == 44 &&
      (ui.gov_tab != 2 || ui.catalogue_selection != "recipe:axe")) {
    throw std::runtime_error("Lost catalogue selection");
  }
  click(44, "ready-filter");
  click(47, "ready-filter");
  key(50, KEY_ESCAPE);
  if (frame == 53 || frame == 58) {
    PlayAutomationEvent({0, frame == 53 ? 2u : 1u, {KEY_LEFT_ALT}});
  }
  key(55, KEY_G);
  if (frame == 60 &&
      (!ui.government || ui.gov_tab != 6 || !ui.shortcut_tip_seen)) {
    throw std::runtime_error("Tutorial shortcut failed");
  }
  key(60, KEY_ESCAPE);
  key(63, KEY_SPACE);
  if (frame == 67 && (!ui.plan_button.width || !ui.finish_plan_button.width ||
                      save.turn || save.turn_steps)) {
    throw std::runtime_error("Turn review did not restore the decision");
  }
}
void StrategySmokeInput(int frame, const frontier::Ui& ui,
                        const Camera2D& camera,
                        const frontier::Settings& settings) {
  constexpr unsigned kKeyUp = 1, kKeyDown = 2, kMouseUp = 5, kMouseDown = 6,
                     kPosition = 7;
  auto click = [&](int start, int x, int y) {
    if (frame == start) {
      PlayAutomationEvent({0, kPosition, {x, y}});
      PlayAutomationEvent({0, kMouseDown, {MOUSE_BUTTON_LEFT}});
    } else if (frame == start + 1) {
      PlayAutomationEvent({0, kMouseUp, {MOUSE_BUTTON_LEFT}});
    }
  };
  auto key = [&](int start, int code) {
    if (frame == start || frame == start + 1) {
      PlayAutomationEvent({0, frame == start ? kKeyDown : kKeyUp, {code}});
    }
  };
  const int h = GetScreenHeight();
  const int right = GetScreenWidth() - 120;
  // Drag from the town centre without selecting the building. A second
  // gesture on the flat atlas must pan without starting a note.
  static frontier::Vec start;
  const bool atlas = frame >= 119;
  const int phase = frame - (atlas ? 123 : 3);
  const auto center = atlas ? ui.map_center : ui.strategy_camera;
  if (phase == 0) {
    start = center;
    auto test = settings;
    test.drag_inertia = atlas;
    test.drag_sensitivity = 1.5f;
    frontier::SetActiveSettings(test);
    PlayAutomationEvent({0, kPosition, {GetScreenWidth() / 2, h / 2}});
    PlayAutomationEvent({0, kMouseDown, {MOUSE_BUTTON_LEFT}});
  } else if (phase == 1) {
    PlayAutomationEvent(
        {0, kPosition, {GetScreenWidth() / 2 + 60, h / 2 + 20}});
  } else if (phase == 2) {
    PlayAutomationEvent({0, kMouseUp, {MOUSE_BUTTON_LEFT}});
  } else if (phase == 4) {
    const auto pixels =
        atlas ? (start - center) * (std::min(GetScreenWidth() - 120, h - 160) /
                                    (2 * ui.map_range))
              : frontier::Project(start - center) * camera.zoom;
    if (ui.map_journal || ui.government || !ui.command_target.label.empty() ||
        (atlas
             ? (!ui.cartography || ui.globe || pixels.x <= 90 || pixels.y <= 30)
             : frontier::Length(pixels - frontier::Vec{90, 30}) > .5f)) {
      throw std::runtime_error(
          "Map drag selected a target or moved incorrectly: " +
          std::to_string(pixels.x) + ", " + std::to_string(pixels.y));
    }
    frontier::SetActiveSettings(settings);
  }
  key(119, KEY_M);
  key(121, KEY_G);
  key(127, KEY_ESCAPE);
  click(10, 185, 93);
  click(14, 36, 183);
  click(19, 36, 137);
  click(25, ui.work_bounds.x + ui.work_bounds.width / 2,
        ui.work_bounds.y + ui.work_bounds.height / 2);
  click(30, right, h - 150);
  const auto& orders = frontier::WorkOrders();
  const auto berries =
      std::find_if(orders.begin(), orders.end(), [](const auto& order) {
        return order.kind == "gather" && order.good == 2;
      });
  click(35, right,
        ui.order_bounds.y + 49 + 37 * (berries - orders.begin()) + 16);
  key(42, KEY_SPACE);
  key(116, KEY_X);
  const auto nav = ui.header_bounds[2];
  click(130, nav.x + 10 + (nav.width - 20) * .7f, 35);
  key(132, KEY_DOWN);
  key(134, KEY_DOWN);
  key(136, KEY_ENTER);
  for (int index = 0; index < 8; ++index) {
    click(143 + index * 3, 302, 134);
  }
  click(168, 90, 171);
}
void ShortcutSmokeInput(int frame, const frontier::Ui& ui) {
  auto hold = [frame](int key, int start, int end) {
    if (frame == start || frame == end) {
      PlayAutomationEvent({0, frame == start ? 2u : 1u, {key}});
    }
  };
  hold(KEY_LEFT_ALT, 5, 10);
  hold(KEY_G, 7, 8);
  if (frame == 7 && !ui.shortcuts_open) {
    throw std::runtime_error("Left Alt did not open shortcuts");
  }
  if (frame == 9 && (!ui.government || ui.gov_tab != 6 || ui.shortcuts_open)) {
    throw std::runtime_error("Alt+G did not open Growth");
  }
  hold(KEY_ESCAPE, 11, 12);
  if (frame == 13 && ui.Blocked()) {
    throw std::runtime_error("Esc did not close Growth");
  }
  hold(KEY_RIGHT_ALT, 14, 16);
  if (frame == 17 && (ui.shortcuts_open || ui.Blocked())) {
    throw std::runtime_error("Alt release did not return to planning");
  }
  hold(KEY_LEFT_ALT, 18, 21);
  hold(KEY_E, 19, 20);
  hold(KEY_RIGHT_ALT, 23, 26);
  if (frame == 25 &&
      (ui.npc < 0 || !ui.npc_chat || ui.shortcuts_open || !ui.input.empty())) {
    throw std::runtime_error("Shortcut intercepted chat input");
  }
  hold(KEY_ESCAPE, 27, 28);
  hold(KEY_RIGHT_ALT, 30, 34);
  hold(KEY_R, 31, 32);
  if (frame == 33 && (!ui.realm_open || ui.shortcuts_open)) {
    throw std::runtime_error("Realm shortcut failed");
  }
  hold(KEY_LEFT_ALT, 35, 39);
  hold(KEY_V, 36, 37);
  if (frame == 38 && (!ui.realm_open || ui.vessel_preview != 1)) {
    throw std::runtime_error("Fleet shortcut failed");
  }
  if (frame == 40 || frame == 41) {
    const auto nav = ui.header_bounds[2];
    if (frame == 40) {
      PlayAutomationEvent({0, 7, {static_cast<int>(nav.x + 30), 35}});
    }
    PlayAutomationEvent({0, frame == 40 ? 6u : 5u, {MOUSE_BUTTON_LEFT}});
  }
  if (frame == 42 && ui.realm_open) {
    throw std::runtime_error("Normal HUD input did not resume");
  }
  hold(KEY_ESCAPE, 42, 43);
  hold(KEY_LEFT_ALT, 44, 47);
  hold(KEY_R, 45, 46);
  if (frame == 48 && !ui.realm_open) {
    throw std::runtime_error("Realm did not reopen");
  }
  hold(KEY_LEFT_CONTROL, 48, 49);
  if (frame == 50 && !ui.realm_open) {
    throw std::runtime_error("Ctrl closed Realm");
  }
  hold(KEY_ESCAPE, 52, 53);
  if (frame == 54 && (ui.realm_open || ui.Blocked())) {
    throw std::runtime_error("Esc did not return from Realm to planning");
  }
  hold(KEY_ESCAPE, 54, 55);
  if (frame == 56 && !ui.paused) {
    throw std::runtime_error("Esc did not open pause");
  }
  hold(KEY_ESCAPE, 56, 57);
  if (frame == 58 && ui.Blocked()) {
    throw std::runtime_error("Esc did not resume planning");
  }
  hold(KEY_RIGHT_ALT, 59, 75);
}
void TownSmokeInput(int frame, frontier::World& world, frontier::Save& save,
                    const frontier::Ui& ui, const Camera2D& camera,
                    bool from_map) {
  const int city = save.home_city;
  const auto center = frontier::Settlements()[city].pos;
  auto click = [](float x, float y) {
    PlayAutomationEvent(
        {0,
         7,
         {static_cast<int>(std::round(x)), static_cast<int>(std::round(y))}});
    PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
  };
  auto pick = [&](frontier::Vec point, float height) {
    const auto p = frontier::Project(point);
    auto screen = GetWorldToScreen2D({p.x, p.y - height}, camera);
    click(screen.x, screen.y);
  };
  if (frame == 20) {
    for (const auto& skill : frontier::Skills()) {
      save.skills.insert(skill.id);
    }
    save.stocks[city][0] += 20;
    save.stocks[city][1] += 5;
    save.stocks[city][5] += 4;
    if (!frontier::BuildFreightCart(save, city).ok) {
      throw std::runtime_error("Could not stage a cart at the town depot");
    }
    pick(center + frontier::Vec{235, 0}, 35);
  } else if (frame == 24 || frame == 34) {
    if (!ui.government || ui.gov_tab != (frame == 24 ? 1 : 2) ||
        (frame == 34 && !ui.gov_facility)) {
      throw std::runtime_error(frame == 24 ? "Warehouse click failed"
                                           : "Workshop click failed");
    }
    if (frame == 34) {
      for (int i = 0; i < static_cast<int>(frontier::Recipes().size()); ++i) {
        if (frontier::Recipes()[i].result == "axe" &&
            !frontier::QueueProduction(save, i, city, ui.gov_facility).ok) {
          throw std::runtime_error("Could not start workbench job");
        }
      }
    }
    PlayAutomationEvent({0, 2, {KEY_ESCAPE}});
  } else if (frame == 25 || frame == 35) {
    PlayAutomationEvent({0, 1, {KEY_ESCAPE}});
  } else if (frame == 30) {
    for (const auto& f : save.facilities) {
      if (f.city == city && f.kind == "workbench") {
        pick(f.position, 32);
        break;
      }
    }
  } else if (from_map && frame == 40) {
    for (int y = 224; y >= -224; y -= 16) {
      for (int x = 224; x >= -224; x -= 16) {
        const auto point = center + frontier::Vec{float(x), float(y)};
        if (frontier::PickCommandTarget(world, save, point).kind == "ground" &&
            frontier::QuoteConstruction(world, save, city, "house", point).ok) {
          pick(point, 0);
          return;
        }
      }
    }
    throw std::runtime_error("No clear land for Build here");
  } else if (from_map && frame == 44) {
    const auto box = frontier::UiTargetBounds("strategy:build-here");
    if (!box.width) {
      throw std::runtime_error("Build here missing on " +
                               ui.command_target.kind);
    }
    click(box.x + box.width / 2, box.y + box.height / 2);
  } else if (frame == 40) {
    pick(center, 70);
  } else if (frame == 44) {
    if (!ui.government || !ui.town_hall) {
      throw std::runtime_error("Hall click failed");
    }
    const auto box = ui.state_tabs[frontier::kConstructionTab];
    click(box.x + box.width / 2, box.y + box.height / 2);
  } else if (!from_map && frame == 46) {
    const auto box = ui.state_tabs[frontier::kConstructionTab];
    click(box.x + box.width / 2, box.y + box.height / 2);
  } else if (frame == 48) {
    if (ui.gov_tab != frontier::kConstructionTab || !ui.housing_button.width) {
      throw std::runtime_error("Construction catalogue did not open");
    }
    const auto box = ui.housing_button;
    click(box.x + box.width / 2, box.y + box.height / 2);
  } else if (frame == 54) {
    if (ui.build_kind != "house") {
      throw std::runtime_error("Housing placement failed");
    }
    if (from_map) {
      return;
    }
    for (int y = 240; y >= -240; y -= 16) {
      for (int x = 240; x >= -240; x -= 16) {
        const auto point = center + frontier::Vec{static_cast<float>(x),
                                                  static_cast<float>(y)};
        if (frontier::QuoteConstruction(world, save, city, "house", point).ok) {
          pick(point, 0);
          return;
        }
      }
    }
    throw std::runtime_error("No clear housing site");
  } else if (frame == 61) {
    click(GetScreenWidth() / 2 + 90, GetScreenHeight() - 40);
  } else if (frame == 62) {
    PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
  } else if (frame == 65 || frame == 66) {
    PlayAutomationEvent({0, frame == 65 ? 2u : 1u, {KEY_SPACE}});
  } else if (frame == 125) {
    for (const auto& f : save.facilities) {
      if (f.city == city && f.kind == "workbench") {
        const auto p = frontier::Project(f.position);
        const auto screen = GetWorldToScreen2D({p.x, p.y - 32}, camera);
        PlayAutomationEvent(
            {0, 7, {static_cast<int>(screen.x), static_cast<int>(screen.y)}});
        break;
      }
    }
  } else if (frame % 2 == 1 && frame <= 63) {
    PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
  }
}
// This encounter exists only in a fresh, hidden, non-saving test world.
constexpr uint64_t kSmokeWolf = 0xfeed0001;
void CaptureFrame(const std::filesystem::path& path) {
  if (path.empty()) {
    return;
  }
  if (!path.parent_path().empty()) {
    std::filesystem::create_directories(path.parent_path());
  }
  Image screenshot{rlReadScreenPixels(GetRenderWidth(), GetRenderHeight()),
                   GetRenderWidth(), GetRenderHeight(), 1,
                   PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
  if (!screenshot.data) {
    throw std::runtime_error("Cannot read screenshot pixels");
  }
  const bool exported = ExportImage(screenshot, path.c_str());
  UnloadImage(screenshot);
  if (!exported) {
    throw std::runtime_error("Cannot export screenshot");
  }
}
void PrepareSkirmish(frontier::World& world, frontier::Save& save,
                     frontier::Ui& ui) {
  auto* guard = frontier::GetCitizen(save, save.controlled_npc);
  if (!guard) {
    throw std::runtime_error("Missing test guard");
  }
  for (const auto& skill : frontier::Skills()) {
    save.skills.insert(skill.id);
  }
  for (const auto& node : frontier::ResearchNodes()) {
    save.technologies.insert(node.id);
  }
  guard->trained = true;
  guard->job = "guard";
  guard->weapon = "bow";
  ++guard->weapons["bow"];
  ++save.weapon_copies["bow"];
  guard->cargo.ammo = 20;
  frontier::RefreshControlled(save);
  for (int i = 0; i < 32; ++i) {
    const float angle = i * .19634954f;
    const auto position =
        save.player + frontier::Vec{std::cos(angle), std::sin(angle)} * 160;
    if (!world.ActiveAt(position) ||
        !save.visible_surface.contains(frontier::MapCell(position)) ||
        !world.Clear(position, save, 32) ||
        world.SightBlocked(save.player, position, save, true)) {
      continue;
    }
    auto& enemies = world.chunks.at(frontier::ChunkAt(position)).enemies;
    enemies.push_back({kSmokeWolf, position, position, position});
    ui.command_target = frontier::PickCommandTarget(world, save, position);
    if (ui.command_target.resource == kSmokeWolf) {
      return;
    }
    enemies.pop_back();
  }
  throw std::runtime_error("No clear test lane for the guard");
}
void ConfigureWindow(bool hidden) {
  unsigned flags = FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_ALWAYS_RUN;
  if (hidden) {
    flags |= FLAG_WINDOW_HIDDEN | FLAG_WINDOW_UNFOCUSED;
#ifdef FRONTIER_BUNDLED_COCOA
    // Suppress Dock activation before GLFW initializes AppKit.
    glfwInitHint(GLFW_COCOA_MENUBAR, GLFW_FALSE);
#endif
  }
  SetConfigFlags(flags);
}
void PrepareHarbor(frontier::Save& save, const std::string& panel) {
  const bool berths = panel == "berths" || panel == "port-works";
  const int home = save.home_city;
  auto* captain = frontier::GetCitizen(save, save.controlled_npc);
  for (auto& site : save.facilities) {
    if (site.city != home) {
      continue;
    }
    site.kind = "shipyard";
    captain->workplace = site.id;
    captain->position = save.player = site.position + frontier::Vec{0, 70};
    captain->practice["shipyard"] = 1;
    captain->practice["captain"] = 2;
    break;
  }
  auto tick = [&] {
    save.turn_steps = 1;
    frontier::AdvancePorts(save);
    ++save.turn;
    save.turn_steps = 0;
  };
  auto require = [](const frontier::Action& result) {
    if (!result.ok) {
      throw std::runtime_error(result.message);
    }
  };
  save.stocks[home][4] = 100;
  const bool survey = panel.starts_with("survey-");
  const bool circuit = panel == "survey-world" || panel == "survey-globe" ||
                       panel == "survey-city" || panel == "survey-region";
  if (circuit) {
    save.technologies.insert("shipbuilding");
    for (const auto& tech : frontier::ResearchNodes()) {
      save.technologies.insert(tech.id);
    }
    save.stocks[home][4] = 500;
    captain->practice["captain"] = 100;
    int assigned = 0;
    for (auto& c : save.citizens) {
      if (c.city != home || c.npc == captain->npc || c.job == "guard") {
        continue;
      }
      c.position = captain->position;
      c.workplace = captain->workplace;
      c.practice[assigned ? "ship_doctor" : "sailor"] = 2;
      if (++assigned == 2) {
        break;
      }
    }
  }
  const bool landfall = panel == "survey-camp" || panel == "survey-log" ||
                        panel == "survey-report" ||
                        panel == "survey-partners" ||
                        panel == "survey-evacuate" ||
                        panel == "survey-ascent" || panel == "survey-summit";
  if (landfall) {
    save.technologies.insert("cartography");
    save.technologies.insert("astronomy");
    save.technologies.insert("meteorology");
    for (auto& resident : save.citizens) {
      if (resident.city == home && resident.npc != captain->npc &&
          resident.job != "guard") {
        resident.position = captain->position;
        resident.workplace = captain->workplace;
        resident.practice["sailor"] = 2;
        break;
      }
    }
  }
  if (survey) {
    save.technologies.insert("navigation_school");
  }
  save.city_products[home][circuit    ? "vessel:expedition_barque"
                           : landfall ? "vessel:caravel"
                           : survey   ? "vessel:survey_cutter"
                                      : "boat"] = 1;
  require(frontier::BuildPort(save, home));
  for (int n = 0; n < 4; ++n) {
    tick();
  }
  require(frontier::FitHull(save, home,
                            circuit    ? 13
                            : landfall ? 11
                            : survey   ? 10
                                       : 1));
  tick();
  tick();
  if (survey) {
    captain->practice["navigator"] = 2;
    if (circuit) {
      require(frontier::NameHull(save, home, 0, "Evening Star"));
      require(frontier::SendMission(save, home, 0, 1,
                                    frontier::Mission::kCircumnavigate));
      for (int i = 0; i < 600 && save.reports.empty(); ++i) {
        tick();
      }
      if (save.circumnavigator < 0) {
        throw std::runtime_error(
            save.reports.empty() ? "No report" : save.reports.back().result);
      }
    }
    if (landfall) {
      require(frontier::DispatchShip(save, home, -8, 0, 0));
      for (int n = 0; n < 200 && !save.survey_camps[1].y; ++n) {
        tick();
      }
      if (!save.survey_camps[1].y ||
          save.discoverers[1] != save.controlled_npc) {
        throw std::runtime_error("No northern landfall");
      }
      if (panel != "survey-camp") {
        for (int i = 0; i < 350 && save.reports.empty(); ++i) {
          tick();
        }
        if (save.reports.empty()) {
          throw std::runtime_error("No expedition report");
        }
        if (panel == "survey-ascent" || panel == "survey-summit") {
          auto& ship = save.ports.front();
          auto& coast = save.coasts[1];
          coast.surveyed = true;
          coast.summit = frontier::SurveySummit(save, 1);
          save.skills.insert("geology");
          save.stocks[home].fill(400);
          ship.hull = 100;
          for (auto& c : save.citizens) {
            if (c.city == home && c.npc != save.controlled_npc &&
                c.job != "guard" && !c.practice.contains("sailor")) {
              c.position = captain->position;
              c.workplace = captain->workplace;
              c.cargo.pickaxe = true;
              c.practice["climber"] = 8;
              break;
            }
          }
          require(frontier::SendMission(save, home, 0, 1,
                                        frontier::Mission::kAscent));
          for (int i = 0; i < 350 && !ship.log.acclimatization; ++i) {
            tick();
          }
          if (ship.phase != "inland" || !ship.log.acclimatization) {
            throw std::runtime_error("No climbing party");
          }
          if (panel == "survey-summit") {
            for (int i = 0; i < 60 && !coast.ascents; ++i) {
              tick();
            }
            if (!coast.ascents ||
                frontier::Length(save.player - coast.summit) > 1) {
              throw std::runtime_error("No summit");
            }
          }
        }
        if (panel == "survey-evacuate") {
          auto& ship = save.ports.front();
          ship.model = 9;
          ship.hull = 100;
          auto& coast = save.coasts[1];
          coast.surveyed = coast.contact = true;
          coast.trust = coast.stage = 1;
          for (auto& c : save.citizens) {
            if (c.city == home && c.npc != save.controlled_npc &&
                c.job != "guard" && !c.practice.contains("sailor")) {
              c.position = save.survey_camps[1];
              c.workplace = 0;
              c.cargo.axe = true;
              c.practice["docker"] = 1;
              coast.settlers.push_back(c.npc);
              break;
            }
          }
          if (coast.settlers.empty()) {
            throw std::runtime_error("No evacuee");
          }
        }
        if (panel == "survey-partners") {
          save.stocks[home][4] = 500;
          require(frontier::FitHull(save, home, 11));
          tick();
          tick();
          require(frontier::SendMission(save, home, 0, 1,
                                        frontier::Mission::kContact));
          for (int i = 0; i < 350 && !save.coasts[1].contact; ++i) {
            tick();
          }
          if (!save.coasts[1].contact) {
            throw std::runtime_error("No contact");
          }
          for (int i = 0; i < 350 && !save.coasts[1].fleet.second.hull; ++i) {
            tick();
          }
        }
      }
    }
    if (panel == "survey-raft") {
      require(frontier::DispatchShip(save, home, -3, 0, 0));
      auto& ship = save.ports.front();
      for (int i = 0; i < 120 && ship.phase != "unloading"; ++i) {
        tick();
      }
      if (ship.phase != "unloading") {
        throw std::runtime_error("No rescue station");
      }
      ship.phase = "distress";
      ship.log.distress = 1;
      ship.leg = int(ship.course.size()) - 2;
      tick();
      if (save.wrecks.empty() || save.wrecks.back().log.raft_turns != 180) {
        throw std::runtime_error("Missing raft");
      }
    }
    if (panel == "survey-sail") {
      require(frontier::DispatchShip(save, home, -3, 0, 0));
      for (int n = 0; n < 40 && save.ports.front().phase == "loading"; ++n) {
        tick();
      }
    }
    return;
  }
  if (berths) {
    save.stocks[home][0] = 60;
    save.stocks[home][1] = 30;
    require(frontier::BuildPort(save, home, 1));
    for (int n = 0; n < 4; ++n) {
      tick();
    }
    if (panel == "port-works") {
      for (const auto& node : frontier::ResearchNodes()) {
        save.technologies.insert(node.id);
      }
      save.technologies.insert("shipbuilding");
      save.city_products[home]["vessel:cutter"] = 1;
      require(frontier::FitHull(save, home, 7, 1));
    } else {
      save.city_products[home]["boat"] = 1;
      require(frontier::FitHull(save, home, 1, 1));
    }
    tick();
    tick();
  }
  if (panel == "port-works") {
    auto& stock = save.stocks[home];
    stock[0] = 400;
    stock[1] = 320;
    stock[6] = 80;
    for (int stage = 0; stage < frontier::kDryDock; ++stage) {
      require(frontier::UpgradePier(save, home, 0));
      for (int n = 0; n < 4 && save.ports.front().construction; ++n) {
        tick();
      }
    }
    for (int i = 0; i < frontier::kAnnexCount; ++i) {
      require(
          frontier::BuildAnnex(save, home, 0, static_cast<frontier::Annex>(i)));
      for (int n = 0; n < 4 && save.ports.front().construction; ++n) {
        tick();
      }
    }
    require(frontier::ExchangeHull(save, home, 0));
    tick();
    save.city_products[home]["boat"] = 1;
    require(frontier::FitHull(save, home, 1));
    tick();
    tick();
    captain->practice["docker"] = 1;
    require(frontier::HaulPierGoods(save, home, 0, 1, 18, false));
    for (int n = 0; n < 40 && !save.ports.front().works.stored; ++n) {
      tick();
    }
    if (!save.ports.front().works.stored) {
      throw std::runtime_error("No quay cargo");
    }
    return;
  }
  int island = -1;
  for (int city = 0; city < int(save.owners.size()); ++city) {
    if (panel.starts_with("carrier") &&
        std::none_of(save.local_artisans.begin(), save.local_artisans.end(),
                     [city](const auto& c) {
                       return c.city == city && c.practice.contains("captain");
                     })) {
      continue;
    }
    if (frontier::IslandTown(city) &&
        (island < 0 ||
         frontier::Length(frontier::Settlements()[city].pos) <
             frontier::Length(frontier::Settlements()[island].pos))) {
      island = city;
    }
  }
  if (island < 0) {
    throw std::runtime_error("Missing island town");
  }
  save.relations[island] = {75, frontier::Treaty::kAlliance, false};
  if (panel.starts_with("carrier")) {
    save.skills.insert("trading");
  }
  save.region_fund -= 100;
  save.coins += 100;
  require(frontier::DispatchShip(save, home, island, 0, 0, berths ? 1 : 0));
  for (int n = 0; n < 200 && !frontier::IslandDelegation(save, island); ++n) {
    tick();
  }
  if (!frontier::IslandDelegation(save, island)) {
    throw std::runtime_error("No island landing");
  }
  if (panel.starts_with("freight-job")) {
    save.skills.insert("trading");
    require(frontier::SailHome(save, home));
    for (int n = 0; n < 250 && save.ports.front().phase != "berth"; ++n) {
      tick();
    }
    int buyer = -1;
    for (int i = 0; i < int(save.owners.size()); ++i) {
      if (i != island && frontier::IslandTown(i) &&
          (buyer < 0 ||
           frontier::Length(frontier::Settlements()[i].pos) <
               frontier::Length(frontier::Settlements()[buyer].pos))) {
        buyer = i;
      }
    }
    if (buyer < 0) {
      throw std::runtime_error("Need a second freight market");
    }
    save.relations[buyer] = {50, frontier::Treaty::kAlliance, false};
    save.stocks[island][0] = 80;
    save.stocks[buyer][1] = 80;
    require(frontier::DispatchShip(save, home, buyer, 0, 0));
    for (int n = 0; n < 250 && !frontier::IslandDelegation(save, buyer); ++n) {
      tick();
    }
    require(frontier::SailHome(save, home));
    for (int n = 0; n < 250 && save.ports.front().phase != "berth"; ++n) {
      tick();
    }
    if (save.ports.front().hull < 100) {
      require(frontier::FitHull(save, home, 1));
      tick();
      tick();
    }
  }
  if (panel == "merchant-line") {
    save.skills.insert("trading");
    require(frontier::Diplomacy(save, island, 4));
    require(frontier::SailHome(save, home));
    for (int n = 0; n < 200 && save.ports.front().phase != "berth"; ++n) {
      tick();
    }
  }
}
int Play(const Options& options) {
  frontier::Perf perf(options.log_dir);
  if (options.benchmark_gameplay || options.benchmark_expedition ||
      options.benchmark_community || options.benchmark_llm || options.spawn ||
      !options.preview.empty()) {
    throw std::runtime_error(
        "Manual-control preview/autoroute scenarios were retired. "
        "Start a fresh strategy world instead.");
  }
  frontier::Save save;
  const bool existing_world =
      !options.no_save && std::filesystem::exists(options.save_path);
  if (existing_world) {
    save = frontier::LoadSave(options.save_path);
  } else {
    save.seed = options.seed_explicit
                    ? options.seed
                    : (static_cast<uint64_t>(std::random_device{}()) << 32) ^
                          std::random_device{}();
  }
  frontier::ConfigureWorld(save.seed);
  frontier::EnsureCityState(save);
  frontier::InitializeCampaign(save, options.panel_smoke == 15);
  frontier::InitializeAdventure(save);
  frontier::InitializeNation(save);
  if (!existing_world) {
    frontier::FoundBerryGarden(save);
  }
  save.strategy_mode = true;
  if (options.panel_preview == "professions") {
    auto* model = frontier::GetCitizen(save, save.controlled_npc);
    model->practice = {
        {"workbench", 8}, {"farming", 3}, {"reporter", 5}, {"mining", 0}};
  }
  if (options.panel_preview == "wardrobe") {
    auto* model = frontier::GetCitizen(save, save.controlled_npc);
    model->practice = {
        {"workbench", 0}, {"farming", 0}, {"mining", 0}, {"school", 0}};
  }
  if (options.panel_smoke == 20) {
    save.skills.insert({"gathering", "crafting", "tools"});
  }
  if (options.panel_smoke == 15) {
    PrepareHarbor(save, options.panel_preview);
  }
  if (options.panel_smoke == 17) {
    auto* c = frontier::GetCitizen(save, save.controlled_npc);
    const int city = c->city;
    c->position = save.player = frontier::Settlements()[city].pos;
    save.inventory.pickaxe = true;
    save.skills.insert({"gathering", "geology"});
    c->practice["climber"] = 8;
    c->practice["geology"] = 1;
    c->practice["guide"] = 4;
    std::vector<int> party{c->npc};
    for (auto& resident : save.citizens) {
      if (resident.city != city || resident.npc == c->npc ||
          resident.state != "active") {
        continue;
      }
      if (party.size() < (options.panel_preview == "ridge-camp" ||
                                  options.panel_preview == "ridge-base"
                              ? 6u
                              : 2u)) {
        resident.position = c->position;
        resident.practice["porter"] = 1;
        party.push_back(resident.npc);
      } else {
        resident.practice["reporter"] = 0;
        resident.workplace = save.next_entity++;
        save.facilities.push_back(
            {city, "press", resident.position, resident.workplace});
        break;
      }
    }
    save.alpine.kits[city] = 2;
    save.stocks[city][4] = 500;
    for (int dir = 0; dir < 8 && save.alpine.teams.empty(); ++dir) {
      frontier::StartClimb(save, frontier::LocalMountain(save, city, dir),
                           party, 0);
    }
    if (save.alpine.teams.empty()) {
      throw std::runtime_error("No ridge route");
    }
    for (int i = 0;
         i < 100 && !save.alpine.teams.empty() &&
         (options.panel_preview == "ridge-camp"
              ? !save.alpine.teams.front().rest ||
                    frontier::TeamProgress(save.alpine.teams.front()) < .49f
              : frontier::TeamProgress(save.alpine.teams.front()) < .54f);
         ++i) {
      save.turn_steps = 1;
      frontier::AdvanceAlpine(save);
      ++save.turn;
      save.turn_steps = 0;
    }
    if (save.alpine.teams.empty() || save.registry.entries.empty()) {
      throw std::runtime_error("Ridge survey failed");
    }
    if (options.panel_preview == "ridge-base") {
      for (int i = 0; i < 320 && frontier::Climbing(save, c->npc); ++i) {
        save.turn_steps = 1;
        frontier::AdvanceAlpine(save);
        ++save.turn;
        save.turn_steps = 0;
      }
      if (save.alpine.bases.empty() || frontier::Climbing(save, c->npc)) {
        throw std::runtime_error("Base not established");
      }
    }
    if (options.panel_preview == "discoveries" ||
        options.panel_preview == "newspapers") {
      save.stocks[city][3] = 16;
      save.stocks[city][0] = 16;
      for (auto& relation : save.relations) {
        relation.discovered = true;
      }
      const auto it =
          std::find_if(save.registry.entries.begin(),
                       save.registry.entries.end(), [](const auto& pair) {
                         return pair.second.subject.starts_with("Outcrop:");
                       });
      if (it == save.registry.entries.end() ||
          !frontier::ReleaseFinding(save, it->first,
                                    frontier::Disclosure::kHeadline)
               .ok) {
        throw std::runtime_error("Unable to publish outcrop");
      }
      save.turn_steps = 1;
      frontier::AdvanceRegistry(save);
      ++save.turn;
      save.turn_steps = 0;
    }
  }
  if (!IsWindowReady()) {
    SetTraceLogLevel(LOG_INFO);
    SetTraceLogCallback(StartupTrace);
    ConfigureWindow(options.hidden);
    InitWindow(options.width, options.height, "Forest Frontier");
    SetTraceLogLevel(LOG_WARNING);
    SetTraceLogCallback(nullptr);
  }
  if (!IsWindowReady()) {
    throw std::runtime_error("Cannot create window / OpenGL context");
  }
  SetWindowMinSize(900, 650);
  SetExitKey(KEY_NULL);
  SetTargetFPS(options.uncapped ? 0 : options.fps);
  if (options.fullscreen != IsWindowFullscreen()) {
    ToggleGameFullscreen();
  }
  {
    frontier::Renderer renderer;
    if (options.panel_smoke == 16) {
      for (int frame = 0; frame < options.frames; ++frame) {
        BeginDrawing();
        ClearBackground({13, 33, 38, 255});
        if (options.panel_preview == "submarine") {
          renderer.SubmarinePreview(frame / 60.f);
        } else {
          renderer.FleetPreview(save, options.panel_preview.ends_with("fleet"),
                                frame / 60.f,
                                options.panel_preview.starts_with("science-"));
        }
        EndDrawing();
      }
      CaptureFrame(options.screenshot);
      return 0;
    }
    if (options.panel_smoke == 7 || options.panel_smoke == 8) {
      frontier::SaveSlot slot;
      slot.path = "Pine Valley.json";
      slot.save = save;
      slot.owned = std::count(save.owners.begin(), save.owners.end(), 0);
      slot.discovered =
          std::count_if(save.relations.begin(), save.relations.end(),
                        [](const auto& r) { return r.discovered; });
      const int scene = frontier::MenuScene();
      int selection = 0;
      for (int frame = 0; frame < options.frames; ++frame) {
        frontier::BeginUiNavigation("lobby:preview");
        BeginDrawing();
        ClearBackground(BLACK);
        renderer.DrawHome(scene, options.panel_smoke == 8 ? &slot : nullptr,
                          selection);
        frontier::EndUiNavigation();
        EndDrawing();
      }
      CaptureFrame(options.screenshot);
      return 0;
    }
    frontier::World world(save.seed);
    frontier::SyncNationActors(world, save);
    frontier::Gameplay game;
    frontier::Dialogue dialogue(options.port, options.dialogues);
    std::vector<std::vector<frontier::Message>> history(world.npcs.size());
    std::vector<std::string> replies(world.npcs.size());
    for (const auto& [npc, exchanges] : save.npc_memory) {
      if (npc >= 0 && npc < static_cast<int>(history.size())) {
        for (const auto& exchange : exchanges) {
          history[npc].push_back({"user", exchange.user});
          history[npc].push_back({"assistant", exchange.assistant});
        }
        replies[npc] = exchanges.back().assistant;
      }
    }
    frontier::Ui ui;
    if (options.panel_smoke == 15) {
      ui.realm_open = ui.port_open = true;
      ui.vessel_preview = 1;
      if (options.panel_preview == "merchant-line") {
        ui.sea_target = save.ports.back().city;
        ui.sea_good = 1;
        ui.sea_quantity = 4;
        ui.return_amount = 6;
      }
    }
    ui.debug = options.debug;
    const bool city_preview = options.panel_preview == "survey-city";
    const bool region_preview = options.panel_preview == "survey-region";
    const bool atlas_preview = city_preview || region_preview ||
                               options.panel_preview == "survey-globe";
    if (atlas_preview) {
      ui.realm_open = ui.port_open = false;
      ui.cartography = ui.globe = true;
      ui.globe_angles = {-2.f, .26f};
      if (city_preview || region_preview) {
        ui.globe_angles = frontier::GlobeAngles(
            save, frontier::Settlements()[save.home_city].pos);
        ui.globe_zoom = region_preview ? 6.2f : 1;
        world.SyncInfrastructure(save);
      }
      // Staged atlas: a surveyed northern continent and the real track
      // of the completed voyage. Never reveal terrain in a live world.
      for (int y = -475; y < 110; ++y) {
        for (int x = -295; x < 295; ++x) {
          if (std::hypot(x, y + 360) < 114 ||
              std::hypot(x + 184, y + 355) < 97 ||
              std::hypot(x, y + 45) < 156 ||
              std::hypot(x + 35, y + 185) < 104) {
            save.explored.insert({x, y});
          }
        }
      }
    }
    ui.temporary_session = options.no_save;
    ui.benchmark = options.benchmark_seconds > 0;
    ui.summary.caption = "Live world · includes current unsaved progress";
    Camera2D camera{};
    camera.zoom = options.zoom;
    if (options.panel_preview == "survey-summit") {
      ui.realm_open = ui.port_open = false;
      ui.strategy_camera_ready = true;
      ui.strategy_camera = save.player - frontier::Unproject({120, 95});
      camera.zoom = 1.7f;
    }
    if (options.panel_preview == "survey-camp") {
      camera.zoom = 1.6f;
    }
    if (options.panel_preview == "survey-sail" ||
        options.panel_preview == "survey-raft") {
      camera.zoom = 3;
    }
    if (options.panel_preview == "port-works") {
      const auto a = frontier::Harbor(save, save.home_city)->dock;
      const auto b = frontier::Harbor(save, save.home_city, 1)->dock;
      ui.strategy_camera_ready = true;
      ui.strategy_camera = (a + b) * .5f - frontier::Unproject({120, -92});
      camera.zoom =
          std::min(1.55f, GetScreenWidth() * .50f /
                              frontier::Length(frontier::Project(a - b)));
    }
    double sim_accumulator = 0, last_flush = 0, last_save = 0, notice_until = 0;
    double path_ms_total = 0, path_ms_max = 0;
    int plans = 0, frame_count = 0;
    frontier::Clock::time_point session_start = frontier::Clock::now(),
                                last_presentation = session_start;
    auto context = [&] {
      size_t animals = 0, resources = 0, enemies = 0, active_enemies = 0;
      for (auto& [coord, c] : world.chunks) {
        animals += c.animals.size();
        resources += c.resources.size();
        for (auto& enemy : c.enemies) {
          if (!save.defeated.contains(enemy.id)) {
            enemies++;
            if (frontier::Length(enemy.home - save.player) <= 1300) {
              active_enemies++;
            }
          }
        }
      }
      return nlohmann::json{
          {"chunks", world.chunks.size()},
          {"pending_chunks", world.Pending()},
          {"visible_objects", ui.visible},
          {"resident_animals", animals},
          {"resident_resources", resources},
          {"resident_enemies", enemies},
          {"active_enemies", active_enemies},
          {"player", {save.player.x, save.player.y}},
          {"zoom", camera.zoom},
          {"width", GetScreenWidth()},
          {"height", GetScreenHeight()},
          {"framebuffer_width", GetRenderWidth()},
          {"framebuffer_height", GetRenderHeight()},
          {"chunk_generation_count", world.generated_count},
          {"chunk_generation_ms_total", world.generated_ms},
          {"chunk_generation_ms_max", world.max_generation_ms},
          {"harvested", save.harvested.size()},
          {"route", ui.benchmark},
          {"llm_busy", dialogue.Snapshot().busy},
          {"health", save.health},
          {"coins", save.coins},
          {"attacks", game.attacks},
          {"kills", game.kills},
          {"damage_taken", game.damage_taken},
          {"respawns", game.respawns},
          {"collision_frames", game.collisions},
          {"path_plans", plans},
          {"path_ms_total", path_ms_total},
          {"path_ms_max", path_ms_max},
          {"biome",
           frontier::TerrainName(frontier::TerrainAt(save.player, save.seed))},
          {"submerged", save.submerged},
          {"audio_ready", renderer.AudioReady()},
          {"music_mode", frontier::ActiveSettings().music_mode},
          {"music_volume", frontier::ActiveSettings().music_volume},
          {"effects_volume", frontier::ActiveSettings().effects_volume},
          {"map_notes", save.map_notes.size()},
          {"map_open", ui.cartography},
          {"map_overlay", ui.map_overlay},
          {"new_vessels", save.vessels.size()},
          {"visible_surface_cells", save.visible_surface.size()},
          {"known_surface_cells", save.explored.size()},
          {"known_underwater_cells", save.explored_underwater.size()},
          {"home_city", save.home_city},
          {"skills", save.skills.size()},
          {"gathered", save.gathered},
          {"crafted", save.crafted},
          {"game_time", save.game_time},
          {"work_events", game.WorkStats().events},
          {"work_overdue", game.WorkStats().overdue},
          {"work_terrain_chunks", game.WorkStats().terrain_chunks},
          {"craft_wait", frontier::CraftWait(save)},
          {"activity_buildings", save.facilities.size()},
          {"built_roads", save.roads.size()},
          {"tribute_towns", save.tributes.size()},
          {"active_residents", frontier::ActiveResidents(save)},
          {"paused", ui.paused || ui.progression},
          {"summary_tab", ui.progression ? ui.summary.tab : -1},
          {"owned_cities",
           std::count(save.owners.begin(), save.owners.end(), 0)},
          {"quests", save.quests.size()},
          {"resident_jobs", save.citizens.size()},
          {"controlled_resident", save.controlled_npc},
          {"production_jobs", save.production.size()},
          {"production_time", save.production_time},
          {"money_total", frontier::MoneySupply(save)},
          {"outfit", save.outfit_id},
          {"walls", save.walls.size()},
          {"technologies", save.technologies.size()},
          {"weapons", save.inventory.weapons.size()},
          {"oxygen", save.oxygen},
          {"hull", save.hull}};
    };
    perf.Event({{"event", "session_start"},
                {"cpu", CpuName()},
                {"seed", save.seed},
                {"width", options.width},
                {"height", options.height},
                {"graphics", graphics_info},
                {"fps_limit", options.uncapped ? 0 : options.fps},
                {"benchmark_s", options.benchmark_seconds},
                {"benchmark_llm", options.benchmark_llm},
                {"llm_port", options.port},
                {"raylib", RAYLIB_VERSION},
                {"benchmark_expedition", options.benchmark_expedition},
                {"npc_types", frontier::GetContent().npcs.size()},
                {"weapon_types", frontier::GetContent().weapons.size()},
                {"settlements", frontier::Settlements().size()},
                {"recipes", frontier::Recipes().size()},
                {"build", "Release recommended"},
                {"timing_note",
                 "render_submit is CPU only; present_wait includes GPU/driver "
                 "and FPS limiter"}});
    std::cout << "Performance log: " << perf.Path() << '\n';
    auto notify = [&](std::string s, double now) {
      ui.notice = std::move(s);
      notice_until = now + 3;
    };
    auto ask = [&](int id, const std::string& input, double now) {
      if (!options.dialogues) {
        notify("NPC chat is disabled (--no-llm)", now);
        return;
      }
      if (id < 0 || id >= static_cast<int>(world.npcs.size()) ||
          input.empty() || input.size() > frontier::kChatInputBytes ||
          input.find_first_not_of(" \t\r\n") == std::string::npos ||
          dialogue.Snapshot().busy) {
        return;
      }
      history.resize(world.npcs.size());
      replies.resize(world.npcs.size());
      auto messages = history[id];
      while (messages.size() > 4) {
        messages.erase(messages.begin(), messages.begin() + 2);
      }
      messages.push_back({"user", input});
      std::string previous;
      for (const auto& message : messages) {
        if (message.role == "user") {
          previous += "\n" + message.text;
        }
      }
      std::string step;
      if (dialogue.Ask(id,
                       frontier::NpcChatPrompt(world.npcs[id], save, input,
                                               previous, &step),
                       messages)) {
        ui.advice_npc = id;
        ui.advice_step = step;
        history[id].push_back({"user", input});
        replies[id].clear();
        ui.input.clear();
        ui.chat_scroll = 0;
        (void)now;
        perf.Event({{"event", "llm_request"},
                    {"npc_id", id},
                    {"history_messages", history[id].size()},
                    {"max_tokens", 128}});
      }
    };
    frontier::Settings live_settings = frontier::ActiveSettings();
    frontier::SettingsPanel settings_panel;
    bool quit = false, saved_for_exit = false;
    auto production_updated = frontier::Clock::now();
    while (!quit && !WindowShouldClose()) {
      if (options.town_smoke == "mine" || options.town_smoke == "quarry") {
        ui.discovered_towns.clear();
        if (frame_count == 10) {
          const int city = save.home_city;
          auto& d = save.exchange.accounts[city].deposit;
          if (!frontier::ExchangeOrder(save, city, "field").ok) {
            throw std::runtime_error("Mine fixture needs a surveyor");
          }
          auto& site = d.sites[d.target - 6];
          const bool deep = options.town_smoke == "mine";
          d.remaining = deep ? 0 : 6;
          site.built = true;
          d.shaft[d.target - 6] = deep;
          for (int y = -9; y <= 9; ++y) {
            for (int x = -9; x <= 9; ++x) {
              save.explored.insert({x, y});
            }
          }
        }
        if (frame_count == 105) {
          // Start the smoke approach from the camera-facing side so the
          // headframe does not hide the miner's tool animation.
          const auto& field = save.exchange.accounts[save.home_city].deposit;
          const auto& site = field.sites[field.target - 6];
          auto* worker = frontier::GetCitizen(save, field.worker);
          for (auto offset : {frontier::Vec{-16, 80}, frontier::Vec{80, -16},
                              frontier::Vec{24, 80}}) {
            const auto start = frontier::Vec{site.x, site.y} + offset;
            if (worker && world.Clear(start, save)) {
              worker->position = start;
              if (worker->npc == save.controlled_npc) {
                frontier::RefreshControlled(save);
              }
              break;
            }
          }
          frontier::ApproveTowns(save, false);
          if (!frontier::BeginStrategyTurn(save, &world, [](const auto&, int) {
                 return frontier::DayConditions{};
               }).ok) {
            throw std::runtime_error("Could not begin the mine shift");
          }
        }
      } else if (!options.town_smoke.empty()) {
        TownSmokeInput(frame_count, world, save, ui, camera,
                       options.town_smoke == "preview");
      }
      if (options.panel_preview.starts_with("carrier")) {
        if (frame_count == 20 ||
            (options.panel_preview == "carrier-signed" && frame_count == 27)) {
          PlayAutomationEvent(
              {0,
               7,
               {frame_count == 20 ? 180 : 170, frame_count == 20 ? 401 : 365}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 21 || frame_count == 28) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        }
      }
      if (options.panel_preview == "merchant-line" && frame_count == 20) {
        PlayAutomationEvent({0, 7, {167, 362}});
        PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
      } else if (options.panel_preview == "merchant-line" &&
                 frame_count == 21) {
        PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
      }
      if (city_preview) {
        if (frame_count == 10 || frame_count == 11) {
          PlayAutomationEvent({0, frame_count == 10 ? 2u : 1u, {KEY_ENTER}});
        }
        if (frame_count == 20 && ui.globe_zoom < 8) {
          throw std::runtime_error("Town zoom failed");
        }
        const auto town = frontier::Settlements()[save.home_city].pos;
        if (frame_count == 22 || frame_count == 23) {
          PlayAutomationEvent({0, frame_count == 22 ? 2u : 1u, {KEY_T}});
        }
        if (frame_count == 26) {
          if (frontier::Length(frontier::AtlasPoint(save, ui.globe_angles) -
                               town) < 1) {
            throw std::runtime_error("Next town did not change atlas focus");
          }
          ui.globe_angles = frontier::GlobeAngles(save, town);
          ui.globe_zoom = 5.5f;
        }
        if (frame_count == 30) {
          PlayAutomationEvent(
              {0, 7, {GetScreenWidth() / 2, GetScreenHeight() / 2}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 31) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 35) {
          if (ui.globe_zoom < 8 ||
              frontier::Length(frontier::AtlasPoint(save, ui.globe_angles) -
                               town) > 1) {
            throw std::runtime_error("Atlas town click missed the town hall");
          }
          PlayAutomationEvent(
              {0, 7, {GetScreenWidth() / 2, GetScreenHeight() / 2 - 28}});
        }
      }
      if (options.panel_preview == "survey-globe") {
        if (frame_count == 10 || frame_count == 16) {
          PlayAutomationEvent({0, 2, {KEY_G}});
        } else if (frame_count == 11 || frame_count == 17) {
          PlayAutomationEvent({0, 1, {KEY_G}});
        }
        if ((frame_count == 14 && ui.globe) ||
            (frame_count == 20 && !ui.globe)) {
          throw std::runtime_error("Globe/local map switch failed");
        }
        if (frame_count == 24 || frame_count == 30) {
          PlayAutomationEvent(
              {0, 2, {frame_count == 24 ? KEY_EQUAL : KEY_MINUS}});
        } else if (frame_count == 25 || frame_count == 31) {
          PlayAutomationEvent(
              {0, 1, {frame_count == 25 ? KEY_EQUAL : KEY_MINUS}});
        }
        if (frame_count == 28 && ui.globe_zoom <= 1) {
          throw std::runtime_error("Globe zoom failed");
        }
        if (frame_count >= 40 && frame_count < 290) {
          ui.globe_angles.x += .006f;
        }
      }
      if (options.panel_preview == "survey-log" ||
          options.panel_preview == "survey-ascent" ||
          options.panel_preview == "survey-report" ||
          options.panel_preview == "survey-world" ||
          options.panel_preview == "survey-partners" ||
          options.panel_preview == "survey-evacuate") {
        if (frame_count == 12) {
          PlayAutomationEvent({0, 7, {250, 202}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 13) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        }
        if (options.panel_preview == "survey-ascent") {
          ui.ocean_choice = 7;
        } else if (options.panel_preview == "survey-evacuate") {
          ui.ocean_choice = 3;
        } else if (options.panel_preview != "survey-log" && frame_count == 22) {
          PlayAutomationEvent(
              {0,
               7,
               {GetScreenWidth() / 2 +
                    (options.panel_preview == "survey-partners" ? 285 : 145),
                GetScreenHeight() / 2 - 205}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 23) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        }
      }
      if (options.panel_preview == "survey-sail") {
        if (frame_count == 12) {
          PlayAutomationEvent({0, 7, {80, 363}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 13) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 16) {
          save.turn_steps = frontier::kStrategyTurnSteps;
        }
      }
      if (options.panel_preview == "survey-map") {
        if (frame_count == 17 || frame_count == 26) {
          PlayAutomationEvent(
              {0,
               7,
               {frame_count == 17 ? 150 : GetScreenWidth() / 2,
                frame_count == 17 ? 293 : GetScreenHeight() / 2}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 18 || frame_count == 27) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        }
      }
      if (options.panel_preview.starts_with("freight-job")) {
        const bool negotiate = options.panel_preview == "freight-job-terms";
        if (frame_count == 20 ||
            (frame_count == 27 &&
             (negotiate || options.panel_preview == "freight-job-signed"))) {
          PlayAutomationEvent({0,
                               7,
                               {frame_count == 20 ? 274
                                : negotiate       ? 90
                                                  : 217,
                                frame_count == 20 ? 402
                                : negotiate       ? 318
                                                  : 361}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 21 || frame_count == 28) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        }
      }
      if (options.panel_preview == "port-works" && frame_count == 20) {
        PlayAutomationEvent({0, 7, {77, 401}});
        PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
      } else if (options.panel_preview == "port-works" && frame_count == 21) {
        PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
      }
      if (options.panel_preview == "berths" && frame_count == 25) {
        PlayAutomationEvent({0, 7, {262, 172}});
        PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
      } else if (options.panel_preview == "berths" && frame_count == 26) {
        PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
      }
      if (options.panel_preview == "island-union" && frame_count == 25) {
        PlayAutomationEvent({0, 7, {222, 309}});
        PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
      } else if (options.panel_preview == "island-union" && frame_count == 26) {
        PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
      }
      if (options.panel_preview == "discoveries") {
        if (frame_count == 48 || frame_count == 49 || frame_count == 98 ||
            frame_count == 99) {
          PlayAutomationEvent(
              {0,
               frame_count % 2 ? 1u : 2u,
               {frame_count < 90 ? KEY_PAGE_DOWN : KEY_PAGE_UP}});
        }
        if ((frame_count == 88 && ui.field_entry != 1) ||
            (frame_count == 145 && ui.field_entry != 0)) {
          throw std::runtime_error("Archive page turn failed");
        }
      }
      if (options.panel_smoke == 18) {
        // Raylib automation changes the hidden window's input state only.
        if (options.panel_preview == "opening") {
          ClickWidget(frame_count, 32, "strategy:dismiss-guide");
          ClickWidget(frame_count, 35, "section:Knowledge");
          ClickWidget(frame_count, 38, "destination:First 50 turns");
          ClickWidget(frame_count, 41, "strategy:dismiss-guide");
          if ((frame_count == 35 || frame_count == 44) && ui.opening_guide) {
            throw std::runtime_error("Tutorial did not close");
          }
          if (frame_count == 44 || frame_count == 49) {
            PlayAutomationEvent(
                {0, frame_count == 44 ? 2u : 1u, {KEY_LEFT_ALT}});
          }
          if (frame_count == 46 || frame_count == 47) {
            PlayAutomationEvent({0, frame_count == 46 ? 2u : 1u, {KEY_Z}});
          }
        }
        if (frame_count == 10) {
          const auto box = frontier::UiTargetBounds("strategy:farming-guide");
          PlayAutomationEvent(
              {0,
               7,
               {int(box.x + box.width / 2), int(box.y + box.height / 2)}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 11) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 15 || frame_count == 16) {
          if (frame_count == 15 && (!ui.manual_open || ui.book_cover ||
                                    ui.chapter != 7 || ui.book_page)) {
            throw std::runtime_error("Tutorial did not open Farming");
          }
          PlayAutomationEvent({0, frame_count == 15 ? 2u : 1u, {KEY_F1}});
        }
        if (frame_count == 30 &&
            !frontier::UnlockProgress(save, "gathering").ok) {
          throw std::runtime_error("Cannot reach the Farmer lesson");
        }
        if (frame_count == 31 && options.panel_preview == "staffing") {
          const int city = save.home_city;
          save.stocks[city][2] = frontier::CityPopulation(save, city) * 2;
          save.stocks[city][4] = 0;
          const int npc = save.controlled_npc;
          if (!frontier::OrderResident(save, npc, "gather", 0).ok) {
            throw std::runtime_error("Staffing scenario needs a timber order");
          }
          frontier::GetCitizen(save, npc)->order.status =
              frontier::kNoReachableResource;
          const auto hint = frontier::ForecastMeals(save, city);
          if (hint.stalled != npc || hint.relief != npc) {
            throw std::runtime_error("Missing low-food staffing hint");
          }
        }
        if (frame_count == 5 || frame_count == 6) {
          const auto box = ui.advice_bounds;
          PlayAutomationEvent({0, 7, {int(box.x + 60), int(box.y + 72)}});
          PlayAutomationEvent(
              {0, frame_count == 5 ? 6u : 5u, {MOUSE_BUTTON_LEFT}});
        }
        if (frame_count == 26 || frame_count == 27) {
          if (frame_count == 26 && !ui.progression) {
            throw std::runtime_error("Knowledge missing");
          }
          PlayAutomationEvent({0, 7, {GetScreenWidth() - 87, 45}});
          PlayAutomationEvent(
              {0, frame_count == 26 ? 6u : 5u, {MOUSE_BUTTON_LEFT}});
        }
      }
      if (options.panel_smoke == 20) {
        LedgerSmokeInput(frame_count, ui, save);
      } else if (options.panel_smoke == 19) {
        const auto bar = ui.header_bounds[2];
        if (frame_count == 5 || frame_count == 6 || frame_count == 28 ||
            frame_count == 29) {
          const float part = frame_count < 10 ? .1f : .3f;
          PlayAutomationEvent(
              {0, 7, {int(bar.x + 10 + (bar.width - 20) * part), 35}});
          PlayAutomationEvent({0,
                               frame_count == 5 || frame_count == 28 ? 6u : 5u,
                               {MOUSE_BUTTON_LEFT}});
        }
        if (frame_count >= 9 && frame_count <= 16) {
          constexpr std::array keys{KEY_RIGHT, KEY_DOWN, KEY_ENTER, KEY_ESCAPE};
          if (frame_count == 15 && (!ui.government || ui.gov_tab != 2)) {
            throw std::runtime_error("Economy did not open Production");
          }
          PlayAutomationEvent(
              {0, frame_count % 2 ? 2u : 1u, {keys[(frame_count - 9) / 2]}});
        }
      } else if (options.panel_smoke == 3) {
        ShortcutSmokeInput(frame_count, ui);
      } else if (options.panel_smoke && options.panel_smoke != 15 &&
                 (frame_count == 20 || frame_count == 21)) {
        PlayAutomationEvent(
            {0,
             frame_count == 20 ? 2u : 1u,
             {options.panel_smoke == 1 ? KEY_Y
              : options.panel_smoke == 17
                  ? (options.panel_preview.starts_with("ridge") ? KEY_F6
                                                                : KEY_F7)
              : options.panel_smoke == 2  ? KEY_C
              : options.panel_smoke == 6  ? KEY_ESCAPE
              : options.panel_smoke == 11 ? KEY_F1
              : options.panel_smoke == 12 || options.panel_smoke == 18 ? KEY_K
              : options.panel_smoke == 13                              ? KEY_F1
              : options.panel_smoke == 14 ? KEY_ESCAPE
              : (options.panel_smoke == 4 || options.panel_smoke == 10) &&
                      options.state_tab_smoke == 5
                  ? KEY_SPACE
                  : KEY_N}});
      }
      if (options.panel_smoke == 4 && options.state_tab_smoke != 0 &&
          options.state_tab_smoke != 5 &&
          (frame_count == 21 || frame_count == 22)) {
        const auto group = ui.state_tabs.at(options.state_tab_smoke);
        PlayAutomationEvent({0,
                             7,
                             {int(group.x + group.width / 2),
                              int(group.y + group.height / 2)}});
        PlayAutomationEvent(
            {0, frame_count == 21 ? 6u : 5u, {MOUSE_BUTTON_LEFT}});
      }
      if ((options.panel_smoke == 5 ||
           (options.panel_smoke == 4 && options.state_tab_smoke != 5)) &&
          (frame_count == 23 || frame_count == 24)) {
        if (frame_count == 23) {
          const auto box = options.panel_smoke == 5
                               ? ui.council_button
                               : ui.state_tabs.at(options.state_tab_smoke);
          PlayAutomationEvent({0,
                               7,
                               {static_cast<int>(box.x + box.width / 2),
                                static_cast<int>(box.y + box.height / 2)}});
        }
        PlayAutomationEvent(
            {0, frame_count == 23 ? 6u : 5u, {MOUSE_BUTTON_LEFT}});
      }
      if (options.panel_preview == "professions") {
        ClickWidget(frame_count, 27,
                    "professions:" + std::to_string(save.controlled_npc));
        if (frame_count == 32 &&
            (!ui.show_professions || save.turn || save.turn_steps)) {
          throw std::runtime_error("Could not inspect resident practice");
        }
      }
      if (options.panel_preview == "wardrobe" && frame_count >= 27 &&
          frame_count <= 36) {
        if (frame_count % 2) {
          const std::string id =
              "appearance:" + std::to_string(save.controlled_npc);
          const auto box = frontier::UiTargetBounds(
              frame_count == 33   ? id + ":look:school"
              : frame_count == 35 ? id + ":look:farming"
              : frame_count == 31 ? id
                                  : id + ":secondary");
          if (!box.width) {
            throw std::runtime_error("Missing appearance selector");
          }
          PlayAutomationEvent(
              {0,
               7,
               {int(box.x + box.width / 2), int(box.y + box.height / 2)}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
          const auto& skin =
              frontier::GetCitizen(save, save.controlled_npc)->skin;
          if (skin != (frame_count == 30   ? "mining"
                       : frame_count == 34 ? "school"
                                           : "farming") ||
              save.turn || save.turn_steps) {
            throw std::runtime_error("Appearance selection failed at frame " +
                                     std::to_string(frame_count) + ": " + skin);
          }
        }
      }
      if (options.panel_preview == "wardrobe" && frame_count == 37) {
        PlayAutomationEvent({0, 7, {1, 1}});
      }
      if (options.panel_smoke == 4 && options.state_tab_smoke == 4 &&
          frame_count == 25) {
        if (options.exchange_smoke) {
          const auto& panel = options.news_smoke;
          ui.news_article = panel == "tender" || panel == "award"       ? 0
                            : panel == "ledger"                         ? 1
                            : panel == "industry"                       ? 2
                            : panel == "imports" || panel == "priority" ? 3
                                                                        : -1;
          if (panel == "mining") {
            ui.news_article = 4;
            ui.gov_city = save.home_city;
            auto& field = save.exchange.accounts[save.home_city].deposit;
            field.remaining = 0;
            save.city_products[save.home_city]["scrap:6"] = 6;
          }
          if (panel == "supply") {
            ui.news_article = 6;
            ui.board_local = true;
            save.city_tasks.clear();
            for (int i = 0; i < 3; ++i) {
              frontier::CityTask task{};
              task.id = save.next_entity++;
              task.city = save.home_city;
              task.kind = "trade";
              task.good = i;
              task.quantity = 4 + i;
              task.price = 8 + i;
              task.expires = save.game_time + 300 + 60 * i;
              save.city_tasks.push_back(task);
            }
          }
          if (panel == "award" || panel == "gazette") {
            save.turn = 42;
            const int supplier = save.home_city == 1 ? 2 : 1;
            save.exchange.tender = {
                1, 0, 1, frontier::Urgency::kHigh, 12, 0, supplier, 6, 1, 0};
            save.exchange.award = {supplier, 0, 6, 2, 72, 0, 3};
          }
          if (panel == "ledger" || panel == "gazette") {
            save.turn = 78;
            if (panel == "gazette") {
              save.exchange.tender.delivered = 2;
              save.exchange.award.remaining = 1;
              save.exchange.award.due = 102;
            }
            auto& account = save.exchange.accounts[save.home_city];
            account.prior = {37, 27, 0, 10, 0, 0, 0, 0, 0, 10, 20, 0};
            account.latest = {43, 27, 0, 8, 4, 0, 2, 7, 12, 8, 28, 0};
            account.sales = account.boundary.sales = 80;
            account.operations = account.boundary.running = 54;
            account.upkeep = 18;
            account.trade = 4;
            account.change = 2;
            account.boundary.cash = save.treasury[save.home_city];
          }
        }
        if (options.tender_smoke) {
          save.turn = 8;
          save.exchange.tender = {2,  1, 2, frontier::Urgency::kEmergency,
                                  12, 0};
        }
        if (options.priority_smoke) {
          auto& house = save.exchange.houses[0];
          house.kits = 1;
          house.manufactured = 1;
          house.cash -= 2;
          save.exchange.port_wages += 2;
          house.partner = save.home_city;
          house.priority_until = save.turn + 60;
          house.privileges = 1;
          house.collections = house.delivered = 3;
        }
        if (options.imports_smoke) {
          ui.gov_page = 0;
          ui.expanded_offer =
              "offer:port:" + std::to_string(save.home_city) + ":import6";
          for (auto& house : save.exchange.houses) {
            house.kits = 1;
            house.manufactured = 1;
            house.cash -= 2;
            save.exchange.port_wages += 2;
          }
        }
        const int partner = options.news_smoke == "market"
                                ? (save.home_city == 0 ? 1 : 0)
                            : save.home_city == 2 ? 3
                                                  : 2;
        save.relations[partner] = {50, frontier::Treaty::kPeace, true};
        if (options.news_smoke == "market") {
          ui.news_article = 5;
          ui.gov_city = save.home_city;
          save.owners[partner] = partner + 1;
          save.stocks[partner][2] = 100;
          save.stocks[save.home_city][2] = save.stocks[save.home_city][4] = 0;
          const auto start = frontier::Settlements()[partner].pos;
          const auto finish = frontier::Settlements()[save.home_city].pos;
          save.roads.push_back({partner, save.home_city, {start, finish}});
          for (int i = 0; i <= 1000; ++i) {
            save.explored.insert(
                frontier::MapCell(start + (finish - start) * (i / 1000.f)));
          }
          ui.expanded_offer =
              "offer:specialty:" + std::to_string(save.home_city) + ":" +
              std::to_string(partner) + ":in:2";
        }
      }
      if (options.news_smoke == "supply" && frame_count >= 27 &&
          frame_count <= 34) {
        const auto box = ui.first_offer;
        const int phase = (frame_count - 27) % 3;
        if (!phase) {
          if (!box.width || ui.expanded_offer.empty() != (frame_count != 30)) {
            throw std::runtime_error("Supply offer toggle failed");
          }
          PlayAutomationEvent({0,
                               7,
                               {static_cast<int>(box.x + box.width / 2),
                                static_cast<int>(box.y + box.height / 2)}});
        }
        if (phase < 2) {
          PlayAutomationEvent({0, phase == 0 ? 6u : 5u, {MOUSE_BUTTON_LEFT}});
        }
      }
      if (options.panel_smoke == 10) {
        if (frame_count == 27 &&
            !frontier::UiTargetBounds("topic:Governor").width) {
          PlayAutomationEvent({0, 2, {KEY_PAGE_DOWN}});
        } else if (frame_count == 28) {
          PlayAutomationEvent({0, 1, {KEY_PAGE_DOWN}});
        }
        if (frame_count == 24 || frame_count == 30) {
          const auto box = frontier::UiTargetBounds(
              frame_count == 24 ? "topic:Turn plan" : "topic:Governor");
          if (!box.width) {
            throw std::runtime_error("Town topic unreachable at frame " +
                                     std::to_string(frame_count));
          }
          PlayAutomationEvent(
              {0,
               7,
               {int(box.x + box.width / 2), int(box.y + box.height / 2)}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 25 || frame_count == 31) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        }
        if (frame_count == 34 || frame_count == 39) {
          const auto id =
              "town-plan:" + std::to_string(ui.gov_city) + ":delegate";
          if (!ui.government || ui.gov_tab != 5 || ui.council_open ||
              !ui.town_topics.at("Governor") ||
              !frontier::UiTargetBounds(id).width) {
            throw std::runtime_error(
                "Governor controls hidden: open=" +
                std::to_string(ui.town_topics.at("Governor")) +
                " scroll=" + std::to_string(ui.town_scroll));
          }
        }
        if (frame_count == 36 && ui.Blocked()) {
          throw std::runtime_error("Closing Governor exposed another menu");
        }
        if (frame_count >= 34 && frame_count <= 37) {
          PlayAutomationEvent({0,
                               frame_count % 2 ? 1u : 2u,
                               {frame_count < 36 ? KEY_ESCAPE : KEY_N}});
        }
      }
      if (options.panel_smoke == 9 && frame_count == 25) {
        const int town = save.home_city == 2 ? 3 : 2;
        save.relations[town].discovered = true;
        save.turn = 4;
        save.cabinets[town].day = frontier::ResolveExposure(2, false);
        frontier::UpdateObjective(save, town);
        frontier::PlanIndependentWorkshops(save);
        ui.gov_city = town;
        ui.gov_tab = 5;
        ui.gov_page = 0;
      }
      if (options.panel_smoke == 5 && frame_count == 25) {
        if (!ui.council_open) {
          throw std::runtime_error("Council button did not open the chamber");
        }
        ui.council = frontier::Convene(save, save.home_city,
                                       frontier::CouncilRole::kGovernor);
        if (!frontier::ReadAdvice(
                ui.council,
                R"({"choice":"fund","reason":"Keep a reserve for town expenses.","benefit":"More funds stay in town.","risk":"The state has less money for diplomacy."})")) {
          throw std::runtime_error("Council fixture unavailable");
        }
      }
      if (options.battle_smoke) {
        if (frame_count == 25) {
          PrepareSkirmish(world, save, ui);
        }
        if (frame_count == 30) {
          CaptureFrame(options.screenshot);
          const auto box = ui.order_bounds;
          PlayAutomationEvent({0,
                               7,
                               {static_cast<int>(box.x + box.width / 2),
                                static_cast<int>(box.y + box.height - 32)}});
          PlayAutomationEvent({0, 6, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 31) {
          PlayAutomationEvent({0, 5, {MOUSE_BUTTON_LEFT}});
        } else if (frame_count == 34) {
          const auto* guard = frontier::GetCitizen(save, save.controlled_npc);
          if (!guard || guard->order.kind != "attack" ||
              guard->order.target != kSmokeWolf) {
            throw std::runtime_error(
                "Attack button failed to issue the target order");
          }
          PlayAutomationEvent({0, 2, {KEY_SPACE}});
        } else if (frame_count == 35) {
          PlayAutomationEvent({0, 1, {KEY_SPACE}});
        }
      }
      if (options.strategy_smoke) {
        StrategySmokeInput(frame_count, ui, camera, live_settings);
        if (frame_count == 116 || frame_count == 119) {
          const auto* resident =
              frontier::GetCitizen(save, save.controlled_npc);
          if (!resident || save.turn != 1 || save.turn_steps ||
              (frame_count == 116 ? resident->order.kind != "gather" ||
                                        resident->order.good != 2
                                  : resident->order.kind != "idle")) {
            throw std::runtime_error(
                "Stop shortcut failed at frame " + std::to_string(frame_count) +
                " " + (resident ? resident->order.kind : "missing") + " turn " +
                std::to_string(save.turn) + " blocked " +
                std::to_string(ui.Blocked()) + " picker " +
                std::to_string(ui.work_picker) + " " + ui.strategy_status);
          }
        }
        if (frame_count == 16 || frame_count == 21) {
          const auto residents = frontier::FindResidents(save, "");
          const int expected = frame_count == 16 ? 1 : 0;
          if (!ui.roster_folded || residents.size() < 2 ||
              residents[expected] != save.controlled_npc ||
              !ui.command_target.label.empty()) {
            throw std::runtime_error("Compact roster selection failed");
          }
        }
      }
      // Personal orders now leave a town decision outstanding. Exercise
      // the actual Approve control before returning to the planning map.
      const int review_frame = options.strategy_smoke         ? 45
                               : options.battle_smoke         ? 37
                               : options.town_smoke == "site" ? 68
                                                              : -1;
      if (review_frame >= 0) {
        const int offset = frame_count - review_frame;
        const bool quick = options.strategy_smoke;
        if (offset == 0) {
          const auto box = quick ? ui.finish_plan_button : ui.plan_button;
          if (!ui.government || !box.width) {
            throw std::runtime_error("Town review missing after order");
          }
          PlayAutomationEvent(
              {0,
               7,
               {int(box.x + box.width / 2), int(box.y + box.height / 2)}});
          PlayAutomationEvent({0, 6u, {MOUSE_BUTTON_LEFT}});
        } else if (offset == 1) {
          PlayAutomationEvent({0, 5u, {MOUSE_BUTTON_LEFT}});
        }
        if (!quick && offset >= 2 && offset <= 5) {
          PlayAutomationEvent(
              {0, offset % 2 ? 1u : 2u, {offset < 4 ? KEY_ESCAPE : KEY_SPACE}});
        }
      }
      if (options.panel_smoke == 14 && frame_count >= 24 && frame_count <= 27) {
        PlayAutomationEvent({0,
                             frame_count % 2 ? 1u : 2u,
                             {frame_count < 26 ? KEY_UP : KEY_ENTER}});
      }
      if (options.panel_preview == "settings-flow" && frame_count >= 30) {
        // Change only the draft; capture and cancel a State binding, then
        // adjust both drag options without writing preferences.
        constexpr std::array keys = {
            KEY_PAGE_DOWN, KEY_DOWN,    KEY_RIGHT,   KEY_PAGE_DOWN, KEY_RIGHT,
            KEY_PAGE_DOWN, KEY_DOWN,    KEY_RIGHT,   KEY_PAGE_DOWN, KEY_ENTER,
            KEY_TAB,       KEY_TAB,     KEY_ENTER,   KEY_ENTER,     KEY_ESCAPE,
            KEY_ESCAPE,    KEY_PAGE_UP, KEY_PAGE_UP, KEY_UP,        KEY_RIGHT,
            KEY_UP,        KEY_RIGHT};
        const int index = (frame_count - 30) / 2;
        if (frame_count == 58 &&
            (!settings_panel.capturing || settings_panel.binding_group != 1)) {
          throw std::runtime_error("State key capture did not start");
        }
        if (frame_count == 60 &&
            (settings_panel.capturing || !settings_panel.controls)) {
          throw std::runtime_error("Cancel must only leave key capture");
        }
        if (index < static_cast<int>(keys.size())) {
          PlayAutomationEvent({0, frame_count % 2 ? 1u : 2u, {keys[index]}});
        }
      }
      if (options.panel_smoke == 13 &&
          (frame_count == 24 || frame_count == 25)) {
        PlayAutomationEvent({0, frame_count == 24 ? 2u : 1u, {KEY_LEFT}});
      }
      if (options.panel_smoke == 11 &&
          (frame_count == 24 || frame_count == 25)) {
        PlayAutomationEvent({0, frame_count == 24 ? 2u : 1u, {KEY_SPACE}});
      }
      if (options.panel_smoke == 11 && frame_count >= 26 && frame_count < 34) {
        PlayAutomationEvent({0, frame_count % 2 ? 1u : 2u, {KEY_DOWN}});
      }
      if (options.panel_smoke == 11 && options.panel_preview.empty() &&
          frame_count >= 34 && frame_count < 38) {
        PlayAutomationEvent({0,
                             frame_count % 2 ? 1u : 2u,
                             {frame_count < 36 ? KEY_DOWN : KEY_UP}});
      }
      const double now = frontier::ElapsedMilliseconds(session_start) / 1000;
      float dt = std::clamp(GetFrameTime(), .00001f, .05f);
      const auto update_start = frontier::Clock::now();
      const double production_elapsed =
          std::chrono::duration<double>(update_start - production_updated)
              .count();
      production_updated = update_start;
      const int completed_items =
          save.strategy_mode
              ? 0
              : frontier::TickProduction(save, production_elapsed);
      if (completed_items > 0) {
        ui.gov_status =
            "Production finished: " + std::to_string(completed_items) +
            " item(s) added to city resources";
        perf.Event(
            {{"event", "production_finished"}, {"items", completed_items}});
      }
      game.moving = false;
      if (now > notice_until) {
        ui.notice.clear();
      }
      if (!ui.pending_notice.empty()) {
        notify(ui.pending_notice, now);
        ui.pending_notice.clear();
      }
      frontier::Reply completed;
      if (dialogue.TakeCompletion(completed)) {
        if (completed.npc_id == frontier::kCouncilSpeaker) {
          ui.council_pending = false;
          if (!completed.error.empty() ||
              !frontier::ReadAdvice(ui.council, completed.text)) {
            ui.gov_status =
                "No valid proposal. Check the local model and retry.";
          } else if (ui.gov_city == ui.council.city && ui.gov_tab == 5) {
            ui.gov_page = 0;
            ui.gov_status =
                "Council reply ready. Review the terms before deciding.";
          }
        } else if (completed.error.empty()) {
          if (!history[completed.npc_id].empty() &&
              !frontier::StoreChatExchange(
                  save, completed.npc_id, history[completed.npc_id].back().text,
                  completed.text)) {
            notify(
                "Conversation exchange could not be saved; it stays in session",
                now);
          }
          history[completed.npc_id].push_back({"assistant", completed.text});
          while (history[completed.npc_id].size() > 8) {
            history[completed.npc_id].erase(
                history[completed.npc_id].begin(),
                history[completed.npc_id].begin() + 2);
          }
          replies[completed.npc_id] = completed.text;
        } else {
          if (ui.npc == completed.npc_id && ui.input.empty() &&
              !history[completed.npc_id].empty()) {
            ui.input = history[completed.npc_id].back().text;
          }
          if (!history[completed.npc_id].empty() &&
              history[completed.npc_id].back().role == "user") {
            history[completed.npc_id].pop_back();
          }
          replies[completed.npc_id] =
              "No reply received. Check the local model server and try again.";
        }
        perf.Event(
            {{"event", "llm_result"},
             {"npc_id", completed.npc_id},
             {"ok", completed.error.empty()},
             {"error", completed.error},
             {"total_ms", completed.total_ms},
             {"first_token_ms", completed.first_token_ms},
             {"prompt_tokens", completed.prompt_tokens},
             {"output_tokens", completed.output_tokens},
             {"prompt_ms", completed.prompt_ms},
             {"generation_ms", completed.generation_ms},
             {"output_tokens_per_s",
              completed.generation_ms > 0
                  ? completed.output_tokens * 1000 / completed.generation_ms
                  : 0}});
      }
      // The book owns the whole input frame, including the key that closes it.
      const bool book_key =
          frontier::ActionPressed(frontier::InputAction::kManual);
      if (ui.manual_open ||
          (book_key && save.strategy_mode && !save.turn_steps &&
           !ui.Blocked() && ui.build_kind.empty() && !ui.shortcuts_open)) {
        const bool close = ui.manual_open && (book_key || frontier::MenuBack());
        ui.manual_open = true;
        frontier::BeginUiNavigation(ui.book_cover ? "book-cover" : "manual");
        BeginDrawing();
        renderer.DrawManual(ui);
        frontier::EndUiNavigation();
        EndDrawing();
        if (close) {
          ui.manual_open = false;
        }
        if (!ui.manual_open) {
          renderer.CloseManual();
        }
        last_presentation = frontier::Clock::now();
        ++frame_count;
        if ((options.frames > 0 && frame_count >= options.frames) ||
            (options.benchmark_seconds > 0 &&
             now >= options.benchmark_seconds)) {
          quit = true;
        }
        continue;
      }
      // One choice per hold. Never capture Option during text entry or when
      // the player has explicitly bound that modifier to another action.
      const auto held = [](int key) {
        const auto& bindings = frontier::ActiveSettings().bindings;
        return IsKeyDown(key) &&
               std::none_of(bindings.begin(), bindings.end(),
                            [key](auto binding) {
                              return binding.primary == key ||
                                     binding.alternative == key;
                            });
      };
      if (!held(KEY_LEFT_ALT) && !held(KEY_RIGHT_ALT)) {
        ui.shortcuts_open = ui.shortcuts_used = false;
      } else if (!ui.shortcuts_used) {
        if (!ui.shortcuts_open) {
          ui.shortcut_start = now;
        }
        ui.shortcuts_open = save.strategy_mode && !save.turn_steps &&
                            !ui.Blocked() && ui.build_kind.empty();
        if (ui.shortcuts_open && ui.opening_guide) {
          ui.shortcut_tip_seen = true;
        }
        ui.shortcuts_used = !ui.shortcuts_open;
      }
      if (save.strategy_mode && !save.turn_steps && ui.GlobeVisible() &&
          IsKeyPressed(KEY_F6)) {
        const auto cursor = frontier::AtlasPoint(save, ui.globe_angles);
        ui.field_peak = frontier::AtlasMountain(save, cursor);
        if (const auto* base = frontier::AtlasBase(save, cursor)) {
          ui.cartography = ui.globe = false;
          ui.field_peak = base->peak;
          ui.field_page = 5;
          ui.field_follow = ui.field_camp = true;
          ui.field_pan_x = 0;
          ui.field_zoom = 3.5f;
          ui.field_status.clear();
        } else if (ui.field_peak.height) {
          ui.cartography = ui.globe = false;
          ui.field_page = 0;
          ui.field_status = "Atlas target · return to local routes with Route";
        } else {
          notify("Center a mountain", now);
        }
      } else if (save.strategy_mode && !save.turn_steps && !ui.Blocked() &&
                 !ui.shortcuts_open && ui.build_kind.empty() &&
                 (IsKeyPressed(KEY_F6) || IsKeyPressed(KEY_F7))) {
        const bool active =
            std::any_of(save.alpine.teams.begin(), save.alpine.teams.end(),
                        [](const auto& t) { return !t.state; }) ||
            std::any_of(
                save.ports.begin(), save.ports.end(), [](const auto& p) {
                  return p.log.mission == frontier::Mission::kAscent &&
                         (p.phase == "inland" || p.phase == "back to camp");
                });
        ui.field_page = IsKeyPressed(KEY_F7) ? 2 : active ? 1 : 0;
        if (options.panel_preview == "ridge-base") {
          ui.field_page = 5;
          ui.field_peak = save.alpine.bases.begin()->second.peak;
        }
        if (options.panel_preview == "ridge-camp" ||
            options.panel_preview == "ridge-base") {
          ui.field_camp = true;
          ui.field_zoom = 3.5f;
        }
        if (options.panel_preview == "newspapers") {
          ui.field_page = 4;
          ui.international = true;
        }
        ui.field_status.clear();
      }
      const bool modal_at_input = ui.Blocked();
      frontier::BeginUiNavigation(
          ui.navigation_section >= 0
              ? "navigation:" + std::to_string(ui.navigation_section)
          : ui.field_page >= 0 ? "field:" + std::to_string(ui.field_page)
          : ui.shortcuts_open  ? "shortcuts"
          : ui.settings_open
              ? "world-settings:" + std::to_string(settings_panel.controls)
          : ui.paused      ? "pause"
          : ui.ocean_open  ? "ocean:" + std::to_string(ui.ocean_page)
          : ui.progression ? "knowledge"
          : ui.government && ui.gov_tab == 5 && ui.council_open
              ? "council:" + std::to_string(ui.gov_city) + ":" +
                    ui.council.choice
          : ui.government  ? "state:" + std::to_string(ui.gov_tab) + ":" +
                                 std::to_string(ui.gov_page)
          : ui.map_journal ? "map-journal:" + std::to_string(ui.note_edit)
          : !ui.build_kind.empty() ? "construction:" + ui.build_kind
          : ui.planting_good >= 0
              ? "planting:" + std::to_string(ui.planting_good)
          : ui.resident_route_npc >= 0
              ? "resident-route:" + std::to_string(ui.resident_route_npc)
          : ui.road_edit      ? "roads"
          : ui.GlobeVisible() ? "globe"
          : ui.cartography    ? "map"
          : ui.npc >= 0       ? "conversation:" + std::to_string(ui.npc) +
                                    (ui.npc_chat ? ":chat" : ":services")
          : ui.Blocked()      ? "equipment-menu"
                              : "world",
          !ui.settings_open || !settings_panel.capturing);
      const bool discovery_was_open = !ui.discovered_towns.empty();
      const bool text_entry_active =
          ui.navigation_section >= 0 || ui.field_page >= 0 || ui.ocean_open ||
          ui.shortcuts_open || !ui.build_kind.empty() ||
          (ui.government &&
           ((ui.gov_tab >= 0 && ui.gov_tab <= 4) || ui.gov_tab == 7) &&
           ui.state_search_focus) ||
          (ui.npc >= 0 && ui.npc_chat);
      if (!discovery_was_open && !text_entry_active && !ui.settings_open &&
          !ui.map_journal && !ui.RouteEditing() &&
          frontier::ActionPressed(frontier::InputAction::kDebug)) {
        ui.debug = !ui.debug;
      }
      if (!discovery_was_open && !text_entry_active && !ui.settings_open &&
          frontier::ActionPressed(frontier::InputAction::kFullscreen)) {
        ToggleGameFullscreen();
      }
      const bool settings_was_open = ui.settings_open;
      const bool pause_was_active =
          discovery_was_open || ui.paused || ui.progression;
      if (save.nation && !discovery_was_open && ui.request_control >= 0) {
        auto result = frontier::SelectResident(save, ui.request_control);
        notify(result.message, now);
        ui.request_control = -1;
        if (result.ok) {
          ui.strategy_camera = save.player;
          ui.strategy_cursor = save.player;
          ui.government = false;
          frontier::SyncNationActors(world, save);
        }
      }
      if (save.nation && save.turn_steps == 0 && !discovery_was_open &&
          !text_entry_active && !ui.settings_open && !ui.map_journal &&
          !ui.RouteEditing()) {
        bool state_key =
            frontier::ActionPressed(frontier::InputAction::kNation);
        bool resident_key =
            frontier::ActionPressed(frontier::InputAction::kResidents);
        bool inventory_key =
            frontier::ActionPressed(frontier::InputAction::kInventory);
        bool projects_key =
            frontier::ActionPressed(frontier::InputAction::kQuests) ||
            (ui.npc < 0 &&
             frontier::ActionPressed(frontier::InputAction::kQuestAction));
        bool production_key =
            frontier::ActionPressed(frontier::InputAction::kCraft);
        bool hall_key = frontier::ActionPressed(frontier::InputAction::kHall);
        if (state_key || resident_key || inventory_key || projects_key ||
            production_key || hall_key) {
          int local = frontier::CityAt(save, save.player);
          bool near_hall =
              local >= 0 &&
              frontier::Length(save.player -
                               (frontier::Settlements()[local].pos +
                                frontier::Vec{55, 55})) < 90;
          if (hall_key && !near_hall && !save.strategy_mode) {
            notify("Approach a town hall entrance", now);
          } else {
            frontier::StoreControlled(save);
            ui.government = !ui.government || ui.gov_tab != 5 || resident_key ||
                            inventory_key || projects_key || production_key ||
                            hall_key;
            ui.town_hall = hall_key;
            ui.council_open = false;
            ui.state_search_focus = false;
            ui.gov_city = local >= 0 ? local : save.home_city;
            ui.gov_tab = resident_key               ? 0
                         : inventory_key            ? 1
                         : production_key           ? 2
                         : projects_key || hall_key ? 3
                                                    : 5;
            ui.gov_page = 0;
            ui.gov_facility = 0;
            ui.gov_status.clear();
            ui.paused = ui.progression = ui.crafting = ui.trading = ui.civic =
                ui.equipment = ui.cartography = ui.wardrobe = ui.journal =
                    false;
            ui.npc = -1;
            world.talking_npc = -1;
          }
        }
      }
      if (frontier::MenuBack() && !ui.settings_open) {
        if (ui.shortcuts_open) {
          ui.shortcuts_used = true;
        } else if (discovery_was_open) {
          perf.Event({{"event", "discovery_dismissed"},
                      {"city", ui.discovered_towns.front()}});
          ui.discovered_towns.erase(ui.discovered_towns.begin());
        } else if (ui.navigation_section >= 0) {
          ui.navigation_section = -1;
          frontier::ClearUiFocus();
        } else if (ui.field_page >= 0) {
          ui.field_page = -1;
          frontier::ClearUiFocus();
        } else if (ui.ocean_open) {
          ui.ocean_open = false;
          frontier::ClearUiFocus();
        } else if (!ui.build_kind.empty()) {
          ui.build_kind.clear();
          ui.strategy_status = "Construction preview closed";
          frontier::ClearUiFocus();
        } else if (ui.government && ui.council_open) {
          ui.council_open = false;
        } else if (ui.government) {
          ui.government = false;
          if (save.nation && !frontier::HasControlled(save)) {
            ui.paused = true;
            ui.pause_selection = 0;
          }
        } else if (ui.RouteEditing()) {
          ui.survey_city = -1;
          ui.survey_points.clear();
          ui.resident_route_npc = -1;
          ui.planting_good = -1;
          ui.resident_route_points.clear();
          ui.road_edit = false;
          ui.road_replacing = -1;
          ui.road_points.clear();
        } else if (ui.map_journal) {
          ui.map_journal = false;
          ui.note_edit = false;
        } else if (ui.progression) {
          ui.summary.requested_node.clear();
          ui.summary.requested_assignment = false;
          ui.summary.requested_ransom = -1;
          ui.progression = false;
        } else if (ui.paused) {
          ui.paused = false;
        } else if (ui.Blocked()) {
          ui.npc = -1;
          ui.input.clear();
          ui.crafting = false;
          ui.trading = false;
          ui.civic = false;
          ui.equipment = false;
          ui.cartography = false;
          ui.globe = false;
          ui.progression = ui.wardrobe = ui.journal = false;
          world.talking_npc = -1;
        } else if (ui.work_picker) {
          ui.work_picker = false;
          frontier::ClearUiFocus();
        } else if (ui.realm_open || ui.strategy_goals) {
          ui.realm_open = false;
          ui.strategy_goals = false;
          ui.vessel_preview = 0;
          ui.roster_folded = false;
          frontier::ClearUiFocus();
        } else if (!ui.command_target.label.empty()) {
          ui.command_target = {};
          frontier::ClearUiFocus();
        } else {
          ui.paused = true;
          ui.pause_selection = 0;
          ui.pause_error.clear();
        }
      }
      if (save.turn_steps == 0 && !discovery_was_open && !text_entry_active &&
          !ui.settings_open && !ui.map_journal && !ui.RouteEditing() &&
          frontier::ActionPressed(frontier::InputAction::kProgress)) {
        ui.government = false;
        bool opened = !ui.progression;
        ui.npc = -1;
        world.talking_npc = -1;
        ui.crafting = ui.trading = ui.civic = ui.equipment = ui.cartography =
            ui.wardrobe = ui.journal = false;
        ui.paused = false;
        ui.progression = opened;
        ui.summary.requested_node.clear();
        ui.summary.requested_assignment = false;
        ui.summary.requested_ransom = -1;
        ui.summary.editable = true;
        if (opened) {
          ui.summary.tab = 4;
          ui.summary.status.clear();
        }
      }
      if (save.turn_steps == 0 && !discovery_was_open && !text_entry_active &&
          !ui.settings_open && !ui.paused && !ui.map_journal &&
          !ui.RouteEditing() &&
          frontier::ActionPressed(frontier::InputAction::kMap)) {
        if (ui.cartography) {
          ui.cartography = ui.globe = false;
        } else {
          frontier::OpenAtlas(save, ui);
        }
        ui.government = false;
        ui.progression = false;
        ui.map_center = ui.strategy_camera;
      }
      if (ui.progression) {
        renderer.SummaryInput(ui.summary,
                              frontier::Renderer::ProgressSummaryBounds());
        if (!ui.summary.requested_node.empty()) {
          auto result =
              frontier::UnlockProgress(save, ui.summary.requested_node);
          ui.summary.status = result.message;
          perf.Event({{"event", "progress_unlock"},
                      {"id", ui.summary.requested_node},
                      {"ok", result.ok}});
          ui.summary.requested_node.clear();
        }
        if (ui.summary.requested_ransom >= 0) {
          ui.summary.status =
              frontier::RansomResident(save, ui.summary.requested_ransom)
                  .message;
          ui.summary.requested_ransom = -1;
        }
        if (ui.summary.requested_assignment) {
          auto weapons = frontier::OwnedWeapons(save),
               outfits = frontier::OwnedOutfits(save);
          outfits.insert(outfits.begin(), "");
          auto result = frontier::AssignCitizen(
              save, ui.summary.selected_resident,
              frontier::ResidentJobs().at(ui.summary.resident_job),
              weapons.at(ui.summary.resident_weapon),
              outfits.at(ui.summary.resident_outfit));
          ui.summary.status = result.message;
          ui.summary.requested_assignment = false;
          ui.summary.requested_ransom = -1;
          perf.Event({{"event", "resident_assignment"},
                      {"npc", ui.summary.selected_resident},
                      {"ok", result.ok}});
        }
        if (frontier::UiActivate(frontier::Renderer::ProgressCloseButton())) {
          ui.progression = false;
          ui.summary.requested_node.clear();
          ui.summary.requested_assignment = false;
          ui.summary.requested_ransom = -1;
        }
      }
      if (ui.paused && !ui.settings_open) {
        if (frontier::MenuUp()) {
          ui.pause_selection = (ui.pause_selection + 3) % 4;
          if (options.no_save && ui.pause_selection == 1) {
            ui.pause_selection = 0;
          }
        }
        if (frontier::MenuDown()) {
          ui.pause_selection = (ui.pause_selection + 1) % 4;
          if (options.no_save && ui.pause_selection == 1) {
            ui.pause_selection = 2;
          }
        }
        bool activate = frontier::MenuConfirm();
        for (int i = 0; i < 4; ++i) {
          if (frontier::UiActivate(frontier::Renderer::PauseButton(i),
                                   i != 1 || !options.no_save,
                                   "pause:" + std::to_string(i))) {
            ui.pause_selection = i;
            activate = true;
          }
        }
        if (activate) {
          if (ui.pause_selection == 0) {
            ui.paused = false;
          } else if (ui.pause_selection == 3) {
            settings_panel = {};
            settings_panel.draft = live_settings;
            ui.settings_open = true;
          } else {
            try {
              auto started = frontier::Clock::now();
              if (!options.no_save) {
                frontier::WriteSave(options.save_path, save);
                last_save = now;
              }
              ui.pause_error = options.no_save
                                   ? "Temporary world: no save file."
                                   : "World saved successfully.";
              if (ui.pause_selection == 2) {
                saved_for_exit = true;
                quit = true;
              }
              perf.Event(
                  {{"event",
                    ui.pause_selection == 2 ? "quit_to_menu" : "manual_save"},
                   {"saved", !options.no_save},
                   {"duration_ms", frontier::ElapsedMilliseconds(started)}});
            } catch (const std::exception& error) {
              ui.pause_error = "Could not save: " + std::string(error.what()) +
                               ". Your session is still open. Retry after "
                               "fixing the save path.";
              perf.Event({{"event", "save_failed"},
                          {"reason", "pause"},
                          {"error", error.what()}});
            }
          }
        }
      }
      if (ui.cartography && !ui.globe && ui.discovered_towns.empty() &&
          !ui.government && !ui.paused && !ui.settings_open &&
          !ui.map_journal && !quit) {
        ui.map_range = std::clamp(
            ui.map_range * (1 - GetMouseWheelMove() * .12f), 900.f, 18000.f);
      }
      const frontier::Resource* resource = nullptr;
      // A closing click belongs to the old layer, including raw map input.
      const bool exposed_world = modal_at_input && !ui.Blocked();
      if (!quit && !pause_was_active && !ui.shortcuts_open && !exposed_world) {
        renderer.UpdateStrategy(world, save, game, ui, camera, dt);
      }
      if (!game.notice.empty()) {
        notify(game.notice, now);
        game.notice.clear();
      }
      const bool autosave_allowed =
          save.nation || (!ui.paused && !ui.progression && !ui.map_journal &&
                          !ui.RouteEditing());
      if (!options.no_save && autosave_allowed && !quit &&
          now - last_save > 30) {
        auto started = frontier::Clock::now();
        // Bound retries even if the disk/path stays unavailable. A failed
        // background save must not throw away the still-running world.
        last_save = now;
        try {
          frontier::WriteSave(options.save_path, save);
          perf.Event({{"event", "save"},
                      {"duration_ms", frontier::ElapsedMilliseconds(started)},
                      {"harvested", save.harvested.size()}});
        } catch (const std::exception& error) {
          notify(
              "Autosave failed. Your world is still open; retry Save from "
              "the pause menu. " +
                  std::string(error.what()),
              now);
          perf.Event({{"event", "save_failed"},
                      {"reason", "autosave"},
                      {"error", error.what()}});
        }
      }
      if (ui.council_send) {
        ui.council_send = false;
        const auto& c = ui.council;
        std::vector<std::string> keys;
        for (const auto& option : c.options) {
          keys.push_back(option.key);
        }
        if (options.dialogues && ui.government && ui.gov_tab == 5 &&
            ui.gov_city == c.city && !save.turn_steps && c.turn == save.turn &&
            !keys.empty() &&
            dialogue.Ask(frontier::kCouncilSpeaker, frontier::CouncilPrompt(c),
                         {{"user", c.request == "initiative"
                                       ? "What terms would your town propose?"
                                   : c.request.empty()
                                       ? "Advise me on our next decision."
                                       : "I propose: " + c.request}},
                         keys)) {
          ui.council_pending = true;
          ui.gov_status = "Waiting for council...";
        } else {
          ui.gov_status = "Council unavailable. Check the model or retry.";
        }
      }
      if (ui.chat_send) {
        ui.chat_send = false;
        if (ui.npc >= 0 && ui.npc_chat && !ui.paused && !ui.settings_open &&
            ui.discovered_towns.empty() &&
            frontier::ResidentActive(save, ui.npc) &&
            (save.strategy_mode ||
             frontier::Length(world.npcs[ui.npc].pos - save.player) <= 190)) {
          ask(ui.npc, ui.input, now);
        }
      }
      history.resize(world.npcs.size());
      replies.resize(world.npcs.size());
      auto state = dialogue.Snapshot();
      ui.model_busy = state.busy;
      ui.busy = state.busy;
      ui.online = state.online;
      ui.reply = ui.npc >= 0
                     ? (state.busy && state.npc_id == ui.npc ? state.text
                                                             : replies[ui.npc])
                     : "";
      // Busy label applies to the current speaker only; another request can
      // keep running after closing.
      ui.busy = state.busy && state.npc_id == ui.npc;
      ui.chat_enabled = options.dialogues;
      ui.chat_other_busy = state.busy && state.npc_id != ui.npc;
      ui.chat_messages.clear();
      if (ui.npc != ui.advice_npc) {
        ui.advice_step.clear();
      }
      if (ui.npc >= 0 && ui.npc < static_cast<int>(history.size())) {
        for (const auto& message : history[ui.npc]) {
          ui.chat_messages.push_back({message.role, message.text});
        }
        if (ui.busy && !state.text.empty()) {
          ui.chat_messages.push_back({"assistant", state.text});
        }
      }
      ui.wood = save.inventory.wood;
      ui.stone = save.inventory.stone;
      ui.berries = save.inventory.berries;
      ui.fps = perf.fps;
      ui.p95 = perf.p95;
      ui.p99 = perf.p99;
      ui.work_ms = perf.work_ms;
      ui.chunks = world.chunks.size();
      ui.pending = world.Pending();
      ui.time = now;
      ui.animals = 0;
      for (auto& [coord, c] : world.chunks) {
        for (auto& a : c.animals) {
          if (frontier::Length(a.pos - save.player) < 1100) {
            ui.animals++;
          }
        }
      }
      double update_ms = frontier::ElapsedMilliseconds(update_start);
      auto render_start = frontier::Clock::now();
      if (ui.planting_good >= 0) {
        ui.actions = {{"Click / Enter", "Plant here"},
                      {"Arrows", "Move cursor"},
                      {"+ / -", "Zoom"},
                      {"Esc", "Cancel planting"}};
        ui.hint =
            "Plant within reach on home-town land using carried "
            "supplies.";
      } else if (ui.survey_city >= 0) {
        ui.actions = {{"Click / Enter", "Survey station"},
                      {"Backspace", "Undo"},
                      {"Esc", "Cancel survey"}};
        ui.hint = "Choose up to six sea stations. Tab: focus launch controls.";
      } else if (ui.RouteEditing()) {
        ui.actions = {{"Click", "Town / waypoint"},
                      {"Backspace", "Undo"},
                      {"Ctrl+Enter", ui.road_edit ? "Build entire road"
                                                  : "Assign resident route"},
                      {"Esc", "Cancel plan"},
                      {"Left / middle drag", "Pan"},
                      {"Wheel", "Zoom"}};
        ui.hint = ui.road_edit ? "Construction requires a valid route and "
                                 "the full material cost."
                               : "Resident routes require local land "
                                 "in the active area.";
      }
      if (save.nation) {
        frontier::StoreControlled(save);
        frontier::SyncNationActors(world, save);
        if (!frontier::HasControlled(save) && !ui.government && !ui.paused) {
          ui.government = true;
          ui.gov_tab = 0;
          ui.gov_city = save.home_city;
        }
        if (ui.government) {
          ui.actions = {{"Esc", "Close management"},
                        {"Arrows", "Switch tab"},
                        {"Tab / Shift+Tab", "Focus buttons"},
                        {"N", "State"},
                        {"U", "Residents"},
                        {"Y", "Cargo / resources"}};
        }
      }
      renderer.UpdateAudio(&save, &game, ui.Blocked(), &world);
      BeginDrawing();
      ClearBackground(save.submerged ? Color{12, 28, 39, 255}
                                     : Color{41, 58, 42, 255});
      if ((options.town_smoke == "mine" || options.town_smoke == "quarry") &&
          frame_count >= 10) {
        auto& d = save.exchange.accounts[save.home_city].deposit;
        const auto& site = d.sites[d.target - 6];
        auto pos = frontier::Project({site.x, site.y});
        camera.target = {pos.x, pos.y - 22};
        camera.zoom = 3;
      }
      if (!ui.GlobeVisible()) {
        BeginMode2D(camera);
        ui.visible =
            renderer.DrawWorld(world, save, game, camera, now,
                               static_cast<float>(sim_accumulator / .1),
                               resource, ui.harvest_progress);
        EndMode2D();
        renderer.DrawStrategyOverlay(world, save, ui, camera);
        renderer.DrawLabels(world, save, ui, camera);
      }
      const bool government_was_open = ui.government;
      if (!ui.government || ui.gov_tab != 5) {
        ui.council_open = false;
      }
      if (!exposed_world) {
        renderer.DrawUi(world, save, ui, camera);
      }
      if (ui.shortcuts_used) {
        ui.shortcuts_open = false;
      }
      if (government_was_open) {
        renderer.DrawNationPanel(world, save, ui);
      }
      renderer.DrawDiscovery(world, save, ui);
      if (ui.settings_open && settings_was_open) {
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                      Color{0, 0, 0, 185});
        if (frontier::DrawSettingsPanel(renderer, settings_panel, live_settings,
                                        options.settings_path)) {
          ui.settings_open = false;
        }
        ui.debug = live_settings.debug;
        camera.zoom = live_settings.zoom;
      }
      frontier::EndUiNavigation();
      double submit_ms = frontier::ElapsedMilliseconds(render_start);
      auto present_start = frontier::Clock::now();
      EndDrawing();
      double present_ms = frontier::ElapsedMilliseconds(present_start);
      auto presented = frontier::Clock::now();
      perf.Frame(std::chrono::duration<double, std::milli>(presented -
                                                           last_presentation)
                     .count(),
                 update_ms, submit_ms, present_ms, state.busy);
      last_presentation = presented;
      if (now - last_flush >= 5) {
        perf.Flush(context());
        last_flush = now;
      }
      frame_count++;
      if (options.battle_smoke && save.turn == 1 && save.turn_steps == 0) {
        quit = true;
      }
      if ((options.frames > 0 && frame_count >= options.frames) ||
          (options.benchmark_seconds > 0 && now >= options.benchmark_seconds)) {
        quit = true;
      }
    }
    if (options.panel_smoke == 3 &&
        ((options.panel_preview == "chat" ? !ui.npc_chat
                                          : !ui.shortcuts_open) ||
         save.turn_steps || save.turn)) {
      throw std::runtime_error("Shortcut guide not visible in planning");
    }
    if (options.panel_smoke == 5 &&
        (!ui.council_open || ui.council.choice != "fund" ||
         ui.council.city != ui.gov_city)) {
      throw std::runtime_error("Council proposal not visible");
    }
    if (options.news_smoke == "supply" && ui.expanded_offer.empty()) {
      throw std::runtime_error("Supply offer did not reopen");
    }
    if (options.panel_smoke == 6 && !ui.paused) {
      throw std::runtime_error("Escape did not pause the game");
    }
    if (options.panel_smoke == 11 &&
        (!ui.manual_open || ui.chapter != 4 || save.turn || save.turn_steps ||
         ui.government)) {
      throw std::runtime_error("Manual must capture planning input");
    }
    if (options.panel_smoke == 18 &&
        (!ui.opening_guide || ui.Blocked() || save.turn || save.turn_steps)) {
      throw std::runtime_error("Tutorial or Knowledge close isolation failed");
    }
    if (options.panel_smoke == 12 &&
        (!ui.progression || save.turn || save.turn_steps)) {
      throw std::runtime_error("Knowledge panel did not open");
    }
    if (options.panel_smoke == 13 &&
        (!ui.manual_open || !ui.book_cover || save.turn || save.turn_steps)) {
      throw std::runtime_error("Book cover did not open");
    }
    if (options.panel_preview.starts_with("carrier") &&
        (!ui.freight_offer || ui.carrier_city < 0 ||
         (frontier::Harbor(save, ui.carrier_city)->contract.escrow > 0) !=
             (options.panel_preview == "carrier-signed") ||
         frontier::MoneySupply(save) != save.money_supply)) {
      throw std::runtime_error("Carrier offer UI failed");
    }
    if (options.panel_preview.starts_with("freight-job") &&
        (!ui.freight_board_open ||
         (options.panel_preview == "freight-job-terms" &&
          ui.negotiating.empty()) ||
         frontier::MoneySupply(save) != save.money_supply ||
         (options.panel_preview == "freight-job-signed"
              ? !save.ports.front().freight.escrow
              : save.freight_board.empty()))) {
      throw std::runtime_error("Freight board failed: " + ui.strategy_status);
    }
    if (options.panel_preview == "merchant-line" && !ui.line_open) {
      throw std::runtime_error("Merchant line UI failed");
    }
    if (options.panel_preview == "port-works" &&
        (!ui.port_works || !save.ports.front().works.reserve.model)) {
      throw std::runtime_error("Dry dock panel failed");
    }
    if (options.panel_preview == "berths" &&
        (ui.berth != 1 ||
         frontier::Harbor(save, save.home_city, 1)->phase != "visiting")) {
      throw std::runtime_error("Second berth not selected");
    }
    if (options.panel_preview == "island-union" &&
        (!frontier::OwnsCity(save, save.ports.front().destination) ||
         frontier::MoneySupply(save) != save.money_supply)) {
      throw std::runtime_error("Island union failed");
    }
    if ((options.panel_preview == "survey-log" ||
         options.panel_preview == "survey-ascent" ||
         options.panel_preview == "survey-report" ||
         options.panel_preview == "survey-world" ||
         options.panel_preview == "survey-partners" ||
         options.panel_preview == "survey-evacuate") &&
        (!ui.ocean_open ||
         ui.ocean_page != (options.panel_preview == "survey-log" ||
                                   options.panel_preview == "survey-ascent" ||
                                   options.panel_preview == "survey-evacuate"
                               ? 0
                           : options.panel_preview == "survey-partners" ? 4
                                                                        : 3))) {
      throw std::runtime_error("Ocean log navigation failed");
    }
    if (options.panel_preview == "survey-sail" &&
        (!save.turn_steps || ui.follow_ship != save.ports.front().ship_id ||
         frontier::Length(ui.strategy_camera - save.ports.front().position) >
             30 ||
         save.ports.front().sailed <= 0 ||
         save.ports.front().sailed >= save.ports.front().allowance)) {
      throw std::runtime_error("Survey did not move within the turn");
    }
    if (options.panel_preview == "survey-map" &&
        (!ui.cartography || ui.survey_points.size() != 1)) {
      throw std::runtime_error("Survey station selection failed");
    }
    if (atlas_preview && (!ui.globe || !ui.cartography || save.turn_steps)) {
      throw std::runtime_error("Globe preview failed");
    }
    if (options.panel_preview == "survey-summit") {
      if (ui.realm_open || save.turn_steps ||
          save.coasts[1].first_climber < 0) {
        throw std::runtime_error("Summit view failed");
      }
    } else if (options.panel_smoke == 15 && !atlas_preview &&
               (!ui.realm_open || !ui.port_open || !ui.vessel_preview ||
                (save.turn_steps && options.panel_preview != "survey-sail"))) {
      throw std::runtime_error("Island delegation not visible");
    }
    if (options.panel_smoke == 14 &&
        (!ui.settings_open || !ui.paused || save.turn_steps)) {
      throw std::runtime_error("Language settings did not open");
    }
    if (options.panel_preview == "settings-flow" &&
        (settings_panel.controls || settings_panel.selection != 9 ||
         settings_panel.draft.drag_inertia == live_settings.drag_inertia ||
         settings_panel.draft.drag_sensitivity ==
             live_settings.drag_sensitivity ||
         settings_panel.draft.width == live_settings.width ||
         settings_panel.draft.text_scale == live_settings.text_scale ||
         settings_panel.draft.music_volume == live_settings.music_volume)) {
      throw std::runtime_error("Settings category navigation lost the draft");
    }
    if (options.panel_smoke == 17 &&
        ui.field_page != (options.panel_preview == "ridge-base"        ? 5
                          : options.panel_preview.starts_with("ridge") ? 1
                          : options.panel_preview == "newspapers"      ? 4
                                                                       : 2)) {
      throw std::runtime_error("Field journal did not open");
    }
    if (options.panel_smoke == 19 && (ui.navigation_section != 1 || save.turn ||
                                      save.turn_steps || ui.government)) {
      throw std::runtime_error("Section navigation leaked input");
    }
    if (options.panel_smoke && options.panel_smoke != 3 &&
        options.panel_smoke != 20 && options.panel_smoke != 19 &&
        options.panel_smoke != 18 && options.panel_smoke != 17 &&
        options.panel_smoke != 14 && options.panel_smoke != 12 &&
        options.panel_smoke != 13 && options.panel_smoke != 11 &&
        options.panel_smoke != 6 && options.panel_smoke != 15 &&
        (!ui.government ||
         ui.gov_tab !=
             (options.panel_smoke == 5 ? 5 : options.state_tab_smoke) ||
         save.turn_steps)) {
      throw std::runtime_error(
          "State panel shortcut did not open the requested tab");
    }
    if (options.town_smoke == "preview" &&
        (!ui.build_pinned || !ui.build_quote.ok || !save.buildings.empty())) {
      throw std::runtime_error("Invalid construction preview: " +
                               ui.build_quote.message);
    }
    if (options.town_smoke == "site" &&
        (save.buildings.size() != 1 ||
         save.buildings.front().remaining !=
             (save.cabinets[save.home_city].day.hit &&
                      save.cabinets[save.home_city].day.hazard ==
                          frontier::Hazard::kBreakdown
                  ? 2
                  : 1) ||
         save.turn != 1 || save.production.empty())) {
      throw std::runtime_error(
          "Workshop and construction did not advance one turn: " +
          ui.strategy_status);
    }
    if (!options.battle_smoke) {
      CaptureFrame(options.screenshot);
    }
    if (options.battle_smoke &&
        (!save.defeated.contains(kSmokeWolf) || save.turn != 1 ||
         save.inventory.ammo >= 20 || ui.turn_combat[1] < 1)) {
      throw std::runtime_error("Guard encounter did not resolve: " +
                               ui.strategy_status);
    }
    if (options.strategy_smoke) {
      const auto* resident = frontier::GetCitizen(save, save.controlled_npc);
      if (!resident || resident->order.kind != "idle" || save.turn != 1 ||
          save.turn_steps != 0 || !ui.realm_open || ui.vessel_preview != 9 ||
          !ui.port_open || !ui.command_target.label.empty()) {
        throw std::runtime_error(
            "Background strategy smoke failed: " + ui.strategy_status +
            ", turn " + std::to_string(save.turn) + ", realm " +
            std::to_string(ui.realm_open));
      }
    }
    if (!options.no_save && !saved_for_exit) {
      frontier::WriteSave(options.save_path, save);
    }
    perf.Flush(context());
    auto final_reply = dialogue.Snapshot();
    if (final_reply.busy) {
      perf.Event({{"event", "llm_cancelled"},
                  {"npc_id", final_reply.npc_id},
                  {"reason", "session_exit"}});
    }
    perf.Event({{"event", "session_end"}, {"total_frames", frame_count}});
    std::cout << "Frames: " << frame_count << ". Last window FPS: " << perf.fps
              << ", p95: " << perf.p95 << " ms\n";
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    auto options = Parse(argc, argv);
    const bool menu_preview =
        options.preview == "menu" || options.preview == "newgame" ||
        options.preview == "saves" || options.preview == "settings" ||
        options.preview == "controls";
    const bool use_menu = menu_preview || (options.frames == 0 &&
                                           options.benchmark_seconds == 0 &&
                                           options.preview.empty());
    if (!use_menu) {
      auto preview = frontier::ActiveSettings();
      preview.language = frontier::LoadSettings(options.settings_path).language;
      frontier::SetActiveSettings(preview);
      int result = Play(options);
      CloseWindow();
      return result;
    }
    const auto settings_path = options.settings_path;
    auto settings = frontier::LoadSettings(settings_path);
    settings.fullscreen = options.fullscreen;
    if (options.width != 1600 || options.height != 900) {
      settings.width = options.width;
      settings.height = options.height;
    }
    if (options.port_explicit) {
      settings.port = options.port;
    }
    if (options.uncapped) {
      settings.fps = 0;
    }
    SetTraceLogLevel(LOG_INFO);
    SetTraceLogCallback(StartupTrace);
    ConfigureWindow(options.hidden);
    InitWindow(settings.width, settings.height, "Forest Frontier");
    SetTraceLogLevel(LOG_WARNING);
    SetTraceLogCallback(nullptr);
    if (!IsWindowReady()) {
      throw std::runtime_error("Cannot create window");
    }
    SetWindowMinSize(900, 650);
    SetExitKey(KEY_NULL);
    if (settings.fullscreen) {
      ToggleGameFullscreen();
    }
    frontier::SetActiveSettings(settings);
    frontier::MenuOptions menu;
    menu.directory = options.save_path.parent_path();
    if (menu.directory.empty()) {
      menu.directory = ".";
    }
    menu.preferred = options.save_explicit
                         ? options.save_path
                         : std::filesystem::path(settings.last_save);
    menu.settings_path = settings_path;
    menu.settings = settings;
    menu.preview = menu_preview ? options.preview : "";
    menu.frames = menu_preview ? options.frames : 0;
    menu.screenshot = options.screenshot;
    frontier::SetActiveSettings(menu.settings);
    bool direct_start =
        (options.direct || options.no_save || options.spawn.has_value()) &&
        !menu_preview;
    while (!WindowShouldClose()) {
      bool first_direct_session = direct_start;
      direct_start = false;
      auto slot = first_direct_session
                      ? std::optional<std::filesystem::path>(options.save_path)
                      : frontier::MainMenu(menu);
      if (!slot) {
        break;
      }
      menu.settings.last_save = std::filesystem::absolute(*slot).string();
      frontier::WriteSettings(settings_path, menu.settings);
      auto game_options = options;
      game_options.save_path = *slot;
      game_options.preview.clear();
      game_options.frames = 0;
      if (!first_direct_session) {
        game_options.screenshot.clear();
      }
      if (!first_direct_session) {
        game_options.no_save = false;
        game_options.spawn.reset();
        game_options.width = menu.settings.width;
        game_options.height = menu.settings.height;
        game_options.fullscreen = menu.settings.fullscreen;
        game_options.fps = menu.settings.fps;
        game_options.uncapped = false;
        game_options.port = menu.settings.port;
        game_options.zoom = menu.settings.zoom;
        game_options.debug = menu.settings.debug;
      }
      frontier::SetActiveSettings(menu.settings);
      Play(game_options);
      menu.settings = frontier::ActiveSettings();
      menu.preferred = *slot;
      menu.settings.fullscreen = IsWindowFullscreen();
    }
    CloseWindow();
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "Forest Frontier: " << e.what() << '\n';
    if (IsWindowReady()) {
      CloseWindow();
    }
    return 1;
  }
}
