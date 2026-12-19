#include "fleet_art.hpp"

#include <algorithm>
#include <cmath>

#include "rlgl.h"

namespace frontier {
namespace {
constexpr Color kRope{65, 53, 47, 255};
constexpr Color kBrass{244, 187, 86, 255};
constexpr Color kNavy{26, 54, 78, 255};
constexpr Color kCanvas{255, 240, 195, 255};
void Line(float x, float y, float a, float b, float w, Color color) {
  DrawLineEx({x, y}, {a, b}, w, color);
}
void Triangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
  if ((b.x - a.x) * (c.y - a.y) > (b.y - a.y) * (c.x - a.x)) {
    std::swap(b, c);
  }
  DrawTriangle(a, b, c, color);
}
void Sail(float x, float y, float width, float height, float wind,
          Color stripe) {
  Line(x - width - 4, y, x + width + 4, y, 2, kRope);
  auto point = [&](float u, float v) {
    const float belly = std::sin(v * 3.141593f);
    return Vector2{x + u * width * (.84f + .15f * v) + belly * (4 + wind),
                   y + 1 + height * v + (1 - u * u) * v * 3};
  };
  for (int i = 0; i < 10; ++i) {
    const float u = i * .2f - 1;
    for (int row = 0; row < 5; ++row) {
      const float v = row * .2f;
      const auto a = point(u, v), b = point(u + .2f, v),
                 c = point(u + .2f, v + .2f), d = point(u, v + .2f);
      Color color =
          i == 0 || i == 9
              ? stripe
              : ColorBrightness(kCanvas, -.16f * std::abs(u) - .1f * v);
      Triangle(a, b, c, color);
      Triangle(a, c, d, color);
      Line(a.x, a.y, d.x, d.y, .65f, {78, 51, 30, 65});
    }
  }
}
void SailingShip(int type, float time) {
  const bool royal = type == 9;
  const int masts = royal ? 3 : type == 8 ? 2 : 1;
  const Color trim = royal ? kNavy : Color{164, 56, 40, 255};
  Line(221, 116, 278, 87, 3, kRope);
  for (int mast = 0; mast < masts; ++mast) {
    const float x = 148 + (mast - (masts - 1) * .5f) * 55;
    const float top = mast == masts / 2 ? 9 : 30;
    const float wind = std::sin(time * 1.6f + mast);
    Line(x, 114, x, top, 3, kRope);
    Line(x, top + 9, 60, 106, 1, kRope);
    Line(x, top + 9, 274, 89, 1, kRope);
    Line(x, top + 16, x - 19, 112, 1, kRope);
    Line(x, top + 16, x + 18, 112, 1, kRope);
    if (mast == masts - 1) {
      Triangle({x + 10, top + 18}, {265, 89}, {x + 32, 97}, kCanvas);
      Triangle({x + 10, top + 18}, {x + 32, 97}, {x + 25, 94},
               {202, 174, 128, 255});
    }
    Triangle({x, top}, {x - 27, top + 5 + wind * 2}, {x, top + 10}, trim);
    DrawCircleV({x - 7, top + 5}, 2, kBrass);
    const int tiers = top < 20 && masts > 1 ? 3 : 2;
    const float gap = (98 - top) / tiers;
    for (int tier = 0; tier < tiers; ++tier) {
      const float y = top + 10 + tier * gap;
      const float width = (masts == 1 ? 34 : 18) + tier * 4;
      Sail(x, y, width, gap - 5, wind, trim);
      if (royal && tier == tiers - 1) {
        const Vector2 crest{x + 4 + wind, y + gap * .5f};
        DrawPoly(crest, 4, 9, 0, kNavy);
        DrawPoly(crest, 4, 5, 0, kBrass);
      }
    }
  }
  if (masts > 1) {
    DrawRectangle(43, 87, 40, 25, kRope);
    DrawRectangle(39, 85, 47, 4, trim);
    for (int i = 0; i < 4; ++i) {
      DrawRectangle(46 + i * 9, 91, 6, 9, kBrass);
      DrawRectangle(47 + i * 9, 92, 4, 5, kCanvas);
    }
    Line(37, 76, 45, 103, 3, kRope);
    DrawCircle(37, 76, 4, kBrass);
  }
  // Sheer and keel are distinct curves. Narrow the hull into a raised bow.
  for (int i = 0; i <= 218; ++i) {
    const float u = i / 218.f;
    const float deck = 113 - 14 * std::pow(2 * u - 1, 4);
    const float keel = 139 - 41 * std::pow(std::abs(2 * u - 1), 7);
    const float x = 39 + i;
    if (keel <= deck) {
      continue;
    }
    Line(x, deck, x, keel, 1.5f, {97, 50, 33, 255});
    Line(x, deck, x, std::min(keel, deck + 13), 1.5f, trim);
    for (float level : {0.f, 12.f, 16.f}) {
      if (keel - deck > level) {
        DrawRectangle(i + 39, deck + level, 1, 2, kBrass);
      }
    }
  }
  for (int i = 14; i < 218; i += 14) {
    const float x = 39 + i;
    const float deck = 113 - 14 * std::pow(2 * i / 218.f - 1, 4);
    DrawCircleV({x, deck + 7}, 3.5f, kBrass);
    DrawCircleV({x, deck + 7}, 2, kRope);
  }
}
void Submarine(float time) {
  DrawRectangle(113, 44, 74, 32, kNavy);
  Line(148, 51, 148, 19, 6, kBrass);
  Line(145, 20, 167, 20, 7, kBrass);
  DrawCircle(168, 20, 5, kNavy);
  for (int x = 124; x < 182; x += 13) {
    DrawCircle(x, 54, 4, kCanvas);
  }
  Line(21, 92, 68, 92, 6, kNavy);
  const float blade = std::cos(time * 5) * 22;
  Line(26, 92 - blade, 26, 92 + blade, 7, kBrass);
  DrawEllipse(150, 92, 109, 35, kNavy);
  DrawEllipse(150, 88, 107, 30, {83, 117, 127, 255});
  DrawEllipse(150, 79, 98, 17, {127, 157, 154, 255});
  for (int x = 69; x <= 231; x += 27) {
    DrawCircle(x, 90, 11, kNavy);
    DrawCircle(x, 90, 9, kBrass);
    DrawCircle(x, 90, 7, {35, 103, 128, 255});
    DrawCircle(x - 2, 87, 3, kCanvas);
    DrawCircle(x, 110, 1.5f, kBrass);
  }
  DrawCircle(255, 87, 6, kCanvas);
}
}  // namespace
void DrawVesselProfile(Rectangle bounds, const VesselDef& vessel, float time) {
  BeginScissorMode(bounds.x, bounds.y, bounds.width, bounds.height);
  rlPushMatrix();
  rlTranslatef(bounds.x, bounds.y, 0);
  rlScalef(bounds.width / 298, bounds.height / 162, 1);
  const int type = vessel.number;
  const bool sub = type == 3;
  DrawRectangleGradientV(
      0, 0, 298, 162, sub ? Color{40, 122, 142, 255} : Color{97, 159, 175, 255},
      sub ? kNavy : Color{255, 204, 137, 255});
  if (!sub) {
    DrawCircle(247, 46, 22, {255, 228, 162, 255});
    for (int i = 0; i < 10; ++i) {
      DrawEllipse(i * 33, 129, 42, 18 + (i * 11) % 34, {65, 116, 123, 255});
    }
    DrawRectangleGradientV(0, 128, 298, 34, {61, 141, 148, 255}, kNavy);
  }
  rlPushMatrix();
  rlTranslatef(0, std::sin(time * 1.7f) * 1.5f, 0);
  if (sub) {
    Submarine(time);
  } else if (type == 2 || type >= 7) {
    SailingShip(type, time);
  } else {
    const float half = type == 5 ? 76 : type == 4 ? 117 : 99;
    for (int i = -half; i <= half; ++i) {
      const float u = i / half;
      const float rim = type == 5 ? 113 : 111 - u * u * (type == 4 ? 27 : 16);
      const float bottom = type == 5 ? 134 : 134 - 39 * std::pow(u, 6);
      Line(149 + i, rim, 149 + i, bottom, 1.5f, {140, 72, 37, 255});
      Line(149 + i, rim, 149 + i, rim + 4, 1.5f, kBrass);
      if (type == 5 && i % 13 == 0) {
        Line(149 + i, rim, 149 + i, bottom, 2, kRope);
      }
    }
    for (int i : {-1, 1}) {
      Line(150 + i * 9, 79, 150 + i * 66, 139, 4, kRope);
      Line(150 + i * 51, 123, 150 + i * 66, 139, 9, kBrass);
    }
  }
  rlPopMatrix();
  for (int i = 0; i < 42; ++i) {
    const float x = (i * 107) % 300 + std::sin(time + i) * 4;
    const float y = 130 + (i * 13) % 31;
    Line(x, y, x + 15, y, 1.5f, {202, 236, 215, 128});
  }
  rlPopMatrix();
  EndScissorMode();
}
}  // namespace frontier
