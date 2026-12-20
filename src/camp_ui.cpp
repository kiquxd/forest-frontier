#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "adventure.hpp"
#include "alpine.hpp"
#include "careers.hpp"
#include "input.hpp"
#include "nation.hpp"
#include "ocean.hpp"
#include "render.hpp"

namespace frontier {
namespace {
constexpr Color kInk{22, 40, 52, 255};
constexpr Color kCanvas{255, 224, 166, 255};
constexpr Color kTimber{107, 66, 46, 255};
constexpr Color kShadow{17, 30, 51, 110};

void Facet(Vector2 a, Vector2 b, Vector2 c, Color color) {
  if ((b.x - a.x) * (c.y - a.y) > (b.y - a.y) * (c.x - a.x)) {
    std::swap(b, c);
  }
  DrawTriangle(a, b, c, color);
}
void Lamp(Vector2 p, float radius) {
  DrawCircleGradient(p.x, p.y, radius, Fade(ORANGE, .55f), BLANK);
  DrawCircleV(p, 3, kCanvas);
}
void Crate(int x, int y) {
  DrawRectangle(x, y, 33, 23, kTimber);
  DrawRectangle(x + 2, y + 2, 29, 18, {176, 116, 69, 255});
  DrawLineEx({float(x + 3), float(y + 3)}, {float(x + 29), float(y + 18)}, 3,
             kTimber);
  for (int dx : {3, 26}) {
    DrawRectangle(x + dx, y, 3, 23, kInk);
  }
}
void Shelter(float x, float y, float size, Color fabric, bool lit,
             bool marquee) {
  const float h = size * (marquee ? .79f : 1.04f);
  const float wall = marquee ? size * .32f : 0;
  const Vector2 top{x, y - h}, left{x - size, y - wall},
      right{x + size, y - wall};
  DrawEllipse(x + 8, y + 5, size * 1.28f, size * .23f, kShadow);
  for (float sign : {-1.f, 1.f}) {
    const Vector2 pin{x + sign * size * 1.22f, y + 4};
    DrawLineEx(top, pin, 1.5f, kCanvas);
    DrawLineEx(pin, {pin.x - 3, pin.y - 10}, 3, kInk);
  }
  if (marquee) {
    DrawRectangle(x - size, y - wall, size * 2, wall,
                  ColorBrightness(fabric, -.22f));
    for (int i : {-1, 1}) {
      DrawRectangle(x + i * size * .65f - 11, y - wall + 6, 22, wall * .52f,
                    lit ? kCanvas : kInk);
      DrawRectangle(x + i * size * .65f, y - wall + 6, 2, wall * .52f, kTimber);
    }
  }
  Facet(top, left, {x + size * .35f, y - wall}, fabric);
  Facet(top, {x + size * .35f, y - wall}, right,
        ColorBrightness(fabric, -.32f));
  Facet(top, left, {x - size * .63f, y - wall}, ColorBrightness(fabric, .22f));
  DrawLineEx(left, right, 3, kCanvas);
  const Vector2 apex{x - size * .17f, y - h * .78f};
  Facet(apex, {x - size * .47f, y}, {x + size * .16f, y}, kInk);
  Facet(apex, {x + size * .16f, y}, {x + size * .35f, y}, kCanvas);
  DrawLineEx(top, apex, 2, kCanvas);
  if (lit) {
    Lamp({x - size * .18f, y - 9}, size * .54f);
  }
}
void Dome(float x, float y, Color fabric, bool lit) {
  DrawEllipse(x + 4, y, 65, 13, kShadow);
  DrawEllipse(x, y - 18, 55, 36, fabric);
  DrawRectangle(x - 55, y - 18, 110, 24, ColorBrightness(fabric, -.19f));
  DrawEllipse(x - 8, y - 10, 23, 26, kInk);
  DrawRectangle(x - 55, y + 4, 110, 7, kInk);
  for (float sign : {-1.f, 1.f}) {
    DrawLineEx({x, y - 54}, {x + sign * 36, y - 29}, 3, kCanvas);
    DrawLineEx({x + sign * 36, y - 29}, {x + sign * 47, y + 5}, 3, kCanvas);
  }
  if (lit) {
    Lamp({x - 8, y - 8}, 26);
  }
}
}  // namespace

void Renderer::DrawCamp(const Save& save, Ui& ui, Rectangle view,
                        const Mountain& peak, int stage, const RopeTeam* team,
                        const BaseCamp* base, int supplies) {
  // Keep the campsite in one coordinate system at all window sizes.
  constexpr float kWidth = 800, kHeight = 540;
  const float scale = std::min(view.width / kWidth, view.height / kHeight);
  const Vector2 origin{view.x + (view.width - scale * kWidth) / 2,
                       view.y + (view.height - scale * kHeight) / 2};
  BeginScissorMode(view.x, view.y, view.width, view.height);
  BeginMode2D({origin, {}, 0, scale});
  const bool night = OceanConditions(peak.summit, save.seed, save.turn).night;
  const bool occupied = team != nullptr;
  const float time = GetTime();
  DrawRectangleGradientV(-500, -600, 1800, 850, night ? kInk : SKYBLUE,
                         night ? Color{59, 90, 120, 255} : kCanvas);
  DrawCircle(636, 91, 32, night ? RAYWHITE : GOLD);
  for (int i = -5; i < 16; ++i) {
    const auto key = ObjectId(i, stage, peak.seed);
    const float x = i * 82.f, y = 52 + key % 121;
    Facet({x, y}, {x - 175, 269}, {x + 163, 269},
          night ? Color{46, 62, 86, 255} : Color{94, 132, 153, 255});
    Facet({x, y}, {x - 175, 269}, {x - 21, 269},
          night ? kInk : Color{61, 98, 118, 255});
    Facet({x, y}, {x - 51, y + (269 - y) * .3f}, {x + 36, y + (269 - y) * .23f},
          night ? LIGHTGRAY : RAYWHITE);
  }
  DrawRectangle(-500, 240, 1800, 1000,
                night ? Color{50, 71, 91, 255} : Color{121, 145, 151, 255});
  DrawEllipse(400, 346, 502, 169,
              night ? Color{90, 115, 137, 255} : Color{209, 222, 215, 255});
  for (int i = 0; i < 36; ++i) {
    const auto key = ObjectId(i, stage + 46, peak.seed);
    const float x = i * 24.f - 18, y = 223 + std::abs(i - 17) * 2.1f + key % 18;
    const float h = 15 + (key >> 6) % 44;
    if (stage * 3 < PitchCount(peak)) {
      for (int layer = 0; layer < 3; ++layer) {
        const float span = h * (.34f - .065f * layer);
        Facet({x, y - h - layer * .22f * h}, {x - span, y - layer * .22f * h},
              {x + span, y - layer * .22f * h},
              night ? Color{24, 49, 61, 255} : Color{37, 85, 75, 255});
      }
    } else {
      Facet({x, y - h * .51f}, {x - h * .65f, y}, {x + h * .4f, y},
            night ? kInk : Color{92, 107, 117, 255});
      Facet({x, y - h * .51f}, {x - h * .65f, y}, {x - 5, y},
            Fade(kCanvas, .32f));
    }
  }
  for (int i = 0; i < 190; ++i) {
    const auto key = ObjectId(i, stage + 13, peak.seed);
    const float x = key % 875, y = 230 + (key >> 12) % 284;
    Facet({x, y}, {x + 8, y - 4}, {x + 18, y}, Fade(kInk, .19f));
  }
  for (Vector2 target : std::array<Vector2, 5>{
           {{134, 272}, {397, 228}, {672, 276}, {173, 433}, {635, 433}}}) {
    DrawLineEx({400, 348}, target, 36, Fade(kTimber, .22f));
    DrawCircleV(target, 18, Fade(kTimber, .15f));
    for (int i = 0; i < 12; ++i) {
      DrawEllipse(std::lerp(400.f, target.x, i / 12.f),
                  std::lerp(348.f, target.y, i / 12.f) + i % 2 * 7, 4, 2,
                  kShadow);
    }
  }
  Shelter(396, 225, 101, {181, 65, 45, 255}, occupied, true);
  Shelter(137, 273, 76, {25, 134, 134, 255}, occupied, false);
  Dome(656, 266, {237, 155, 41, 255}, occupied);
  if (base || (team && team->members.size() > 3)) {
    Dome(731, 294, {180, 76, 45, 255}, occupied);
  }
  DrawLineEx({525, 235}, {525, 106}, 4, kTimber);
  const float wave = std::sin(time * 3) * 6;
  Facet({526, 106}, {526, 142}, {590, 120 + wave}, base ? GOLD : MAROON);
  DrawLineEx({54, 424}, {54, 341}, 5, kTimber);
  DrawLineEx({153, 424}, {153, 341}, 5, kTimber);
  DrawLineEx({40, 352}, {168, 352}, 6, kTimber);
  for (int i = 0; i < 3; ++i) {
    DrawCircleLines(78 + 24 * i, 375, 16, kTimber);
    DrawCircleLines(78 + 24 * i, 374, 14, kCanvas);
    DrawCircleLines(78 + 24 * i, 378, 13, ORANGE);
  }
  for (int i = 0; i < 3; ++i) {
    Crate(646 + i * 36, 413);
  }
  Crate(671, 389);
  if (supplies) {
    Crate(708, 389);
  }
  if (occupied) {
    DrawCircleGradient(400, 348, 119, Fade(ORANGE, .68f), BLANK);
    for (int i = 0; i < 12; ++i) {
      const float t = std::fmod(time * .46f + i / 12.f, 1.f);
      DrawCircleV({400 + 34 * t + 6 * std::sin(12 * t), 323 - 88 * t},
                  4 + 12 * t, Fade(kCanvas, .34f * (1 - t)));
    }
    for (int i = -2; i <= 2; ++i) {
      const float h = 37 - 8 * std::abs(i) + 5 * std::sin(time * 6 + i);
      Facet({405.f + i * 7, 349 - h}, {389.f + i * 7, 351},
            {411.f + i * 7, 351}, i ? ORANGE : YELLOW);
    }
  }
  for (int i = 0; i < 12; ++i) {
    const float a = i * PI / 6;
    DrawEllipse(400 + 34 * std::cos(a), 351 + 12 * std::sin(a), 9, 5,
                a < PI ? DARKGRAY : kInk);
  }
  if (team) {
    if (std::find(team->members.begin(), team->members.end(),
                  ui.field_camper) == team->members.end()) {
      ui.field_camper = team->members.front();
    }
    constexpr std::array<Vector2, 6> kPlaces{{{319, 340},
                                              {481, 340},
                                              {242, 423},
                                              {558, 423},
                                              {195, 316},
                                              {608, 316}}};
    for (size_t i = 0; i < team->members.size(); ++i) {
      const auto p = kPlaces[i];
      const auto id = team->members[i];
      DrawEllipse(p.x, p.y, 19, 6, kShadow);
      DrawResident(save, id, {p.x, p.y}, 0, p.x > 400, WHITE, 63);
      const Rectangle label{p.x - 56, p.y + 9, 112, 23};
      const Rectangle hit{origin.x + label.x * scale,
                          origin.y + (p.y - 57) * scale, 112 * scale,
                          89 * scale};
      if (UiActivate(hit, true, "camper:" + std::to_string(id))) {
        ui.field_camper = id;
      }
      const bool selected = id == ui.field_camper;
      DrawRectangleRounded(label, .36f, 5,
                           selected ? kCanvas : Fade(kInk, .9f));
      if (UiFocused(hit) || CheckCollisionPointRec(GetMousePosition(), hit)) {
        DrawRectangleRoundedLinesEx(label, .36f, 5, 3, GOLD);
      }
      LedgerText(ResidentName(save, id), label, 16, selected ? kInk : kCanvas);
    }
  }
  DrawRectangle(16, 14, 768, 39, Fade(kInk, .88f));
  LedgerText((base || stage == 0 ? Tr("Base camp") : Tr("High camp")) +
                 "   /   " + Tr("Pitch") + " " +
                 std::to_string(std::min(stage + 1, PitchCount(peak))) +
                 "   ·   " + std::to_string(100 * stage / PitchCount(peak)) +
                 "%",
             {32, 21, 461, 25}, 19, kCanvas, false);
  LedgerText(occupied
                 ? Tr("At camp") + " · " + std::to_string(team->members.size())
                 : Tr("Unoccupied"),
             {536, 21, 234, 25}, 18, kCanvas);
  if (team) {
    const auto* resident = GetCitizen(save, ui.field_camper);
    if (!resident) {
      for (const auto& worker : save.local_artisans) {
        if (worker.npc == ui.field_camper) {
          resident = &worker;
          break;
        }
      }
    }
    DrawRectangle(16, 475, 768, 48, Fade(kInk, .93f));
    ResidentPortrait(save, ui.field_camper, {47, 499}, 21);
    std::string info = ResidentName(save, ui.field_camper);
    if (resident) {
      info += " · " + std::to_string(resident->health) + " HP";
      for (const auto* skill :
           {"climber", "guide", "porter", "geology", "mining", "naturalist",
            "ship_doctor", "rescue", "weather", "cartographer", "captain"}) {
        if (Proficiency(*resident, skill)) {
          info += " · " + Tr(Profession(skill));
        }
      }
    }
    LedgerText(info, {83, 484, 682, 29}, 18, kCanvas, false);
  } else if (base) {
    DrawRectangle(16, 475, 768, 44, Fade(kInk, .88f));
    LedgerText(
        Tr("Founders") + " · " + ResidentName(save, base->founders.front()) +
            "   /   " + Tr("Turn") + " " + std::to_string(base->founded) +
            "   ·   " + Tr("Cached fish") + " " + std::to_string(supplies),
        {26, 481, 748, 29}, 18, kCanvas);
  }
  EndMode2D();
  EndScissorMode();
}
}  // namespace frontier
