#include "render.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <ios>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "adventure.hpp"
#include "alpine.hpp"
#include "construction.hpp"
#include "fleet_art.hpp"
#include "freight.hpp"
#include "input.hpp"
#include "json.hpp"
#include "maritime.hpp"
#include "mine_art.hpp"
#include "nation.hpp"
#include "ocean.hpp"
#include "progress.hpp"
#include "sea_trade.hpp"
#include "settlement_system.hpp"
#include "terrain_art.hpp"
#include "vessels.hpp"

namespace frontier {
static constexpr Color kInk{222, 231, 213, 255};
static constexpr Color kMuted{151, 174, 150, 255};
static constexpr Color kGold{231, 189, 115, 255};
static constexpr Color kPanel{20, 31, 29, 238};
namespace {
constexpr int kOutfitStart = 64;
Vector2 ToVector2(Vec position) {
  return {position.x, position.y};
}
void Crate(Vec p) {
  DrawRectangle(p.x - 9, p.y - 15, 18, 16, {83, 48, 31, 255});
  DrawRectangle(p.x - 7, p.y - 13, 14, 12, {181, 111, 51, 255});
  for (int s : {-1, 1}) {
    DrawLineEx({p.x - 7 * s, p.y - 13}, {p.x + 7 * s, p.y - 1}, 2, kGold);
  }
  DrawRectangle(p.x - 10, p.y - 16, 20, 3, {228, 176, 96, 255});
}
// Workshop vignettes are decoration tied to live jobs, not extra residents.
void DrawBench(Vec p, float phase, bool forge) {
  const Color wood{99, 54, 30, 255};
  const Color iron{56, 68, 76, 255};
  const float swing = std::sin(phase);
  DrawEllipse(p.x, p.y, 25, 6, {30, 26, 18, 75});
  for (int s : {-1, 1}) {
    DrawLineEx({p.x - 9 + 4 * s, p.y - 14}, {p.x - 9 + 6 * s, p.y}, 5, iron);
    DrawRectangle(p.x + 8 + 7 * s, p.y - 11, 4, 12, wood);
  }
  DrawRectangle(p.x - 16, p.y - 24, 14, 15,
                forge ? iron : Color{63, 123, 112, 255});
  DrawCircleV({p.x - 9, p.y - 30}, 7, {229, 172, 115, 255});
  DrawRectangle(p.x - 16, p.y - 36, 14, 5, wood);
  DrawRectangle(p.x - 18, p.y - 33, 20, 3, kGold);
  DrawRectangle(p.x - 2, p.y - 15, 24, 5, forge ? iron : wood);
  DrawRectangle(p.x + 3, p.y - 18, 14, 3,
                forge ? Color{255, 150, 51, 255} : kGold);
  const Vector2 hand{p.x, p.y - 23 + swing * 5};
  const Vector2 head{p.x + 8, p.y - 30 + swing * 10};
  DrawLineEx({p.x - 12, p.y - 23}, hand, 4, {219, 157, 101, 255});
  DrawLineEx(hand, head, 3, wood);
  DrawRectangle(head.x - 5, head.y - 3, 10, 6, iron);
  if (forge && swing > .5f) {
    for (int i = 0; i < 5; ++i) {
      DrawCircleV(
          {p.x + 10 + i * 3, p.y - 22 - std::abs(std::sin(phase + i)) * 11},
          1.5f, kGold);
    }
  }
}
void DrawSite(Vec p, const BuildingProject& site, float phase) {
  const int total = BuildTurns(site.kind);
  const int stage = total - site.remaining;
  const float height = 29 + stage * 18;
  const Color beam{142, 86, 40, 255};
  for (int side : {-1, 1}) {
    const float edge = p.x + side * 45;
    for (int level = 0; level <= stage + 1; ++level) {
      float y = p.y - level * 12;
      DrawLineEx({p.x, y}, {edge, y - 22}, 6, beam);
      DrawLineEx({p.x, y - 2}, {edge, y - 24}, 2, kGold);
    }
    DrawLineEx({edge, p.y - 22}, {edge, p.y - 22 - height}, 5, beam);
    DrawLineEx({edge, p.y - 22 - height}, {p.x, p.y - height}, 4, kGold);
    DrawLineEx({edge, p.y - 22}, {p.x, p.y - height}, 3, beam);
    DrawLineEx({edge, p.y - 22 - height}, {p.x, p.y - 44 - height}, 4, beam);
  }
  DrawLineEx({p.x, p.y}, {p.x, p.y - height}, 6, beam);
  DrawRectangle(p.x - 24, p.y - height - 59, 48, 8, {25, 40, 41, 255});
  for (int i = 0; i < total; ++i) {
    DrawRectangle(p.x - 22 + i * 44 / total, p.y - height - 57, 44 / total - 2,
                  4, i < stage ? kGold : Color{112, 124, 111, 255});
  }
  Crate(p + Vec{-33, 1});
  DrawBench(p + Vec{17, 7}, phase, false);
}
void DrawArmament(const Gameplay& game, const Citizen& resident, Vec position) {
  const auto& weapon = Weapon(resident.weapon);
  const auto strike = std::find_if(
      game.guard_strikes.begin(), game.guard_strikes.end(),
      [&](const auto& event) { return event.npc == resident.npc; });
  const bool active = strike != game.guard_strikes.end();
  const Vec aim =
      active ? Normalized(Project(strike->direction)) : Vec{.57f, -.82f};
  const float phase = active ? strike->age / .6f : 0;
  const bool bow = weapon.kind == "bow";
  const bool spear = weapon.kind == "spear";
  const float angle = std::atan2(aim.y, aim.x) +
                      (active && !spear && !bow ? phase * 1.4f - .35f : 0);
  const Vec axis{std::cos(angle), std::sin(angle)}, normal{-axis.y, axis.x};
  const Vec shoulder = position + Vec{0, -18};
  const Vec hand = shoulder + axis * (active ? 14.f : 10.f);
  auto line = [](Vec a, Vec b, float width, Color color) {
    DrawLineEx(ToVector2(a), ToVector2(b), width, color);
  };
  line(shoulder, hand, 4, {208, 155, 106, 255});
  if (bow) {
    for (int s : {-1, 1}) {
      line(hand + axis * 4, hand + normal * (s * 14), 2.5f, {132, 78, 40, 255});
      line(hand + normal * (s * 14), hand - axis * (active ? phase * 6 : 6), 1,
           {255, 226, 161, 255});
    }
    return;
  }
  const Vec tip =
      hand + axis * ((spear ? 30.f : 17.f) + (active ? 13 * (1 - phase) : 0));
  const Color metal{219, 233, 229, 255};
  line(hand - axis * (spear ? 16 : 6), tip, 4, {69, 51, 43, 255});
  line(hand, tip, spear ? 2 : 3, spear ? kGold : metal);
  if (spear) {
    line(tip - axis * 7, tip, 5, metal);
  } else if (weapon.kind == "axe" || weapon.kind == "hammer") {
    line(tip - normal * 4, tip + normal * 9, 8, metal);
  } else {
    line(hand - normal * 5, hand + normal * 5, 3, kGold);
  }
  if (active && !spear) {
    const float degrees = angle * 57.29578f;
    DrawRing(ToVector2(shoulder), 32, 35, degrees - 57, degrees, 12,
             {255, 216, 130, static_cast<unsigned char>(190 * (1 - phase))});
  }
}
void DrawSeaLife(Vec at, uint64_t id, float time, bool coast, bool ice) {
  const float phase = time * .7f + float(id % 47);
  if (coast) {
    for (int i = 0; i < 3; ++i) {
      const float x = at.x + std::sin(phase + i) * 32,
                  y = at.y - 53 + i * 12 + std::cos(phase + i) * 6;
      const float flap = std::sin(phase * 6 + i) * 5;
      for (int side : {-1, 1}) {
        DrawLineEx({x, y}, {x + side * 5, y - 3 + flap}, 1.7f, WHITE);
        DrawLineEx({x + side * 5, y - 3 + flap}, {x + side * 10, y - 2 + flap},
                   1.4f, {59, 71, 79, 230});
      }
    }
    return;
  }
  if (ice) {
    const float x = at.x, y = at.y + std::sin(phase) * 2;
    DrawEllipse(x, y, 32, 8, {169, 226, 240, 111});
    DrawTriangle({x - 10, y - 39}, {x - 27, y}, {x + 3, y + 4},
                 {218, 246, 246, 255});
    DrawTriangle({x - 10, y - 39}, {x + 3, y + 4}, {x + 25, y - 1},
                 {99, 165, 199, 255});
    DrawTriangle({x + 10, y - 24}, {x - 4, y + 2}, {x + 22, y + 1},
                 {161, 215, 230, 255});
    return;
  }
  const bool whale = id % 2;
  for (int i = 0; i < (whale ? 1 : 3); ++i) {
    const float size = whale ? 1 : .42f;
    const float x = at.x + std::sin(phase + i * .6f) * 26, y = at.y + i * 14;
    const float lift = std::max(0.f, std::sin(phase * 2 + i));
    const Color skin =
        whale ? Color{40, 71, 86, 220} : Color{97, 158, 174, 225};
    DrawEllipse(x, y, 32 * size, 7 * size, {23, 63, 79, 110});
    const float back = y - lift * 7 * size;
    DrawEllipse(x, back, 26 * size, 8 * size, skin);
    DrawTriangle({x - 10 * size, back - 15 * size}, {x - 7 * size, back},
                 {x + 5 * size, back}, skin);
    DrawLineEx({x - 32 * size, y}, {x - 14 * size, back}, 6 * size, skin);
    DrawLineEx({x - 18 * size, back - 3 * size},
               {x + 12 * size, back - 6 * size}, 2 * size,
               {155, 208, 210, 136});
    DrawEllipseLines(x, y + 3, 31 * size, 5 * size, {203, 244, 244, 161});
    if (whale && lift > .6f) {
      for (int j = -3; j <= 3; ++j) {
        DrawLineEx({x + 14, back - 6},
                   {x + 14 + j * 3, back - 6 - (lift - .6f) * (69 - j * j * 3)},
                   1.4f, {216, 245, 245, 187});
      }
    }
  }
}
int ApronEnd(const Port& p) {
  if (HasAnnex(p, kSupplyDepot) || HasAnnex(p, kAdmiralty)) {
    return 415;
  }
  if (HasAnnex(p, kChartRoom) || HasAnnex(p, kGreatYard)) {
    return 325;
  }
  if (HasAnnex(p, kRepairShop)) {
    return 235;
  }
  return 165;
}
void DrawSummit(Vec base, uint64_t seed, bool claimed, float time) {
  auto point = [&](float x, float y) {
    return Vector2{base.x + x, base.y + y};
  };
  DrawEllipse(base.x, base.y - 9, 216, 42, {27, 43, 44, 95});
  auto ridge = [&](float x, float y, float width, float height, int index) {
    const auto top = point(x, y - height);
    auto edge = [&](int i) {
      const auto key = ObjectId(i, index, seed);
      return point(x + width * (i / 8.f - 1),
                   y + std::sin(i * .19635f) * 26 - float(key % 17));
    };
    for (int i = 0; i < 16; ++i) {
      const auto key = ObjectId(i, index, seed);
      const auto a = edge(i), b = edge(i + 1);
      const float sun = (i < 7    ? .18f
                         : i < 11 ? -.03f
                                  : -.23f) +
                        float(key % 23) * .01f - .12f;
      DrawTriangle(top, a, b, ColorBrightness({115, 119, 128, 255}, sun));
      auto snow = [&](int j, Vector2 foot) {
        const float fraction = .28f + .016f * (ObjectId(j, index, seed) % 16);
        return Vector2{std::lerp(top.x, foot.x, fraction),
                       std::lerp(top.y, foot.y, fraction)};
      };
      DrawTriangle(top, snow(i, a), snow(i + 1, b),
                   ColorBrightness({214, 225, 230, 255}, sun));
      if (key % 3 == 0) {
        auto tip = snow(i, a);
        DrawLineEx(tip,
                   {std::lerp(tip.x, a.x, .54f), std::lerp(tip.y, a.y, .54f)},
                   2, {227, 231, 228, 146});
      }
    }
  };
  ridge(-116, -28, 103, 116, 1);
  ridge(122, -35, 106, 140, 2);
  ridge(0, -18, 168, 218, 3);
  DrawTriangle(point(-40, -220), point(-53, -155), point(0, -201),
               {191, 210, 218, 255});
  DrawTriangle(point(-40, -220), point(0, -201), point(40, -220), RAYWHITE);
  DrawTriangle(point(40, -220), point(0, -201), point(58, -139),
               {145, 164, 187, 255});
  DrawEllipse(base.x, base.y - 219, 42, 8, {237, 244, 245, 255});
  if (claimed) {
    DrawLineEx(point(36, -220), point(36, -281), 4, {61, 48, 37, 255});
    DrawTriangle(point(36, -281), point(36, -260),
                 point(72, -273 + 4 * std::sin(time * 4)), {207, 66, 34, 255});
  }
}
struct PierFootprint {
  Vec dock;
  Vec axis;
  float end;
  float edge;
  bool Covers(Vec pos) const {
    const auto delta = pos - dock;
    const float along = delta.x * axis.x + delta.y * axis.y;
    const float across = delta.x * axis.y - delta.y * axis.x;
    return along >= 32 && along <= end + 6 && across >= -107 &&
           across <= edge + 6;
  }
};
void DrawPierWorks(const Port& p, float time) {
  const auto& w = p.works;
  const auto axis = Normalized(FreightDepot(p.city) - p.dock);
  const Vec across{axis.y, -axis.x};
  auto point = [&](float x, float y, float z = 0.f) {
    return ToVector2(Project(p.dock + axis * x + across * y) - Vec{0, z});
  };
  constexpr Color kBeam{76, 46, 33, 255}, kBoard{171, 104, 57, 255},
      kTile{43, 94, 102, 255}, kShade{22, 49, 61, 255};
  auto line = [](Vector2 a, Vector2 b, float width, Color color) {
    DrawLineEx(a, b, width, color);
  };
  auto triangle = [](Vector2 a, Vector2 b, Vector2 c, Color color) {
    if ((b.x - a.x) * (c.y - a.y) > (b.y - a.y) * (c.x - a.x)) {
      std::swap(b, c);
    }
    DrawTriangle(a, b, c, color);
  };
  auto quad = [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color color) {
    triangle(a, b, c, color);
    triangle(a, c, d, color);
  };
  if (w.level < 2) {
    return;
  }
  auto draw_annex = [&](Annex annex, float x, float y) {
    const float height = annex == kAdmiralty   ? 61
                         : annex == kGreatYard ? 49
                                               : 31;
    const Color roof = annex == kRepairShop    ? Color{158, 69, 44, 255}
                       : annex == kSupplyDepot ? Color{106, 106, 52, 255}
                                               : kTile;
    // Only the two walls facing the camera can be visible.
    const int near_side = Project(axis).y > 0 ? 1 : -1;
    const int near_end = Project(across).y > 0 ? 1 : -1;
    {
      const float side = x + near_side * 20;
      const float end = y + near_end * 30;
      quad(point(side, y - 30, 4), point(side, y + 30, 4),
           point(side, y + 30, height), point(side, y - 30, height), kBoard);
      quad(point(x - 20, end, 4), point(x + 20, end, 4),
           point(x + 20, end, height), point(x - 20, end, height), kBeam);
      triangle(point(x - 20, end, height), point(x + 20, end, height),
               point(x, end, height + 17), kBeam);
      for (int i : {-12, 0, 12}) {
        line(point(side, y + i, 12), point(side, y + i, 23), 6, kGold);
        line(point(x + i, end, 12), point(x + i, end, 23), 6, kGold);
      }
    }
    for (int sign : {-near_side, near_side}) {
      quad(point(x + sign * 23, y - 34, height),
           point(x + sign * 23, y + 34, height), point(x, y + 34, height + 18),
           point(x, y - 34, height + 18), ColorBrightness(roof, .14f * sign));
      for (int i = -30; i <= 30; i += 10) {
        line(point(x + sign * 23, y + i, height), point(x, y + i, height + 18),
             1.2f, kShade);
      }
    }
    line(point(x, y - 34, height + 18), point(x, y + 34, height + 18), 3,
         kGold);
    if (annex == kChartRoom) {
      DrawObservatory(point(x, y, height + 26), .7f, kTile);
    }
    if (annex == kRepairShop) {
      line(point(x + 10, y, 40), point(x + 10, y, 68), 9, kBeam);
    }
    if (annex == kAdmiralty) {
      const auto top = point(x, y, height + 55);
      line(point(x, y, height + 18), top, 2, kBeam);
      triangle(top, {top.x + 27, top.y + 6}, {top.x, top.y + 14}, kGold);
    }
  };
  auto draw_lighthouse = [&](float x, float y) {
    const auto lantern = point(x, y, 126);
    for (int i = 0; i < 12; ++i) {
      const auto a = point(x, y, 5 + i * 10), b = point(x, y, 15 + i * 10);
      line(a, b, 30 - i,
           i / 3 % 2 ? Color{167, 58, 33, 255} : Color{245, 223, 174, 255});
      line({a.x - 9 + i * .35f, a.y}, {b.x - 9 + i * .35f, b.y}, 4,
           {78, 51, 43, 100});
    }
    DrawEllipse(lantern.x, lantern.y, 19, 6, kShade);
    DrawRectangle(lantern.x - 10, lantern.y - 20, 20, 19, kGold);
    for (int i : {-10, 0, 10}) {
      line({lantern.x + i, lantern.y}, {lantern.x + i, lantern.y - 20}, 2,
           kBeam);
    }
    triangle({lantern.x - 17, lantern.y - 19}, {lantern.x + 17, lantern.y - 19},
             {lantern.x, lantern.y - 36}, kTile);
    DrawCircleGradient(lantern.x, lantern.y - 10, 32 + 4 * std::sin(time * 2),
                       {255, 242, 158, 195}, {255, 202, 92, 0});
  };
  // A timber apron flanks the original pier. Its two wings carry the
  // bonded shed and the slipway without displacing the moored vessel.
  const float edge = w.level == kDryDock ? 112 : 26;
  const int apron_end = ApronEnd(p);
  // Support the two camera-facing edges. Draw the feet and braces before
  // the boards so the deck caps each pile whichever way the pier faces.
  auto supports = [&](float x0, float y0, float x1, float y1) {
    const int bays =
        std::max(1, int(std::round(std::hypot(x1 - x0, y1 - y0) / 48)));
    auto joint = [&](int i, float depth) {
      const float t = float(i) / bays;
      return point(std::lerp(x0, x1, t), std::lerp(y0, y1, t), -depth);
    };
    line(joint(0, 23), joint(bays, 23), 15, {37, 29, 25, 84});
    quad(joint(0, 0), joint(bays, 0), joint(bays, 17), joint(0, 17),
         {48, 33, 27, 210});
    for (int i = 0; i < bays; ++i) {
      line(joint(i, 21), joint(i + 1, 4), 5, kBeam);
      line(joint(i, 4), joint(i + 1, 21), 5, kBeam);
      line(joint(i, 3), joint(i + 1, 20), 2, kBoard);
    }
    for (int i = 0; i <= bays; ++i) {
      const auto foot = joint(i, 24);
      DrawEllipse(foot.x, foot.y, 11, 4, {31, 28, 21, 116});
      line(joint(i, 0), foot, 10, kBeam);
      line({foot.x - 2, foot.y - 20}, {foot.x - 2, foot.y - 1}, 3, kBoard);
      line({foot.x - 5, foot.y - 5}, {foot.x + 5, foot.y - 5}, 3, kShade);
      DrawCircleV(joint(i, 8), 1.6f, kGold);
    }
    line(joint(0, 4), joint(bays, 4), 7, kBeam);
    line(joint(0, 2), joint(bays, 2), 2, kBoard);
  };
  const float front = Project(axis).y > 0 ? apron_end : 38;
  const float side = Project(across).y > 0 ? edge : -101;
  supports(front, -101, front, edge);
  supports(38, side, apron_end, side);
  if (HasAnnex(p, kLighthouse)) {
    supports(-10, -98, -10, -42);
    supports(-10, side > 0 ? -42 : -98, 38, side > 0 ? -42 : -98);
    for (int x = -10; x < 38; x += 6) {
      line(point(x, -98, 3), point(x, -42, 3), 7, x % 4 ? kBoard : kBeam);
    }
  }
  for (int x = 38; x <= apron_end; x += 6) {
    line(point(x, -101), point(x, edge), 8, kBeam);
    line(point(x, -101, 3), point(x, edge, 3), 6.5f,
         x % 4 ? kBoard : Color{192, 131, 77, 255});
  }
  for (float y : {-101.f, edge}) {
    line(point(34, y, 4), point(apron_end + 3, y, 4), 5, kBeam);
    for (int x = 38; x <= apron_end; x += 24) {
      line(point(x, y), point(x, y, 15), 7, kBeam);
      DrawCircleV(point(x, y, 15), 3, kGold);
    }
  }
  if (w.level == kDryDock) {
    quad(point(40, 38, 4), point(160, 38, 4), point(160, 102, 4),
         point(40, 102, 4), kShade);
    for (int x = 46; x < 160; x += 13) {
      line(point(x, 37, 5), point(x, 103, 5), 6, kBoard);
      for (int y : {39, 101}) {
        line(point(x, y, 4), point(x, y, 16), 5, kBeam);
      }
    }
    for (int y : {49, 91}) {
      line(point(40, y, 7), point(160, y, 7), 3, kGold);
    }
  }
  auto draw_warehouse = [&] {
    for (int x : {90, 156}) {
      quad(point(x, -90, 4), point(x, -24, 4), point(x, -24, 45),
           point(x, -90, 45), kBeam);
      triangle(point(x, -90, 45), point(x, -24, 45), point(x, -57, 72), kBoard);
    }
    for (int y : {-90, -24}) {
      quad(point(90, y, 4), point(156, y, 4), point(156, y, 45),
           point(90, y, 45), kBoard);
      for (int x = 92; x < 156; x += 8) {
        line(point(x, y, 4), point(x, y, 45), 2, kBeam);
      }
      for (int x : {102, 143}) {
        line(point(x, y, 22), point(x, y, 37), 13, kBeam);
        line(point(x, y, 24), point(x, y, 35), 8, kGold);
        line(point(x, y, 24), point(x, y, 35), 1, kBeam);
      }
    }
    const int face = Project(axis).y > 0 ? 156 : 90;
    for (int y = -88; y <= -25; y += 6) {
      line(point(face, y, 4), point(face, y, 45), 5, kBoard);
    }
    line(point(face, -57, 4), point(face, -57, 35), 30, kShade);
    for (int y : {-74, -40}) {
      line(point(face, y, 3), point(face, y, 43), 4, kGold);
    }
    for (int sign : {-1, 1}) {
      for (int j = 0; j <= 10; ++j) {
        const int y = -57 + sign * (38 - j * 4);
        line(point(84, y, 43 + 3 * j), point(162, y, 43 + 3 * j), 6,
             j % 2 ? kTile : Color{57, 119, 122, 255});
      }
      line(point(face, -57 + sign * 38, 43), point(face, -57, 73), 4, kGold);
    }
    line(point(83, -57, 74), point(163, -57, 74), 5, kGold);
  };
  auto draw_crane = [&] {
    const auto base = point(45, 10, 6), peak = point(45, 10, 106),
               tip = point(-28, 10, 80);
    for (int sign : {-1, 1}) {
      line(point(45, 10 + sign * 14, 5), point(45, 10, 62), 5, kBeam);
    }
    line(base, peak, 10, kBeam);
    line(base, peak, 5, kBoard);
    line(peak, tip, 2, kShade);
    line(peak, point(76, 10, 52), 2, kShade);
    line(point(76, 10, 52), tip, 8, kBeam);
    line(point(76, 10, 54), tip, 4, kGold);
    line(point(45, 10, 26), point(4, 10, 68), 5, kBoard);
    for (auto pin : {tip, peak, point(45, 10, 61)}) {
      DrawCircleV(pin, 6, kShade);
      DrawCircleV(pin, 4, kGold);
      DrawCircleV(pin, 2, kBeam);
    }
    Vector2 hook{
        tip.x,
        tip.y + 32 + (w.trip.empty() ? 0.f : float(std::sin(time * 2)) * 6)};
    line(tip, hook, 2, kShade);
    DrawRing(hook, 3, 5, 0, 290, 16, kGold);
    triangle(peak, {peak.x + 26, peak.y + 5}, {peak.x, peak.y + 12},
             {191, 68, 42, 255});
  };
  // Sort by the projected foot of each structure, never by roof height.
  // The shore can face any direction, even between piers of the same town.
  enum class Part { kWarehouse, kCrane, kAnnex, kCrate };
  struct Site {
    float x;
    float y;
    Part part;
    Annex annex = kAnnexCount;
  };
  std::array<Site, 12> sites = {{{123, -57, Part::kWarehouse},
                                 {45, 10, Part::kCrane},
                                 {12, -70, Part::kAnnex, kLighthouse},
                                 {207, -62, Part::kAnnex, kRepairShop},
                                 {297, -62, Part::kAnnex, kChartRoom},
                                 {387, -62, Part::kAnnex, kSupplyDepot},
                                 {387, 72, Part::kAnnex, kAdmiralty},
                                 {257, 72, Part::kAnnex, kGreatYard}}};
  int count = 8;
  for (int i = 0; i < std::min(4, (w.stored + 3) / 4); ++i) {
    sites[count++] = {145.f - i * 19, 4, Part::kCrate};
  }
  std::sort(sites.begin(), sites.begin() + count,
            [&](const Site& a, const Site& b) {
              return point(a.x, a.y).y < point(b.x, b.y).y;
            });
  for (int i = 0; i < count; ++i) {
    const auto& site = sites[i];
    switch (site.part) {
      case Part::kWarehouse:
        draw_warehouse();
        break;
      case Part::kCrane:
        if (w.level >= 3) {
          draw_crane();
        }
        break;
      case Part::kCrate:
        Crate(Project(p.dock + axis * site.x + across * site.y) - Vec{0, 6});
        break;
      case Part::kAnnex:
        if (HasAnnex(p, site.annex)) {
          if (site.annex == kLighthouse) {
            draw_lighthouse(site.x, site.y);
          } else {
            draw_annex(site.annex, site.x, site.y);
          }
        }
        break;
    }
  }
}
void DrawFreightCart(const FreightCart& cart, Vec position) {
  Vec forward = Normalized(cart.facing);
  Vec side{-forward.y, forward.x};
  auto point = [&](float along, float across, float height = 0) {
    return ToVector2(position + Project(forward * along + side * across) -
                     Vec{0, height});
  };
  auto ellipse = [](Vector2 centre, float width, float height, Color color) {
    DrawEllipse(static_cast<int>(centre.x), static_cast<int>(centre.y), width,
                height, color);
  };
  ellipse(point(0, 0), 23, 9, {12, 19, 17, 100});
  for (float across : {-18.f, 18.f}) {
    for (float along : {-13.f, 13.f}) {
      auto wheel = point(along, across, 3);
      DrawCircleV(wheel, 5, {35, 29, 23, 255});
      DrawCircleLines(static_cast<int>(wheel.x), static_cast<int>(wheel.y), 4,
                      {169, 126, 70, 255});
      for (int spoke = 0; spoke < 3; ++spoke) {
        const float angle = spoke * 1.0472f;
        const float x = std::cos(angle) * 4, y = std::sin(angle) * 4;
        DrawLineEx({wheel.x - x, wheel.y - y}, {wheel.x + x, wheel.y + y}, 1,
                   kGold);
      }
      DrawCircleV(wheel, 1.5f, {79, 61, 41, 255});
    }
  }
  const std::array<Vector2, 4> bed = {point(-24, -15, 10), point(24, -15, 10),
                                      point(24, 15, 10), point(-24, 15, 10)};
  DrawTriangle(bed[0], bed[2], bed[1], {126, 85, 46, 255});
  DrawTriangle(bed[0], bed[3], bed[2], {126, 85, 46, 255});
  for (int plank = -3; plank <= 3; ++plank) {
    DrawLineEx(point(plank * 6, -15, 10), point(plank * 6, 15, 10), 1,
               {84, 53, 35, 255});
  }
  for (size_t i = 0; i < bed.size(); ++i) {
    DrawLineEx(bed[i], bed[(i + 1) % bed.size()], 3, {195, 151, 86, 255});
  }
  if (cart.quantity > 0) {
    for (float along : {-12.f, 7.f}) {
      ellipse(point(along, 0, 16), 7, 5, {190, 176, 118, 255});
      DrawLineEx(point(along, -4, 16), point(along, 4, 16), 1,
                 {100, 85, 49, 255});
    }
  }
  // One draft animal indicates this transport's abstraction; no roster
  // resident is cloned or silently removed to provide a driver.
  DrawLineEx(point(24, -9, 9), point(41, -9, 9), 2, {126, 85, 46, 255});
  DrawLineEx(point(24, 9, 9), point(41, 9, 9), 2, {126, 85, 46, 255});
  ellipse(point(44, 0, 10), 10, 6, {148, 143, 123, 255});
  ellipse(point(43, 0, 13), 8, 3, {187, 178, 151, 255});
  for (int side_sign : {-1, 1}) {
    DrawLineEx(point(40, side_sign * 5, 10), point(40, side_sign * 5, 0), 3,
               {104, 86, 71, 255});
    DrawLineEx(point(54, side_sign * 3, 11), point(50, side_sign * 7, 18), 3,
               {122, 108, 89, 255});
  }
  DrawCircleV(point(56, 0, 10), 5, {121, 119, 103, 255});
  DrawLineEx(point(55, -8, 13), point(58, 8, 13), 2, {216, 207, 175, 255});
}
}  // namespace

Renderer::Renderer() {
  // Residents have their own strips; the terrain atlas retains legacy outfits.
  const int building_start =
      kOutfitStart + static_cast<int>(GetContent().outfits.size()) * 5;
  biome_sprite_start_ = building_start + 2 * kBuildingSet;
  int count = biome_sprite_start_ + 36;
  sprites_.resize(count);
  Image atlas = GenImageColor(1024, ((count + 7) / 8) * 160, BLANK);
  for (int index = 0; index < count; index++) {
    const int ox = (index % 8) * 128, oy = (index / 8) * 160;
    sprites_[index] = {static_cast<float>(ox), static_cast<float>(oy), 128,
                       160};
    const int climate_sprite = index - biome_sprite_start_;
    const int biome = climate_sprite >= 0 ? (climate_sprite % 18) / 3 : -1;
    int base = index, frame = 0;
    if (index >= 28 && index < 44) {
      base = 13 + (index - 28) / 4;
      frame = (index - 28) % 4 + 1;
    }
    if (index >= 44 && index < 48) {
      base = 17;
      frame = (index - 44) % 4 + 1;
    }
    if (index >= 48 && index < 52) {
      base = 25;
      frame = (index - 48) % 4 + 1;
    }
    int clothing = index >= kOutfitStart && index < building_start
                       ? (index - kOutfitStart) / 5
                       : -1;
    int building = index >= building_start && index < biome_sprite_start_
                       ? index - building_start
                       : -1;
    if (building >= 0) {
      PaintBuilding(atlas, ox, oy, building % kBuildingSet,
                    building >= kBuildingSet);
      continue;
    }
    if (clothing >= 0) {
      base = 16;
      frame = (index - kOutfitStart) % 5;
    }
    int stride = frame ? std::array<int, 4>{-3, 0, 3, 0}[(frame - 1) % 4] : 0;
    int bob = frame ? (frame % 2) : 0;
    auto rect = [&](int x, int y, int w, int h, Color color) {
      ImageDrawRectangle(&atlas, ox + x, oy + y, w, h, color);
    };
    auto circle = [&](int x, int y, int r, Color color) {
      ImageDrawCircle(&atlas, ox + x, oy + y, r, color);
    };
    auto line = [&](int x, int y, int xx, int yy, Color color) {
      ImageDrawLine(&atlas, ox + x, oy + y, ox + xx, oy + yy, color);
    };
    auto tri = [&](int x, int y, int xx, int yy, int xxx, int yyy,
                   Color color) {
      ImageDrawTriangle(
          &atlas, {static_cast<float>(ox + x), static_cast<float>(oy + y)},
          {static_cast<float>(ox + xx), static_cast<float>(oy + yy)},
          {static_cast<float>(ox + xxx), static_cast<float>(oy + yyy)}, color);
    };
    if (biome >= 0) {
      if (climate_sprite < 18) {
        PaintUnderstory(atlas, ox, oy, static_cast<Biome>(biome),
                        climate_sprite % 3);
      } else {
        PaintTree(atlas, ox, oy, static_cast<Biome>(biome), climate_sprite % 3);
      }
      continue;
    }
    if (base < 8 || (base >= 20 && base <= 22) || base == 52) {
      Color c =
          base < 6 ? Color{static_cast<uint8_t>(65 + base * 2),
                           static_cast<uint8_t>(91 + base * 3),
                           static_cast<uint8_t>(58 + base * 2), 255}
                   : Color{static_cast<uint8_t>(123 + (base - 6) * 5),
                           static_cast<uint8_t>(111 + (base - 6) * 4), 80, 255};
      if (base == 20) {
        c = {179, 162, 112, 255};
      }
      if (base == 21) {
        c = {69, 137, 143, 255};
      }
      if (base == 22) {
        c = {43, 97, 126, 255};
      }
      if (base == 52) {
        c = {63, 105, 113, 255};
      }
      tri(22, 120, 64, 96, 106, 120, c);
      tri(22, 120, 106, 120, 64, 144, c);
      for (int i = 0; i < 9; i++) {
        uint64_t h = Hash(index * 200 + i);
        int x = 32 + h % 64, y = 102 + (h >> 16) % 35;
        if (std::abs(x - 64) / 42.f + std::abs(y - 120) / 24.f > .8f) {
          continue;
        }
        if (base < 6) {
          line(x, y, x + 3, y - 1,
               Color{static_cast<unsigned char>(c.r - 13),
                     static_cast<unsigned char>(c.g - 13),
                     static_cast<unsigned char>(c.b - 10), 255});
        } else if (base <= 20) {
          rect(x, y, 2, 1, Color{150, 137, 102, 170});
        } else if (i % 5 == 0) {
          line(x, y, x + 9, y, {116, 179, 183, 125});
        }
      }
    } else if (base <= 10) {
      PaintTree(atlas, ox, oy, Biome::kWoodland, base - 8);
    } else if (base == 11 || base == 53) {
      const bool ore = base == 53;
      auto crag = [&](int cx, int cy, int size) {
        const Color sun =
            ore ? Color{132, 143, 161, 255} : Color{181, 186, 164, 255};
        const Color mid =
            ore ? Color{80, 90, 111, 255} : Color{126, 141, 132, 255};
        const Color dark =
            ore ? Color{58, 65, 84, 255} : Color{87, 105, 104, 255};
        const int left = cx - size, right = cx + size, top = cy - size;
        tri(left, cy, right + size / 2, cy - 2, cx + size / 2, cy + size / 3,
            {17, 36, 32, 90});
        tri(left, cy, cx - size / 2, top + 3, cx + size / 3, top, sun);
        tri(left, cy, cx + size / 3, top, cx, cy + 2, mid);
        tri(cx, cy + 2, cx + size / 3, top, right, cy - 2, dark);
        line(cx - size / 2, top + 3, cx + size / 3, top, {225, 217, 187, 255});
        line(cx + size / 3, top, cx - 1, cy - 4, {116, 123, 128, 255});
        if (size > 10) {
          const int seam = cy - size / 2;
          line(cx - size / 3, seam, cx - 2, seam + 2, dark);
          line(cx - 2, seam + 2, cx - 4, cy - 2, dark);
          line(cx - 3, seam + 3, cx - 5, cy - 2, sun);
          tri(cx + size / 3, top + 2, cx + size / 2, cy - 5, right - 1, cy - 3,
              mid);
          for (int i = 0; i < 12; ++i) {
            const auto bits = Hash(i + size * 10);
            const int px = cx - size / 2 + bits % (size / 2);
            const int py = cy - 3 - (bits >> 8) % (size / 3);
            line(px, py, px + 1, py, (bits & 64) ? dark : sun);
          }
        }
        if (ore) {
          for (int i = 0; i < 3; ++i) {
            const int px = cx - size / 2 + i * size / 3, py = cy - size / 2 + i;
            circle(px, py, 2, {204, 113, 60, 255});
            line(px - 1, py - 1, px + 1, py - 2, {255, 191, 113, 255});
          }
        }
      };
      crag(68, 142, 23);
      crag(49, 145, 13);
      crag(81, 148, 9);
      circle(60, 150, 3, {109, 119, 108, 255});
    } else if (base == 12 || base == 59) {
      tri(38, 142, 90, 142, 72, 152, {25, 48, 29, 90});
      for (int clump = 0; clump < 3; ++clump) {
        const int cx = 49 + clump * 15, cy = clump == 1 ? 124 : 135;
        circle(cx, cy, 14, {30, 74, 50, 255});
        for (int leaf = 0; leaf < 21; ++leaf) {
          const auto bits = Hash(clump * 100 + leaf);
          const int dx = static_cast<int>(bits % 21) - 10,
                    dy = static_cast<int>((bits >> 8) % 18) - 10;
          circle(
              cx + dx, cy + dy, 3,
              dx + dy < 0 ? Color{99, 151, 66, 255} : Color{49, 108, 58, 255});
          line(
              cx + dx - 2, cy + dy, cx + dx + 1, cy + dy - 2,
              dx + dy < 0 ? Color{172, 194, 81, 255} : Color{93, 141, 56, 255});
        }
        if (base == 59) {
          circle(cx, cy - 1, 13, {57, 99, 103, 255});
          for (int tuft = -2; tuft <= 2; ++tuft) {
            const int py = cy - 10 + tuft * tuft;
            circle(cx + tuft * 5, py, 6, {169, 201, 211, 255});
            circle(cx + tuft * 5, py - 2, 5, {239, 249, 249, 255});
          }
        }
        for (int fruit = 0; fruit < 3; ++fruit) {
          const int px = cx + fruit * 7 - 8,
                    py = cy + (fruit * 5 + clump * 3) % 11 - 7;
          circle(px, py, 3, {154, 37, 60, 255});
          circle(px - 1, py - 1, 2, {245, 86, 70, 255});
          line(px - 2, py - 2, px - 1, py - 2, {255, 204, 147, 255});
        }
      }
    } else if (base <= 16) {
      Color coat = base == 16   ? Color{216, 176, 98, 255}
                   : base == 13 ? Color{115, 151, 137, 255}
                   : base == 14 ? Color{171, 110, 89, 255}
                                : Color{143, 135, 171, 255};
      if (clothing >= 0) {
        auto color = GetContent().outfits[clothing].color;
        coat = {static_cast<uint8_t>(color[0]), static_cast<uint8_t>(color[1]),
                static_cast<uint8_t>(color[2]), 255};
      }
      rect(53, 141, 24, 4, {13, 26, 25, 100});
      rect(57 - stride, 127, 5, 16 - stride, {52, 56, 54, 255});
      rect(68 + stride, 127, 5, 16 + stride, {52, 56, 54, 255});
      tri(54, 107 - bob, 48, 134, 69, 127, {78, 51, 43, 255});
      tri(54, 108 - bob, 50, 132, 67, 125, coat);
      rect(55, 103 - bob, 21, 27, coat);
      rect(51, 106 - bob + stride, 4, 21, coat);
      rect(76, 106 - bob - stride, 4, 21, coat);
      circle(65, 96 - bob, 11, {85, 53, 35, 255});
      circle(66, 98 - bob, 9, {239, 190, 135, 255});
      rect(55, 89 - bob, 19, 6, {91, 56, 39, 255});
      const Color hair = (clothing + base - 1) % 3 == 1
                             ? Color{156, 82, 45, 255}
                             : Color{82, 52, 39, 255};
      for (int i = 0; i < 5; ++i) {
        circle(57 + i * 4, 90 - bob + i % 2, 4, hair);
        line(56 + i * 4, 88 - bob, 58 + i * 4, 87 - bob, {185, 120, 65, 255});
      }
      circle(56, 96 - bob, 3, hair);
      line(65, 102 - bob, 69, 102 - bob, {166, 91, 67, 255});
      rect(61, 97 - bob, 3, 3, {45, 44, 34, 255});
      rect(70, 97 - bob, 3, 3, {45, 44, 34, 255});
      rect(56, 105 - bob, 19, 4, {246, 220, 157, 255});
      rect(69, 109 - bob, 7, 21, {40, 35, 25, 68});
      rect(58, 116 - bob, 16, 3, {74, 66, 47, 255});
      rect(63, 116 - bob, 5, 4, {249, 198, 85, 255});
      for (int i = 0; i < 3; ++i) {
        circle(65, 110 - bob + i * 2, 1, kGold);
      }
      line(57, 110 - bob, 72, 125 - bob, {99, 61, 44, 255});
      rect(68, 120 - bob, 9, 7, {116, 69, 36, 255});
      rect(69, 121 - bob, 7, 3, {191, 122, 57, 255});
      circle(73, 124 - bob, 1, kGold);
      for (int s : {-1, 1}) {
        circle(65 + s * 12, 109 - bob - s * stride, 4, coat);
        circle(65 + s * 13, 126 - bob - s * stride, 3, {231, 171, 122, 255});
      }
      rect(58 - stride, 141 - stride, 7, 3, {75, 58, 43, 255});
      rect(68 + stride, 141 + stride, 7, 3, {75, 58, 43, 255});
      if (base == 16) {
        rect(53, 105 - bob, 6, 19, {107, 80, 48, 255});
        rect(54, 89 - bob, 24, 4, {127, 80, 40, 255});
        rect(58, 82 - bob, 15, 7, {218, 157, 69, 255});
      }
      if (base == 14 ||
          (clothing >= 0 && GetContent().outfits[clothing].id == "guard")) {
        circle(66, 91 - bob, 12, {80, 100, 117, 255});
        circle(63, 90 - bob, 9, {140, 164, 170, 255});
        rect(53, 92 - bob, 26, 3, {57, 72, 85, 255});
        rect(64, 79 - bob, 3, 17, kGold);
        tri(64, 81 - bob, 56, 74 - bob, 50, 83 - bob, {178, 55, 42, 255});
        rect(52, 101 - bob, 26, 5, {184, 192, 190, 255});
        circle(54, 113 - bob, 10, {69, 50, 39, 255});
        circle(54, 113 - bob, 9, kGold);
        circle(54, 113 - bob, 7,
               base == 14 ? Color{170, 57, 40, 255} : Color{42, 102, 124, 255});
        circle(54, 113 - bob, 3, kGold);
      }
      if (clothing >= 0 && GetContent().outfits[clothing].id == "scholar") {
        rect(54, 126, 22, 12, coat);
      }
    } else if (base == 17) {
      rect(51, 143, 29, 4, {14, 27, 22, 70});
      circle(62, 136 - bob * 2, 10, {188, 176, 146, 255});
      circle(74, 128 - bob * 2, 6, {198, 184, 150, 255});
      rect(73, 112 - bob * 2, 3, 14, {187, 171, 140, 255});
      rect(78, 114 - bob * 2, 3, 13, {187, 171, 140, 255});
      circle(76, 127 - bob * 2, 1, {39, 43, 32, 255});
      circle(51, 135 - bob * 2, 4, {224, 216, 194, 255});
      circle(58, 137 - bob * 2, 7, {159, 137, 107, 255});
      circle(57, 135 - bob * 2, 5, {213, 189, 147, 255});
      circle(77, 131 - bob * 2, 3, {244, 219, 182, 255});
      line(74, 114 - bob * 2, 74, 122 - bob * 2, {218, 149, 136, 255});
      line(79, 116 - bob * 2, 79, 123 - bob * 2, {218, 149, 136, 255});
      line(77, 127 - bob * 2, 78, 127 - bob * 2, {42, 33, 30, 255});
      circle(80, 130 - bob * 2, 1, {112, 72, 59, 255});
      rect(56, 142, 10, 3, {221, 201, 158, 255});
      rect(69, 142, 7, 3, {216, 191, 148, 255});
      if (frame) {
        rect(59 - stride, 139, 4, 5, {170, 160, 132, 255});
        rect(69 + stride, 139, 4, 5, {170, 160, 132, 255});
      }
    } else if (base == 18 || base == 19 || base == 58) {
      PaintBuilding(atlas, ox, oy, base == 58 ? kTownHall : base - 18, false);
    } else if (base == 23) {
      for (int i = 0; i < 7; i++) {
        int x = 44 + i * 6, y = 112 + (i * 13) % 21;
        const int tip = x + (i % 3 - 1) * 5;
        const int root = 142 + (i * 7) % 6;
        line(x, root, tip, y, {72, 112, 54, 255});
        tri(x - 1, root, x + 2, root, x + 8, y + 5, {105, 147, 61, 255});
        line(x, root, x - 6, y + 9, {179, 183, 74, 255});
        if (i % 3 != 0) {
          rect(tip - 2, y - 6, 4, 11, {125, 72, 40, 255});
          line(tip - 1, y - 5, tip - 1, y + 1, {217, 157, 83, 255});
        }
      }
    } else if (base == 24) {
      line(44, 141, 83, 141, {165, 207, 199, 190});
      line(49, 146, 77, 146, {129, 189, 190, 150});
      tri(49, 133, 77, 133, 66, 139, {160, 193, 193, 190});
      tri(73, 136, 82, 130, 82, 141, {172, 206, 202, 190});
      tri(50, 134, 63, 128, 76, 134, {56, 111, 132, 220});
      line(55, 134, 72, 134, {214, 238, 206, 230});
      circle(56, 132, 1, {32, 69, 73, 255});
      for (int i = 0; i < 4; ++i) {
        line(45 + i * 9, 146 + i % 2, 51 + i * 9, 146 + i % 2,
             {208, 246, 224, 210});
      }
    } else if (base == 25) {
      rect(40, 144, 54, 4, {14, 26, 27, 90});
      rect(46 - stride, 127, 6, 17 - stride, {88, 100, 100, 255});
      rect(69 + stride, 127, 6, 17 + stride, {88, 100, 100, 255});
      rect(42, 119 - bob, 40, 17, {106, 121, 121, 255});
      circle(83, 117 - bob, 10, {126, 137, 130, 255});
      tri(76, 110 - bob, 77, 101 - bob, 83, 110 - bob, {105, 119, 113, 255});
      tri(85, 110 - bob, 90, 101 - bob, 92, 113 - bob, {105, 119, 113, 255});
      rect(88, 117 - bob, 10, 6, {127, 135, 130, 255});
      rect(89, 115 - bob, 2, 2, {228, 164, 85, 255});
      tri(42, 122, 28, 113, 36, 128, {97, 113, 112, 255});
      circle(54, 126 - bob, 11, {96, 108, 112, 255});
      circle(75, 123 - bob, 13, {84, 98, 105, 255});
      tri(64, 112 - bob, 80, 127 - bob, 56, 120 - bob, {64, 79, 87, 255});
      tri(72, 119 - bob, 80, 132 - bob, 88, 121 - bob, {197, 197, 173, 255});
      for (int i = 0; i < 9; ++i) {
        const int px = 45 + i * 4;
        line(px, 120 - bob - i % 3, px - 5, 124 - bob, {153, 164, 156, 255});
      }
      rect(95, 116 - bob, 4, 4, {35, 41, 43, 255});
      line(85, 114 - bob, 91, 112 - bob, {54, 66, 72, 255});
      rect(88, 115 - bob, 3, 2, {255, 191, 74, 255});
      rect(46 - stride, 141 - stride, 10, 3, {52, 64, 68, 255});
      rect(69 + stride, 141 + stride, 10, 3, {52, 64, 68, 255});
    } else if (base == 26) {
      tri(26, 130, 103, 130, 89, 153, {125, 82, 48, 255});
      tri(26, 130, 89, 153, 40, 153, {155, 102, 55, 255});
      rect(35, 128, 60, 4, {205, 156, 82, 255});
      line(40, 138, 89, 138, {84, 66, 41, 255});
    } else if (base == 27) {
      for (int i = 0; i < 12; ++i) {
        const int px = 64 + 22 * std::cos(i * .524f),
                  py = 141 + 7 * std::sin(i * .524f);
        circle(px, py, 5, {82, 81, 73, 255});
        circle(px - 1, py - 2, 3, {151, 142, 119, 255});
      }
      rect(44, 137, 42, 7, {97, 70, 42, 255});
      line(48, 147, 81, 133, {139, 91, 42, 255});
      tri(48, 138, 65, 105, 84, 138, {228, 114, 48, 255});
      tri(58, 138, 65, 119, 73, 138, {244, 195, 80, 255});
      tri(51, 134, 48, 116, 65, 134, {227, 87, 39, 255});
      tri(68, 135, 80, 113, 80, 134, {244, 153, 49, 255});
      circle(64, 136, 6, {255, 231, 141, 255});
      for (int i = 0; i < 6; ++i) {
        circle(54 + (i * 11) % 23, 95 + i * 4, 1, kGold);
      }
    } else if (base == 54) {
      tri(51, 145, 61, 105, 73, 143, {131, 182, 213, 255});
      tri(73, 143, 80, 116, 89, 144, {151, 113, 220, 255});
      line(60, 116, 62, 137, {212, 225, 239, 255});
      tri(61, 106, 64, 139, 73, 143, {65, 123, 195, 255});
      tri(73, 143, 80, 116, 82, 137, {196, 154, 255, 255});
      line(56, 125, 61, 106, WHITE);
    } else if (base == 55) {
      circle(64, 138, 14, {105, 117, 148, 255});
      circle(64, 131, 7, {240, 229, 198, 255});
      line(50, 143, 78, 143, {163, 177, 180, 255});
      for (int i = -3; i <= 3; ++i) {
        line(64 + i * 4, 138 + std::abs(i), 64 + i * 2, 149,
             {189, 149, 173, 255});
      }
      circle(62, 129, 3, WHITE);
    } else if (base == 56) {
      rect(44, 122, 40, 23, {104, 104, 91, 255});
      rect(49, 127, 30, 4, {68, 83, 84, 255});
      rect(62, 132, 5, 7, {195, 154, 85, 255});
      for (int px : {46, 77}) {
        rect(px, 122, 4, 23, {76, 76, 68, 255});
        circle(px + 2, 126, 1, kGold);
        circle(px + 2, 142, 1, kGold);
      }
      line(44, 122, 83, 122, {186, 151, 87, 255});
      circle(64, 134, 1, {43, 60, 61, 255});
    } else if (base == 57) {
      for (int i = 0; i < 6; i++) {
        int x = 46 + i * 7;
        line(x, 144, x - 4, 110 + (i * 9) % 20, {154, 107, 131, 255});
        circle(x - 4, 110 + (i * 9) % 20, 4, {174, 131, 141, 255});
        line(x - 2, 136, x + 5, 126, {209, 133, 126, 255});
        circle(x + 5, 126, 3, {246, 175, 135, 255});
        circle(x - 5, 108 + (i * 9) % 20, 2, {243, 186, 161, 255});
      }
    }
  }
  // Deterministic fine grain enriches every material without new GPU textures.
  for (int index = 0; index < count; index++) {
    for (int grain = 0; grain < 180; grain++) {
      auto bits = Hash(index * 701 + grain);
      int x = (index % 8) * 128 + bits % 128,
          y = (index / 8) * 160 + (bits / 128) % 160;
      Color c = GetImageColor(atlas, x, y);
      if (c.a != 255) {
        continue;
      }
      int shade = static_cast<int>((bits >> 20) % 11) - 5;
      c.r = static_cast<unsigned char>(std::clamp(c.r + shade, 0, 255));
      c.g = static_cast<unsigned char>(std::clamp(c.g + shade, 0, 255));
      c.b = static_cast<unsigned char>(std::clamp(c.b + shade, 0, 255));
      ImageDrawPixel(&atlas, x, y, c);
    }
  }
  atlas_ = LoadTextureFromImage(atlas);
  mines_ = MineAtlas();
  UnloadImage(atlas);
  SetTextureFilter(atlas_, TEXTURE_FILTER_POINT);
  const std::string candidates[] = {
      std::string(FRONTIER_ROOT) + "/assets/IosevkaNerdFont-Medium.ttf",
      std::string(FRONTIER_ROOT) + "/assets/NotoSans.ttf",
      "/usr/share/fonts/google-noto-vf/NotoSans[wght].ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"};
  std::vector<int> points;
  for (int c = 32; c < 127; c++) {
    points.push_back(c);
  }
  for (int c = 0x400; c <= 0x45f; c++) {
    points.push_back(c);
  }
  points.push_back(0x2014);
  points.push_back(0x2026);
  for (int c = 0xa1; c <= 0xff; ++c) {
    points.push_back(c);
  }
  for (int point :
       {0x152, 0x153, 0x2013, 0x2019, 0x2190, 0x2191, 0x2192, 0x2193, 0x2212}) {
    points.push_back(point);
  }
  std::string font_path;
  for (auto& path : candidates) {
    if (std::filesystem::exists(path)) {
      font_path = path;
      break;
    }
  }
  int bytes = 0;
  auto* font_data =
      font_path.empty() ? nullptr : LoadFileData(font_path.c_str(), &bytes);
  // Rasterize each HUD size from one copy of the font file.
  for (int size = 12; size <= 64; size++) {
    Font loaded =
        !font_data
            ? GetFontDefault()
            : LoadFontFromMemory(".ttf", font_data, bytes, size, points.data(),
                                 static_cast<int>(points.size()));
    bool owned = loaded.texture.id != GetFontDefault().texture.id &&
                 loaded.texture.id != 0;
    if (!owned) {
      loaded = GetFontDefault();
    }
    SetTextureFilter(loaded.texture, TEXTURE_FILTER_POINT);
    fonts_.push_back({size, loaded, owned});
  }
  if (font_data) {
    UnloadFileData(font_data);
  }
  const std::string icon_root = std::string(FRONTIER_ROOT) + "/assets/ui/";
  icons_ = LoadTexture((icon_root + "icons.png").c_str());
  SetTextureFilter(icons_, TEXTURE_FILTER_POINT);
  std::ifstream manifest(icon_root + "icons.json");
  auto ids = nlohmann::json::parse(manifest).get<std::vector<std::string>>();
  for (int i = 0; i < static_cast<int>(ids.size()); i++) {
    icon_ids_[ids[i]] = i;
  }
  std::ifstream seals(icon_root + "knowledge.json");
  auto keys = nlohmann::json::parse(seals).get<std::vector<std::string>>();
  for (int i = 0; i < static_cast<int>(keys.size()); ++i) {
    seal_ids_[keys[i]] = i;
  }
  knowledge_ = LoadTexture((icon_root + "knowledge.png").c_str());
  parchment_ = LoadTexture((icon_root + "parchment.png").c_str());
  SetTextureFilter(knowledge_, TEXTURE_FILTER_BILINEAR);
  SetTextureFilter(parchment_, TEXTURE_FILTER_BILINEAR);
  items_.reserve(4096);
  ground_details_.reserve(4096);
}
Renderer::~Renderer() {
  if (regional_map_.texture.id) {
    UnloadTexture(regional_map_.texture);
  }
  if (globe_texture_.id) {
    UnloadTexture(globe_texture_);
  }
  for (auto& f : fonts_) {
    if (f.owned) {
      UnloadFont(f.font);
    }
  }
  for (auto& map : maps_) {
    if (map.texture.id) {
      UnloadTexture(map.texture);
    }
  }
  UnloadTexture(icons_);
  UnloadTexture(knowledge_);
  UnloadTexture(parchment_);
  CloseManual();
  UnloadTexture(atlas_);
  for (const auto& [id, art] : resident_art_) {
    UnloadTexture(art.strip);
  }
  for (const auto& [skin, preview] : look_previews_) {
    UnloadTexture(preview.texture);
  }
  UnloadTexture(mines_);
}
const Font& Renderer::GetFont(float size) const {
  const float scale =
      static_cast<float>(GetRenderHeight()) / std::max(1, GetScreenHeight());
  const int pixels = std::clamp(static_cast<int>(std::round(size * scale)),
                                fonts_.front().size, fonts_.back().size);
  return fonts_[pixels - fonts_.front().size].font;
}
float Renderer::TextSize(float size) {
  return std::round(std::max(16.f, size) * 1.25f * ActiveSettings().text_scale);
}
float Renderer::Measure(const std::string& s, float size) const {
  size = TextSize(size);
  return MeasureTextEx(GetFont(size), s.c_str(), size, 1).x;
}
void Renderer::Text(const std::string& s, float x, float y, float size,
                    Color color) const {
  size = TextSize(size);
  DrawTextEx(GetFont(size), s.c_str(), {std::round(x), std::round(y)}, size, 1,
             color);
}
std::vector<std::string> Renderer::WrapLines(const std::string& text,
                                             float width, float size) const {
  std::vector<std::string> lines;
  std::string line;
  for (size_t i = 0; i < text.size();) {
    int bytes = 0;
    GetCodepointNext(text.c_str() + i, &bytes);
    if (bytes <= 0) {
      break;
    }
    auto ch = text.substr(i, bytes);
    i += bytes;
    if (ch == "\n") {
      lines.push_back(line);
      line.clear();
      continue;
    }
    if (Measure(line + ch, size) > width && !line.empty()) {
      auto space = line.find_last_of(' ');
      if (space != std::string::npos) {
        auto tail = line.substr(space + 1);
        line.resize(space);
        lines.push_back(line);
        line = tail;
      } else {
        lines.push_back(line);
        line.clear();
      }
    }
    line += ch;
  }
  if (!line.empty()) {
    lines.push_back(line);
  }
  return lines;
}
void Renderer::Wrapped(const std::string& s, float x, float y, float width,
                       float size, Color color, int max_lines) const {
  const auto lines = WrapLines(s, width, size);
  const float line_height = TextSize(size) + 6;
  for (int i = 0; i < std::min(max_lines, static_cast<int>(lines.size()));
       ++i) {
    Text(lines[i], x, y + i * line_height, size, color);
  }
  if (max_lines > 0 && static_cast<int>(lines.size()) > max_lines) {
    Text("…", x + width - 20, y + (max_lines - 1) * line_height, size, color);
  }
}
Vec ClimbingOffset(const Save& save, const Port& ship, int npc) {
  if (ship.log.mission != Mission::kAscent ||
      (ship.phase != "inland" && ship.phase != "back to camp") ||
      (npc != ship.captain && npc != ship.specialist)) {
    return {};
  }
  const auto peak = ClimbTarget(save, ship);
  const auto* leader = GetCitizen(save, ship.specialist);
  const float lift =
      std::max(0.f, 1 - Length(leader->position - peak) / 180) * 218;
  return {npc == ship.captain ? -19.f : 19.f, -lift};
}
void Renderer::Sprite(int index, Vec position, Color tint, bool flip) const {
  auto src = sprites_[index];
  if (index < 8 || (index >= 20 && index <= 22) || index == 52) {
    src.x += 22;
    src.y += 96;
    src.width = 84;
    src.height = 48;
    DrawTexturePro(atlas_, src,
                   {position.x, position.y, kTileSize * 1.7320508f, kTileSize},
                   {kTileSize * .8660254f, kTileSize * .5f}, 0, tint);
  } else {
    if (flip) {
      src.width = -src.width;
    }
    DrawTextureRec(atlas_, src, {position.x - 64, position.y - 144}, tint);
  }
}
bool Renderer::Visible(Vec position, const Camera2D& c, float margin) const {
  auto screen = GetWorldToScreen2D(ToVector2(position), c);
  return screen.x > -margin && screen.y > -margin &&
         screen.x < GetScreenWidth() + margin &&
         screen.y < GetScreenHeight() + margin;
}
size_t Renderer::DrawWorld(const World& world, const Save& save,
                           const Gameplay& game, const Camera2D& camera,
                           double time, float alpha,
                           const Resource* highlighted, float gathering) {
  items_.clear();
  ground_.Begin(camera);
  std::vector<Vec> visible_claims;
  std::vector<PierFootprint> aprons;
  std::vector<Item> pier_scenery;
  if (!save.submerged) {
    for (const auto& port : save.ports) {
      if (port.works.level >= 2 && Visible(Project(port.dock), camera, 560)) {
        aprons.push_back({port.dock,
                          Normalized(FreightDepot(port.city) - port.dock),
                          float(ApronEnd(port)),
                          port.works.level == kDryDock ? 112.f : 26.f});
      }
    }
    for (int city = 0; city < static_cast<int>(save.exchange.accounts.size());
         ++city) {
      const auto& field = save.exchange.accounts[city].deposit;
      for (int i = 0; i < 3; ++i) {
        const auto& site = field.sites[i];
        Vec pos{site.x, site.y};
        if (site.serviced >= 0 && world.chunks.contains(ChunkAt(pos)) &&
            Visible(Project(pos), camera)) {
          visible_claims.push_back(Project(pos));
          items_.push_back(
              {Project(pos), -1, WHITE, false, -1, -1, nullptr, city * 3 + i});
        }
      }
    }
  }
  ground_details_.clear();
  size_t count = 0;
  for (auto& [coord, chunk] : world.chunks) {
    // Chunk bounds first, then individual tile bounds, all in projected
    // coordinates.
    Vec mid =
        Project({(coord.x + .5f) * kChunkSize, (coord.y + .5f) * kChunkSize});
    if (!Visible(mid, camera, kChunkSize * 1.5f * camera.zoom)) {
      continue;
    }
    for (int y = 0; y < kChunkTiles; y++) {
      for (int x = 0; x < kChunkTiles; x++) {
        Vec position = Project({(coord.x * kChunkTiles + x + .5f) * kTileSize,
                                (coord.y * kChunkTiles + y + .5f) * kTileSize});
        if (!Visible(position, camera, 100)) {
          continue;
        }
        auto t = chunk.tiles[y * kChunkTiles + x];
        Vec tile_world = Unproject(position);
        // The procedural town clearing is a spawn exclusion zone, not pavement.
        t.path = !save.submerged && RoadAt(save, tile_world);
        if (save.submerged && t.terrain != Terrain::kDeep &&
            t.terrain != Terrain::kShallow) {
          continue;
        }
        Color tint = WHITE;
        if (!save.submerged &&
            (t.terrain == Terrain::kDeep || t.terrain == Terrain::kShallow)) {
          uint8_t light = static_cast<uint8_t>(
              243 + std::sin(time * 1.5 + (coord.x * kChunkTiles + x) * .8 +
                             (coord.y * kChunkTiles + y) * .6) *
                        12);
          tint = {light, light, 255, 255};
        }
        if (save.submerged) {
          Vec cell_world{(coord.x * kChunkTiles + x + .5f) * kTileSize,
                         (coord.y * kChunkTiles + y + .5f) * kTileSize};
          auto cell = MapCell(cell_world);
          if (ObjectId(cell.x, cell.y, save.seed) % 31 == 0) {
            tint = {209, 137, 160, 255};
          }
          if (Length(cell_world - save.player) > 650) {
            tint = {115, 139, 147, 255};
          }
        }
        if (save.submerged) {
          Sprite(52, position, tint);
        } else {
          const int tx = coord.x * kChunkTiles + x,
                    ty = coord.y * kChunkTiles + y;
          ground_.Add(
              tx, ty, ColorTint(SurfaceColor(t.terrain, t.biome), tint),
              t.terrain == Terrain::kShallow || t.terrain == Terrain::kDeep);
          ground_details_.push_back({position, ObjectId(tx, ty, save.seed),
                                     t.terrain, t.path, t.biome, tint});
        }
        count++;
      }
    }
    for (auto& resource : save.submerged ? chunk.underwater : chunk.resources) {
      if (save.harvested.contains(resource.id) ||
          (!save.submerged &&
           (RoadAt(save, resource.pos) ||
            std::any_of(save.facilities.begin(), save.facilities.end(),
                        [&](const auto& f) {
                          return Length(resource.pos - f.position) < 75;
                        })))) {
        continue;
      }
      auto position = Project(resource.pos);
      if (!Visible(position, camera)) {
        continue;
      }
      if (std::any_of(aprons.begin(), aprons.end(), [&](const auto& apron) {
            return apron.Covers(resource.pos);
          })) {
        continue;
      }
      int image = resource.kind == ResourceKind::kTree    ? 8 + resource.variant
                  : resource.kind == ResourceKind::kStone ? 11
                  : resource.kind == ResourceKind::kBerry ? 12
                  : resource.kind == ResourceKind::kReed  ? 23
                  : resource.kind == ResourceKind::kFish  ? 24
                  : resource.kind == ResourceKind::kOre ||
                          resource.kind == ResourceKind::kCopperOutcrop
                      ? 53
                  : resource.kind == ResourceKind::kCrystal ||
                          resource.kind == ResourceKind::kCrystalOutcrop
                      ? 54
                  : resource.kind == ResourceKind::kPearl ? 55
                                                          : 56;
      Color resource_tint = WHITE;
      if (resource.kind == ResourceKind::kCopperOutcrop) {
        resource_tint = {255, 164, 103, 255};
      }
      if (image == 12 && BiomeAt(resource.pos, save.seed) == Biome::kTundra) {
        image = 59;
      }
      if (!save.submerged && resource.kind == ResourceKind::kTree) {
        for (Vec claim : visible_claims) {
          const auto delta = position - claim;
          if (std::abs(delta.x) < 66 && delta.y >= 0 && delta.y < 103) {
            resource_tint.a = 42;
            break;
          }
        }
        const int biome = static_cast<int>(BiomeAt(resource.pos, save.seed));
        if (biome < 6) {
          image = biome_sprite_start_ + 18 + biome * 3 + resource.variant % 3;
        }
      }
      // Trees rooted in front of the pier stay in the foreground. Use
      // smaller shoreline trees where full crowns would hide the buildings.
      const bool shoreline_tree =
          resource.kind == ResourceKind::kTree &&
          std::any_of(aprons.begin(), aprons.end(), [&](const auto& apron) {
            return apron.Covers(resource.pos - Vec{55, 55}) ||
                   apron.Covers(resource.pos - Vec{90, 90});
          });
      const bool behind_pier =
          resource.kind == ResourceKind::kFish &&
          std::any_of(aprons.begin(), aprons.end(), [&](const auto& apron) {
            return Length(resource.pos - apron.dock) < 100;
          });
      (behind_pier ? pier_scenery : items_)
          .push_back({.pos = position,
                      .sprite = image,
                      .tint = resource_tint,
                      .shoreline_tree = shoreline_tree});
    }
    for (auto& a : chunk.animals) {
      if (save.submerged) {
        continue;
      }
      auto position = Project(a.previous + (a.pos - a.previous) * alpha);
      bool moving = Length(a.pos - a.previous) > .01f;
      if (Visible(position, camera)) {
        items_.push_back({position,
                          moving ? 44 + static_cast<int>(a.walk) % 4 : 17,
                          WHITE, Project(a.pos - a.previous).x < 0});
      }
    }
    for (auto& enemy : chunk.enemies) {
      if (save.submerged) {
        continue;
      }
      if (save.defeated.contains(enemy.id)) {
        continue;
      }
      auto position =
          Project(enemy.previous + (enemy.pos - enemy.previous) * alpha);
      int image = enemy.kind ? (Length(enemy.pos - enemy.previous) > .01f
                                    ? 32 + static_cast<int>(enemy.walk) % 4
                                    : 14)
                             : (Length(enemy.pos - enemy.previous) > .01f
                                    ? 48 + static_cast<int>(enemy.walk) % 4
                                    : 25);
      if (Visible(position, camera)) {
        items_.push_back({position, image,
                          enemy.flash > 0    ? Color{255, 160, 135, 255}
                          : enemy.windup > 0 ? Color{236, 188, 130, 255}
                                             : WHITE,
                          Project(enemy.pos - enemy.previous).x < 0});
      }
    }
  }
  if (!save.submerged) {
    for (const auto& plot : save.plots) {
      if (!plot.resource.id ||
          !world.chunks.contains(ChunkAt(plot.resource.pos))) {
        continue;
      }
      Vec position = Project(plot.resource.pos);
      if (Visible(position, camera)) {
        int sprite = plot.ready ? (plot.good == 0   ? 8
                                   : plot.good == 2 ? 12
                                                    : 23)
                                : 12;
        if (sprite == 12 &&
            BiomeAt(plot.resource.pos, save.seed) == Biome::kTundra) {
          sprite = 59;
        }
        if (plot.ready && plot.good == 0) {
          const int biome =
              static_cast<int>(BiomeAt(plot.resource.pos, save.seed));
          if (biome < 6) {
            sprite =
                biome_sprite_start_ + 18 + biome * 3 + plot.resource.id % 3;
          }
        }
        items_.push_back(
            {position, sprite, plot.ready ? WHITE : Color{138, 183, 112, 190}});
      }
    }
  }
  ground_.Draw();
  ground_.DrawSurf(time);
  for (const auto& tile : ground_details_) {
    if (tile.path || tile.terrain != Terrain::kForest) {
      continue;
    }
    const auto bits = tile.id;
    const bool lush =
        tile.biome == Biome::kMeadow || tile.biome == Biome::kMarsh;
    if (bits % 9 >= (lush ? 6 : tile.biome == Biome::kTundra ? 2 : 4)) {
      continue;
    }
    const int sprite = biome_sprite_start_ + static_cast<int>(tile.biome) * 3 +
                       (bits >> 9) % 3;
    const Vec offset{static_cast<float>((bits >> 18) % 35) - 17,
                     static_cast<float>((bits >> 25) % 17) + 12};
    Sprite(sprite, tile.position + offset, tile.tint, (bits >> 33) % 2 != 0);
  }
  // Draw decoration after all terrain sprites to keep the atlas batch intact.
  for (const auto& tile : ground_details_) {
    Vec position = tile.position;
    uint64_t detail = tile.id;
    if ((tile.terrain == Terrain::kDeep || tile.terrain == Terrain::kShallow)) {
      float phase = static_cast<float>(time) * 1.7f + (detail % 97) * .1f;
      Vec ripple =
          position + Vec{std::sin(phase) * 8 +
                             static_cast<float>((detail >> 12) % 31) - 15,
                         static_cast<float>(detail % 23) - 11};
      DrawLineEx(
          ToVector2(ripple - Vec{12, 0}),
          ToVector2(ripple + Vec{8, std::sin(phase) * 2}), 1.5f,
          {135, 201, 206,
           static_cast<unsigned char>(60 + 45 * (1 + std::sin(phase)) * .5f)});
      if (tile.terrain == Terrain::kShallow && detail % 3 == 0) {
        DrawEllipseLines(static_cast<int>(ripple.x), static_cast<int>(ripple.y),
                         20, 5, {204, 224, 196, 100});
      }
      const bool coast = tile.terrain == Terrain::kShallow;
      if (!save.submerged && detail % (coast ? 53 : 257) == 0) {
        const auto location = Unproject(position);
        if (location.y < -3000) {
          const auto sea = OceanConditions(location, save.seed, save.turn);
          const auto drift =
              Vec{std::sin(float(save.turn % 480) * .01309f) * 320,
                  std::cos(float(save.turn % 480) * .01309f) * 220};
          const Vec displaced = location + drift;
          if (coast || (sea.ice && OpenWater(save, displaced))) {
            DrawSeaLife(coast ? position : Project(displaced), detail, time,
                        coast, sea.ice);
          }
          if (!coast && detail % 4 == 0) {
            const int school = SchoolSize(save, location);
            for (int i = 0; i < school; ++i) {
              const float x =
                  position.x + (i % 6) * 12 + std::sin(time + i) * 4;
              const float y = position.y + (i / 6) * 7 + std::cos(time + i) * 2;
              DrawEllipse(x, y, 4, 1.6f, {144, 217, 222, 162});
              DrawTriangle({x - 3, y}, {x - 7, y - 2}, {x - 7, y + 2},
                           {97, 184, 199, 160});
            }
          }
        }
      }
    } else if (tile.terrain == Terrain::kSand) {
      for (int i = 0; i < 5; ++i) {
        const auto bits = Hash(detail + i);
        const float dx = static_cast<int>(bits % 43) - 21,
                    dy = static_cast<int>((bits >> 12) % 21) - 10;
        DrawEllipse(position.x + dx, position.y + dy, 1 + bits % 3, 1,
                    {153, 109, 66, 125});
      }
    }
  }
  if (!save.submerged) {
    // Footpaths are scenery; only explicit roads participate in freight.
    for (const auto& town : Settlements()) {
      const Vec centre = Project(town.pos);
      if (!Visible(centre, camera, 430 * camera.zoom)) {
        continue;
      }
      const bool snow = BiomeAt(town.pos, save.seed) == Biome::kTundra;
      DrawEllipse(centre.x, centre.y, 99, 53, {67, 59, 45, 98});
      DrawEllipse(centre.x, centre.y, 94, 50, {151, 119, 70, 205});
      DrawEllipse(centre.x, centre.y, 84, 44, {174, 143, 102, 235});
      for (int p = 0; p < 48; ++p) {
        const float angle = p * 6.2831853f / 48;
        const Vector2 curb{centre.x + std::cos(angle) * 89,
                           centre.y + std::sin(angle) * 47};
        const Vector2 tangent{-std::sin(angle) * 5, std::cos(angle) * 2.65f};
        DrawLineEx(
            {curb.x - tangent.x, curb.y - tangent.y},
            {curb.x + tangent.x, curb.y + tangent.y}, 5,
            snow ? Color{218, 226, 217, 245} : Color{224, 188, 135, 245});
      }
      for (int ring = 1; ring <= 5; ++ring) {
        for (int p = 0; p < ring * 9; ++p) {
          const float angle = p * 6.2831853f / (ring * 9) + ring * .39f;
          const int px = centre.x + std::cos(angle) * ring * 15;
          const int py = centre.y + std::sin(angle) * ring * 7.7f;
          DrawEllipse(px, py, 7, 3.8f, {119, 96, 72, 155});
          DrawEllipse(px, py - 1, 6.6f, 3.4f,
                      p % 3 == 0 ? Color{194, 161, 120, 255}
                                 : Color{218, 188, 144, 255});
        }
      }
      for (int i = 0; i < 5 + town.rarity; ++i) {
        const float angle = i * 6.2831853f / (5 + town.rarity);
        const Vec house =
            town.pos + Vec{std::cos(angle) * 235, std::sin(angle) * 235};
        const auto key = ObjectId(static_cast<int>(house.x),
                                  static_cast<int>(house.y), save.seed);
        const Vec door = Project(house) + Vec{key & 256 ? -17.f : 17.f, -3};
        const Vec bend = centre + (door - centre) * .54f + Vec{9, 8};
        for (const auto point : {centre, door}) {
          const Vec normal =
              Normalized(Vec{point.y - bend.y, bend.x - point.x});
          DrawLineEx(ToVector2(point), ToVector2(bend), 26, {101, 82, 58, 140});
          DrawLineEx(ToVector2(point), ToVector2(bend), 19,
                     {201, 167, 108, 213});
          for (int sign : {-1, 1}) {
            const auto offset = normal * (sign * 5);
            DrawLineEx(ToVector2(point + offset), ToVector2(bend + offset), 2,
                       {142, 97, 58, 98});
          }
          DrawCircleV(ToVector2(bend), 10, {201, 167, 108, 255});
          const int steps =
              std::max(2, static_cast<int>(Length(bend - point) / 7));
          for (int j = 1; j < steps; ++j) {
            const auto bits = Hash(key + j + (point.x == door.x ? 71 : 0));
            const Vec p =
                point + (bend - point) * (static_cast<float>(j) / steps);
            const Vec stone = p + normal * (static_cast<float>(bits % 15) - 7);
            DrawEllipse(stone.x, stone.y, 2 + bits % 3, 1.5f,
                        {248, 214, 155, 158});
            const Vec edge = p + normal * ((bits & 16 ? 1.f : -1.f) *
                                           (11 + (bits >> 6) % 5));
            DrawEllipse(edge.x, edge.y, 4, 2, {81, 72, 48, 105});
            DrawEllipse(
                edge.x, edge.y - 1, 3, 1.5f,
                snow ? Color{229, 236, 230, 222} : Color{205, 179, 128, 196});
          }
        }
      }
    }
    for (const auto& port : save.ports) {
      if (!port.works.level) {
        continue;
      }
      const auto start = FreightDepot(port.city);
      const auto axis = Normalized(port.dock - start);
      const Vec cross{-axis.y, axis.x};
      const float length = Length(port.dock - start) - 144;
      for (float d = 0; d < length; d += 18) {
        const auto a = start + axis * d;
        if (!Visible(Project(a), camera, 48)) {
          continue;
        }
        const auto b = start + axis * std::min(d + 18, length);
        DrawLineEx(ToVector2(Project(a)), ToVector2(Project(b)), 22,
                   {99, 77, 57, 255});
        DrawLineEx(ToVector2(Project(a)), ToVector2(Project(b)), 17,
                   {180, 150, 108, 255});
        for (int i : {-5, 5}) {
          DrawLineEx(ToVector2(Project(a + cross * i)),
                     ToVector2(Project(b + cross * i)), 2, {119, 91, 66, 255});
        }
      }
    }
    for (const auto& road : save.roads) {
      for (size_t i = 1; i < road.points.size(); ++i) {
        float length = Length(road.points[i] - road.points[i - 1]);
        int steps = static_cast<int>(std::ceil(length / 24));
        for (int j = 0; j < steps; ++j) {
          Vec a = road.points[i - 1] + (road.points[i] - road.points[i - 1]) *
                                           (static_cast<float>(j) / steps);
          Vec b = road.points[i - 1] + (road.points[i] - road.points[i - 1]) *
                                           (static_cast<float>(j + 1) / steps);
          if (!Visible(Project(a), camera, 70)) {
            continue;
          }
          bool bridge = BridgeAt(save, (a + b) * .5f);
          Vec normal = Normalized(Vec{-(b - a).y, (b - a).x}) * 22;
          Color road_color =
              bridge ? Color{149, 106, 65, 255} : Color{151, 129, 88, 255};
          auto p0 = ToVector2(Project(a - normal)),
               p1 = ToVector2(Project(a + normal));
          auto p2 = ToVector2(Project(b + normal)),
               p3 = ToVector2(Project(b - normal));
          auto triangle = [&](Vector2 x, Vector2 y, Vector2 z) {
            if ((y.x - x.x) * (z.y - x.y) - (y.y - x.y) * (z.x - x.x) > 0) {
              std::swap(y, z);
            }
            DrawTriangle(x, y, z, road_color);
          };
          triangle(p0, p1, p2);
          triangle(p0, p2, p3);
          if (bridge) {
            for (float fraction : {0.f, .5f}) {
              const Vec joint = a + (b - a) * fraction;
              DrawLineEx(ToVector2(Project(joint - normal)),
                         ToVector2(Project(joint + normal)), 2,
                         {86, 55, 33, 255});
            }
            for (int sign : {-1, 1}) {
              const Vec post = Project(a + normal * sign),
                        next = Project(b + normal * sign);
              DrawLineEx(ToVector2(post), ToVector2(post - Vec{0, 14}), 5,
                         {91, 60, 38, 255});
              DrawLineEx(ToVector2(post - Vec{0, 11}),
                         ToVector2(next - Vec{0, 11}), 3, {217, 171, 101, 255});
              DrawCircleV(ToVector2(post - Vec{0, 14}), 2.5f, kGold);
            }
          } else {
            for (int sign : {-1, 1}) {
              const auto wheel = normal * (sign * .48f);
              DrawLineEx(ToVector2(Project(a + wheel)),
                         ToVector2(Project(b + wheel)), 3, {112, 83, 56, 136});
            }
          }
        }
      }
    }
  }
  if (!save.submerged) {
    for (auto& b : world.buildings) {
      auto position = Project(b.pos);
      if (Visible(position, camera)) {
        const int building_start =
            kOutfitStart + static_cast<int>(GetContent().outfits.size()) * 5;
        Color tint = WHITE;
        auto head = Project(save.player) + Vec{0, -24};
        if (head.x > position.x - 58 && head.x < position.x + 58 &&
            head.y > position.y - 135 && head.y < position.y - 15) {
          tint.a = 201;
        }
        const auto key = ObjectId(static_cast<int>(b.pos.x),
                                  static_cast<int>(b.pos.y), save.seed);
        const auto* project = ProjectAt(save, b.pos);
        const bool improved =
            project && project->kind == "extension" && !project->remaining;
        const int style = improved ? (BuildingStyle(b, key) == 5 ? 9 : 5)
                                   : BuildingStyle(b, key);
        const bool snow = BiomeAt(b.pos, save.seed) == Biome::kTundra;
        const bool mirrored = !b.hall && (key & 256);
        items_.push_back({position,
                          building_start + style + (snow ? kBuildingSet : 0),
                          tint, mirrored, -1, -1, &b});
        if (!b.hall && b.facility != "site" && (snow || key % 3 != 0)) {
          const Vec stack =
              position + Vec{mirrored ? 30.f : -30.f,
                             -static_cast<float>(ChimneyHeight(style))};
          for (int i = 0; i < 6; ++i) {
            const float age =
                std::fmod(time * .29 + i / 6. + (key % 31) * .17, 1.);
            const Vec puff =
                stack +
                Vec{age * age * 22 +
                        age * std::sin(age * 9 + static_cast<float>(time)) * 4,
                    -age * 49};
            DrawCircleV(
                ToVector2(puff), 3 + age * 8,
                {227, 222, 199, static_cast<unsigned char>(110 * (1 - age))});
          }
        }
      }
    }
  }
  for (auto& n : world.npcs) {
    if (save.submerged || n.ruler ||
        (save.nation && n.id == save.controlled_npc) ||
        !ResidentActive(save, n.id) ||
        (SeaDuty(save, n.id) && OpenWater(save, n.pos))) {
      continue;
    }
    auto position = Project(n.previous + (n.pos - n.previous) * alpha);
    const int image = Length(n.pos - n.previous) > .01f
                          ? 1 + static_cast<int>(n.walk) % 4
                          : 0;
    bool flip = n.id == world.talking_npc ? Project(save.player - n.pos).x < 0
                                          : Project(n.pos - n.previous).x < 0;
    if (Visible(position, camera)) {
      items_.push_back({position, image, WHITE, flip, n.id});
    }
  }
  if (!save.submerged) {
    auto add_ridge = [&](Vec point, bool claimed) {
      if (Visible(Project(point), camera, 360)) {
        items_.push_back({.pos = Project(point),
                          .sprite = -1,
                          .tint = WHITE,
                          .summit = claimed ? 4 : 3});
      }
    };
    for (const auto& [id, ridge] : save.alpine.records) {
      add_ridge(ridge.peak.summit, ridge.ascents > 0);
    }
    for (const auto& port : save.ports) {
      const auto target = port.log.ridge_target;
      if (target.y &&
          !save.alpine.records.contains(MountainAt(save, target).seed)) {
        add_ridge(target, false);
      }
    }
    for (int region = 0; region < 3; ++region) {
      const auto& coast = save.coasts[region];
      if (coast.summit.y && Visible(Project(coast.summit), camera, 360)) {
        items_.push_back({.pos = Project(coast.summit),
                          .sprite = -1,
                          .tint = WHITE,
                          .summit = region});
      }
      for (const auto* ship : coast.fleet.Ships()) {
        const auto& fleet = *ship;
        if (fleet.hull && fleet.destination >= 0 &&
            Visible(Project(fleet.position), camera)) {
          Vehicle(save, 1, fleet.course.at(fleet.leg) - fleet.position,
                  save.turn_steps > 0, Project(fleet.position), time, true);
        }
      }
      const auto camp = save.survey_camps[region];
      if (!camp.y || !Visible(Project(camp), camera)) {
        continue;
      }
      const auto site = Project(camp);
      const float x = site.x + 34, y = site.y;
      DrawEllipse(x, y, 48, 13, {57, 47, 37, 113});
      DrawTriangle({x - 12, y - 38}, {x - 39, y}, {x + 12, y},
                   {206, 145, 74, 255});
      DrawTriangle({x - 12, y - 38}, {x + 12, y}, {x + 40, y - 9},
                   {252, 219, 152, 255});
      DrawTriangle({x - 12, y - 38}, {x + 40, y - 9}, {x + 14, y - 46},
                   {245, 192, 103, 255});
      DrawTriangle({x - 12, y - 24}, {x - 24, y}, {x - 5, y},
                   {58, 49, 46, 255});
      DrawLineEx({x + 14, y - 46}, {x + 14, y - 69}, 2, {72, 54, 46, 255});
      DrawTriangle({x + 14, y - 69}, {x + 14, y - 57}, {x + 38, y - 63}, kGold);
      Crate(site + Vec{65, 4});
      for (int i = 0; i < coast.stage; ++i) {
        const auto base = site + Vec{float((i - 1) * 90), -74.f - 26 * (i % 2)};
        const float u = base.x, v = base.y;
        DrawEllipse(u, v, 40, 9, {42, 33, 23, 110});
        DrawRectangle(u - 30, v - 36, 60, 36, {157, 98, 55, 255});
        for (int j = -28; j <= 28; j += 7) {
          DrawLine(u + j, v - 36, u + j, v, {98, 63, 38, 255});
        }
        DrawTriangle({u, v - 63}, {u - 38, v - 34}, {u + 38, v - 34},
                     {38, 93, 99, 255});
        DrawLineEx({u - 38, v - 34}, {u, v - 63}, 3, kGold);
        DrawLineEx({u, v - 63}, {u + 38, v - 34}, 3, kGold);
        DrawRectangle(u - 7, v - 25, 14, 25, {64, 43, 32, 255});
        for (int sign : {-1, 1}) {
          DrawRectangle(u + sign * 20 - 4, v - 23, 8, 11, kGold);
        }
      }
    }
    for (int pod = 0; pod < kOceanPods; ++pod) {
      const auto point = PodPosition(save, pod, save.turn);
      if (Visible(Project(point), camera)) {
        for (int i = 0; i < save.pods[pod].animals; ++i) {
          const auto offset =
              Vec{float((i % 3) * 51), float((i / 3) * 36 + (i % 2) * 18)};
          DrawSeaLife(Project(point + offset), pod, time + i * .54f, false,
                      false);
        }
      }
    }
    for (const auto& wreck : save.wrecks) {
      const auto pos = Project(wreck.position);
      if (!Visible(pos, camera)) {
        continue;
      }
      for (int i = 0; i < 6; ++i) {
        const float x = pos.x + std::sin(i * 4.f) * 24;
        const float y = pos.y + i * 5 + std::cos(time + i) * 2;
        DrawLineEx({x, y}, {x + 18, y - 6 + i * 2.f}, 4, {130, 81, 48, 220});
        DrawLineEx({x, y - 1}, {x + 14, y - 6 + i * 2.f}, 1, kGold);
      }
      if (wreck.log.raft_turns) {
        const float x = pos.x, y = pos.y + std::sin(time * 2) * 1.5f;
        DrawEllipse(x, y + 5, 35, 10, {17, 49, 56, 138});
        for (int i = -2; i <= 2; ++i) {
          const float offset = i * 3.f;
          DrawLineEx({x - 21 + offset, y + offset + 4},
                     {x + 21 + offset, y + offset - 4}, 4, {128, 72, 37, 255});
          DrawLineEx({x - 21 + offset, y + offset + 3},
                     {x + 21 + offset, y + offset - 5}, 2,
                     {226, 177, 106, 255});
        }
        for (int sign : {-1, 1}) {
          const float u = x + sign * 13;
          DrawLineEx({u - 8, y - sign * 2 - 7}, {u + 8, y - sign * 2 + 7}, 2,
                     {70, 48, 30, 255});
        }
        DrawLineEx({x + 16, y - 3}, {x + 16, y - 44}, 2, {100, 65, 41, 255});
        DrawTriangle({x + 16, y - 44}, {x + 16, y - 31},
                     {x + 34, y - 38 + std::sin(float(time) * 5) * 2}, RED);
        DrawCircleGradient(x + 16, y - 45, 17, {255, 182, 72, 150},
                           {255, 132, 48, 0});
        DrawCircle(x + 16, y - 45, 2, WHITE);
        if (wreck.captain != save.controlled_npc) {
          items_.push_back({pos, 0, WHITE, false, wreck.captain});
        }
      }
    }
    for (auto fire : save.campfires) {
      auto position = Project(fire);
      if (Visible(position, camera)) {
        items_.push_back(
            {position,
             27,
             {255, static_cast<uint8_t>(232 + std::sin(time * 9) * 20), 210,
              255}});
      }
    }
  }
  Vec player = Project(save.player);
  auto terrain = TerrainAt(save.player, save.seed);
  bool afloat = Watercraft(save) && !BridgeAt(save, save.player) &&
                (terrain == Terrain::kDeep || terrain == Terrain::kShallow);
  int player_image = game.moving && game.swing <= 0
                         ? 40 + static_cast<int>(game.walk) % 4
                         : 16;
  bool player_flip = Project(game.facing).x < 0;
  if (save.strategy_mode && save.controlled_npc >= 0 &&
      save.controlled_npc < int(world.npcs.size())) {
    const auto& person = world.npcs[save.controlled_npc];
    const Vec motion = person.pos - person.previous;
    player_image =
        Length(motion) > .01f ? 1 + static_cast<int>(person.walk) % 4 : 0;
    if (player_image) {
      player_flip = Project(motion).x < 0;
    }
  } else if (save.controlled_npc >= 0) {
    player_image = game.moving && game.swing <= 0
                       ? 1 + static_cast<int>(game.walk) % 4
                       : 0;
  } else if (save.adventure) {
    for (int i = 0; i < static_cast<int>(GetContent().outfits.size()); i++) {
      if (GetContent().outfits[i].id == save.outfit_id) {
        player_image = kOutfitStart + i * 5 +
                       (game.moving && game.swing <= 0
                            ? 1 + static_cast<int>(game.walk) % 4
                            : 0);
      }
    }
  }
  const bool seated =
      save.controlled_npc >= 0 &&
      std::any_of(save.ports.begin(), save.ports.end(), [&](const Port& port) {
        return (port.captain == save.controlled_npc ||
                port.sailor == save.controlled_npc ||
                port.specialist == save.controlled_npc ||
                port.log.survivor == save.controlled_npc ||
                port.log.settler == save.controlled_npc ||
                (port.ReturningGroup() &&
                 port.log.Carries(save.controlled_npc))) &&
               Length(port.position - save.player) < 1 &&
               port.phase != "loading" && port.phase != "ashore";
      });
  if (!afloat && !seated && (!save.nation || HasControlled(save))) {
    items_.push_back({player, player_image,
                      game.invulnerable > 0 && static_cast<int>(time * 12) % 2
                          ? Color{255, 158, 145, 210}
                          : WHITE,
                      player_flip, save.controlled_npc});
  }
  if (!save.submerged) {
    for (const auto& item : pier_scenery) {
      Sprite(item.sprite, item.pos, item.tint, item.flip);
    }
    for (const auto& port : save.ports) {
      if (Visible(Project(port.dock), camera, 560)) {
        const auto axis = Normalized(FreightDepot(port.city) - port.dock);
        const Vec side{axis.y * 15, -axis.x * 15};
        for (Vec stop : GuestBerths(save, port)) {
          const Vec direction = Normalized(stop - port.dock);
          const auto tip = ToVector2(Project(stop - direction * 32));
          DrawLineEx(ToVector2(Project(port.dock)), tip, 9, {86, 55, 35, 255});
          DrawLineEx(ToVector2(Project(port.dock)), tip, 6,
                     {175, 126, 78, 255});
          DrawCircleV(tip, 5, {79, 54, 39, 255});
          DrawCircleV({tip.x, tip.y - 3}, 3, {237, 196, 126, 255});
        }
        for (int i = 0; i < 24; ++i) {
          const auto a = port.dock + axis * (i * 7.f);
          const auto left = ToVector2(Project(a - side)),
                     right = ToVector2(Project(a + side));
          DrawLineEx(
              left, right, 6,
              i % 2 ? Color{154, 105, 63, 255} : Color{176, 127, 81, 255});
          if (i % 4 == 0) {
            for (auto end : {left, right}) {
              DrawLineEx(end, {end.x, end.y - 11}, 6, {78, 51, 35, 255});
              DrawCircleV({end.x, end.y - 11}, 3, {222, 179, 111, 255});
            }
          }
        }
        DrawPierWorks(port, time);
        if (port.works.inner.model) {
          Vehicle(save, port.works.inner.model, axis, false,
                  Project(port.dock + axis * 110 + side * 10), time, false);
        }
        if (port.works.reserve.model) {
          Vehicle(
              save, port.works.reserve.model, axis, false,
              Project(port.dock + axis * 100 + side * (70.f / 15)) - Vec{0, 12},
              time, false);
        }
      }
      const auto& works = port.works;
      if (!works.trip.empty() && works.trip != "home" &&
          Visible(Project(works.cart), camera)) {
        FreightCart cart{};
        cart.good = works.good;
        cart.quantity = works.load;
        cart.facing =
            Normalized(port.dock - FreightDepot(port.city)) *
            (works.trip == "send" || works.trip == "fetch" ? 1.f : -1.f);
        DrawFreightCart(cart, Project(works.cart));
      }
      if (port.cargo && Length(port.consignment - port.position) > 16 &&
          Visible(Project(port.consignment), camera)) {
        FreightCart cart{};
        cart.good = port.good;
        cart.quantity = port.cargo;
        cart.facing = Normalized(port.consignment - port.position);
        DrawFreightCart(cart, Project(port.consignment));
      }
      if (port.hull && Visible(Project(port.position), camera)) {
        const bool moving = port.phase == "outbound" || port.phase == "return";
        const auto dir =
            moving ? port.course.at(port.leg) - port.position : Vec{1, 0};
        Vehicle(save, port.model, dir,
                moving && save.turn_steps && port.sail_turn == save.turn &&
                    !port.stopped,
                Project(port.position), time,
                moving || port.phase == "unloading" || port.phase == "recall" ||
                    port.phase == "shore party" || port.phase == "embarking" ||
                    port.phase == "distress" || port.phase == "inland" ||
                    port.phase == "back to camp" ||
                    (port.sailor >= 0 &&
                     (port.phase == "visiting" || port.phase == "landing" ||
                      port.phase == "boarding")));
        const auto sea = OceanConditions(port.position, save.seed, save.turn);
        const auto light = Project(port.position) - Vec{0, 34};
        if (sea.night || port.phase == "distress") {
          DrawCircleGradient(light.x, light.y, 28,
                             port.phase == "distress" ? RED : kGold,
                             {254, 194, 88, 0});
          DrawCircle(light.x, light.y, 3, WHITE);
        }
        if (sea.fog && moving) {
          for (int i = 0; i < 6; ++i) {
            DrawCircleGradient(light.x + std::sin(time * .2 + i) * 178,
                               light.y + i * 32 - 90, 157, {197, 216, 220, 68},
                               {197, 216, 220, 0});
          }
        }
        if (port.storm && moving) {
          const auto centre = Project(port.position);
          for (int i = 0; i < 80; ++i) {
            const float x =
                centre.x - 230 + std::fmod(i * 113. + time * 80, 460.);
            const float y =
                centre.y - 210 + std::fmod(i * 59. + time * 260, 340.);
            DrawLineEx({x, y}, {x + 4, y + 13}, 1.2f, {213, 234, 242, 135});
          }
          DrawCircleGradient(centre.x, centre.y - 42, 220, {178, 200, 215, 60},
                             {143, 180, 185, 0});
        }
        if (port.IsSurvey()) {
          const auto stern =
              port.position -
              Normalized(dir) * (Vessel(port.model).length * .83f);
          const auto pos = ToVector2(Project(stern) - Vec{0, 20});
          DrawLineEx({pos.x, pos.y + 12}, {pos.x, pos.y - 46}, 2,
                     {89, 54, 30, 255});
          const float outward = pos.x < Project(port.position).x ? -1.f : 1.f;
          DrawTriangle({pos.x, pos.y - 40 - 6 * outward},
                       {pos.x, pos.y - 40 + 6 * outward},
                       {pos.x + 24 * outward, pos.y - 40}, {249, 206, 95, 255});
          DrawCircleV({pos.x + 7 * outward, pos.y - 40}, 3, {13, 79, 91, 255});
        }
      }
    }
    for (int city = 0; city < static_cast<int>(save.exchange.accounts.size());
         ++city) {
      const auto& ship = save.exchange.accounts[city].ship;
      if (!ship.cargo || ship.leg < 0) {
        continue;
      }
      const Vec location = CharterPosition(save, city);
      if (world.chunks.contains(ChunkAt(location)) &&
          Visible(Project(location), camera)) {
        Vehicle(save, 2, {0, -1}, false, Project(location), time);
      }
    }
    for (int i = 0; i < static_cast<int>(save.freight_carts.size()); ++i) {
      const auto& cart = save.freight_carts[i];
      Vec position =
          Project(cart.previous + (cart.position - cart.previous) * alpha);
      if (world.chunks.contains(ChunkAt(cart.position)) &&
          Visible(position, camera)) {
        items_.push_back({position, -1, WHITE, false, -1, i});
      }
    }
  }
  if (highlighted) {
    auto position = Project(highlighted->pos);
    DrawEllipse(static_cast<int>(position.x), static_cast<int>(position.y), 20,
                10, {228, 195, 116, 160});
  }
  DrawEllipse(static_cast<int>(player.x), static_cast<int>(player.y), 17, 8,
              {237, 202, 123, 60});
  const bool behind_mine =
      std::any_of(visible_claims.begin(), visible_claims.end(), [&](Vec claim) {
        return std::abs(player.x - claim.x) < 48 && player.y < claim.y &&
               player.y > claim.y - 64;
      });
  // Keep the summit in the same depth pass as foliage. Only the roped
  // party gets an altitude offset; simulation and collisions stay planar.
  for (const auto& ship : save.ports) {
    if (ship.log.mission != Mission::kAscent ||
        (ship.phase != "inland" && ship.phase != "back to camp")) {
      continue;
    }
    const auto* leader = GetCitizen(save, ship.specialist);
    if (!leader || !Visible(Project(leader->position), camera, 360)) {
      continue;
    }
    for (int id : {ship.captain, ship.specialist}) {
      auto item = std::find_if(items_.begin(), items_.end(),
                               [&](const Item& i) { return i.worker == id; });
      if (item == items_.end()) {
        if (id < 0 || id >= int(world.npcs.size())) {
          continue;
        }
        items_.push_back({Project(leader->position), 0, WHITE, false, id});
        item = items_.end() - 1;
      }
      const auto offset = ClimbingOffset(save, ship, id);
      item->pos = Project(leader->position) + Vec{offset.x, 0};
      item->climb_height = -offset.y;
    }
  }
  if (!save.alpine.teams.empty()) {
    for (auto& item : items_) {
      if (item.worker < 0) {
        continue;
      }
      const auto offset = TeamOffset(save, item.worker);
      item.pos.x += offset.x;
      item.climb_height -= offset.y;
    }
  }
  std::sort(items_.begin(), items_.end(), [&](const auto& a, const auto& b) {
    if ((a.climb_height > 0) != (b.climb_height > 0)) {
      return b.climb_height > 0;
    }
    // Keep the command subject legible even behind a roof or a canopy.
    const bool selected_a = a.worker >= 0 && a.worker == save.controlled_npc;
    const bool selected_b = b.worker >= 0 && b.worker == save.controlled_npc;
    if (!behind_mine && selected_a != selected_b) {
      return selected_b;
    }
    if (a.pos.y == b.pos.y) {
      return a.worker < b.worker;
    }
    return a.pos.y < b.pos.y;
  });
  std::vector<Vec> drawn_people;
  for (auto& item : items_) {
    if (item.summit >= 0) {
      DrawSummit(item.pos, save.seed + item.summit,
                 item.summit >= 3 ? item.summit == 4
                                  : save.coasts[item.summit].ascents > 0,
                 time);
      continue;
    }
    if (item.climb_height > 0) {
      item.pos.y -= item.climb_height;
      for (const auto& p : save.ports) {
        if (p.log.mission == Mission::kAscent && item.worker == p.specialist) {
          DrawLineBezier(ToVector2(item.pos + Vec{-38, -15}),
                         ToVector2(item.pos + Vec{0, -18}), 2, kGold);
        }
      }
    }
    if (item.claim >= 0) {
      DrawMine(mines_, item.pos, save, item.claim);
      continue;
    }
    if (item.building) {
      const auto& b = *item.building;
      const auto* site = ProjectAt(save, b.pos);
      const float phase = time * 5 + b.pos.x * .01f;
      if (b.facility != "site") {
        Sprite(item.sprite, item.pos, item.tint, item.flip);
      }
      if (site && site->remaining) {
        DrawSite(item.pos, *site, phase);
      } else if (site && site->kind == "extension") {
        DrawRectangle(item.pos.x + 9, item.pos.y - 43, 14, 31,
                      {45, 109, 116, 255});
        DrawPoly({item.pos.x + 16, item.pos.y - 31}, 4, 5, 0, kGold);
      } else if (b.hall && save.strategy_mode) {
        const auto depot = item.pos + Project({55, 55});
        Crate(depot + Vec{-39, 0});
        Crate(depot + Vec{-54, -5});
        Crate(depot + Vec{-46, -15});
      } else if (b.warehouse) {
        Crate(item.pos + Vec{-32, 1});
        Crate(item.pos + Vec{-13, 5});
        Crate(item.pos + Vec{-24, -11});
      } else if (!b.facility.empty() && !save.production.empty() &&
                 world.ActiveAt(b.pos)) {
        for (const auto& f : save.facilities) {
          if (Length(f.position - b.pos) > .1f) {
            continue;
          }
          for (const auto& job : save.production) {
            if (job.facility == f.id &&
                GetProductionProgress(save, job).state == "Crafting") {
              DrawBench(item.pos + Vec{21, 6}, phase, b.facility == "forge");
              break;
            }
          }
          break;
        }
      }
      continue;
    }
    if (item.freight >= 0) {
      DrawFreightCart(save.freight_carts[item.freight], item.pos);
      continue;
    }
    if (item.worker >= 0 && save.strategy_mode) {
      for (const auto& a : save.exchange.accounts) {
        if (a.deposit.worker == item.worker && a.deposit.load) {
          DrawOreCart(item.pos + Vec{23, 4}, a.deposit.target);
        }
      }
      const auto* c = GetCitizen(save, item.worker);
      if (c && OwnsVessel(*c, c->vehicle) && OpenWater(save, c->position)) {
        const bool sailing = c->order.phase == "sail" && save.turn_steps > 0;
        Vehicle(save, c->vehicle,
                sailing ? c->order.destination - c->position : Vec{1, -.65f},
                sailing, item.pos, time);
        continue;
      }
    }
    if (item.worker >= 0) {
      DrawEllipse(item.pos.x, item.pos.y, 13, 5, {19, 36, 22, 100});
      Color tint = item.tint;
      if (save.strategy_mode) {
        float opacity = 1;
        for (const auto previous : drawn_people) {
          const auto delta = item.pos - previous;
          const float coverage = std::max(0.f, 1 - std::abs(delta.x) / 31) *
                                 std::max(0.f, 1 - std::abs(delta.y) / 48);
          opacity = std::min(opacity, 1 - .6f * coverage);
        }
        tint.a = static_cast<unsigned char>(tint.a * opacity);
        drawn_people.push_back(item.pos);
      }
      DrawResident(save, item.worker, item.pos, item.sprite, item.flip, tint,
                   save.strategy_mode ? 53 : 68);
    } else if ((item.sprite == 14 || (item.sprite >= 32 && item.sprite < 36)) &&
               save.strategy_mode) {
      auto source = sprites_[item.sprite];
      if (item.flip) {
        source.width = -source.width;
      }
      DrawEllipse(item.pos.x, item.pos.y, 12, 5, {19, 36, 22, 90});
      DrawTexturePro(atlas_, source, {item.pos.x, item.pos.y, 88, 110},
                     {44, 99}, 0, item.tint);
    } else if (item.shoreline_tree) {
      const auto src = sprites_[item.sprite];
      constexpr float kScale = .48f;
      DrawTexturePro(
          atlas_, src,
          {item.pos.x, item.pos.y, src.width * kScale, src.height * kScale},
          {64 * kScale, 144 * kScale}, 0, item.tint);
    } else {
      Sprite(item.sprite, item.pos, item.tint, item.flip);
    }
    if (item.worker >= 0) {
      if (DrawMiningTool(item.pos, save, item.worker)) {
        continue;
      }
      auto resident = GetCitizen(save, item.worker);
      if (resident && resident->order.kind == "gather" &&
          resident->order.good == 4 && resident->order.phase == "work" &&
          !resident->order.retry) {
        const auto hand = item.pos + Vec{6, -20};
        const auto bobber =
            item.pos + Project(resident->order.site - resident->position);
        const Vec tip =
            hand + Vec{(bobber.x < hand.x ? -22.f : 22.f),
                       -25 + 2 * static_cast<float>(std::sin(time * 4))};
        DrawLineEx(ToVector2(hand), ToVector2(tip), 2, kGold);
        DrawLineEx(ToVector2(tip), ToVector2(bobber), 1, {234, 228, 190, 224});
        DrawCircleV(ToVector2(bobber), 3, {225, 90, 54, 255});
        DrawEllipseLines(bobber.x, bobber.y, 10, 4, {185, 223, 236, 190});
      } else if (resident && !resident->weapon.empty() &&
                 resident->state == "active" && !resident->underwater) {
        DrawArmament(game, *resident, item.pos);
      } else if (resident && ((resident->trained && resident->job != "idle") ||
                              (resident->order.kind != "idle" &&
                               (resident->order.status == "Gathering" ||
                                resident->order.status == "Planting")))) {
        float phase = std::sin(time * 5 + item.worker);
        auto hand = ToVector2(item.pos + Vec{10, -19 + phase * 3});
        DrawLineEx({item.pos.x + 6, item.pos.y - 22}, hand, 3,
                   {206, 165, 122, 255});
        if (resident->job == "fisher") {
          DrawLineEx(hand, {hand.x + 16, hand.y - 32}, 2, {181, 144, 83, 255});
        } else if (resident->job == "scholar" ||
                   resident->job == "ambassador" || resident->job == "trader") {
          DrawRectangle(static_cast<int>(hand.x - 5),
                        static_cast<int>(hand.y - 8), 10, 12,
                        {201, 187, 135, 255});
        } else {
          DrawLineEx(hand, {hand.x + phase * 13, hand.y - 20}, 3,
                     {149, 116, 70, 255});
          DrawCircleV({hand.x + phase * 13, hand.y - 20}, 4,
                      {162, 180, 177, 255});
        }
      }
    }
  }
  if (afloat && (!save.nation || HasControlled(save)) &&
      !SeaDuty(save, save.controlled_npc)) {
    const auto* c = GetCitizen(save, save.controlled_npc);
    const bool sailing = c && c->order.phase == "sail" && save.turn_steps > 0;
    const Vec facing = sailing              ? c->order.destination - save.player
                       : save.strategy_mode ? Vec{1, -.65f}
                                            : game.facing;
    Vehicle(save, ActiveVehicle(save), facing, sailing || game.moving, player,
            time);
  }
  if (!save.submerged) {
    for (auto& wall : save.walls) {
      if (wall.gate && wall.open && wall.hp > 0) {
        const auto a = Project(wall.a), b = Project(wall.b);
        DrawLineEx(ToVector2(a), ToVector2(b), 3, {155, 191, 117, 255});
        DrawCircleV(ToVector2(a), 5, {155, 191, 117, 255});
        DrawCircleV(ToVector2(b), 5, {155, 191, 117, 255});
      }
      if (WallSolid(wall)) {
        auto a = Project(wall.a), b = Project(wall.b);
        if (!Visible(a, camera) && !Visible(b, camera)) {
          continue;
        }
        Color wall_color = save.technologies.contains("fortification")
                               ? Color{142, 155, 147, 255}
                               : Color{153, 111, 66, 255};
        DrawLineEx(ToVector2(a), ToVector2(b), 12, {85, 69, 47, 255});
        const bool stone =
            save.technologies.contains("fortification") && !wall.gate;
        const int posts =
            std::max(1, static_cast<int>(Length(wall.b - wall.a) / 10));
        if (stone) {
          for (int row = 0; row < 4; ++row) {
            const Vec rise{0, 4.f + row * 7};
            DrawLineEx(ToVector2(a - rise), ToVector2(b - rise), 8,
                       {89, 99, 102, 255});
            for (int i = 0; i < posts; ++i) {
              const Vec span = (b - a) * (1.f / posts);
              const Vec block = a - rise + span * i;
              DrawLineEx(
                  ToVector2(block), ToVector2(block + span * .88f), 6,
                  (i + row) % 3 ? wall_color : Color{162, 169, 153, 255});
            }
          }
        }
        for (int i = 0; i <= posts; i++) {
          auto position = a + (b - a) * (static_cast<float>(i) / posts);
          if (stone) {
            if (i % 2 == 0) {
              DrawRectangle(position.x - 4, position.y - 36, 9, 10, wall_color);
              DrawRectangle(position.x - 4, position.y - 36, 9, 2,
                            {206, 205, 177, 255});
            }
            continue;
          }
          DrawLineEx({position.x, position.y}, {position.x, position.y - 27}, 8,
                     wall_color);
          DrawLineEx({position.x - 2, position.y},
                     {position.x - 2, position.y - 27}, 2, {219, 167, 93, 255});
          DrawTriangle({position.x, position.y - 36},
                       {position.x - 4, position.y - 27},
                       {position.x + 4, position.y - 27}, {196, 145, 85, 255});
        }
        if (!stone) {
          for (int height : {7, 21}) {
            DrawLineEx({a.x, a.y - height}, {b.x, b.y - height}, 3,
                       {93, 67, 43, 255});
          }
        }
      }
    }
  }
  if (gathering > 0 && highlighted) {
    float phase = std::sin(time * 10);
    Vec direction = Normalized(Project(highlighted->pos - save.player));
    Vec hand = player + Vec{direction.x * 15, -26},
        tip = hand + Vec{phase * 18, -18 + phase * 15};
    DrawLineEx(ToVector2(player + Vec{0, -26}), ToVector2(hand), 4,
               {205, 167, 124, 255});
    DrawLineEx(ToVector2(hand), ToVector2(tip), 3, {161, 120, 64, 255});
    DrawLineEx(ToVector2(tip - Vec{7, 2}), ToVector2(tip + Vec{7, -2}), 6,
               {183, 194, 176, 255});
  }
  for (const auto& effect : game.hit_effects) {
    auto p = Project(effect.position);
    if (effect.defeated) {
      auto image = sprites_[effect.kind ? 14 : 25];
      image.x += effect.kind ? 50 : 28;
      image.y += effect.kind ? 89 : 98;
      image.width = effect.kind ? 34 : 84;
      image.height = effect.kind ? 59 : 48;
      DrawTexturePro(
          atlas_, image, {p.x - 28, p.y - 14, 56, 24}, {0, 0}, 0,
          {129, 137, 118,
           static_cast<unsigned char>(200 * (1 - effect.age / 1.5f))});
    } else {
      for (int i = 0; i < 6; i++) {
        float angle = i * 6.2831853f / 6;
        DrawCircleV({p.x + std::cos(angle) * effect.age * 80,
                     p.y - 24 + std::sin(angle) * effect.age * 45},
                    2,
                    {239, 194, 105,
                     static_cast<unsigned char>(220 * (1 - effect.age / .3f))});
      }
    }
  }
  if (game.swing > 0) {
    auto& weapon = game.SwingingWeapon();
    float progress =
        game.attack_elapsed / std::max(game.attack_duration, .001f);
    float angle = progress < .3f    ? -1.3f - progress
                  : progress < .58f ? -1.6f + (progress - .3f) / .28f * 2.9f
                                    : 1.3f * (1 - (progress - .58f) / .42f);
    float aim = std::atan2(game.attack_facing.y, game.attack_facing.x);
    if (weapon.kind == "spear" || weapon.kind == "bow" ||
        weapon.kind == "fists") {
      angle = 0;
    }
    Vec direction{std::cos(aim + angle), std::sin(aim + angle)};
    float reach = std::min(weapon.reach, 150.f) * .75f;
    Vec hand = player + Vec{0, -25} + Project(direction * 17),
        tip = player + Vec{0, -25} + Project(direction * reach);
    DrawLineEx({player.x, player.y - 24}, ToVector2(hand), 5,
               {205, 165, 121, 255});
    if (weapon.kind == "fists") {
      DrawCircleV(ToVector2(hand + Project(direction * 12)), 5,
                  {208, 166, 123, 255});
    } else if (weapon.kind == "bow") {
      auto normal = Normalized(Project(direction));
      Vec cross{-normal.y, normal.x};
      float degrees = std::atan2(normal.y, normal.x) * 180 / 3.14159265f;
      DrawCircleSectorLines(ToVector2(hand), 20, degrees - 90, degrees + 90, 12,
                            {192, 154, 85, 255});
      DrawLineEx(ToVector2(hand + cross * 20),
                 ToVector2(hand - normal * (progress < .3f ? 10.f : 0)), 1,
                 kInk);
      DrawLineEx(ToVector2(hand - cross * 20),
                 ToVector2(hand - normal * (progress < .3f ? 10.f : 0)), 1,
                 kInk);
    } else {
      Color blade = weapon.rarity >= 2 ? Color{166, 207, 237, 255}
                                       : Color{222, 224, 208, 255};
      auto unit = Normalized(tip - hand);
      Vec cross{-unit.y, unit.x};
      DrawLineEx(ToVector2(hand), ToVector2(tip),
                 weapon.kind == "hammer" ? 6.f : 4.f, blade);
      DrawLineEx(ToVector2(hand + cross * 8), ToVector2(hand - cross * 8), 3,
                 kGold);
      if (weapon.kind == "axe") {
        DrawLineEx(ToVector2(tip + cross * 13), ToVector2(tip - cross * 3), 9,
                   blade);
      }
      if (weapon.kind == "hammer") {
        DrawLineEx(ToVector2(tip + cross * 10), ToVector2(tip - cross * 10), 12,
                   blade);
      }
      if (progress >= .3f && progress < .58f) {
        for (int i = 1; i <= 3; i++) {
          Vec d{std::cos(aim + angle - i * .15f),
                std::sin(aim + angle - i * .15f)};
          auto trail = player + Vec{0, -25} + Project(d * reach);
          DrawLineEx(
              ToVector2(player + Vec{0, -25} + Project(d * reach * .45f)),
              ToVector2(trail), 2,
              {184, 207, 209, static_cast<uint8_t>(100 / i)});
        }
      }
    }
  }
  for (auto& arrow : game.projectiles) {
    auto position = Project(arrow.pos),
         d = Project(Normalized(arrow.velocity) * 23);
    DrawLineEx({position.x, position.y - 24},
               {position.x - d.x, position.y - d.y - 24}, 2, kGold);
    const Vec head = position + Vec{0, -24};
    const Vec fin = Normalized(Vec{-d.y, d.x}) * 4;
    for (int sign : {-1, 1}) {
      DrawLineEx(ToVector2(head), ToVector2(head - d * .35f + fin * sign), 2,
                 WHITE);
    }
  }
  for (auto& [coord, chunk] : world.chunks) {
    for (auto& enemy : chunk.enemies) {
      if (save.submerged || save.defeated.contains(enemy.id)) {
        continue;
      }
      auto position =
          Project(enemy.previous + (enemy.pos - enemy.previous) * alpha);
      if (!Visible(position, camera, 30)) {
        continue;
      }
      if (enemy.windup > 0) {
        const Vec aim = Normalized(Project(enemy.attack_target - enemy.pos));
        const float angle = std::atan2(aim.y, aim.x) * 57.29578f;
        DrawCircleSector(ToVector2(position), 46, angle - 36, angle + 36, 16,
                         {255, 92, 42, 99});
        DrawRing(ToVector2(position), 42, 46, angle - 36, angle + 36, 16,
                 {255, 170, 74, 225});
        DrawEllipseLines(static_cast<int>(position.x),
                         static_cast<int>(position.y), 26, 13,
                         {241, 143, 93, 255});
      }
      int max_hp = enemy.kind ? 100 : 60;
      if (enemy.hp == max_hp) {
        continue;
      }
      DrawRectangle(static_cast<int>(position.x - 20),
                    static_cast<int>(position.y - 52), 40, 5,
                    {30, 38, 33, 240});
      DrawRectangle(static_cast<int>(position.x - 20),
                    static_cast<int>(position.y - 52),
                    std::max(0, enemy.hp) * 40 / max_hp, 5, {207, 98, 79, 255});
    }
  }
  return count + items_.size();
}
void Renderer::DrawLabels(const World& world, const Save& save, const Ui& ui,
                          const Camera2D& camera) const {
  if (save.submerged) {
    return;
  }
  for (size_t city = 0; city < Settlements().size(); city++) {
    if (save.strategy_mode && OwnsCity(save, city)) {
      continue;
    }
    auto& s = Settlements()[city];
    auto iso = Project(s.pos) + Vec{0, -330};
    if (!Visible(iso, camera)) {
      continue;
    }
    auto screen = GetWorldToScreen2D(ToVector2(iso), camera);
    Vec position{screen.x, screen.y};
    std::string city_label =
        s.name + (OwnsCity(save, static_cast<int>(city)) ? " · your town" : "");
    float width = Measure(city_label, 22);
    DrawRectangleRounded(
        {position.x - width * .5f - 15, position.y - 6, width + 30, 35}, .25f,
        4, {22, 35, 29, 200});
    Color color = save.relations[city].treaty == Treaty::kWar
                      ? Color{228, 131, 110, 255}
                      : kInk;
    Text(city_label, position.x - width * .5f, position.y, 22, color);
  }
  for (auto& npc : world.npcs) {
    if (npc.ruler || npc.id == ui.npc) {
      continue;
    }
    auto point = Project(npc.pos) + Vec{0, -83};
    if (!Visible(point, camera)) {
      continue;
    }
    auto quest = NpcQuest(save, npc);
    if (!quest) {
      continue;
    }
    auto found = save.quests.find(npc.id);
    if (found != save.quests.end() && found->second.completed) {
      continue;
    }
    auto screen = GetWorldToScreen2D(ToVector2(point), camera);
    DrawCircleV({screen.x, screen.y}, 10, {38, 52, 39, 230});
    Text(found == save.quests.end() ? "?" : "!", screen.x - 4, screen.y - 9, 18,
         kGold);
  }
  if (ui.npc >= 0 && ui.npc < static_cast<int>(world.npcs.size()) &&
      !world.npcs[ui.npc].ruler) {
    auto& npc = world.npcs[ui.npc];
    auto iso = Project(npc.pos) + Vec{0, -90};
    auto screen = GetWorldToScreen2D(ToVector2(iso), camera);
    DrawEllipse(static_cast<int>(screen.x), static_cast<int>(screen.y), 28, 18,
                {238, 235, 212, 255});
    DrawTriangle({screen.x - 10, screen.y + 12}, {screen.x + 3, screen.y + 29},
                 {screen.x + 10, screen.y + 12}, {238, 235, 212, 255});
    for (int i = -1; i <= 1; i++) {
      DrawCircleV(
          {screen.x + i * 9.f, screen.y},
          ui.busy ? 2.5f + static_cast<float>(std::sin(ui.time * 4 + i)) * .6f
                  : 2.5f,
          {54, 69, 56, 255});
    }
  }
}
void Renderer::Vehicle(const Save& save, int type, Vec facing, bool moving,
                       Vec position, double time, bool crewed) const {
  const Vec heading = Length(facing) > .001f ? Normalized(facing) : Vec{1, 0};
  // Project the hull's ground plane before adding vertical height. Rotating an
  // orthogonal screen-space footprint made every heading look top-down.
  const Vec direction = Project(heading);
  const Vec side = Project({-heading.y, heading.x});
  const auto& vessel = Vessel(type);
  const float size = vessel.length, width = vessel.width;
  const float hull_height = type == 5                ? 5.f
                            : vessel.prestige >= 6   ? 28.f
                            : type == 2 || type == 7 ? 21.f
                                                     : 11.f;
  auto point = [&](float x, float y, float elevation = 0) {
    return ToVector2(position + direction * x + side * y +
                     Vec{0, -hull_height - elevation});
  };
  const Vec deck_center{position.x, position.y - hull_height};
  auto triangle = [](Vector2 a, Vector2 b, Vector2 c, Color color) {
    if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0) {
      std::swap(b, c);
    }
    DrawTriangle(a, b, c, color);
  };
  if (save.submerged) {
    for (int bubble = 0; bubble < 9; bubble++) {
      float age =
          std::fmod(static_cast<float>(time) * .65f + bubble * .13f, 1.f);
      auto p = position - direction * (size + age * (moving ? 120.f : 25.f)) +
               side * (std::sin(bubble * 3.f) * 12) + Vec{0, -age * 28};
      DrawCircleLines(
          static_cast<int>(p.x), static_cast<int>(p.y), 2 + age * 5,
          {161, 218, 224, static_cast<unsigned char>(170 * (1 - age))});
    }
  }
  if (!save.submerged) {
    for (int sign : {-1, 1}) {
      for (int i = 0; i < (moving ? 26 : 15); ++i) {
        const float u = (i + std::fmod(time * 2, 1.)) / 16;
        const float spread = width * std::min(1.05f, u * 3) +
                             std::sin(time * 2 + i * 3) * 2 +
                             (moving ? u * width * .58f : 0);
        const Vec a = position + direction * (size * (1 - 2 * u)) +
                      side * (sign * spread);
        DrawLineEx(
            ToVector2(a), ToVector2(a - direction * (size * .1f)),
            i % 3 ? 1.4f : 2.4f,
            {208, 246, 225,
             static_cast<unsigned char>((moving ? 185 : 95) * (1 - u * .58f))});
      }
    }
  }
  if (type == 3) {
    DrawSubmarine({position.x, position.y - 6}, direction, side, size / 64.f,
                  moving ? time * 9 : .4f, save.submerged);
    if (save.submerged) {
      DrawCircleLines(static_cast<int>(position.x),
                      static_cast<int>(position.y),
                      75 + std::sin(time * 1.4) * 5, {110, 205, 213, 100});
      if (std::max(0.0, save.sonar_ready - save.game_time) > 6) {
        DrawCircleLines(
            static_cast<int>(position.x), static_cast<int>(position.y),
            (10 - std::max(0.0, save.sonar_ready - save.game_time)) * 180,
            {113, 219, 224, 140});
      }
    }
    return;
  }
  const auto paint = Livery(type);
  const Color hull = paint.timber;
  std::vector<Vec> shape;
  if (type == 5) {
    shape = {{size, width}, {-size, width}, {-size, -width}, {size, -width}};
  } else {
    for (int sign : {1, -1}) {
      for (int n = 0; n <= 12; ++n) {
        float u = sign * (1 - n / 6.f);
        if (sign < 0 && (n == 12 || (type == 4 && n == 0))) {
          continue;
        }
        const float beam =
            type == 4 ? 1 - u * u : 1 - u * u * (u < 0 ? .58f : 1.f);
        shape.push_back({size * u, sign * width * beam});
      }
    }
  }
  auto shade = [](Color color, float light) {
    return Color{static_cast<uint8_t>(color.r * light),
                 static_cast<uint8_t>(color.g * light),
                 static_cast<uint8_t>(color.b * light), color.a};
  };
  std::vector<Vector2> outline, waterline;
  for (const auto& vertex : shape) {
    outline.push_back(point(vertex.x, vertex.y));
    waterline.push_back(point(vertex.x * .91f, vertex.y * .82f, -hull_height));
  }
  // Only camera-facing hull walls are visible below the deck. Their lower rim
  // stays on the water; the narrower waterline gives the sides a curved flare.
  for (size_t i = 0; i < outline.size(); ++i) {
    const size_t next = (i + 1) % outline.size();
    const auto a = outline[i], b = outline[next];
    if (b.x >= a.x) {
      continue;
    }
    const auto c = waterline[next], d = waterline[i];
    const float light = b.y > a.y ? .62f : .82f;
    triangle(a, b, c, shade(hull, light));
    triangle(a, c, d, shade(hull, light));
    for (int plank = 1; plank <= 3; ++plank) {
      const float t = plank / 4.f;
      DrawLineEx({a.x + (d.x - a.x) * t, a.y + (d.y - a.y) * t},
                 {b.x + (c.x - b.x) * t, b.y + (c.y - b.y) * t}, 1,
                 shade(hull, light * .7f));
    }
    DrawLineEx(d, c, 2, {48, 59, 53, 225});
    auto band = [&](float t, float thickness, Color tint) {
      DrawLineEx({a.x + (d.x - a.x) * t, a.y + (d.y - a.y) * t},
                 {b.x + (c.x - b.x) * t, b.y + (c.y - b.y) * t}, thickness,
                 tint);
    };
    band(.25f, hull_height * .31f, paint.trim);
    band(.42f, 1.2f, kGold);
    if (type == 4 && i % 2) {
      DrawPoly({a.x, a.y + 3}, 4, 2.4f, 0, paint.canvas);
    }
    if (type == 2 || type >= 7) {
      const float edge_length = std::hypot(b.x - a.x, b.y - a.y);
      const int windows = edge_length > 10 ? 1 : 0;
      for (int window = 0; window < windows; ++window) {
        const float t = (window + .5f) / windows;
        const Vector2 port{a.x + (b.x - a.x) * t,
                           a.y + (b.y - a.y) * t + hull_height * .55f};
        DrawCircleV(port, 3.5f, {207, 170, 94, 255});
        DrawCircleV(port, 2, {39, 61, 65, 255});
      }
    }
  }
  const Color rim{213, 171, 103, 255};
  for (size_t i = 0; i < outline.size(); ++i) {
    triangle(ToVector2(deck_center), outline[i],
             outline[(i + 1) % outline.size()], shade(hull, .66f));
    DrawLineEx(outline[i], outline[(i + 1) % outline.size()], 3, rim);
  }
  if (type != 5) {
    for (int plank = -7; plank <= 7; ++plank) {
      const float u = plank / 8.f;
      const float beam =
          width * (1 - u * u * (type == 4 || u >= 0 ? 1 : .58f)) * .84f;
      const float x = size * u;
      const Color wood = ColorBrightness(hull, plank % 2 ? .13f : .22f);
      DrawLineEx(point(x, -beam), point(x, beam), size * .085f, wood);
      DrawLineEx(point(x, -beam * .8f), point(x, beam * .65f), .8f,
                 {95, 50, 27, 105});
      if (plank % 3 == 0) {
        DrawCircleV(point(x, beam * .7f), 1, {238, 197, 122, 245});
      }
    }
    if (type == 1 || type == 4 || type == 6) {
      for (int i : {-1, 1}) {
        const float x = i * size * .43f;
        DrawLineEx(point(x, -width * .72f, 2), point(x, width * .72f, 2), 6,
                   kGold);
        DrawLineEx(point(x, -width * .72f, 3), point(x, width * .72f, 3), 3,
                   paint.trim);
      }
    }
  }
  if (type == 2 || type >= 7) {
    for (int sign : {-1, 1}) {
      DrawLineEx(point(-size * .8f, sign * width * .7f, 10),
                 point(size * .55f, sign * width * .7f, 10), 2,
                 {224, 199, 145, 255});
      for (int i = -3; i <= 2; i++) {
        DrawLineEx(point(i * size * .22f, sign * width * .7f),
                   point(i * size * .22f, sign * width * .7f, 10), 2,
                   {188, 152, 94, 255});
      }
    }
    triangle(point(-size * .45f, -width * .45f), point(-size * .8f, 0),
             point(-size * .4f, width * .45f), {100, 54, 34, 255});
    DrawCircleV(point(-size * .6f, 0), 6, {202, 176, 112, 255});
    DrawLineEx(point(size * .7f, 0), point(size * 1.14f, 0, 20), 3, kGold);
  }
  const bool rowing = type == 1 || type == 4 || type == 5 || type == 6;
  // Seated pilot is part of the vehicle; no walking legs are drawn on water.
  if (crewed) {
    const auto seat = point(rowing ? -5.f : -size * .29f, 0);
    const float x = seat.x, y = seat.y;
    constexpr Color kJacket{39, 61, 73, 255};
    constexpr Color kSkin{223, 172, 121, 255};
    DrawEllipse(x, y, 10, 4, {50, 32, 28, 158});
    DrawRectangleRounded({x - 7, y - 16, 14, 16}, .5f, 6, kJacket);
    for (int i : {-1, 1}) {
      if (rowing) {
        continue;
      }
      DrawLineEx({x + i * 4, y - 13}, {x + i * 8, y - 5}, 5, paint.trim);
      DrawCircleV({x + i * 8, y - 5}, 2, kSkin);
    }
    DrawLineEx({x - 5, y - 12}, {x + 5, y - 12}, 2, kGold);
    DrawCircleV({x, y - 19}, 6, kSkin);
    DrawCircleV({x + (direction.x < 0 ? -3.f : 3.f), y - 19}, 1, kJacket);
    DrawEllipse(x, y - 24, 7, 4, kJacket);
    DrawLineEx({x - 7, y - 22}, {x + 7, y - 22}, 2, kGold);
  }
  if (type == 5) {
    for (int i = -4; i <= 4; i++) {
      const float y = i * width / 4;
      DrawLineEx(point(-size, y), point(size, y), 4, paint.timber);
      DrawLineEx(point(-size, y, 1), point(size, y, 1), 1, paint.canvas);
    }
    for (float t : {-.72f, -.64f, .64f, .72f}) {
      DrawLineEx(point(t * size, -width), point(t * size, width), 2,
                 paint.trim);
    }
    const auto top = point(size * .45f, 0, 52);
    DrawLineEx(point(size * .45f, 0), top, 3, {82, 56, 35, 255});
    for (int i = 0; i < 9; ++i) {
      float y = top.y + 4 + i * 3.f;
      float x = top.x + std::sin(i * .35f) * 3;
      DrawLineEx({x - 14, y}, {x + 14, y}, 2.8f,
                 i % 4 == 0 ? paint.trim : paint.canvas);
    }
  }
  if (type == 6) {
    for (int i : {-1, 1}) {
      const auto basket = point(i * size * .55f, 0, 3);
      DrawCircleV(basket, 8, paint.trim);
      for (int r : {3, 5, 7}) {
        DrawCircleLines(basket.x, basket.y, r, kGold);
      }
    }
    const auto pole = point(-size * .74f, 0, 36);
    DrawLineEx(point(-size * .74f, 0), pole, 2, kGold);
    triangle(pole, {pole.x - 18, pole.y + 6}, {pole.x, pole.y + 11},
             paint.trim);
  }
  if (rowing) {
    if (!crewed) {
      return;
    }
    const float phase = time * 4.2;
    const float sweep = moving ? .53f * std::cos(phase) : -.24f;
    const float drive = moving ? std::sin(phase) : 0;
    const float lift = std::max(0.f, -drive) * 9;
    const float reach = 40 * std::cos(sweep);
    for (int sign : {-1, 1}) {
      const float rail = width * .98f;
      const auto pivot = point(-5, sign * rail, 3);
      const auto blade = point(-5 + 40 * std::sin(sweep), sign * (rail + reach),
                               lift - hull_height);
      const float inboard = (rail - 7) / reach;
      const Vector2 grip{pivot.x + (pivot.x - blade.x) * inboard,
                         pivot.y + (pivot.y - blade.y) * inboard};
      if (drive > 0) {
        for (int i = 0; i < 3; ++i) {
          const float r = 3 + drive * 4 + i * 3;
          const Vector2 edge{blade.x + sign * r, blade.y + i * 1.6f};
          DrawLineEx(edge, {edge.x - direction.x * r, edge.y - direction.y * r},
                     1.2f, Fade({208, 249, 245, 255}, drive * .8f));
          DrawCircleV({edge.x, edge.y - drive * (5 + i)}, .9f,
                      Fade(WHITE, drive));
        }
      }
      DrawCircleV(pivot, 3.4f, {61, 40, 32, 255});
      DrawCircleV(pivot, 2.6f, kGold);
      DrawOar(grip, blade, 1, paint.trim);
      DrawCircleV({pivot.x, pivot.y + 1.6f}, 1.6f, {246, 193, 96, 255});
      const auto shoulder = point(-5, sign * 4, 12);
      const auto elbow = point(-7, sign * 9, 8);
      DrawLineEx(shoulder, elbow, 4.5f, paint.trim);
      DrawLineEx(elbow, grip, 3.5f, paint.trim);
      DrawCircleV(grip, 2.2f, {236, 183, 126, 255});
    }
  } else {
    const int masts = MastCount(type);
    for (int mast = 0; mast < masts; mast++) {
      auto foot = point((mast - (masts - 1) * .5f) * size * .62f, 0);
      float height = type == 9   ? 132.f
                     : type == 8 ? 120.f
                     : type == 7 ? 96.f
                                 : 116.f;
      if (masts > 1 && mast != masts / 2) {
        height *= .8f;
      }
      Vector2 top{foot.x, foot.y - height};
      if (mast == masts - 1 && std::abs(direction.x) > .32f) {
        const auto tip = point(size * 1.14f, 0, 20);
        const Vector2 peak{top.x, top.y + 17};
        const Vector2 hem{foot.x + (tip.x - foot.x) * .46f, foot.y - 12};
        triangle(peak, tip, hem, paint.canvas);
        DrawLineEx(peak, tip, 1.6f, paint.trim);
        DrawLineEx(tip, hem, 2, kGold);
        for (int i = 1; i < 5; ++i) {
          DrawLineEx(peak,
                     {hem.x + (tip.x - hem.x) * i / 5,
                      hem.y + (tip.y - hem.y) * i / 5},
                     1, {139, 99, 51, 110});
        }
      }
      DrawLineEx(foot, top, 4, {154, 120, 75, 255});
      float wind = std::sin(time * 1.3 + mast) * 5;
      const Color cloth = paint.canvas;
      const bool gaff = ForeAndAft(type, mast);
      const int courses = gaff ? 1 : 2;
      for (int course = 0; course < courses; ++course) {
        const float span = (height - 36) / courses;
        const float yard = top.y + 14 + course * span;
        const float half = gaff ? 27.f : 22.f + course * 6;
        DrawLineEx({foot.x - half - 5, yard}, {foot.x + half + 5, yard}, 3,
                   {109, 70, 42, 255});
        auto sail = [&](float u, float v) {
          const float belly = std::sin(v * 3.14159f);
          const float breadth = gaff ? (.08f + .92f * v) : (.8f + .2f * v);
          return Vector2{foot.x + u * half * breadth + (wind + 6) * belly,
                         yard + v * (span - 4) + v * (1 - u * u) * 5};
        };
        for (int i = 0; i < 8; ++i) {
          const float u = i * .25f - 1;
          for (int row = 0; row < 5; ++row) {
            const float v = row * .2f;
            const auto a = sail(u, v), b = sail(u + .25f, v),
                       c = sail(u + .25f, v + .2f), d = sail(u, v + .2f);
            const Color canvas = (type == 8 && i % 3 == 0) || i == 0 || i == 7
                                     ? paint.trim
                                     : cloth;
            const auto tone = shade(
                canvas, .99f - .17f * u * u - .14f * v - (i % 2 ? .04f : 0));
            triangle(a, b, c, tone);
            triangle(a, c, d, tone);
            DrawLineEx(a, d, .8f, {98, 72, 48, 100});
            if (row == 4) {
              DrawLineEx(d, c, 1.6f, paint.trim);
            }
          }
        }
        if ((type == 2 && course == 1) || gaff ||
            (SurveyHull(type) && course == 1)) {
          const auto centre = sail(0, gaff ? .72f : .5f);
          DrawCircleV(centre, 11, paint.trim);
          DrawPoly(centre, 4, 9, 0, cloth);
          DrawPoly(centre, 4, 5, 45, kGold);
        } else if (type == 9 && course == 1) {
          const auto centre = sail(0, .5f);
          DrawPoly(centre, 4, 11, 0, {41, 80, 123, 255});
          DrawPoly(centre, 4, 6, 0, {244, 193, 96, 255});
        }
      }
      DrawLineEx(top, point(size * .8f, 0), 1, {189, 174, 136, 255});
      DrawLineEx(top, point(-size * .8f, 0), 1, {189, 174, 136, 255});
      triangle({top.x + 2, top.y}, {top.x + 25, top.y + 6},
               {top.x + 2, top.y + 12}, paint.trim);
      if (type == 9) {
        DrawCircleV({top.x + 13, top.y + 6}, 3, {230, 190, 98, 255});
      }
    }
    if (type >= 8) {
      for (int i = -3; i <= 3; i++) {
        for (int sign : {-1, 1}) {
          DrawCircleV(point(i * size * .2f, sign * width * .83f), 3,
                      {237, 198, 116, 255});
        }
      }
      // Raised aft cabin: roof and visible wall faces use the same hull plane.
      const float stern_x = -size * .65f;
      std::array<Vector2, 4> cabin = {point(stern_x - 19, -width * .45f, 28),
                                      point(stern_x + 19, -width * .45f, 28),
                                      point(stern_x + 19, width * .45f, 28),
                                      point(stern_x - 19, width * .45f, 28)};
      for (size_t i = 0; i < cabin.size(); ++i) {
        const auto a = cabin[i], b = cabin[(i + 1) % cabin.size()];
        if (b.x >= a.x) {
          continue;
        }
        const Vector2 c{b.x, b.y + 28}, d{a.x, a.y + 28};
        const Color wall =
            b.y > a.y ? Color{81, 56, 38, 255} : Color{126, 91, 55, 255};
        triangle(a, b, c, wall);
        triangle(a, c, d, wall);
        for (int window = 1; window <= 2; ++window) {
          const float t = window / 3.f;
          DrawRectangle(static_cast<int>(a.x + (b.x - a.x) * t - 2),
                        static_cast<int>(a.y + (b.y - a.y) * t + 9), 4, 8,
                        {172, 218, 219, 255});
        }
      }
      triangle(cabin[0], cabin[1], cabin[2], paint.trim);
      triangle(cabin[0], cabin[2], cabin[3], paint.trim);
      if (type == 15 || type == 12) {
        DrawObservatory(point(stern_x, 0, 42), type == 15 ? 1.25f : .85f,
                        paint.trim);
      }
      for (int i = -3; i <= 3; ++i) {
        DrawLineEx(point(stern_x + i * 5, -width * .45f, 28),
                   point(stern_x + i * 5, width * .45f, 28), 1,
                   {24, 34, 41, 160});
      }
      for (size_t i = 0; i < cabin.size(); ++i) {
        DrawLineEx(cabin[i], cabin[(i + 1) % 4], 2, kGold);
      }
    }
  }
}
void Renderer::SubmarinePreview(float time) {
  const float w = GetScreenWidth() / 2.f, h = GetScreenHeight() / 2.f;
  const char* labels[] = {"Submarine  /  Profile", "Surface  /  Bow",
                          "Surface  /  Stern", "Submerged"};
  const Vec headings[] = {{}, {1, -.17f}, {-1, .17f}, {-.3f, -1}};
  for (int i = 0; i < 4; ++i) {
    Rectangle box{w * (i % 2) + 8, h * (i / 2) + 8, w - 16, h - 16};
    if (i == 0) {
      DrawVesselProfile(box, Vessel(3), time);
    } else {
      DrawRectangleGradientV(
          box.x, box.y, box.width, box.height,
          i == 3 ? Color{24, 83, 98, 255} : Color{61, 150, 152, 255},
          {15, 47, 63, 255});
      const Vec dir = Normalized(headings[i]);
      DrawSubmarine({box.x + box.width * .5f, box.y + box.height * .54f},
                    Project(dir), Project({-dir.y, dir.x}),
                    std::min(box.width / 164, box.height / 118), time * 9,
                    i == 3);
    }
    DrawRectangleLinesEx(box, 2, kGold);
    Text(labels[i], box.x + 18, box.y + 14, 18, {255, 228, 167, 255});
  }
}
void Renderer::FleetPreview(const Save& save, bool profiles, float time,
                            bool science) {
  const float w = GetScreenWidth() / 3.f, h = GetScreenHeight() / 3.f;
  const float top = science ? h * .5f : 0;
  if (science) {
    Text("RESEARCH FLEET", 24, top * .34f, 32, kGold);
    Text("Captain + Navigator     /     Commission at a free pier", 24,
         top * .65f, 18, WHITE);
  }
  for (const auto& model : Vessels()) {
    if (SurveyHull(model.number) != science) {
      continue;
    }
    const int index = model.number - (science ? kFirstSurveyHull : 1);
    Rectangle box{w * (index % 3) + 9, top + h * (index / 3) + 9, w - 18,
                  h - 18};
    if (profiles) {
      DrawVesselProfile(box, model, time);
    } else {
      DrawRectangleGradientV(box.x, box.y, box.width, box.height,
                             {57, 139, 145, 255}, {22, 65, 84, 255});
      for (int i = 0; i < 90; ++i) {
        const float x = box.x + std::fmod(i * 193.f, box.width - 28) + 4;
        const float y = box.y + std::fmod(i * 71.f, box.height - 12) + 5;
        DrawLineEx({x, y}, {x + 5 + i % 14, y}, 1.6f, {144, 217, 201, 65});
      }
      const float scale = std::min(
          box.width / (model.length * 2.7f),
          box.height / (model.number >= 8                        ? 298.f
                        : model.number == 2 || model.number == 7 ? 240.f
                                                                 : 176.f));
      Camera2D camera{};
      camera.offset = {
          box.x + box.width * .5f,
          box.y + box.height *
                      (model.number == 2 || model.number >= 7 ? .76f : .64f)};
      camera.zoom = scale;
      BeginMode2D(camera);
      Vehicle(save, model.number, {1, -.38f}, true, {}, time);
      EndMode2D();
    }
    DrawRectangleLinesEx(box, 2, kGold);
    DrawRectangleRounded({box.x + 10, box.y + 10, 196, 30}, .35f, 6,
                         {12, 34, 41, 229});
    Text(model.name, box.x + 20, box.y + 15, 18, {255, 228, 167, 255});
  }
}
int Renderer::MenuPageRows() {
  return std::clamp(static_cast<int>((GetScreenHeight() - 40 - kMenuListTop -
                                      kMenuFooterHeight) /
                                     kMenuRowHeight),
                    1, 8);
}
Rectangle Renderer::PauseBounds() {
  float width = std::min(980.f, GetScreenWidth() - 48.f),
        height = std::min(590.f, GetScreenHeight() - 48.f);
  return {(GetScreenWidth() - width) * .5f, (GetScreenHeight() - height) * .5f,
          width, height};
}
Rectangle Renderer::PauseSummaryBounds() {
  return ProgressSummaryBounds();
}
Rectangle Renderer::ProgressSummaryBounds() {
  return {44, 94, GetScreenWidth() - 88.f, GetScreenHeight() - 154.f};
}
Rectangle Renderer::ProgressCloseButton() {
  return {GetScreenWidth() - 180.f, 38, 130, 40};
}
Rectangle Renderer::PauseButton(int choice) {
  auto box = PauseBounds();
  const float inset = std::round(box.width * .37f) + 32;
  const float step = (box.height - 271) / 4;
  return {box.x + inset, box.y + 136 + choice * step, box.width - inset - 32,
          step - 10};
}
Rectangle Renderer::MenuBounds(int rows) {
  float width = std::min(960.f, GetScreenWidth() - 40.f),
        height = std::min(rows, 8) * kMenuRowHeight + kMenuListTop +
                 kMenuFooterHeight;
  return {(GetScreenWidth() - width) * .5f, (GetScreenHeight() - height) * .5f,
          width, height};
}
void Renderer::DrawUi(World& world, Save& save, Ui& ui,
                      const Camera2D& camera) {
  if (ui.settings_open) {
    return;
  }
  if (ui.paused) {
    DrawPause(save, ui);
    return;
  }
  if (!ui.discovered_towns.empty() || (save.strategy_mode && ui.government)) {
    return;
  }
  if (ui.field_page >= 0) {
    DrawFieldJournal(world, save, ui);
    return;
  }
  if (ui.ocean_open) {
    DrawOceanDesk(save, ui);
    return;
  }
  if (ui.GlobeVisible()) {
    DrawGlobe(world, save, ui);
    DrawMapJournal(world, save, ui);
    return;
  }
  if (save.strategy_mode && (!ui.Blocked() || ui.navigation_section >= 0)) {
    DrawStrategyHud(world, save, ui, camera);
    return;
  }
  if (ui.npc >= 0 && ui.npc_chat) {
    DrawNpcChat(world, save, ui);
    return;
  }
  float w = static_cast<float>(GetScreenWidth()),
        h = static_cast<float>(GetScreenHeight());
  const std::string title = "FOREST FRONTIER";
  const float title_height = TextSize(28) + 18;
  DrawRectangleRounded({20, 20, Measure(title, 28) + 36, title_height}, .12f, 6,
                       kPanel);
  Text(title, 38, 29, 28, kGold);
  if (save.nation) {
    const bool controlled = HasControlled(save);
    const std::string resident = controlled
                                     ? ResidentName(save, save.controlled_npc)
                                     : "No resident selected";
    const std::string health =
        "Health " + std::to_string(controlled ? save.health : 0) + " / 100";
    const std::string diving = "Air " +
                               std::to_string(static_cast<int>(save.oxygen)) +
                               " · Hull " + std::to_string(save.hull);
    const float panel_y = 20 + title_height + 12;
    const float name_y = panel_y + 12;
    const float health_y = name_y + TextSize(19) + 8;
    const float bar_y = health_y + TextSize(17) + 8;
    const float diving_y = bar_y + 16;
    const float content_width =
        std::max({224.f, Measure(resident, 19), Measure(health, 17),
                  save.submerged ? Measure(diving, 17) : 0.f});
    const float panel_bottom =
        save.submerged ? diving_y + TextSize(17) : bar_y + 6;
    DrawRectangleRounded(
        {20, panel_y, content_width + 36, panel_bottom - panel_y + 12}, .1f, 6,
        kPanel);
    Text(resident, 38, name_y, 19, kGold);
    Text(health, 38, health_y, 17, kInk);
    DrawRectangle(38, bar_y, controlled ? 224 * save.health / 100 : 0, 6,
                  {137, 185, 121, 255});
    if (save.submerged) {
      Text(diving, 38, diving_y, 17, kGold);
    }
  } else {
    DrawRectangleRounded({20, 84, 390, 188}, .1f, 6, kPanel);
    Text("Health " + std::to_string(save.health) + " / 100", 38, 96, 16, kInk);
    DrawRectangle(38, 122, 224, 6, {45, 59, 45, 255});
    DrawRectangle(38, 122, 224 * save.health / 100, 6,
                  save.health < 30 ? Color{220, 104, 83, 255}
                                   : Color{137, 185, 121, 255});
    Text("Coins " + std::to_string(save.coins), 38, 138, 16, kGold);
    Wrapped("Wood " + std::to_string(ui.wood) + "   Stone " +
                std::to_string(ui.stone) + "   Berries " +
                std::to_string(ui.berries),
            38, 163, 354, 14, kInk, 1);
    Wrapped("Reeds " + std::to_string(save.inventory.reeds) + "   Fish " +
                std::to_string(save.inventory.fish) + "   Leather " +
                std::to_string(save.inventory.leather),
            38, 185, 354, 14, kInk, 1);
    Text("Potions " + std::to_string(save.inventory.potions) + "   Campfires " +
             std::to_string(save.inventory.campfires),
         38, 207, 14, kMuted);
    Text(save.submerged ? "Underwater world"
                        : TerrainName(TerrainAt(save.player, save.seed)),
         38, 242, 15, kGold);
    DrawRectangleRounded({20, 284, 390, 86}, .1f, 6, kPanel);
    std::string equipment = CurrentWeapon(save).name;
    if (save.adventure) {
      equipment += " · " + PlayerOutfit(save).name;
    } else if (save.inventory.armor) {
      equipment += " · Armor";
    }
    if (Watercraft(save)) {
      equipment += " · " + Vessel(ActiveVehicle(save)).name;
    }
    Wrapped(equipment, 38, 291, 354, 16, kInk, 2);
    DrawRectangleRounded({20, 372, 390, 102}, .1f, 6, kPanel);
    Text("Iron " + std::to_string(GoodCount(save.inventory, 6)) + " · Copper " +
             std::to_string(GoodCount(save.inventory, 7)) + " · Steel " +
             std::to_string(GoodCount(save.inventory, 10)),
         38, 384, 16, kInk);
    Text("Crystals " + std::to_string(GoodCount(save.inventory, 8)) +
             " · Pearls " + std::to_string(GoodCount(save.inventory, 9)),
         38, 410, 16, kInk);
    Text(save.submerged
             ? "Air " + std::to_string(static_cast<int>(save.oxygen)) +
                   " · Hull " + std::to_string(save.hull)
             : "Arrows " + std::to_string(save.inventory.ammo),
         38, 443, 16, kGold);
  }
  float mx = w - 280, my = 20;
  DrawRectangleRounded({mx, my, 260, 270}, .08f, 6, kPanel);
  Text(save.submerged ? "Seafloor map" : "Explored world", mx + 16, my + 12, 16,
       kInk);
  DrawMap(save, ui, camera, {mx + 15, my + 42, 230, 196}, false);
  Text("Bright area: currently visible", mx + 16, my + 246, 13, kMuted);

  if (ui.debug) {
    DrawRectangleRounded({w - 300, 302, 280, 138}, .1f, 6, kPanel);
    std::ostringstream perf;
    perf << std::fixed << std::setprecision(1) << "FPS "
         << (ui.fps > 0 ? ui.fps : GetFPS()) << "   p95 " << ui.p95 << " ms";
    Text(perf.str(), w - 282, 315, 17, ui.p95 > 20 ? kGold : kInk);
    std::ostringstream work;
    work << std::fixed << std::setprecision(2) << "CPU " << ui.work_ms
         << " ms · p99 " << ui.p99;
    Text(work.str(), w - 282, 342, 13, kMuted);
    Text("Chunks " + std::to_string(ui.chunks) + " / pending " +
             std::to_string(ui.pending),
         w - 282, 364, 14, kMuted);
    Text("Visible " + std::to_string(ui.visible) + " / animals " +
             std::to_string(ui.animals),
         w - 282, 385, 14, kMuted);
    Text(ui.benchmark ? "Auto-route enabled"
                      : ActionKey(InputAction::kDebug) + ": performance",
         w - 282, 409, 13, ui.benchmark ? kGold : kMuted);
  }
  for (const auto& f : save.facilities) {
    auto projected = Project(f.position);
    auto pos = GetWorldToScreen2D(ToVector2(projected + Vec{0, -145}), camera);
    if (pos.x < -100 || pos.x > w + 100 || pos.y < 0 || pos.y > h - 150) {
      continue;
    }
    std::string label = f.kind;
    float width = Measure(label, 14) + 16;
    DrawRectangleRounded({pos.x - width * .5f, pos.y, width, TextSize(14) + 8},
                         .3f, 6, kPanel);
    Text(label, pos.x - width * .5f + 8, pos.y + 3, 14, kGold);
  }
  if (!ui.Blocked()) {
    int patron = -1;
    for (const auto& [coord, chunk] : world.chunks) {
      for (const auto& enemy : chunk.enemies) {
        if (enemy.kind && !save.defeated.contains(enemy.id) &&
            save.relations[enemy.city].treaty == Treaty::kWar &&
            Length(enemy.pos - save.player) < 360) {
          patron = enemy.city;
          break;
        }
      }
      if (patron >= 0) {
        break;
      }
    }
    if (patron >= 0) {
      Rectangle surrender{w - 340, h * .5f, 320, 72};
      DrawRectangleRounded(surrender, .2f, 8, {97, 60, 37, 245});
      Wrapped("Surrender to " + Settlements()[patron].name +
                  " · 30 coins + tribute",
              surrender.x + 10, surrender.y + 8, 300, 17, kInk, 2);
      if (UiActivate(surrender)) {
        int local = CityAt(save, save.player);
        ui.pending_notice =
            SurrenderTown(save, OwnsCity(save, local) ? local : save.home_city,
                          patron)
                .message;
      }
    }
  }
  // Context actions are keycaps on an opaque panel, independent of terrain.
  const float chip_height = 36;
  float usable = w - 64, x = 0, y = 0;
  for (const auto& [key, description] : ui.actions) {
    float width = Measure(key, 17) + Measure(description, 17) + 40;
    if (x + width > usable && x > 0) {
      x = 0;
      y += chip_height + 7;
    }
    x += width + 8;
  }
  float panel_height = y + chip_height + 52;
  ui.action_bar_top = h - panel_height - 16;
  DrawRectangleRounded({20, h - panel_height - 16, w - 40, panel_height}, .1f,
                       10, {13, 26, 19, 245});
  x = 32;
  float row_y = h - panel_height - 4;
  for (const auto& [key, description] : ui.actions) {
    float key_width = Measure(key, 17) + 18,
          width = key_width + Measure(description, 17) + 22;
    if (x + width > w - 32 && x > 32) {
      x = 32;
      row_y += chip_height + 7;
    }
    DrawRectangleRounded({x, row_y, key_width, chip_height}, .3f, 8,
                         {74, 99, 61, 255});
    Text(key, x + 9, row_y + 6, 17, kGold);
    Text(description, x + key_width + 8, row_y + 6, 17, kInk);
    x += width + 8;
  }
  Wrapped(
      ui.hint.empty() ? "Explore, gather and learn through quests." : ui.hint,
      32, h - 49, w - 64, 17, kGold, 1);
  if (!ui.notice.empty()) {
    float tw = Measure(ui.notice, 17), width = std::min(w - 40, tw + 36);
    DrawRectangleRounded(
        {(w - width) * .5f, 28, width, tw > width - 36 ? 62.f : 38.f}, .2f, 4,
        kPanel);
    Wrapped(ui.notice, (w - width) * .5f + 18, 37, width - 36, 17, kGold, 2);
  }
  if (ui.harvest_progress > 0) {
    DrawRectangle(static_cast<int>(w * .5f - 75),
                  static_cast<int>(h * .5f + 50), 150, 6, {20, 32, 24, 230});
    DrawRectangle(static_cast<int>(w * .5f - 75),
                  static_cast<int>(h * .5f + 50),
                  static_cast<int>(150 * ui.harvest_progress), 6, kGold);
  }
  if (!save.nation && save.tracked_quest >= 0 &&
      save.tracked_quest < static_cast<int>(world.npcs.size()) &&
      save.quests.contains(save.tracked_quest)) {
    auto& progress = save.quests.at(save.tracked_quest);
    auto& task = Quest(progress.id);
    auto& giver = world.npcs[save.tracked_quest];
    float y = ui.debug ? 452.f : 302.f;
    DrawRectangleRounded({w - 300, y, 280, 92}, .08f, 6, kPanel);
    Text(task.title, w - 282, y + 10, 17, kGold);
    Text(std::to_string(
             std::min(task.target, GetQuestProgress(save, progress))) +
             " / " + std::to_string(task.target),
         w - 282, y + 36, 16, kInk);
    Text(giver.name + " · " +
             std::to_string(static_cast<int>(Length(giver.pos - save.player) /
                                             kTileSize)) +
             " tiles",
         w - 282, y + 61, 16, kMuted);
  }
  if (ui.npc >= 0 && !ui.npc_chat) {
    const auto conversation_box = ConversationBounds();
    const float pw = conversation_box.width, ph = conversation_box.height,
                px = conversation_box.x, py = conversation_box.y;
    auto& npc = world.npcs.at(ui.npc);
    if (npc.ruler) {
      float room_y = std::max(20.f, py - 125);
      DrawRectangle(static_cast<int>(px - 15), static_cast<int>(room_y),
                    static_cast<int>(pw + 30),
                    static_cast<int>(py + ph - room_y + 15), {73, 58, 43, 255});
      for (float y = room_y; y < py + ph; y += 45) {
        DrawLineEx({px - 15, y}, {px + pw + 15, y}, 2, {105, 82, 54, 255});
      }
      DrawRectangle(static_cast<int>(px + 35), static_cast<int>(room_y + 35),
                    70, 55, {123, 77, 43, 255});
      DrawResident(save, npc.id, {px + 70, room_y + 100}, 0, false, WHITE, 80);
      DrawRectangleRounded({px + 44, room_y + 7, 52, 23}, .4f, 8,
                           {236, 227, 190, 255});
      for (int i = 0; i < 3; i++) {
        DrawCircleV({px + 57 + i * 12.f, room_y + 18}, 2, {80, 99, 75, 255});
      }
      Text("Audience in the town hall", px + 125, room_y + 43, 20, kGold);
    }
    DrawRectangleRounded({px, py, pw, ph}, .04f, 8, {18, 29, 28, 250});
    DrawRectangle(static_cast<int>(px), static_cast<int>(py),
                  static_cast<int>(pw), 3, kGold);
    Text(npc.name + " · " + npc.role, px + 24, py + 20, 24, kGold);
    Text("ESC: close", px + pw - 125, py + 25, 16, kMuted);
    Text(Settlements()[npc.settlement].name, px + 24, py + 53, 16, kMuted);
    {
      Wrapped(NpcIntroduction(save, npc), px + 24, py + 79, pw - 48, 17, kInk,
              3);
      Wrapped(save.nation
                  ? "Projects and trade orders are available in the town hall."
                  : QuestStatus(save, npc),
              px + 24, py + 155, pw - 48, 17, kGold, 5);
      auto quest = NpcQuest(save, npc);
      auto found = save.quests.find(npc.id);
      DrawRectangleRounded(
          {px + 20, py + 269, pw - 40, 32}, .1f, 4,
          quest ? Color{64, 84, 53, 255} : Color{40, 51, 43, 255});
      Text(save.nation ? "Town hall: projects and orders"
           : !quest    ? "No quest offered"
           : found == save.quests.end()
               ? ActionKey(InputAction::kQuestAction) + ": accept quest"
           : found->second.completed
               ? "Quest completed"
               : ActionKey(InputAction::kQuestAction) + ": turn in quest",
           px + 32, py + 275, 17, kInk);
      Text(ActionKey(InputAction::kTeacher) + ": learn from the town master",
           px + 24, py + 315, 16, kMuted);
      if (auto resident = GetCitizen(save, npc.id)) {
        auto weapons = OwnedWeapons(save);
        auto clothes = OwnedOutfits(save);
        clothes.insert(clothes.begin(), "");
        int wi = std::clamp(ui.resident_weapon, 0,
                            static_cast<int>(weapons.size()) - 1),
            oi = std::clamp(ui.resident_outfit, 0,
                            static_cast<int>(clothes.size()) - 1);
        Text("Resident · current job: " + resident->job, px + 24, py + 349, 17,
             kGold);
        Text(ActionKey(InputAction::kResidentJob) + ": job · " +
                 ResidentJobs()[ui.resident_job],
             px + 24, py + 377, 16, kInk);
        Text(ActionKey(InputAction::kResidentWeapon) + ": weapon · " +
                 (weapons[wi].empty() ? std::string("None")
                                      : Weapon(weapons[wi]).name),
             px + 24, py + 402, 16, kInk);
        Text(ActionKey(InputAction::kResidentOutfit) + ": clothes · " +
                 (clothes[oi].empty() ? std::string("None")
                                      : Outfit(clothes[oi]).name),
             px + 24, py + 427, 16, kInk);
        Text(ActionKey(InputAction::kResidentAssign) + ": assign · " +
                 ActionKey(InputAction::kProgress) + ": requirements",
             px + 24, py + 463, 16, kGold);
      } else {
        Wrapped(
            "Not your resident. Trade, quests and knowledge can still build "
            "trust.",
            px + 24, py + 363, pw - 48, 18, kMuted, 3);
      }
    }
  }
  if (ui.crafting || ui.trading || ui.civic || ui.equipment || ui.wardrobe ||
      ui.journal) {
    auto weapons = OwnedWeapons(save);
    auto clothes = OwnedOutfits(save);
    std::vector<int> quests;
    for (auto& [id, q] : save.quests) {
      quests.push_back(id);
    }
    std::sort(quests.begin(), quests.end());
    if (quests.empty()) {
      quests.push_back(-1);
    }
    int total = ui.crafting  ? static_cast<int>(Recipes().size())
                : ui.trading ? kGoodTypes
                : ui.civic   ? static_cast<int>(CityActions().size())
                : ui.progression
                    ? static_cast<int>(Skills().size() + ResearchNodes().size())
                : ui.wardrobe ? std::max(1, static_cast<int>(clothes.size()))
                : ui.journal  ? static_cast<int>(quests.size())
                              : static_cast<int>(weapons.size());
    int page_size = MenuPageRows(), rows = std::min(total, page_size),
        page = ui.selection / page_size * page_size;
    auto box = MenuBounds(rows);
    float px = box.x, py = box.y;
    DrawRectangleRounded(box, .035f, 6, {18, 29, 28, 250});
    DrawRectangle(static_cast<int>(px), static_cast<int>(py),
                  static_cast<int>(box.width), 3, kGold);
    if (ui.civic) {
      float room_x = box.x - 110, room_y = box.y - 80;
      DrawRectangle(static_cast<int>(room_x), static_cast<int>(room_y),
                    static_cast<int>(box.width + 220),
                    static_cast<int>(box.height + 130), {73, 58, 43, 255});
      for (int i = 0; i < 12; i++) {
        DrawLineEx({room_x, room_y + i * 55},
                   {room_x + box.width + 220, room_y + i * 55}, 2,
                   {105, 82, 54, 255});
      }
      DrawRectangle(static_cast<int>(room_x + 30),
                    static_cast<int>(room_y + 20), 74, 48, {123, 77, 43, 255});
      if (!OwnsCity(save, ui.merchant)) {
        for (auto& npc : world.npcs) {
          if (npc.ruler && npc.settlement == ui.merchant) {
            DrawResident(save, npc.id, {room_x + 65, room_y + 85}, 0, false,
                         WHITE, 80);
          }
        }
      }
      Text(OwnsCity(save, ui.merchant)
               ? "Your town hall · the ruler's seat is vacant"
               : "Town hall · the ruler welcomes visitors",
           box.x, room_y + 22, 18, kGold);
      DrawRectangleRounded(box, .035f, 6, {18, 29, 28, 250});
    }
    std::string title = ui.crafting      ? "Crafting"
                        : ui.trading     ? "Market"
                        : ui.civic       ? "Town hall · lessons and diplomacy"
                        : ui.progression ? "Skills and resident training"
                        : ui.wardrobe    ? "Wardrobe"
                        : ui.journal     ? "Quest journal"
                                         : "Weapons";
    Wrapped(title, px + 24, py + 18, box.width - 205, 24, kGold, 1);
    Text("ESC: close", px + box.width - 157, py + 26, 16, kMuted);
    if (ui.civic) {
      auto& city = Settlements()[ui.merchant];
      auto relation = save.relations[ui.merchant];
      Text(
          city.name + " · " + RarityName(city.rarity) + " · " +
              TreatyName(relation.treaty) + " · Trust " +
              std::to_string(relation.opinion),
          px + 24, py + 59, 16,
          relation.treaty == Treaty::kWar ? Color{226, 134, 110, 255} : kMuted);
    } else if (ui.progression || ui.wardrobe || ui.journal) {
      Text("Select a row · ENTER: learn / equip / track", px + 24, py + 61, 16,
           kMuted);
    } else if (ui.crafting) {
      Text(CraftWait(save) > 0
               ? "Cooldown: " +
                     std::to_string(
                         static_cast<int>(std::ceil(CraftWait(save)))) +
                     " game seconds"
               : "Town: local / road-connected activity building required",
           px + 24, py + 61, 16, kMuted);
    } else if (ui.equipment) {
      Text("Weapon                              Damage / reach / rarity",
           px + 24, py + 61, 16, kMuted);
    } else {
      Text("Goods", px + 24, py + 61, 16, kMuted);
      Text("Owned", px + box.width * .31f, py + 61, 16, kMuted);
      Text("Stock", px + box.width * .48f, py + 61, 16, kMuted);
      Text("Buy / sell", px + box.width - 250, py + 61, 16, kMuted);
    }
    for (int row = 0; row < rows && page + row < total; row++) {
      int i = page + row;
      float y = py + kMenuListTop + row * kMenuRowHeight;
      if (ui.selection == i) {
        DrawRectangleRounded({px + 16, y - 5, box.width - 32, 47}, .12f, 4,
                             {56, 70, 52, 255});
      }
      if (ui.crafting) {
        auto& r = Recipes()[i];
        bool ready = true;
        std::string costs;
        for (int g = 0; g < kGoodTypes; g++) {
          if (r.cost[g]) {
            if (!costs.empty()) {
              costs += " · ";
            }
            costs += std::string(GoodName(g)) + " " + std::to_string(r.cost[g]);
            if (GoodCount(save.inventory, g) < r.cost[g]) {
              ready = false;
            }
          }
        }
        bool skill_locked =
            !HasSkill(save, "crafting") || !HasSkill(save, RecipeSkill(r));
        bool facility_locked =
            !FacilityAccess(save, CityAt(save, save.player), RecipeFacility(r));
        bool locked = facility_locked || CraftWait(save) > 0 ||
                      !RecipeKnown(save, r) || skill_locked ||
                      (!r.technology.empty() &&
                       !save.technologies.contains(r.technology));
        Text(r.name, px + 24, y, 17,
             Equipped(save, i) || locked ? kMuted : kInk);
        Wrapped(
            Equipped(save, i) ? "Crafted"
            : locked
                ? "Requires: " +
                      (CraftWait(save) > 0     ? std::string("cooldown")
                       : facility_locked       ? RecipeFacility(r)
                       : !RecipeKnown(save, r) ? std::string("NPC quest reward")
                       : skill_locked
                           ? SkillName(!HasSkill(save, "crafting")
                                           ? "crafting"
                                           : RecipeSkill(r))
                           : std::string(TechnologyName(r.technology)))
                : costs + " · " + RecipeFacility(r) + " · " +
                      std::to_string(static_cast<int>(CraftDelay(r))) + "s",
            px + box.width * .38f, y + 2, box.width * .62f - 24, 16,
            ready && !locked ? kGold : kMuted, 1);
      } else if (ui.progression) {
        if (i < static_cast<int>(Skills().size())) {
          Wrapped(Skills()[i].name + " · " + GetLessonState(save, i).detail,
                  px + 24, y, box.width - 48, 16,
                  GetLessonState(save, i).learned ? kGold : kInk, 1);
        } else {
          auto& node = ResearchNodes()[i - static_cast<int>(Skills().size())];
          Text(node.name + " · " +
                   (save.technologies.contains(node.id) ? "researched"
                                                        : "locked"),
               px + 24, y, 17, kInk);
          Wrapped(node.description, px + 24, y + 26, box.width - 48, 16, kMuted,
                  1);
        }
      } else if (ui.wardrobe) {
        if (clothes.empty()) {
          Text("No clothes yet", px + 24, y, 17, kMuted);
        } else {
          auto& item = Outfit(clothes[i]);
          Text(item.name + (save.outfit_id == item.id ? " · worn" : "") +
                   " · free copies " +
                   std::to_string(AvailableOutfit(save, item.id)),
               px + 24, y, 17, kInk);
        }
      } else if (ui.journal) {
        int id = quests[i];
        Text(id < 0
                 ? "Meet residents to find quests"
                 : Quest(save.quests.at(id).id).title + " · " +
                       (save.quests.at(id).completed ? "completed" : "active"),
             px + 24, y, 17, kInk);
      } else if (ui.trading) {
        Text(GoodName(i), px + 24, y, 17, kInk);
        Text(std::to_string(GoodCount(save.inventory, i)),
             px + box.width * .34f, y, 17, kInk);
        Text(std::to_string(save.stocks[ui.merchant][i]), px + box.width * .5f,
             y, 17, kMuted);
        DrawRectangleRounded({px + box.width - 254, y - 2, 102, 29}, .16f, 4,
                             {70, 88, 60, 255});
        DrawRectangleRounded({px + box.width - 130, y - 2, 102, 29}, .16f, 4,
                             {90, 76, 52, 255});
        Text("Buy " + std::to_string(MerchantQuote(save, ui.merchant, i, true)),
             px + box.width - 246, y + 3, 16, kInk);
        Text("Sell " +
                 std::to_string(MerchantQuote(save, ui.merchant, i, false)),
             px + box.width - 125, y + 3, 16, kInk);
      } else if (ui.civic) {
        bool lesson = i >= 10 && i < 10 + static_cast<int>(Skills().size());
        std::string label = lesson ? Skills()[i - 10].name + " · " +
                                         GetLessonState(save, i - 10).detail
                                   : CityActions()[i];
        if (i == 11 + static_cast<int>(Skills().size())) {
          int level =
              static_cast<int>((CityRadius(save, ui.merchant) - 350) / 150) + 1;
          label = "Expand territory · wood " + std::to_string(level * 15) +
                  ", stone " + std::to_string(level * 10) + ", coins " +
                  std::to_string(level * 25);
        }
        Wrapped(label, px + 24, y, box.width - 48, 16, kInk, 1);
      } else {
        Save display;
        display.inventory.weapon_id = weapons[i];
        auto& item = CurrentWeapon(display);
        Text(item.name, px + 24, y, 17,
             save.inventory.weapon_id == item.id ? kGold : kInk);
        Text(std::to_string(item.damage) + " / " +
                 std::to_string(static_cast<int>(item.reach)) + " / " +
                 RarityName(item.rarity),
             px + 300, y + 2, 16, kMuted);
      }
    }
    float bottom = py + kMenuListTop + rows * kMenuRowHeight;
    std::string detail =
        ui.crafting  ? Recipes()[ui.selection].effect
        : ui.trading ? "Coins " + std::to_string(save.coins) + " · Treasury " +
                           std::to_string(save.treasury[ui.merchant])
        : ui.civic   ? "Town technology: " +
                           std::string(TechnologyName(
                               GetContent()
                                   .towns[Settlements()[ui.merchant].type]
                                   .technology))
                     : "Choose a weapon; bows and crossbows consume arrows";
    if (ui.civic && ui.selection >= 10 &&
        ui.selection < 10 + static_cast<int>(Skills().size())) {
      detail = GetLessonState(save, ui.selection - 10).detail;
    }
    if (ui.civic && ui.selection == 10 + static_cast<int>(Skills().size()) &&
        save.campaign) {
      float y = 35;
      DrawRectangle(360, 20, GetScreenWidth() - 690, 210, {18, 29, 28, 250});
      Text("Attitude to visitors: culture, distance and character", 375, y, 14,
           kGold);
      y += 25;
      for (int city = 0;
           city < static_cast<int>(Settlements().size()) && y < 220; city++) {
        if (city != ui.merchant && save.relations[city].discovered) {
          Text(Settlements()[city].name + " · " +
                   std::to_string(save.city_opinions[ui.merchant][city]),
               375, y, 16, kInk);
          y += 23;
        }
      }
    }
    if (ui.civic && ui.selection == 7) {
      detail = "Offer: " + CityWeapon(ui.merchant, save.seed).name + " · " +
               RarityName(CityWeapon(ui.merchant, save.seed).rarity);
    }
    if (ui.progression) {
      if (ui.selection < static_cast<int>(Skills().size())) {
        detail = GetLessonState(save, ui.selection).detail;
      } else {
        auto& node =
            ResearchNodes()[ui.selection - static_cast<int>(Skills().size())];
        detail = ResearchRequirements(save, node);
      }
    }
    if (ui.wardrobe && !clothes.empty()) {
      detail = Outfit(clothes[ui.selection]).description;
    }
    if (ui.journal && quests[ui.selection] >= 0) {
      int id = quests[ui.selection];
      detail = "Giver: " + world.npcs.at(id).name + " · " +
               Settlements()[world.npcs.at(id).settlement].name +
               " · progress " +
               std::to_string(GetQuestProgress(save, save.quests.at(id))) +
               " / " + std::to_string(Quest(save.quests.at(id).id).target);
    }
    int selected_lesson =
        ui.progression && ui.selection < static_cast<int>(Skills().size())
            ? ui.selection
        : ui.civic && ui.selection >= 10 &&
                ui.selection < 10 + static_cast<int>(Skills().size())
            ? ui.selection - 10
            : -1;
    bool learned =
        selected_lesson >= 0 && GetLessonState(save, selected_lesson).learned;
    Wrapped(detail, px + 24, bottom + 8, box.width - 48, 16, kMuted, 2);
    if (selected_lesson >= 0) {
      auto state = GetLessonState(save, selected_lesson);
      float bar_width = std::min(250.f, box.width * .32f);
      DrawRectangleRounded({px + 24, bottom + 65, bar_width, 7}, 1, 12,
                           {45, 59, 45, 255});
      float fill = static_cast<float>(state.progress) / state.target;
      if (fill > 0) {
        DrawRectangleRounded({px + 24, bottom + 65, bar_width * fill, 7}, 1, 12,
                             kGold);
      }
      Text("Skills learned: " + std::to_string(save.skills.size()) + " / " +
               std::to_string(Skills().size()),
           px + bar_width + 40, bottom + 56, 16, kGold);
    }
    if (!ui.notice.empty()) {
      Wrapped(ui.notice, px + 24, bottom + 83, box.width - 48, 16, kGold, 1);
    }
    Text("Page " + std::to_string(page / page_size + 1) + " / " +
             std::to_string((total + page_size - 1) / page_size) +
             " · PGUP / PGDN",
         px + 24, bottom + 119, 16, kMuted);
    if (!ui.trading) {
      DrawRectangleRounded(
          {px + box.width - 274, bottom + 108, 250, 40}, .65f, 12,
          learned ? Color{43, 57, 47, 255} : Color{75, 91, 60, 255});
      Text(learned       ? "Learned"
           : ui.crafting ? "ENTER: craft"
           : ui.civic
               ? (selected_lesson >= 0 ? "ENTER: learn" : "ENTER: select")
           : ui.progression ? "ENTER: learn"
           : ui.journal     ? "ENTER: track"
                            : "ENTER: equip",
           px + box.width - 259, bottom + 117, 16, learned ? kMuted : kInk);
    } else {
      Text("ENTER / SHIFT+ENTER", px + box.width - 285, bottom + 119, 16, kInk);
    }
  }
  if (ui.cartography) {
    float side = std::min(w - 120, h - 160);
    Rectangle map{(w - side) * .5f, (h - side) * .5f, side, side};
    DrawRectangleRounded(
        {map.x - 28, map.y - 54, map.width + 56, map.height + 106}, .035f, 6,
        {18, 29, 28, 252});
    const bool map_underwater = ui.map_layer_override < 0
                                    ? save.submerged
                                    : static_cast<bool>(ui.map_layer_override);
    Text(map_underwater ? "Seafloor map" : "World map", map.x, map.y - 38, 24,
         kGold);
    DrawMap(save, ui, camera, map, true);
    Text(ui.survey_city >= 0
             ? "Arrows: cursor · Enter: station · Tab: focus · Esc: cancel"
             : "Arrows: cursor · +/-: zoom · Enter: note · J: journal · Tab: "
               "focus "
               "· " +
                   ActionKey(InputAction::kMap) + " / Esc: close",
         map.x, map.y + map.height + 16, 16, kMuted);
  }
  if (ui.cartography) {
    DrawMapJournal(world, save, ui);
  }
  if (ui.progression) {
    KnowledgeFrame(save);
    DrawSummary(save, ui.summary, ProgressSummaryBounds(), true, &world.npcs);
    LedgerText(
        ActionKey(InputAction::kProgress) +
            Tr(save.nation
                   ? " / Esc: close · arrows: select · Enter: learn · Tab: "
                     "focus "
                     "buttons"
                   : " / Esc: close · arrows: tabs · up/down: tree or towns · "
                     "Enter: action"),
        {44, h - 56, w - 88, 28}, 16, kMuted);
  }
}
void Renderer::DrawDiscovery(const World& world, const Save& save,
                             const Ui& ui) {
  if (ui.discovered_towns.empty()) {
    return;
  }
  const int city = ui.discovered_towns.front();
  const auto reports = TownReports(save, world.npcs);
  const auto report =
      std::find_if(reports.begin(), reports.end(),
                   [city](const auto& r) { return r.city == city; });
  if (report == reports.end()) {
    return;
  }
  const auto& town = Settlements()[city];
  const auto& type = GetContent().towns[town.type];
  const auto& relation = save.relations[city];
  const float width = std::min(760.f, GetScreenWidth() - 48.f);
  const float height = std::min(540.f, GetScreenHeight() - 48.f);
  Rectangle box{(GetScreenWidth() - width) / 2,
                (GetScreenHeight() - height) / 2, width, height};
  DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), {0, 0, 0, 185});
  DrawRectangleRounded(box, .07f, 16, {22, 35, 31, 255});
  const float x = box.x + 26, text_width = width - 52;
  Icon("town", {x, box.y + 24, 44, 44});
  Text("TOWN DISCOVERED", x + 58, box.y + 30, 23, kGold);
  Wrapped(town.name, x, box.y + 85, text_width, 28, kInk, 2);
  Wrapped(report->specialty + " · " + RarityName(town.rarity) +
              " · Residents: " + std::to_string(report->residents),
          x, box.y + 168, text_width, 18, kMuted, 2);
  const std::string attitude = report->owned                     ? "Your state"
                               : relation.treaty == Treaty::kWar ? "Hostile"
                               : relation.opinion < 0            ? "Unfriendly"
                               : relation.opinion >= 20          ? "Friendly"
                                                                 : "Neutral";
  const Color color = !report->owned && (relation.treaty == Treaty::kWar ||
                                         relation.opinion < 0)
                          ? Color{232, 149, 133, 255}
                          : Color{166, 205, 143, 255};
  Wrapped("Relations with your state: " + attitude + " · Trust " +
              std::to_string(relation.opinion) + " · " +
              TreatyName(relation.treaty),
          x, box.y + 232, text_width, 18, color, 2);
  std::string goods;
  for (int good : type.goods) {
    if (!goods.empty()) {
      goods += ", ";
    }
    goods += GoodName(good);
  }
  Wrapped(
      "Specialty resources: " + goods + "\nKnowledge: " + report->technology, x,
      box.y + 300, text_width, 18, kInk, 3);
  Wrapped(TownInfrastructure(save, city), x, box.y + 393, text_width, 16,
          kMuted, 2);
  Text("Esc: continue" +
           (ui.discovered_towns.size() > 1
                ? " · More towns: " +
                      std::to_string(ui.discovered_towns.size() - 1)
                : std::string{}),
       x, box.y + height - 49, 18, kGold);
}
}  // namespace frontier
