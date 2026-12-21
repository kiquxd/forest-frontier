#include "menu.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <iomanip>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "adventure.hpp"
#include "input.hpp"
#include "nation.hpp"
#include "rlgl.h"
#include "settings_ui.hpp"

namespace frontier {
namespace {
constexpr Color kBackground{17, 26, 25, 255};
constexpr Color kPanel{27, 39, 35, 255};
constexpr Color kInk{228, 232, 214, 255};
constexpr Color kMuted{143, 164, 146, 255};
constexpr Color kGold{231, 191, 114, 255};
bool Button(Renderer& renderer, Rectangle box, const std::string& label,
            bool active = true, bool chosen = false) {
  bool hover = CheckCollisionPointRec(GetMousePosition(), box);
  DrawRectangleRounded({box.x, box.y + 3, box.width, box.height}, .2f, 8,
                       {7, 15, 14, 100});
  DrawRectangleRounded(box, .2f, 8,
                       chosen || (hover && active) ? Color{49, 104, 94, 255}
                                                   : Color{22, 53, 56, 255});
  DrawRectangleRoundedLinesEx(box, .2f, 8, 1,
                              active ? kGold : Color{73, 92, 86, 255});
  const auto suffix = label.find(" · F");
  auto caption = Tr(label);
  if (caption == label && suffix != std::string::npos) {
    caption = Tr(label.substr(0, suffix)) + label.substr(suffix);
  }
  renderer.LedgerText(caption, {box.x + 8, box.y, box.width - 16, box.height},
                      18, active ? kInk : kMuted);
  return UiActivate(box, active, label);
}
struct Heraldry {
  Skyline landscape;
  const char* badge;
  Color cloth;
};
Heraldry Arms(const std::string& id) {
  if (id == "artisan") {
    return {Skyline::kMill, "crafting", {138, 65, 41, 255}};
  }
  if (id == "envoy") {
    return {Skyline::kHarbor, "trading", {42, 79, 115, 255}};
  }
  if (id == "warden") {
    return {Skyline::kNightWatch, "gathering", {112, 49, 61, 255}};
  }
  if (id == "scout") {
    return {Skyline::kMill, "navigation_school", {42, 90, 64, 255}};
  }
  return {Skyline::kCastle, "gathering", {28, 87, 83, 255}};
}
void Banner(Renderer& renderer, Rectangle box, const std::string& id) {
  auto arms = Arms(id);
  Renderer::LandscapePanel(box, arms.landscape);
  const float mid = box.x + box.width / 2;
  const float r = std::min(box.width * .24f, box.height * .19f);
  const float y = box.y + box.height * .66f;
  DrawRectangleGradientV(mid - r, box.y, r * 2, y - box.y,
                         ColorBrightness(arms.cloth, -.42f), arms.cloth);
  DrawTriangle({mid - r, y}, {mid, y + r * 1.35f}, {mid + r, y}, arms.cloth);
  for (float sign : {-1.f, 1.f}) {
    float x = mid + sign * (r - 5);
    DrawLineEx({x, box.y}, {x, y}, 2, kGold);
    DrawLineEx({x, y}, {mid, y + r * 1.25f}, 2, kGold);
    DrawPoly({mid + sign * r * .56f, box.y + box.height * .14f}, 4, 4, 0,
             kGold);
  }
  renderer.Badge(arms.badge, {mid, y - r * .38f}, r * .83f);
  DrawRectangleLinesEx(box, 2, kGold);
}
std::string UpdatedAt(std::filesystem::file_time_type value);
void ArchivePage(Renderer& renderer, const SaveSlot& slot, Rectangle page) {
  const auto& save = *slot.save;
  renderer.Stationery(page);
  const Color ink{52, 45, 33, 255};
  float map_size = std::min(page.height - 46, page.width * .45f);
  float span = page.width - map_size - 60;
  const float mid = page.x + 25 + span * .5f;
  renderer.Badge(Arms(save.state_trait).badge,
                 {mid, page.y + page.height * .19f}, page.height * .115f);
  int population = 0;
  for (int city = 0; city < static_cast<int>(save.owners.size()); ++city) {
    if (save.owners[city] == 0) {
      population += CityPopulation(save, city);
    }
  }
  const std::array<std::string, 5> labels = {
      Tr(Character(save.state_trait).name),
      Tr("Turn") + "  " + std::to_string(save.turn),
      Tr("Towns") + "  " + std::to_string(slot.owned) + "   ·   " +
          Tr("Residents") + "  " + std::to_string(population),
      Tr("Skills") + "  " + std::to_string(save.skills.size()),
      UpdatedAt(slot.modified)};
  for (int i = 0; i < 5; ++i) {
    renderer.LedgerText(
        labels[i],
        {mid - span / 2, page.y + page.height * (.32f + i * .108f), span,
         page.height * .1f},
        i == 0 ? 25 : 18, ink);
  }
  const Rectangle map{page.x + page.width - map_size - 23,
                      page.y + (page.height - map_size) / 2, map_size,
                      map_size};
  renderer.DrawSavedMap(save, map, 0);
  DrawRectangleLinesEx(map, 2, ink);
}
void EditField(std::string& text, bool& selected, size_t limit,
               bool digits = false) {
  bool control = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
  if (control && IsKeyPressed(KEY_A)) {
    selected = true;
  }
  if (control && IsKeyPressed(KEY_C)) {
    SetClipboardText(text.c_str());
  }
  if (control && IsKeyPressed(KEY_X)) {
    SetClipboardText(text.c_str());
    text.clear();
    selected = false;
  }
  auto append = [&](const std::string& value) {
    if (selected) {
      text.clear();
      selected = false;
    }
    for (unsigned char code : value) {
      if (code >= 32 && code < 127 && (!digits || std::isdigit(code)) &&
          text.size() < limit) {
        text += static_cast<char>(code);
      }
    }
  };
  if (control && IsKeyPressed(KEY_V)) {
    const char* clipboard = GetClipboardText();
    if (clipboard) {
      append(clipboard);
    }
  }
  for (int code = GetCharPressed(); code; code = GetCharPressed()) {
    if (!control && code >= 32 && code < 127) {
      append(std::string(1, static_cast<char>(code)));
    }
  }
  if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE) ||
      IsKeyPressed(KEY_DELETE)) {
    if (selected) {
      text.clear();
      selected = false;
    } else if (!text.empty()) {
      text.pop_back();
    }
  }
}
void Capture(const std::filesystem::path& path) {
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
    throw std::runtime_error("Cannot capture menu");
  }
  bool ok = ExportImage(screenshot, path.c_str());
  UnloadImage(screenshot);
  if (!ok) {
    throw std::runtime_error("Cannot export menu screenshot");
  }
}
std::string UpdatedAt(std::filesystem::file_time_type value) {
  auto time = std::chrono::system_clock::to_time_t(
      std::chrono::time_point_cast<std::chrono::system_clock::duration>(
          std::chrono::file_clock::to_sys(value)));
  std::tm local{};
  localtime_r(&time, &local);
  std::ostringstream out;
  out << std::put_time(&local, "%Y-%m-%d %H:%M");
  return out.str();
}
}  // namespace
int MenuScene() {
  const char* names[] = {"forest", "coast", "town", "underwater"};
  if (const char* requested = std::getenv("FRONTIER_MENU_SCENE")) {
    for (int i = 0; i < 4; i++) {
      if (std::string(requested) == names[i]) {
        return i;
      }
    }
  }
  static int previous = -1;
  unsigned roll = std::random_device{}();
  int chosen = previous < 0 ? static_cast<int>(roll % 4)
                            : (previous + 1 + static_cast<int>(roll % 3)) % 4;
  previous = chosen;
  return chosen;
}
namespace {
void LandscapeTriangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
  // Screen-space Y is downward; keep all procedural faces front-facing.
  if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0) {
    std::swap(b, c);
  }
  DrawTriangle(a, b, c, color);
}

void Facet(Color color, std::initializer_list<Vector2> points) {
  const auto* p = points.begin();
  for (size_t i = 2; i < points.size(); ++i) {
    LandscapeTriangle(p[0], p[i - 1], p[i], color);
  }
}

// Keep the entire subject inside the space beside the menu. The sky,
// water and shoreline can extend past the edges of the composition.
float ArtScale(float w, float h) {
  return std::min(w / 960, h / 800);
}
void BeginIllustration(float left, float w, float h) {
  BeginMode2D({{left + w * .5f, h * .5f}, {480, 400}, 0, ArtScale(w, h)});
}

void Cutter(float time) {
  constexpr Color wood{99, 51, 39, 255};
  constexpr Color dark{41, 35, 39, 255};
  constexpr Color flax{255, 222, 159, 255};
  constexpr Color shade{203, 139, 92, 255};
  const float bob = 3 * std::sin(time * 1.25f);
  rlPushMatrix();
  rlTranslatef(0, bob, 0);
  // The deck, stems and keel share the same waterline.
  Facet(dark, {{119, 499},
               {270, 512},
               {468, 490},
               {451, 540},
               {404, 561},
               {206, 561},
               {159, 538}});
  Facet(
      wood,
      {{140, 511}, {271, 524}, {461, 501}, {452, 529}, {274, 543}, {171, 535}});
  Facet(dark, {{141, 503}, {192, 473}, {235, 473}, {247, 511}});
  DrawRectangle(172, 467, 74, 7, wood);
  for (int i = 0; i < 4; ++i) {
    DrawRectangle(187 + 13 * i, 480, 8, 11, kGold);
  }
  for (int i = 0; i < 9; ++i) {
    const float x = 210 + 26 * i, y = 529 - std::abs(x - 273) * .086f;
    DrawCircleV({x, y}, 5, kGold);
    DrawCircleV({x, y}, 3, dark);
  }
  DrawLineEx({130, 505}, {270, 517}, 4, kGold);
  DrawLineEx({270, 517}, {464, 496}, 4, kGold);
  DrawLineEx({431, 501}, {519, 464}, 6, wood);
  DrawLineEx({115, 497}, {211, 256}, 2, dark);
  DrawLineEx({211, 256}, {342, 176}, 2, dark);
  DrawLineEx({342, 176}, {515, 466}, 2, dark);
  DrawLineEx({342, 176}, {464, 495}, 2, dark);
  for (int mast : {0, 1}) {
    const float x = mast ? 342 : 211, top = mast ? 168 : 248;
    DrawLineEx({x, 510}, {x, top}, 8, wood);
    DrawLineEx({x + 3, 510}, {x + 3, top}, 2, kGold);
    DrawLineEx({x - 83, 458}, {x + 10, 483}, 6, wood);
    DrawLineEx({x - 76, top + 93}, {x, top + 49}, 6, wood);
    const float wind = std::sin(time * 1.3f + mast) * 3;
    Facet(flax, {{x - 5, top + 55},
                 {x - 73, top + 95},
                 {x - 95 + wind, 396},
                 {x - 80, 455},
                 {x - 5, 477}});
    Facet(shade, {{x - 73, top + 95},
                  {x - 95 + wind, 396},
                  {x - 80, 455},
                  {x - 70 + wind, 395}});
    Facet({235, 178, 116, 255},
          {{x - 5, top + 55}, {x - 28, 411}, {x - 5, 477}});
    for (int i = 1; i < 5; ++i) {
      DrawLineEx({x - 5 - 13 * i, top + 55 + 8 * i},
                 {x - 5 - 15 * i, 477.f - 4 * i}, 1, Fade(wood, .26f));
    }
    Facet({170, 49, 39, 255},
          {{x, top}, {x, top + 24}, {x - 77, top + 12 + wind}});
    DrawCircleV({x, top}, 4, kGold);
  }
  Facet(flax, {{351, 216}, {453, 477}, {359, 469}});
  Facet(shade, {{351, 216}, {359, 469}, {376, 447}});
  Facet({245, 192, 132, 255}, {{375, 241}, {502, 465}, {458, 469}});
  DrawLineEx({276, 510}, {342, 220}, 2, dark);
  DrawLineEx({396, 505}, {342, 220}, 2, dark);
  for (int i = 0; i < 9; ++i) {
    const float y = 358 + i * 16.f;
    DrawLineEx({342 - (y - 220) * .226f, y}, {342 + (y - 220) * .19f, y}, 1.5f,
               dark);
  }
  rlPopMatrix();
  for (int i = 0; i < 44; ++i) {
    const float x = 168 + (i * 83 % 278) + 6 * std::sin(time + i);
    const float y = 559 + bob + i * 2.9f;
    DrawLineEx({x, y}, {x + 13 + i % 33, y}, 4,
               Fade(i % 4 ? dark : flax, .72f - i * .015f));
  }
  for (int i = 0; i < 24; ++i) {
    const float x = 124 + i * 15.f, y = 558 + bob + std::sin(i + time * 2) * 4;
    DrawLineEx({x, y}, {x + 24, y + 1}, 3, Fade(flax, .8f));
  }
}

void Headland(float right, float time) {
  constexpr Color rock{32, 51, 59, 255};
  constexpr Color brick{167, 57, 42, 255};
  constexpr Color stone{253, 207, 146, 255};
  Facet(rock, {{556, 474},
               {653, 395},
               {817, 384},
               {right, 413},
               {right, 496},
               {685, 491}});
  Facet({110, 76, 65, 255}, {{556, 474}, {653, 395}, {710, 388}, {631, 470}});
  Facet({72, 62, 62, 255}, {{631, 470}, {710, 388}, {762, 389}, {699, 489}});
  Facet({120, 119, 70, 255},
        {{632, 414}, {689, 381}, {831, 379}, {right, 413}, {843, 404}});
  for (int i = 0; i < 13; ++i) {
    const float x = 556 + i * 34.f, y = 476 + 16 * std::sin(i * .28f);
    DrawPoly({x, y}, 6, 11 + i % 4 * 5, 13 * i, rock);
    DrawLineEx({x - 19, y + 14}, {x + 14, y + 16}, 3, Fade(stone, .55f));
  }
  DrawRectangle(777, 339, 94, 49, stone);
  DrawRectangle(840, 309, 14, 39, rock);
  Facet(brick, {{757, 344}, {805, 303}, {849, 303}, {883, 344}});
  Facet(rock, {{777, 344}, {808, 315}, {840, 344}, {840, 388}, {777, 388}});
  DrawRectangle(798, 355, 15, 33, brick);
  DrawRectangle(850, 353, 12, 16, kGold);
  // Widen each course from the same centreline down to the rock shelf.
  for (int i = 0; i < 5; ++i) {
    const float y = 192 + i * 38.f, r = 21 + i * 4.f;
    Facet(i % 2 ? brick : stone,
          {{731 - r, y}, {731 + r, y}, {735 + r, y + 38}, {727 - r, y + 38}});
  }
  Facet({49, 37, 44, 106}, {{733, 192}, {752, 192}, {772, 382}, {739, 382}});
  DrawRectangle(684, 379, 94, 10, rock);
  DrawRectangle(718, 347, 22, 32, rock);
  DrawCircle(729, 347, 11, rock);
  for (int y : {222, 287}) {
    DrawRectangle(722, y, 10, 17, rock);
  }
  DrawRectangle(692, 183, 78, 11, rock);
  DrawRectangle(706, 140, 50, 43, rock);
  DrawRectangle(711, 145, 40, 33, kGold);
  for (int x : {721, 738}) {
    DrawRectangle(x, 145, 3, 33, rock);
  }
  for (int x = 695; x <= 767; x += 12) {
    DrawRectangle(x, 169, 2, 16, rock);
  }
  DrawRectangle(693, 168, 76, 2, rock);
  Facet(rock, {{694, 141}, {731, 111}, {768, 141}});
  DrawLineEx({731, 113}, {731, 91}, 3, rock);
  DrawCircle(731, 91, 4, brick);
  const float sweep = std::sin(time * .48f);
  LandscapeTriangle({731, 160}, {386, 154 + 45 * sweep},
                    {386, 225 + 45 * sweep}, {255, 233, 155, 35});
  for (int r = 5; r > 0; --r) {
    DrawCircle(731, 160, r * 10, {255, 224, 120, 23});
  }
  DrawCircle(731, 160, 9, {255, 248, 203, 255});
}

void Coast(float panel, float w, float h, float time) {
  constexpr float sea = 432;
  const float horizon = h * .5f + (sea - 400) * ArtScale(w, h);
  DrawRectangleGradientV(panel, 0, w, horizon + 1, {35, 72, 99, 255},
                         {255, 162, 100, 255});
  DrawRectangleGradientV(panel, horizon, w, h - horizon + 1,
                         {59, 142, 146, 255}, {8, 39, 57, 255});
  BeginIllustration(panel, w, h);
  const float span = w / ArtScale(w, h), left = 480 - span / 2,
              right = 480 + span / 2;
  for (int i = 8; i > 0; --i) {
    DrawCircle(535, 310, 78 + i * 17, {255, 184, 100, 16});
  }
  DrawCircle(535, 310, 78, {255, 232, 159, 255});
  for (int i = 0; i < 32; ++i) {
    const float x =
        left + span * (i * 31 % 53) / 53 + 17 * std::sin(i + time * .08f);
    DrawEllipse(x, 68 + i * 71 % 308, 33 + i % 6 * 15, 2 + i % 4,
                {255, 212, 159, 62});
  }
  for (int i = 0; i < 6; ++i) {
    const float x = 410 + i * 31.f + std::sin(time * .21f) * 18;
    const float y = 126 + i * 13 % 47, wing = 5 + 4 * std::sin(time * 2 + i);
    DrawLineEx({x - 10, y - wing}, {x, y}, 2, kBackground);
    DrawLineEx({x, y}, {x + 10, y - wing}, 2, kBackground);
  }
  Facet({85, 93, 106, 255},
        {{left, sea}, {left, sea - 87}, {110, sea - 74}, {422, sea}});
  Facet({53, 78, 90, 255},
        {{left, sea}, {left, sea - 43}, {140, sea - 52}, {281, sea}});
  for (int i = 0; i < 220; ++i) {
    const float x = left + span * (i * 73 % 223) / 223 + 9 * std::sin(i + time);
    const float y = sea + i * 47 % 420;
    DrawLineEx({x, y}, {x + 10 + i % 39, y}, 1 + i % 4, {152, 215, 198, 84});
  }
  for (int i = 0; i < 65; ++i) {
    const float x = 535 + std::sin(time * .8f + i * 7) * (.98f * i + 13),
                y = sea + i * 4.f;
    DrawLineEx({x - 21, y}, {x + 22, y}, 3, Fade(kGold, .88f - i * .012f));
  }
  Headland(right + 50, time);
  Cutter(time);
  EndMode2D();
}
void Pine(float x, float y, float height, Color ink) {
  DrawLineEx({x, y}, {x, y - height * .9f}, std::max(1.f, height * .033f), ink);
  for (int j = 0; j < 7; ++j) {
    const float top = y - height * (1 - j * .106f),
                r = height * (.046f + j * .018f);
    const float base = top + height * (.23f + j * .012f);
    LandscapeTriangle({x, top}, {x - r, base}, {x + r, base - height * .025f},
                      ink);
    LandscapeTriangle({x, top}, {x - r * .8f, base}, {x, base - height * .04f},
                      {106, 164, 136, 28});
  }
}

void AlpineLake(int scene, float w, float h, float horizon, float time) {
  const Color sky =
      scene == 2 ? Color{60, 58, 98, 255} : Color{32, 81, 101, 255};
  const Color light =
      scene == 2 ? Color{252, 140, 96, 255} : Color{255, 201, 125, 255};
  DrawRectangleGradientV(0, 0, w, horizon, sky, light);
  const Vector2 sun{w * .76f, h * .216f};
  for (int ring = 9; ring > 0; --ring) {
    DrawCircleV(sun, h * (.106f + ring * .017f), {255, 211, 130, 13});
  }
  DrawCircleV(sun, h * .106f, {255, 232, 167, 255});
  for (int i = 1; i < 32; ++i) {
    const float x = w * ((i * 71) % 99) * .01f + std::sin(time * .12f + i) * 12;
    const float y = h * (.04f + .01f * ((i * 31) % 34));
    DrawEllipse(x, y, w * (.02f + (i % 5) * .02f), 1 + (i % 4),
                {255, 220, 170, 57});
  }
  const std::array<Color, 3> ridges{
      {{114, 110, 117, 255}, {65, 91, 103, 255}, {34, 70, 78, 255}}};
  for (int depth = 0; depth < 3; ++depth) {
    for (int i = 0; i < 11; ++i) {
      const float x = w * (i * .112f + depth * .031f);
      const float peak =
          h * (.259f + depth * .081f + .06f * std::sin(i * 4.8f + depth));
      const float r = w * (.22f - .03f * depth);
      LandscapeTriangle({x - r, horizon}, {x, peak}, {x + r, horizon},
                        ridges[depth]);
      LandscapeTriangle({x, peak}, {x + r * .22f, horizon}, {x + r, horizon},
                        {241, 180, 118, 58});
      if (depth == 0) {
        const float snow = (horizon - peak) * .22f;
        LandscapeTriangle({x, peak}, {x - r * .22f, peak + snow},
                          {x, peak + snow * .55f}, {222, 209, 187, 255});
        LandscapeTriangle({x, peak}, {x, peak + snow * .55f},
                          {x + r * .29f, peak + snow * 1.32f},
                          {255, 224, 175, 255});
      }
    }
  }
  for (int i = 0; i < 8; ++i) {
    const float x = w * (.50f + i * .023f) + std::sin(time * .12f) * 13;
    const float y = h *
                    ((scene == 2 ? .055f : .12f) + .022f * std::cos(i * .9f)),
                wing = 4 + std::sin(time * 2 + i) * 3;
    DrawLineEx({x - 8, y - wing}, {x, y}, 2, kBackground);
    DrawLineEx({x, y}, {x + 8, y - wing}, 2, kBackground);
  }
  DrawRectangleGradientV(0, horizon - 1, w, h - horizon + 2,
                         {68, 123, 128, 255}, {12, 32, 47, 255});
  for (int i = 0; i < 135; ++i) {
    const float x = w * (i * 83 % 157) / 157 + std::sin(i + time * .6f) * 10;
    const float y = horizon + h * (i * 37 % 139) * .0034f;
    DrawLineEx({x, y}, {x + 11 + (i % 7) * 7, y}, 1 + i % 3,
               {133, 189, 175, 65});
  }
  for (int i = 0; i < 45; ++i) {
    const float x = sun.x + std::sin(i * 11.f + time * .34f) * h * .04f,
                y = horizon + i * h * .007f;
    const float r = h * (.014f + .022f * std::sin(i + time * .7f));
    DrawLineEx({x - r, y}, {x + r, y}, 2, Fade(light, .68f - i * .013f));
  }
}

void Lodge(float w, float h, float time) {
  const float x = w * .635f, y = h * .575f, s = std::min(h / 660, w / 990);
  DrawEllipse(x - 110 * s, y + 12 * s, 274 * s, 22 * s, {24, 49, 47, 255});
  for (int i = 0; i < 25; ++i) {
    Pine(x + s * (i * 14 - 243), y, (83 + (i * 61) % 121) * s,
         {22, 59, 57, 255});
  }
  auto point = [&](float dx, float dy) {
    return Vector2{x + s * dx, y + s * dy};
  };
  auto block = [&](float dx, float dy, float width, float height, Color ink) {
    DrawRectangleRec({x + s * dx, y + s * dy, width * s, height * s}, ink);
  };
  for (int i = 0; i < 7; ++i) {
    const float age = std::fmod(time * .3f + i / 7.f, 1.f);
    DrawCircleV(point(-40 + age * 38, -124 - age * 78), (5 + age * 11) * s,
                Fade(kInk, .34f * (1 - age)));
  }
  block(-46, -125, 14, 66, kBackground);
  block(-50, -129, 22, 6, kBackground);
  block(-81, -60, 162, 69, {101, 64, 43, 255});
  block(-3, -60, 84, 69, {58, 46, 39, 255});
  for (int i = 0; i < 7; ++i) {
    block(-81, -56 + i * 10, 162, 2, {45, 36, 32, 150});
  }
  LandscapeTriangle(point(-99, -58), point(-46, -110), point(42, -110),
                    {93, 49, 37, 255});
  LandscapeTriangle(point(-99, -58), point(42, -110), point(12, -58),
                    {115, 62, 43, 255});
  LandscapeTriangle(point(-9, -58), point(42, -110), point(96, -58),
                    {65, 47, 39, 255});
  DrawLineEx(point(-12, -54), point(42, -111), 6 * s, kBackground);
  DrawLineEx(point(42, -111), point(97, -54), 6 * s, kBackground);
  DrawLineEx(point(-46, -110), point(42, -110), 4 * s, kGold);
  block(26, -43, 26, 52, kBackground);
  for (int window : {-63, -28, 61}) {
    DrawCircleV(point(window + 8, -29), 24 * s, {249, 145, 55, 25});
    block(window, -42, 15, 23, kGold);
    block(window + 6, -42, 2, 23, kBackground);
    block(window, -32, 15, 2, kBackground);
    block(window - 2, -19, 19, 3, kBackground);
  }
  DrawCircleV(point(41, -75), 6 * s, kGold);
  for (int i = 0; i < 16; ++i) {
    block(57 + i * 8, 15, 7, 20, {152, 94, 58, 255});
    if (i % 5 == 0) {
      block(57 + i * 8, 9, 5, 39, kBackground);
      block(57 + i * 8, 9, 5, 3, kGold);
    }
  }
  const float bob = 2 * std::sin(time);
  Facet({139, 61, 37, 255},
        {point(117, 52 + bob), point(171, 59 + bob), point(229, 52 + bob),
         point(204, 68 + bob), point(139, 68 + bob)});
  DrawLineEx(point(117, 52 + bob), point(171, 59 + bob), 3 * s, kGold);
  DrawLineEx(point(171, 59 + bob), point(229, 52 + bob), 3 * s, kGold);
  DrawLineEx(point(159, 47 + bob), point(192, 75 + bob), 3 * s, kBackground);
  for (int i = 0; i < 16; ++i) {
    block(-59 + std::sin(i + time) * 10, 32 + i * 5, 18, 2,
          Fade(kGold, .7f - i * .04f));
  }
}

void RiverTown(float panel, float w, float h, float time) {
  BeginIllustration(panel, w, h);
  const float span = w / ArtScale(w, h);
  const float left = 480 - span / 2, right = 480 + span / 2;
  constexpr Color shadow{43, 45, 58, 255};
  constexpr Color copper{42, 92, 96, 255};
  constexpr Color sunlit{224, 139, 84, 255};
  // The quayside is continuous, even on ultrawide displays.
  DrawRectangleRec({left, 372, span, 78}, shadow);
  for (int i = 0; i < 36; ++i) {
    Pine(left + span * i / 35, 392, 43 + i * 37 % 99, {30, 61, 64, 255});
  }
  for (int i = 0; i < 3; ++i) {
    const float x = 258 + 167 * i, top = i == 1 ? 181 : 250;
    DrawRectangleRec({x - 36, top, 72, 400 - top}, {151, 83, 60, 255});
    DrawRectangleRec({x - 36, top, 32, 400 - top}, shadow);
    DrawRectangleRec({x - 42, top, 84, 12}, kBackground);
    LandscapeTriangle({x - 47, top}, {x, top - 85}, {x + 47, top}, copper);
    LandscapeTriangle({x - 47, top}, {x, top - 85}, {x - 9, top}, shadow);
    DrawLineEx({x, top - 83}, {x, top - 112}, 3, shadow);
    LandscapeTriangle({x, top - 111}, {x, top - 91},
                      {x + 47, top - 102 + 4 * std::sin(time * 2)},
                      {195, 62, 47, 255});
    if (i == 1) {
      DrawCircleV({x, top + 51}, 30, shadow);
      DrawCircleV({x, top + 51}, 25, kGold);
      DrawLineEx({x, top + 51}, {x + 13, top + 39}, 3, shadow);
      DrawLineEx({x, top + 51}, {x - 9, top + 43}, 4, shadow);
    }
    for (int j = -1; j < 2; ++j) {
      DrawRectangleRec({x + j * 19 - 5, top + (i == 1 ? 94 : 25), 10, 24},
                       kGold);
    }
  }
  constexpr Color walls[] = {
      {178, 111, 85, 255}, {197, 146, 101, 255}, {111, 90, 90, 255}};
  for (int i = -9; i <= 9; ++i) {
    const float x = 480 + 74 * i, y = 342 + 21 * std::sin(i * 4.12f);
    const float width = 68;
    DrawRectangleRec({x - 34, y, width, 429 - y}, walls[(i + 9) % 3]);
    DrawRectangleRec({x - 34, y, 17, 429 - y}, Fade(shadow, .67f));
    DrawRectangleRec({x + 13, y - 35, 12, 34}, shadow);
    Facet(i % 3 ? Color{131, 56, 48, 255} : copper,
          {{x - 43, y}, {x - 16, y - 36}, {x + 10, y - 36}, {x + 43, y}});
    LandscapeTriangle({x - 43, y}, {x - 16, y - 36}, {x + 9, y}, shadow);
    DrawRectangleRec({x - 36, y, 72, 5}, shadow);
    for (int j = -1; j <= 1; ++j) {
      DrawRectangleRec({x + 18 * j - 6, y + 14, 12, 21}, shadow);
      DrawRectangleRec({x + 18 * j - 4, y + 16, 8, 15},
                       (i + j) % 4 ? kGold : sunlit);
      DrawRectangleRec({x + 18 * j - 5, y + 22, 10, 2}, shadow);
    }
    DrawRectangleRec({x - 8, 395, 17, 31}, shadow);
    DrawCircleV({x, 395}, 8, shadow);
    for (int j = 0; j < 21; ++j) {
      const float dx = std::sin(i + j + time) * 13;
      DrawLineEx({x + dx - 12, 450 + j * 6.f}, {x + dx + 14, 450 + j * 6.f}, 3,
                 Fade(kGold, .8f - j * .035f));
    }
  }
  DrawRectangleRec({left, 420, span, 7}, sunlit);
  DrawRectangleRec({left, 427, span, 15}, shadow);
  // Vaults are cut through to the water, not painted over the reflections.
  for (float x = 480 - std::ceil(span / 356) * 178; x < right + 90; x += 178) {
    DrawRectangleRec({x - 89, 505, 178, 25}, shadow);
    DrawRectangleRec({x - 89, 500, 178, 6}, sunlit);
    DrawRectangleRec({x - 89, 524, 21, 80}, shadow);
    DrawRectangleRec({x + 68, 524, 21, 80}, shadow);
    for (int i = 0; i < 18; ++i) {
      const float a = PI * i / 18, b = PI * (i + 1) / 18;
      const float x1 = x + 68 * std::cos(a), x2 = x + 68 * std::cos(b);
      Facet(shadow, {{x1, 529},
                     {x2, 529},
                     {x2, 595 - 64 * std::sin(b)},
                     {x1, 595 - 64 * std::sin(a)}});
    }
    DrawRectangleRec({x - 92, 596, 48, 9}, shadow);
    DrawRectangleRec({x - 72, 460, 4, 43}, shadow);
    DrawCircleV({x - 70, 460}, 18, Fade(kGold, .28f));
    DrawCircleV({x - 70, 460}, 6, kGold);
    DrawLineEx({x - 96, 607}, {x - 43, 607}, 3, Fade(kGold, .65f));
  }
  EndMode2D();
}

void Submersible(float time) {
  constexpr Color brass{203, 146, 69, 255};
  constexpr Color bronze{124, 76, 45, 255};
  constexpr Color deep{17, 45, 55, 255};
  constexpr Color glow{255, 242, 164, 255};
  rlPushMatrix();
  rlTranslatef(422, 378 + std::sin(time * .61f) * 9, 0);
  Facet({255, 225, 129, 38}, {{189, -12}, {640, -109}, {640, 236}, {189, 12}});
  Facet({255, 225, 129, 36}, {{189, -7}, {640, -59}, {640, 121}, {189, 8}});
  DrawRectangle(-251, -8, 86, 16, bronze);
  DrawEllipse(-240, 0, 13, 16 + 33 * std::abs(std::sin(time * 5)), brass);
  Facet(bronze, {{-218, -72}, {-185, -63}, {-117, -21}, {-201, 0}});
  Facet(bronze, {{-218, 72}, {-185, 63}, {-117, 21}, {-201, 0}});
  DrawRectangle(-16, -151, 14, 66, bronze);
  DrawRectangle(-13, -152, 6, 63, kGold);
  DrawRectangle(-18, -156, 49, 15, brass);
  DrawRectangle(23, -161, 12, 24, deep);
  DrawRectangleRounded({-69, -110, 122, 67}, .35f, 8, bronze);
  DrawRectangleRounded({-64, -105, 112, 46}, .32f, 8, brass);
  for (int x = -49; x < 43; x += 24) {
    DrawRectangle(x, -97, 17, 20, deep);
    DrawRectangle(x + 2, -94, 13, 13, {76, 164, 168, 255});
  }
  DrawEllipse(0, 0, 213, 81, deep);
  DrawEllipse(0, -4, 207, 74, bronze);
  DrawEllipse(0, -16, 203, 60, brass);
  DrawEllipse(0, -45, 151, 23, {240, 186, 96, 255});
  DrawLineEx({-175, 40}, {176, 40}, 6, bronze);
  for (int i = -8; i <= 8; ++i) {
    DrawCircle(i * 20, 42, 2, kGold);
  }
  for (int i = 0; i < 4; ++i) {
    const int x = -119 + i * 74;
    DrawCircle(x, -4, 32, bronze);
    DrawCircle(x, -5, 29, kGold);
    DrawCircle(x, -5, 24, deep);
    DrawCircle(x, -5, 19, {55, 126, 147, 255});
    DrawCircle(x - 6, -12, 7, {157, 228, 210, 255});
  }
  DrawEllipse(193, 0, 20, 32, deep);
  DrawEllipse(200, 0, 14, 23, glow);
  for (int i = 1; i <= 5; ++i) {
    DrawCircle(206, 0, 20 + i * 9, {255, 235, 152, 14});
  }
  for (int i = 0; i < 14; ++i) {
    const float age = std::fmod(time * .23f + i / 14.f, 1.f);
    DrawCircleLinesV(
        {-249 - age * 130, -age * age * 238 + 6 * std::sin(i + time)},
        3 + age * 7, Fade(glow, .55f * (1 - age)));
  }
  rlPopMatrix();
}

void Reef(float panel, float w, float h, float time) {
  BeginIllustration(panel, w, h);
  constexpr Color reef{16, 60, 69, 255};
  for (int i = 0; i < 3; ++i) {
    const int x = 667 + 111 * i, top = 413 + i * 47 % 80;
    DrawRectangle(x, top, 56, 310, reef);
    DrawRectangle(x + 6, top, 10, 208, {40, 98, 93, 255});
    DrawRectangle(x - 12, top - 12, 80, 24, reef);
    DrawRectangle(x - 15, top - 16, 86, 6, {54, 122, 109, 255});
  }
  Submersible(time);
  const float span = w / ArtScale(w, h);
  DrawRectangleRec({480 - span / 2, 710, span, h / ArtScale(w, h)}, reef);
  const int margin = static_cast<int>(std::ceil(span / 54));
  for (int i = 18 - margin; i <= 18 + margin; ++i) {
    const float x = i * 27 - 36.f;
    const float y = 659 + 47 * std::sin(i * .28f);
    const float height = 35 + std::abs(i * 37 % 122);
    DrawPoly({x, y + 34}, 7, 55 + i % 5 * 5, 12 * i, reef);
    Vector2 start{x, y};
    for (int j = 1; j <= 6; ++j) {
      Vector2 end{x + std::sin(i + time * .7f + j * .52f) * j * 3,
                  y - j * height / 6};
      const Color leaf =
          i % 5 ? Color{43, 127, 99, 255} : Color{197, 95, 65, 255};
      DrawLineEx(start, end, 5, leaf);
      LandscapeTriangle(start, end, {start.x + (j % 2 ? 17 : -17), end.y - 12},
                        leaf);
      start = end;
    }
  }
  EndMode2D();
}

float HomePanelWidth(float w) {
  return std::round(std::clamp(w * .36f, 350.f, 560.f));
}

void Landscape(int scene, float w, float h, bool home = false) {
  const float panel = home ? HomePanelWidth(w) : 0;
  if (w <= panel || h <= 0) {
    return;
  }
  const float time = GetTime();
  if (scene == 0 || scene == 2) {
    AlpineLake(scene, w, h, h * .5f, time);
  }
  if (scene == 0) {
    Lodge(w, h, time);
  } else if (scene == 1) {
    Coast(panel, w - panel, h, time);
  } else if (scene == 2) {
    RiverTown(panel, w - panel, h, time);
  } else {
    DrawRectangleGradientV(0, 0, w, h, {40, 141, 148, 255}, {8, 24, 46, 255});
    for (int i = 0; i < 80; ++i) {
      const Vector2 p{w * (i * 43 % 97) / 97 + std::sin(time + i) * 6,
                      h - std::fmod(i * 79.f + time * 17, h)};
      DrawCircleLinesV(p, 1 + i % 6, {164, 233, 207, 100});
    }
    for (int i = 0; i < 17; ++i) {
      const Vector2 p{
          w * (.44f + (i * 19 % 31) * .016f) + std::sin(time * .4f) * 27,
          h * (.18f + .025f * (i % 6)) + std::cos(time + i) * 8};
      const Color fish{20, 74, 87, 211};
      DrawEllipse(p.x, p.y, 11, 4, fish);
      LandscapeTriangle({p.x - 8, p.y}, {p.x - 17, p.y - 6},
                        {p.x - 17, p.y + 6}, fish);
    }
    for (int i = 0; i < 7; i++) {
      LandscapeTriangle({w * (.46f + i * .085f), 0}, {w * (.5f + i * .085f), 0},
                        {w * (.22f + i * .12f), h}, {135, 225, 195, 32});
    }
    DrawEllipse(static_cast<int>(w * .74f), static_cast<int>(h * 1.02f),
                w * .6f, h * .28f, {19, 44, 48, 255});
    Reef(panel, w - panel, h, time);
  }
  if (scene == 0 || scene == 2) {
    for (int i = 0; i < 38; ++i) {
      const float x = w * (.29f + i * .021f);
      const float distance = std::abs(x / w - .70f);
      const float tree =
          h * (.12f + distance * distance * 4 + .18f * std::sin(i * 4.12f));
      Pine(x, h * 1.04f, std::max(tree, h * .12f), {13, 37, 42, 255});
    }
    Pine(w * .975f, h, h * .73f, {8, 30, 36, 255});
    Pine(w * .389f, h, h * .79f, {8, 30, 36, 255});
  }
  DrawRectangleGradientV(0, h * .72f, w, h * .28f + 1, {7, 19, 25, 0},
                         {7, 19, 25, 205});
  if (!home) {
    DrawRectangleGradientH(0, 0, w, h, {12, 22, 21, 245}, {12, 22, 21, 155});
  }
}
void DrawCrest(Vector2 center, float size) {
  const auto [x, y] = center;
  DrawCircleLinesV(center, size, kGold);
  DrawCircleLinesV(center, size - 4, {162, 136, 82, 255});
  for (int i = 0; i < 4; ++i) {
    DrawPoly({x + size * std::cos(i * PI / 2), y + size * std::sin(i * PI / 2)},
             4, 4, 0, kGold);
  }
  for (int i = -1; i <= 1; ++i) {
    const float px = x + i * size * .36f, tree = i ? size * .67f : size;
    const Color ink = i ? Color{134, 167, 140, 255} : kGold;
    for (int j = 0; j < 3; ++j) {
      const float py = y + size * .39f - tree * (1.07f - j * .31f),
                  r = tree * (.2f + .05f * j);
      DrawTriangle({px, py}, {px - r, py + tree * .49f},
                   {px + r, py + tree * .49f}, ink);
    }
    DrawLineEx({px, y + size * .34f}, {px, y + size * .57f}, 3, ink);
  }
}
}  // namespace

void Renderer::DrawMenuEntry(Rectangle box, MenuMark mark,
                             const std::string& label, bool selected,
                             bool enabled) const {
  const bool focus = UiFocused(box);
  const bool hover = CheckCollisionPointRec(GetMousePosition(), box);
  const bool highlight = enabled && (focus || (!UiFocusActive() && selected));
  const auto bg = highlight          ? kGold
                  : hover && enabled ? Color{44, 79, 77, 255}
                                     : Color{17, 40, 44, 235};
  const auto ink = !enabled    ? Color{122, 143, 139, 255}
                   : highlight ? Color{15, 37, 40, 255}
                               : Color{240, 228, 199, 255};
  const auto accent = highlight || !enabled ? ink : kGold;
  DrawRectangleRounded(box, .17f, 6, bg);
  DrawRectangleRoundedLinesEx(box, .17f, 6, focus ? 2 : 1,
                              focus              ? WHITE
                              : hover && enabled ? kGold
                                                 : Color{110, 137, 123, 128});
  const float x = box.x + 32, y = box.y + box.height / 2;
  auto line = [&](float a, float b, float c, float d) {
    DrawLineEx({x + a, y + b}, {x + c, y + d}, 2, accent);
  };
  switch (mark) {
    case MenuMark::kPlay:
      DrawTriangle({x - 6, y - 10}, {x - 6, y + 10}, {x + 10, y}, accent);
      break;
    case MenuMark::kNew:
      DrawPoly({x, y}, 4, 12, 0, accent);
      DrawPoly({x, y}, 4, 9, 0, bg);
      line(-5, 0, 5, 0);
      line(0, -5, 0, 5);
      break;
    case MenuMark::kWorlds:
      DrawCircleLinesV({x, y}, 11, accent);
      DrawCircleLinesV({x, y}, 10, accent);
      DrawTriangle({x + 6, y - 7}, {x - 3, y - 2}, {x + 3, y + 2}, accent);
      DrawTriangle({x - 6, y + 7}, {x + 3, y + 2}, {x - 3, y - 2}, accent);
      break;
    case MenuMark::kSettings:
      for (int i = -1; i <= 1; ++i) {
        line(-10, i * 7, 10, i * 7);
        DrawCircleV({x + (i ? -4 : 5), y + i * 7}, 3, accent);
      }
      break;
    case MenuMark::kSave:
      DrawRectangleLinesEx({x - 10, y - 10, 20, 20}, 2, accent);
      line(-5, -9, -5, -3);
      line(-5, -3, 5, -3);
      line(5, -3, 5, -9);
      line(-5, 4, 5, 4);
      break;
    case MenuMark::kReturn:
      line(-11, 0, 0, -10);
      line(0, -10, 11, 0);
      line(-8, -2, -8, 9);
      line(-8, 9, 8, 9);
      line(8, 9, 8, -2);
      line(0, 9, 0, 2);
      break;
    case MenuMark::kQuit:
      DrawRing({x, y}, 8, 10, -63, 243, 32, accent);
      line(0, -12, 0, 0);
      break;
  }
  DrawLineEx({x + 25, y - 12}, {x + 25, y + 12}, 1, Fade(accent, .4f));
  LedgerText(Tr(label), {x + 43, box.y, box.width - 116, box.height}, 22, ink,
             false);
  if (highlight || (hover && enabled)) {
    DrawPoly({box.x + box.width - 23, y}, 4, 5, 0, accent);
  }
}

int Renderer::DrawHome(int scene, const SaveSlot* slot, int& choice) {
  const float w = GetScreenWidth(), h = GetScreenHeight();
  Landscape(scene, w, h, true);
  const float panel = HomePanelWidth(w);
  const float pad = std::round(panel * .105f), span = panel - 2 * pad;
  const float scale = std::min({h / 800, panel / 440, 1.22f});
  const float top = std::round((h - 712 * scale) / 2);
  DrawRectangleRec({0, 0, panel, h}, {10, 29, 34, 239});
  DrawRectangleGradientH(panel, 0, static_cast<int>(w * .16f), h,
                         {6, 21, 26, 125}, BLANK);
  DrawLineEx({panel, 0}, {panel, h}, 2, {183, 146, 84, 255});
  DrawLineEx({panel - 6, 0}, {panel - 6, h}, 1, {178, 154, 100, 95});
  DrawCrest({panel / 2, top + 55 * scale}, 42 * scale);
  auto title = [&](const char* text, float dy, float size, float spacing,
                   Color color) {
    const auto& font = GetFont(size * scale);
    const float width =
        MeasureTextEx(font, text, size * scale, spacing * scale).x;
    DrawTextEx(font, text,
               {std::round((panel - width) / 2), std::round(top + dy * scale)},
               size * scale, spacing * scale, color);
  };
  title("FOREST", 120, 36, 11, kGold);
  title("FRONTIER", 159, 55, 3, kInk);
  const float rule = top + 245 * scale;
  DrawLineEx({pad, rule}, {panel - pad, rule}, 1, {162, 136, 82, 195});
  DrawPoly({panel / 2, rule}, 4, 7, 0, kGold);
  DrawPoly({panel / 2, rule}, 4, 4, 0, kBackground);
  constexpr std::array actions{"Continue", "Saved worlds", "New game",
                               "Settings", "Quit"};
  constexpr std::array marks{MenuMark::kPlay, MenuMark::kWorlds, MenuMark::kNew,
                             MenuMark::kSettings, MenuMark::kQuit};
  const int first = slot ? 0 : 1;
  if (!slot && choice == 0) {
    choice = 2;
  }
  if (MenuUp()) {
    choice = choice == first ? 4 : choice - 1;
  }
  if (MenuDown()) {
    choice = choice == 4 ? first : choice + 1;
  }
  int result = -1;
  for (int i = 0; i < 5; ++i) {
    const bool active = i >= first;
    const Rectangle box{pad, top + (281 + 73 * i) * scale, span, 60 * scale};
    DrawMenuEntry(box, marks[i], actions[i], choice == i, active);
    if (UiActivate(box, active, std::string("home:") + actions[i]) ||
        (active && choice == i && MenuConfirm())) {
      result = i;
    }
  }
  LedgerText(Tr("Arrows / Tab   Navigate    ·    Enter   Select"),
             {pad, top + 660 * scale, span, 32}, 16, kMuted);
  if (slot) {
    const auto& save = *slot->save;
    ConfigureWorld(save.seed);
    const float width = std::min(w - panel - 48, 540.f),
                height = std::round(158 * scale);
    const float left = w - width - 24, y = h - height - 26;
    DrawRectangleRec({left, y, width, height}, {11, 31, 36, 242});
    DrawRectangleLinesEx({left, y, width, height}, 1, kGold);
    const float text_width = width - height - 24;
    LedgerText(Tr("LAST WORLD") + "    /    " + Tr("TURN") + " " +
                   std::to_string(save.turn),
               {left + 19, y + height * .09f, text_width, height * .18f}, 16,
               kGold, false);
    LedgerText(slot->path.stem().string(),
               {left + 19, y + height * .29f, text_width, height * .33f}, 27,
               kInk, false);
    LedgerText(Tr("Towns") + ": " + std::to_string(slot->discovered) +
                   "   ·   " + Tr("Your state") + ": " +
                   std::to_string(slot->owned) + "   ·   " + Tr("Skills") +
                   ": " + std::to_string(save.skills.size()),
               {left + 19, y + height * .66f, text_width, height * .22f}, 16,
               kMuted, false);
    if (save.submerged && save.explored_underwater.empty()) {
      DrawCrest({left + width - height * .5f, y + height * .5f}, height * .29f);
    } else {
      DrawSavedMap(
          save, {left + width - height + 10, y + 10, height - 20, height - 20});
    }
  }
  return result;
}

std::optional<std::filesystem::path> MainMenu(MenuOptions& options) {
  Renderer renderer;
  const int scene = MenuScene();
  auto slots = ScanSaveSlots(options.directory);
  int selected = 0;
  for (int i = 0; i < static_cast<int>(slots.size()); i++) {
    if (slots[i].path == options.preferred) {
      selected = i;
    }
  }
  enum class Page { kHome, kSaves, kNew, kSettings, kRecovery };
  Page page = options.preview == "newgame" ? Page::kNew
              : options.preview == "saves" ? Page::kSaves
              : options.preview == "settings" || options.preview == "controls"
                  ? Page::kSettings
                  : Page::kHome;
  int home_choice = 0, frames = 0;
  bool confirm_delete = false, edit_seed = false;
  bool expanded_summary = false;
  SummaryView summary;
  int trait_choice = 0;
  int planet = kDefaultPlanet;
  float trait_scroll = 0;
  for (int i = 0; i < static_cast<int>(GetContent().characters.size()); i++) {
    if (GetContent().characters[i].id == "traveler") {
      trait_choice = i;
    }
  }
  SettingsPanel settings_panel;
  settings_panel.controls = options.preview == "controls";
  settings_panel.draft = options.settings;
  std::vector<SaveSlot> recovered;
  int recovered_choice = 0;
  std::string operation, operation_text, operation_name;
  bool operation_name_focus = false;
  bool field_selected = false;
  std::filesystem::path operation_source;
  std::string world_name = "New world", seed_text, notice;
  double notice_until = 0;
  auto notify = [&](const std::string& s) {
    notice = s;
    notice_until = GetTime() + 5;
  };
  auto refresh = [&] {
    slots = ScanSaveSlots(options.directory);
    selected = std::clamp(selected, 0,
                          std::max(0, static_cast<int>(slots.size()) - 1));
    summary.scroll = summary.horizontal = 0;
  };
  auto valid = [&] {
    return !slots.empty() && slots[selected].save.has_value();
  };
  SetTargetFPS(options.settings.fps);
  while (!WindowShouldClose()) {
    BeginUiNavigation("lobby:" + std::to_string(static_cast<int>(page)) + ":" +
                          operation + ":" + std::to_string(confirm_delete) +
                          ":" + std::to_string(expanded_summary) + ":" +
                          std::to_string(settings_panel.controls),
                      !settings_panel.capturing);
    SetUiNavigationLayer(!confirm_delete && operation.empty() &&
                         !expanded_summary);
    float w = static_cast<float>(GetScreenWidth()),
          h = static_cast<float>(GetScreenHeight());
    if (MenuBack() && page != Page::kSettings) {
      if (expanded_summary) {
        expanded_summary = false;
      } else if (!operation.empty()) {
        operation.clear();
      } else if (confirm_delete) {
        confirm_delete = false;
      } else if (page != Page::kHome) {
        page = Page::kHome;
      }
    }
    bool operation_opened_this_frame = false;
    const auto frame_page = page;
    renderer.UpdateAudio();
    BeginDrawing();
    ClearBackground(kBackground);
    if (frame_page != Page::kHome) {
      Landscape(scene, w, h);
    }
    const float top = 120, left = 40,
                list_width = std::clamp(w * .25f, 230.f, 330.f),
                right = left + list_width + 24, detail_width = w - right - 40;
    if (frame_page == Page::kHome) {
      switch (renderer.DrawHome(scene, valid() ? &slots[selected] : nullptr,
                                home_choice)) {
        case 0:
          EndDrawing();
          return slots[selected].path;
        case 1:
          page = Page::kSaves;
          break;
        case 2:
          page = Page::kNew;
          break;
        case 3:
          settings_panel = {};
          settings_panel.draft = options.settings;
          page = Page::kSettings;
          break;
        case 4:
          EndDrawing();
          return std::nullopt;
      }
    }
    if (frame_page == Page::kSaves) {
      renderer.PanelFrame({left - 12, top - 12, w - 56, h - top - 126});
      renderer.LedgerText(Tr("Saved worlds"), {left, top, list_width, 38}, 24,
                          kGold);
      int visible = std::max(1, static_cast<int>((h - top - 192) / 74));
      if (!confirm_delete && operation.empty() && !expanded_summary) {
        if (MenuUp() && !slots.empty()) {
          selected = (selected + static_cast<int>(slots.size()) - 1) %
                     static_cast<int>(slots.size());
          summary.scroll = summary.horizontal = 0;
        }
        if (MenuDown() && !slots.empty()) {
          selected = (selected + 1) % static_cast<int>(slots.size());
          summary.scroll = summary.horizontal = 0;
        }
        auto mouse = GetMousePosition();
        if (mouse.x < right && !slots.empty()) {
          selected =
              std::clamp(selected - static_cast<int>(GetMouseWheelMove()), 0,
                         static_cast<int>(slots.size()) - 1);
        }
      }

      int first = selected / visible * visible;
      for (int i = first;
           i < std::min(first + visible, static_cast<int>(slots.size())); i++) {
        const auto& volume = slots[i];
        const auto arms = Arms(volume.save ? volume.save->state_trait : "");
        Rectangle spine{left, top + 44 + (i - first) * 74, list_width, 66};
        const bool lit =
            selected == i || CheckCollisionPointRec(GetMousePosition(), spine);
        DrawRectangleGradientV(left, spine.y, list_width, 66, arms.cloth,
                               ColorBrightness(arms.cloth, -.51f));
        DrawRectangleLinesEx(spine, lit ? 2 : 1, lit ? kGold : kMuted);
        for (float x : {left + 7, left + list_width - 9}) {
          DrawRectangle(x, spine.y, 2, 66, kGold);
        }
        renderer.Badge(arms.badge, {left + 38, spine.y + 33}, 22);
        renderer.LedgerText(volume.path.stem().string(),
                            {left + 69, spine.y + 5, list_width - 85, 29}, 19,
                            kInk, false);
        renderer.LedgerText(
            volume.save ? Tr("Turn") + " " + std::to_string(volume.save->turn)
                        : "[invalid]",
            {left + 69, spine.y + 34, list_width - 85, 24}, 15, kGold, false);
        if (UiActivate(
                spine,
                !confirm_delete && operation.empty() && !expanded_summary,
                "volume:" + volume.path.string())) {
          selected = i;
          summary.scroll = summary.horizontal = 0;
        }
      }
      if (slots.empty()) {
        Banner(renderer,
               {right + detail_width * .23f, top + 10, detail_width * .54f,
                h - top - 172},
               "traveler");
        renderer.Badge("apprenticeship", {left + list_width / 2, top + 111},
                       51);
        renderer.Wrapped(
            Tr("No saved worlds. Create a new game to get started."), left,
            top + 187, list_width, 18, kInk, 4);
      }
      if (Button(renderer, {left, h - 76, list_width, 44}, "New game",
                 !confirm_delete && operation.empty() && !expanded_summary)) {
        page = Page::kNew;
      }
      if (!slots.empty()) {
        auto& slot = slots[selected];
        renderer.LedgerText(slot.path.stem().string(),
                            {right, top, detail_width - 138, 50}, 26, kGold,
                            false);
        if (valid() && operation.empty() && !confirm_delete &&
            (Button(renderer, {right + detail_width - 122, top + 15, 110, 34},
                    "Expand · F2", !expanded_summary) ||
             IsKeyPressed(KEY_F2))) {
          expanded_summary = !expanded_summary;
        }
        if (!slot.save) {
          renderer.Wrapped("Cannot load this world: " + slot.error, right + 20,
                           top + 67, detail_width - 40, 18, kInk, 5);
        } else {
          auto& save = *slot.save;
          ConfigureWorld(save.seed);
          summary.caption = "Updated: " + UpdatedAt(slot.modified);
          if (!expanded_summary) {
            ArchivePage(renderer, slot,
                        {right, top + 59, detail_width, h - top - 215});
          }
        }
        if (Button(renderer, {right, h - 76, 170, 44}, "Load world",
                   valid() && !confirm_delete && operation.empty() &&
                       !expanded_summary) ||
            (!confirm_delete && operation.empty() && !expanded_summary &&
             valid() && MenuConfirm())) {
          EndDrawing();
          return slot.path;
        }
        if (Button(renderer, {right + 184, h - 76, 180, 44}, "Delete · DEL",
                   !confirm_delete && operation.empty() && !expanded_summary) ||
            (!confirm_delete && operation.empty() && !expanded_summary &&
             IsKeyPressed(KEY_DELETE))) {
          confirm_delete = true;
        }
      }
    }
    if (frame_page == Page::kNew) {
      float available = w - 80;
      renderer.PanelFrame({left, top, available, h - top - 86});
      renderer.Text(Tr("Choose your state's trait"), left + 20, top + 12, 24,
                    kGold);
      Rectangle size_box{left + available - 334, top + 6, 314, 36};
      DrawRectangleRounded(size_box, .25f, 8, {25, 66, 68, 255});
      DrawRectangleRoundedLinesEx(size_box, .25f, 8,
                                  UiFocused(size_box) ? 3 : 1, kGold);
      renderer.LedgerText(
          Tr("Planet") + " · " + std::to_string(kPlanets[planet].turns / 1000) +
              "k " + Tr("turns") + " · " +
              std::to_string(kPlanets[planet].turns / kTurnsPerYear) + " " +
              Tr("years") + "  >",
          size_box, 18, kInk);
      const bool changed_size = UiActivate(size_box, true, "found:planet");
      if (changed_size) {
        planet = (planet + 1) % kPlanets.size();
      }
      const float label_y = top + 24 + Renderer::TextSize(24);
      const float field_y = label_y + Renderer::TextSize(16) + 8;
      const float field_height = Renderer::TextSize(18) + 16;
      const float field_width = (available - 60) * .5f;
      renderer.Text(Tr("World name"), left + 20, label_y, 16, kMuted);
      renderer.Text(Tr("Seed · empty = random"), left + 40 + field_width,
                    label_y, 16, kMuted);
      Rectangle name_box{left + 20, field_y, field_width, field_height},
          seed_box{left + 40 + field_width, field_y, field_width, field_height};
      if (UiActivate(name_box, true, "found:name")) {
        edit_seed = false;
      }
      if (UiActivate(seed_box, true, "found:seed")) {
        edit_seed = true;
      }
      for (bool seed : {false, true}) {
        const auto field = seed ? seed_box : name_box;
        DrawRectangleRec(field, {9, 30, 35, 255});
        DrawRectangleLinesEx(field, 1, edit_seed == seed ? kGold : kMuted);
        renderer.LedgerText(
            (seed ? seed_text : world_name) + (edit_seed == seed ? "|" : ""),
            {field.x + 10, field.y, field.width - 20, field.height}, 18, kInk,
            false);
      }

      auto& input = edit_seed ? seed_text : world_name;
      EditField(input, field_selected, edit_seed ? 20u : 48u, edit_seed);
      int count = static_cast<int>(GetContent().characters.size());
      if (MenuLeft()) {
        trait_choice = (trait_choice + count - 1) % count;
      }
      if (MenuRight()) {
        trait_choice = (trait_choice + 1) % count;
      }
      const float card_y = field_y + field_height + 16;
      Rectangle card{left + 20, card_y, available - 40, h - 101 - card_y};
      const float art = std::min(card.width * .335f, card.height * .95f);
      const Rectangle painting{card.x, card.y, art, card.height};
      card.x += art + 12;
      card.width -= art + 12;
      renderer.Stationery(card);
      const float heading_height = Renderer::TextSize(22) + 22;
      if (Button(renderer, {card.x + 12, card.y + 10, 48, heading_height},
                 "<")) {
        trait_choice = (trait_choice + count - 1) % count;
        trait_scroll = 0;
      }
      if (Button(renderer,
                 {card.x + card.width - 60, card.y + 10, 48, heading_height},
                 ">")) {
        trait_choice = (trait_choice + 1) % count;
        trait_scroll = 0;
      }
      const auto& trait = GetContent().characters[trait_choice];
      Banner(renderer, painting, trait.id);
      renderer.LedgerText(
          Tr(trait.name) + " · " + std::to_string(trait_choice + 1) + " / " +
              std::to_string(count),
          {card.x + 68, card.y + 10, card.width - 136, heading_height}, 27,
          {90, 44, 21, 255});
      const float padding = std::max(22.f, card.width * .055f);
      const float rule = card.y + heading_height + 16;
      DrawLine(card.x + padding, rule, card.x + card.width - padding, rule,
               {135, 86, 40, 255});
      DrawPoly({card.x + card.width / 2, rule}, 4, 5, 0, {110, 60, 28, 255});
      Rectangle body{card.x + padding, card.y + heading_height + 24,
                     card.width - 2 * padding,
                     card.height - heading_height - 42};
      const float line_height = Renderer::TextSize(17) + 6;
      const std::vector<std::pair<std::string, Color>> sections = {
          {Tr(trait.lore), Color{46, 41, 31, 255}},
          {Tr("Benefits") + ": " + Tr(trait.pros), Color{22, 82, 57, 255}},
          {Tr("Drawbacks") + ": " + Tr(trait.cons), Color{135, 47, 29, 255}},
          {Tr("Applies to every resident in your state, including new "
              "arrivals."),
           Color{89, 65, 41, 255}}};
      float content_height = 0;
      for (const auto& [text, color] : sections) {
        content_height +=
            renderer.WrapLines(text, body.width - 12, 17).size() * line_height +
            12;
      }
      const float max_scroll = std::max(0.f, content_height - 12 - body.height);
      if (CheckCollisionPointRec(GetMousePosition(), card)) {
        trait_scroll -= GetMouseWheelMove() * line_height * 2;
      }
      if (IsKeyPressed(KEY_PAGE_DOWN)) {
        trait_scroll += body.height * .8f;
      }
      if (IsKeyPressed(KEY_PAGE_UP)) {
        trait_scroll -= body.height * .8f;
      }
      if (MenuLeft() || MenuRight()) {
        trait_scroll = 0;
      }
      trait_scroll = std::clamp(trait_scroll, 0.f, max_scroll);
      BeginScissorMode(static_cast<int>(body.x), static_cast<int>(body.y),
                       static_cast<int>(body.width),
                       static_cast<int>(body.height));
      float text_y = body.y - trait_scroll +
                     std::max(0.f, (body.height - content_height) * .3f);
      for (const auto& [text, color] : sections) {
        const auto lines = renderer.WrapLines(text, body.width - 12, 17);
        for (const auto& line : lines) {
          renderer.Text(line, body.x, text_y, 17, color);
          text_y += line_height;
        }
        text_y += 12;
      }
      EndScissorMode();
      if (max_scroll > 0) {
        const float thumb_height =
            std::max(20.f, body.height * body.height / content_height);
        DrawRectangleRounded(
            {body.x + body.width - 5,
             body.y + (body.height - thumb_height) * trait_scroll / max_scroll,
             4, thumb_height},
            .8f, 6, kGold);
      }
      const float create_width =
          std::max(240.f, renderer.Measure(Tr("Create and play"), 18) + 36);
      if (max_scroll > 0) {
        renderer.LedgerText(Tr("PgUp / PgDn: read description"),
                            {left + create_width + 74, h - 78,
                             available - create_width - 85, 40},
                            16, kInk, false);
      }
      const Rectangle stamp{left + 20, h - 80, create_width + 36, 46};
      const bool lit =
          UiFocused(stamp) || CheckCollisionPointRec(GetMousePosition(), stamp);
      DrawRectangleRounded(
          stamp, .22f, 8,
          lit ? Color{172, 62, 38, 255} : Color{119, 40, 29, 255});
      DrawRectangleRoundedLinesEx(stamp, .22f, 8, 2, kGold);
      Vector2 center{stamp.x + 26, stamp.y + 23};
      DrawPoly(center, 14, 24, 0, {153, 40, 25, 255});
      DrawCrest(center, 17);
      renderer.LedgerText(
          Tr("Create and play"),
          {stamp.x + 52, stamp.y, stamp.width - 60, stamp.height}, 19, kInk);
      if (UiActivate(stamp, true, "found:create") ||
          (!changed_size && !UiFocusActive() && MenuConfirm())) {
        try {
          uint64_t seed =
              seed_text.empty()
                  ? (static_cast<uint64_t>(std::random_device{}()) << 32) ^
                        std::random_device{}()
                  : std::stoull(seed_text);
          auto path =
              CreateSaveSlot(options.directory, world_name, seed,
                             GetContent().characters[trait_choice].id, planet);
          EndDrawing();
          return path;
        } catch (const std::exception& e) {
          notify(e.what());
        }
      }
    }
    if (frame_page == Page::kSettings) {
      if (DrawSettingsPanel(renderer, settings_panel, options.settings,
                            options.settings_path)) {
        page = Page::kHome;
      }
    }
    if (frame_page == Page::kSaves) {
      const std::vector<std::string> commands = {"Rename", "Copy", "Export",
                                                 "Import", "Recover"};
      float width = (w - 80) / commands.size();
      for (int i = 0; i < static_cast<int>(commands.size()); ++i) {
        if (Button(renderer, {40 + i * width, h - 127, width - 8, 40},
                   commands[i] + " · F" + std::to_string(6 + i),
                   operation.empty() && !expanded_summary && !confirm_delete &&
                       (i >= 3 || valid())) ||
            (operation.empty() && !expanded_summary && !confirm_delete &&
             (i >= 3 || valid()) && IsKeyPressed(KEY_F6 + i))) {
          if (i == 4) {
            recovered = ScanRecoveredSlots(options.directory);
            recovered_choice = 0;
            page = Page::kRecovery;
          } else {
            operation = commands[i];
            operation_name.clear();
            operation_name_focus = false;
            field_selected = false;
            operation_source =
                i < 3 ? slots[selected].path : std::filesystem::path{};
            operation_text =
                i == 0   ? operation_source.stem().string()
                : i == 1 ? operation_source.stem().string() + " copy"
                : i == 2 ? (options.directory / "exports" /
                            (operation_source.stem().string() + "-" +
                             std::to_string(std::chrono::system_clock::now()
                                                .time_since_epoch()
                                                .count()) +
                             ".json"))
                               .string()
                         : "";
          }
        }
      }
    }
    if (frame_page == Page::kRecovery) {
      renderer.Text("Recover deleted worlds and backups", 40, 120, 26, kGold);
      int shown = std::max(1, static_cast<int>((h - 240) / 60));
      if (operation.empty() && !recovered.empty()) {
        if (MenuUp()) {
          recovered_choice =
              (recovered_choice + static_cast<int>(recovered.size()) - 1) %
              static_cast<int>(recovered.size());
        }
        if (MenuDown()) {
          recovered_choice =
              (recovered_choice + 1) % static_cast<int>(recovered.size());
        }
      }
      int first = recovered_choice / shown * shown;
      for (int i = first;
           i < std::min(first + shown, static_cast<int>(recovered.size()));
           ++i) {
        if (Button(renderer, {40, 175 + (i - first) * 60.f, w - 80, 50},
                   recovered[i].path.filename().string() +
                       (recovered[i].save ? "" : " [invalid]"),
                   operation.empty(), i == recovered_choice)) {
          recovered_choice = i;
        }
      }
      if (recovered.empty()) {
        renderer.Text("No deleted worlds or migration backups.", 40, 185, 20,
                      kMuted);
      }
      if (!recovered.empty() && recovered[recovered_choice].save &&
          operation.empty() &&
          (Button(renderer, {40, h - 76, 320, 44}, "Restore as a new world") ||
           MenuConfirm())) {
        operation = "Restore";
        operation_opened_this_frame = true;
        operation_source = recovered[recovered_choice].path;
        operation_text = "Restored world";
        operation_name.clear();
        operation_name_focus = false;
      }
    }
    if (frame_page != Page::kHome) {
      renderer.Text("FOREST FRONTIER", 40, 30, 36, kGold);
    }
    if (frame_page != Page::kHome && frame_page != Page::kSettings &&
        page != Page::kHome &&
        Button(renderer, {w - 155, 32, 115, 44}, "Back",
               !confirm_delete && operation.empty() && !expanded_summary)) {
      page = Page::kHome;
    }
    if (confirm_delete && !slots.empty()) {
      SetUiNavigationLayer(true);
      DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(h),
                    {0, 0, 0, 185});
      Rectangle box{(w - 560) * .5f, (h - 230) * .5f, 560, 230};
      DrawRectangleRounded(box, .06f, 8, kPanel);
      renderer.Text(Tr("Delete this saved world?"), box.x + 24, box.y + 24, 24,
                    kGold);
      renderer.Wrapped(
          slots[selected].path.stem().string() +
              " will be removed from your saved worlds. You can recover "
              "it using Recover in Saved worlds.",
          box.x + 24, box.y + 71, 512, 18, kInk, 3);
      if (Button(renderer, {box.x + 24, box.y + 166, 230, 44},
                 "Confirm · ENTER") ||
          MenuConfirm()) {
        try {
          DeleteSaveSlot(options.directory, slots[selected].path);
          confirm_delete = false;
          refresh();
          notify("World deleted");
        } catch (const std::exception& e) {
          confirm_delete = false;
          notify(e.what());
        }
      }
      if (Button(renderer, {box.x + 278, box.y + 166, 230, 44}, "Cancel")) {
        confirm_delete = false;
      }
    }
    if (expanded_summary && valid()) {
      SetUiNavigationLayer(true);
      ConfigureWorld(slots[selected].save->seed);
      DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(h),
                    {0, 0, 0, 195});
      DrawRectangleRounded({24, 24, w - 48, h - 48}, .04f, 12, kPanel);
      renderer.Text("Saved world: " + slots[selected].path.stem().string() +
                        " · read-only",
                    44, 40, 24, kGold);
      renderer.SummaryInput(summary, Renderer::ProgressSummaryBounds());
      renderer.DrawSummary(*slots[selected].save, summary,
                           Renderer::ProgressSummaryBounds());
      if (Button(renderer, Renderer::ProgressCloseButton(), "Close · Esc")) {
        expanded_summary = false;
      }
    }
    if (!operation.empty()) {
      SetUiNavigationLayer(true);
      DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(h),
                    {0, 0, 0, 200});
      Rectangle dialog{(w - std::min(760.f, w - 60)) * .5f, (h - 320) * .5f,
                       std::min(760.f, w - 60), 320};
      DrawRectangleRounded(dialog, .06f, 10, kPanel);
      renderer.Text(operation + " world", dialog.x + 20, dialog.y + 20, 26,
                    kGold);
      bool importing = operation == "Import";
      renderer.Wrapped(operation == "Export" || importing ? "File path (.json)"
                                                          : "World name",
                       dialog.x + 20, dialog.y + 64, dialog.width - 40, 18,
                       kInk, 1);
      Rectangle field{dialog.x + 20, dialog.y + 96, dialog.width - 40, 42};
      DrawRectangleRounded(field, .2f, 8, {39, 60, 45, 255});
      renderer.Wrapped(operation_text + (!operation_name_focus ? "|" : ""),
                       field.x + 10, field.y + 8, field.width - 20, 17, kInk,
                       1);
      if (UiActivate(field)) {
        operation_name_focus = false;
      }
      if (importing) {
        Rectangle name{dialog.x + 20, dialog.y + 153, dialog.width - 40, 42};
        DrawRectangleRounded(name, .2f, 8, {39, 60, 45, 255});
        renderer.Wrapped("Name (optional): " + operation_name +
                             (operation_name_focus ? "|" : ""),
                         name.x + 10, name.y + 8, name.width - 20, 17, kInk, 1);
        if (UiActivate(name)) {
          operation_name_focus = true;
        }
      }
      auto& text = operation_name_focus ? operation_name : operation_text;
      EditField(text, field_selected, 512);
      renderer.Wrapped(
          operation == "Restore"
              ? "Restores a separate slot. Existing worlds and the recovery "
                "file remain available."
              : "Existing files are never overwritten. Esc cancels.",
          dialog.x + 20, dialog.y + 210, dialog.width - 40, 16, kMuted, 2);
      if (Button(renderer,
                 {dialog.x + 20, dialog.y + 268, dialog.width * .5f - 30, 40},
                 "Confirm · Enter") ||
          (!operation_opened_this_frame && MenuConfirm())) {
        try {
          std::filesystem::path result;
          if (operation == "Rename") {
            result = RenameSaveSlot(options.directory, operation_source,
                                    operation_text);
          }
          if (operation == "Copy") {
            result = CopySaveSlot(options.directory, operation_source,
                                  operation_text);
          }
          if (operation == "Import") {
            result = ImportSaveSlot(options.directory, operation_text,
                                    operation_name);
          }
          if (operation == "Restore") {
            result = RestoreSaveSlot(options.directory, operation_source,
                                     operation_text);
          }
          if (operation == "Export") {
            ExportSaveSlot(options.directory, operation_source, operation_text);
          }
          if (!result.empty()) {
            options.preferred = result;
            options.settings.last_save =
                std::filesystem::absolute(result).string();
            SetActiveSettings(options.settings);
            try {
              WriteSettings(options.settings_path, options.settings);
            } catch (const std::exception& error) {
              // The world operation succeeded; do not offer a duplicate retry.
              operation += " (preferences could not be saved: " +
                           std::string(error.what()) + ")";
            }
          }
          notify(operation + " completed" +
                 (result.empty() ? "" : " · " + result.filename().string()));
          operation.clear();
          refresh();
          page = Page::kSaves;
          for (int i = 0; i < static_cast<int>(slots.size()); ++i) {
            if (slots[i].path == result) {
              selected = i;
            }
          }
        } catch (const std::exception& error) {
          notify(error.what());
        }
      }
      if (Button(renderer,
                 {dialog.x + dialog.width * .5f + 10, dialog.y + 268,
                  dialog.width * .5f - 30, 40},
                 "Cancel · Esc")) {
        operation.clear();
      }
    }
    if (frame_page != Page::kHome) {
      DrawRectangle(30, static_cast<int>(h - 32), static_cast<int>(w - 60), 27,
                    kPanel);
      renderer.LedgerText(
          Tr("Arrows: choose · Enter: activate · Tab / Shift+Tab: focus · Esc: "
             "back"),
          {40, h - 32, w - 80, 27}, 16, kMuted, false);
    }
    EndUiNavigation();
    if (!notice.empty() && GetTime() < notice_until) {
      DrawRectangle(30, static_cast<int>(h - 32), static_cast<int>(w - 60), 27,
                    kPanel);
      renderer.Wrapped(notice, 40, h - 29, w - 80, 16, kGold, 1);
    }
    EndDrawing();
    frames++;
    if (options.frames > 0 && frames >= options.frames) {
      Capture(options.screenshot);
      return std::nullopt;
    }
  }
  return std::nullopt;
}
}  // namespace frontier
