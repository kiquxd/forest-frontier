#include "fleet_art.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "rlgl.h"

namespace frontier {
VesselPaint Livery(int type) {
  static constexpr std::array<VesselPaint, kLastHull> kPaint = {
      {{{155, 83, 44, 255}, {38, 110, 107, 255}, {242, 222, 178, 255}},
       {{120, 64, 37, 255}, {39, 99, 110, 255}, {252, 235, 192, 255}},
       {{89, 132, 135, 255}, {30, 62, 81, 255}, {209, 152, 70, 255}},
       {{181, 94, 47, 255}, {142, 47, 30, 255}, {242, 205, 141, 255}},
       {{182, 135, 64, 255}, {94, 93, 42, 255}, {241, 201, 119, 255}},
       {{119, 67, 44, 255}, {41, 84, 119, 255}, {249, 218, 162, 255}},
       {{105, 57, 38, 255}, {33, 108, 91, 255}, {243, 213, 147, 255}},
       {{114, 57, 36, 255}, {166, 57, 45, 255}, {251, 227, 186, 255}},
       {{87, 52, 40, 255}, {35, 63, 105, 255}, {255, 239, 197, 255}},
       {{121, 67, 41, 255}, {22, 108, 113, 255}, {255, 236, 190, 255}},
       {{145, 74, 40, 255}, {164, 49, 32, 255}, {253, 213, 147, 255}},
       {{78, 53, 43, 255}, {48, 72, 125, 255}, {249, 242, 201, 255}},
       {{83, 48, 29, 255}, {37, 103, 71, 255}, {247, 211, 154, 255}},
       {{58, 74, 94, 255}, {25, 72, 96, 255}, {211, 238, 248, 255}},
       {{94, 62, 43, 255}, {97, 53, 95, 255}, {248, 234, 203, 255}}}};
  return kPaint.at(type - 1);
}
int MastCount(int type) {
  if (type == 9 || type == 13) {
    return 3;
  }
  return type == 8 || type == 11 || type == 12 || type == 14 ? 2 : 1;
}
bool ForeAndAft(int type, int mast) {
  return type == 7 || type == 10 || type == 11 || type == 14 ||
         (type == 13 && mast == 0);
}
void DrawObservatory(Vector2 base, float scale, Color trim) {
  const float r = 14 * scale;
  DrawCircleV(base, r + 1, {62, 43, 38, 255});
  DrawCircleV(base, r, trim);
  for (int i = -2; i <= 2; ++i) {
    const float x = i * r * .36f;
    DrawLineEx({base.x + x, base.y},
               {base.x + x * .6f, base.y - std::sqrt(r * r - x * x)}, 2 * scale,
               {140, 221, 222, 255});
  }
  DrawRectangle(base.x - r - 2, base.y, 2 * r + 4, r + 2, trim);
  DrawLineEx({base.x - r - 2, base.y}, {base.x + r + 2, base.y}, 3 * scale,
             {238, 184, 81, 255});
  DrawLineEx({base.x, base.y - r * .5f}, {base.x + r * 1.6f, base.y - r * 1.5f},
             5 * scale, {104, 65, 41, 255});
  DrawLineEx({base.x, base.y - r * .6f}, {base.x + r * 1.6f, base.y - r * 1.6f},
             2 * scale, {254, 207, 110, 255});
}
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
          VesselPaint paint, int type) {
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
      const bool stripe = i == 0 || i == 9 || (type == 8 && i % 3 == 0);
      Color color = ColorBrightness(stripe ? paint.trim : paint.canvas,
                                    -.22f * u * u - .14f * v +
                                        .07f * std::sin(v * 3.14f) +
                                        (i % 2 ? .02f : -.025f));
      Triangle(a, b, c, color);
      Triangle(a, c, d, color);
      Line(a.x, a.y, d.x, d.y, .65f, {78, 51, 30, 65});
      if (row == 4) {
        DrawLineEx(d, c, 1.3f, paint.trim);
      }
      if (row == 0) {
        DrawLineEx(a, b, 1.1f, kBrass);
      }
    }
  }
}
void SailingShip(int type, float time) {
  const bool royal = type == 9;
  const int masts = MastCount(type);
  const auto paint = Livery(type);
  const Color trim = paint.trim;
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
    for (int step = 1; step < 13; ++step) {
      float t = step / 13.f;
      float y = top + 16 + (96 - top) * t;
      Line(x - 19 * t, y, x + 18 * t, y, .7f, {68, 49, 32, 175});
    }
    if (mast == masts - 1) {
      Triangle({x + 10, top + 18}, {265, 89}, {x + 32, 97}, kCanvas);
      Triangle({x + 10, top + 18}, {x + 32, 97}, {x + 25, 94},
               {202, 174, 128, 255});
    }
    Triangle({x, top}, {x - 27, top + 5 + wind * 2}, {x, top + 10}, trim);
    DrawCircleV({x - 7, top + 5}, 2, kBrass);
    if (ForeAndAft(type, mast)) {
      if (type == 11 || type == 14 || type == 13) {
        const float span = type == 11 ? 51 : 42;
        const Vector2 peak{x + 11, top + 6}, clew{x - span, 92},
            tack{x + 12, 100};
        Triangle(peak, clew, tack, paint.canvas);
        for (int i = 1; i < 7; ++i) {
          DrawLineEx(peak, {clew.x + (span + 12) * i / 7, 92 + 8 * i / 7.f}, 1,
                     {100, 62, 37, 100});
        }
        DrawLineEx(peak, clew, 3, trim);
        DrawLineEx(clew, tack, 3, trim);
        DrawPoly({x - 6, 77}, 4, 9, 0, trim);
        DrawPoly({x - 6, 77}, 4, 4, 0, kBrass);
        continue;
      }
      // The cutter carries a raked gaff and a narrow staysail.
      Line(x, top + 15, 77, 49, 3, kRope);
      Line(x, 100, 58, 92, 3, kRope);
      for (int i = 0; i < 12; ++i) {
        const auto corner = [&](int n, bool bottom) {
          const float u = n / 12.f;
          return Vector2{x - 4 - (bottom ? 83.f : 65.f) * u + wind * u,
                         bottom ? 99 - 8 * u : top + 17 + 23 * u};
        };
        auto a = corner(i, false), b = corner(i + 1, false),
             c = corner(i + 1, true), d = corner(i, true);
        Color shade = i == 0 || i == 11
                          ? trim
                          : ColorBrightness(paint.canvas,
                                            -.15f + .18f * std::sin(i * .28f));
        Triangle(a, b, c, shade);
        Triangle(a, c, d, shade);
        DrawLineEx(a, d, .7f, {104, 67, 34, 98});
      }
      DrawPoly({109, 70}, 4, 12, 0, trim);
      DrawPoly({109, 70}, 4, 6, 0, kBrass);
      continue;
    }
    const int tiers = top < 20 && masts > 1 ? 3 : 2;
    const float gap = (98 - top) / tiers;
    for (int tier = 0; tier < tiers; ++tier) {
      const float y = top + 10 + tier * gap;
      const float width = (masts == 1 ? 34 : 18) + tier * 4;
      Sail(x, y, width, gap - 5, wind, paint, type);
      if (type == 2 && tier == 1) {
        DrawCircleV({x + 5, y + gap * .5f}, 12, trim);
        DrawPoly({x + 5, y + gap * .5f}, 4, 10, 0, kCanvas);
        DrawPoly({x + 5, y + gap * .5f}, 4, 5, 45, kBrass);
      }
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
  if (SurveyHull(type)) {
    if (type == 15 || type == 12) {
      DrawObservatory({63, 87}, type == 15 ? 1.5f : .85f, trim);
    }
    if (type == 15) {
      DrawRectangle(76, 92, 151, 23, trim);
      for (int x = 80; x < 224; x += 12) {
        DrawRectangle(x, 94, 9, 14, kBrass);
        DrawRectangle(x + 1, 95, 7, 10, {149, 216, 218, 255});
        Line(x + 2, 103, x + 7, 96, 1, kCanvas);
      }
    }
    if (type == 13 || type == 10) {
      Line(211, 111, 225, 75, 3, kRope);
      Line(225, 75, 250, 81, 3, kBrass);
      Line(250, 81, 250, 111, 1, kRope);
      DrawCircle(250, 111, 4, trim);
    }
    if (type == 14) {
      Triangle({213, 111}, {264, 90}, {234, 129}, {175, 212, 226, 255});
      Line(213, 111, 264, 90, 3, kNavy);
    }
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
    Line(x, deck, x, keel, 1.5f,
         ColorBrightness(paint.timber, -.2f + .13f * std::sin(i * .31f)));
    Line(x, deck, x, std::min(keel, deck + 13), 1.5f,
         ColorBrightness(trim, -.22f * std::abs(2 * u - 1)));
    for (int row = 0; deck + 19 + row * 4 < keel; ++row) {
      DrawRectangle(i + 39, deck + 19 + row * 4, 1, 1, {53, 31, 26, 180});
      if ((i + row * 11) % 27 == 0) {
        Line(x, deck + 16 + row * 4, x, deck + 19 + row * 4, 1, kRope);
      }
    }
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
    DrawCircleV({x - .5f, deck + 6}, .85f, kCanvas);
    Line(x, deck - 5, x, deck, 1.5f, kRope);
    const float next = 113 - 14 * std::pow(2 * (i + 14) / 218.f - 1, 4);
    if (i < 204) {
      Line(x, deck - 5, x + 14, next - 5, 1.3f, kBrass);
    }
  }
  Line(238, 103, 263, 89, 4, kBrass);
  DrawPoly({262, 89}, 4, 5, 0, kBrass);
  DrawCircle(262, 89, 2, trim);
}
void SmallCraft(int type, float time) {
  const auto paint = Livery(type);
  const float half = type == 4 ? 117 : type == 6 ? 109 : 93;
  if (type == 5) {
    for (int layer = 0; layer < 5; ++layer) {
      const float y = 110 + layer * 5.f;
      Line(51 + layer, y, 246 - layer, y, 6,
           ColorBrightness(paint.timber, .24f - .13f * layer));
      Line(52 + layer, y - 2, 246 - layer, y - 2, 1, kCanvas);
    }
    for (int x : {69, 104, 197, 232}) {
      for (int wrap = -1; wrap <= 1; ++wrap) {
        Line(x + wrap * 3, 106, x + wrap * 3 + 3, 133, 2, kRope);
      }
    }
    Line(150, 108, 150, 29, 4, kRope);
    Line(150, 35, 75, 108, 1, kRope);
    Line(150, 35, 226, 108, 1, kRope);
    for (int i = 0; i < 12; ++i) {
      float y = 40 + i * 5;
      float dx = std::sin(i * .27f) * 4;
      Line(109 + dx, y, 187 + dx, y, 5, i % 4 == 0 ? paint.trim : paint.canvas);
      Line(109 + dx, y + 2, 187 + dx, y + 2, .85f, kRope);
    }
    for (int x : {115, 151, 182}) {
      Line(x, 38, x, 99, 1.5f, kRope);
    }
    Triangle({150, 29}, {180, 33}, {150, 39}, paint.trim);
    return;
  }
  if (type == 6) {
    Line(89, 105, 89, 54, 4, kRope);
    Line(89, 55, 140, 109, 1, kRope);
    Triangle({90, 55}, {128, 62}, {90, 71}, paint.trim);
    for (int i = 0; i < 3; ++i) {
      DrawCircle(120 + i * 19, 102, 13, kRope);
      DrawCircle(120 + i * 19, 102, 10, {169, 112, 62, 255});
      DrawCircleLines(120 + i * 19, 102, 7, kBrass);
    }
    for (int i = 0; i < 10; ++i) {
      Line(162 + i * 6, 84, 178 + i * 6, 108, 1, kRope);
      Line(162 + i * 6, 84, 146 + i * 6, 108, 1, kRope);
      DrawCircle(162 + i * 6, 84, 3, i % 2 ? kCanvas : paint.trim);
    }
  }
  for (int i = -int(half); i <= int(half); ++i) {
    const float u = i / half;
    const float rim = 108 - u * u * (type == 4 ? 30 : type == 6 ? 23 : 14);
    const float bottom = 135 - std::pow(u, 6) * (type == 4 ? 56 : 40);
    const float x = 149 + i;
    Line(x, rim, x, bottom, 1.5f,
         ColorBrightness(paint.timber,
                         .15f - .33f * u * u + .06f * std::sin(i * .51f)));
    for (int j = 1; j < 5; ++j) {
      const float y = rim + (bottom - rim) * j / 5;
      Line(x, y, x, y + 1, 1, {64, 37, 28, 185});
    }
    Line(x, rim, x, std::min(rim + 8, bottom), 1.5f, paint.trim);
    Line(x, rim - 1, x, rim + 1, 1.5f, kBrass);
    if (i % 11 == 0 && std::abs(u) < .92f) {
      DrawCircleV({x, rim + 4}, 1.4f, kCanvas);
    }
  }
  if (type == 4) {
    for (int i : {-1, 1}) {
      for (int n = 0; n < 5; ++n) {
        const float u = i * (.4f + .09f * n);
        DrawPoly({149 + u * half, 121 - u * u * 32}, 4, 5, 0, kCanvas);
        DrawPoly({149 + u * half, 121 - u * u * 32}, 4, 3, 0, paint.trim);
      }
    }
  }
  for (int sign : {-1, 1}) {
    if (type == 4 && sign < 0) {
      continue;
    }
    const float x = 149 + sign * (67 + 4 * std::sin(time * 2));
    DrawOar({149 + sign * 9.f, 70}, {x, 139}, 1.35f, paint.trim);
  }
}
}  // namespace
void DrawOar(Vector2 grip, Vector2 tip, float scale, Color trim) {
  const float dx = tip.x - grip.x, dy = tip.y - grip.y;
  const float length = std::hypot(dx, dy);
  if (length < .01f) {
    return;
  }
  // Use one projected long axis for the grip, loom and spoon. The blade
  // narrows slightly when viewed end-on.
  scale = std::min(scale, length / 22.f);
  auto point = [&](float t, float offset = 0.f) {
    return Vector2{grip.x + dx * t - dy / length * offset * scale,
                   grip.y + dy * t + dx / length * offset * scale};
  };
  constexpr Color kEdge{68, 37, 26, 255}, kAsh{206, 135, 66, 255},
      kSun{255, 218, 141, 255};
  DrawLineEx(grip, point(.73f), 3.7f * scale, kEdge);
  DrawLineEx(grip, point(.73f), 2.6f * scale, kAsh);
  DrawLineEx(point(.1f, -.65f), point(.68f, -.65f), .8f * scale, kSun);
  DrawLineEx(grip, point(.13f), 3.1f * scale, kRope);
  for (int i = 0; i < 4; ++i) {
    const float t = .03f * i;
    DrawLineEx(point(t, -1.5f), point(t + .015f, 1.5f), .75f * scale, kBrass);
  }
  struct Section {
    float t;
    float radius;
  };
  constexpr Section kBlade[] = {{.62f, 1.7f}, {.7f, 2.4f},  {.78f, 4.1f},
                                {.88f, 4.8f}, {.91f, 4.8f}, {.96f, 4.5f},
                                {.99f, 3.2f}, {1, 0}};
  for (int side : {-1, 1}) {
    for (size_t i = 1; i < std::size(kBlade); ++i) {
      const auto a = kBlade[i - 1], b = kBlade[i];
      const auto left = point(a.t, side * a.radius),
                 right = point(b.t, side * b.radius);
      Color wood =
          side < 0 ? Color{236, 165, 84, 255} : Color{156, 82, 40, 255};
      if (i == 4) {
        wood = kBrass;
      }
      if (i > 4) {
        wood = ColorBrightness(trim, side < 0 ? .21f : -.15f);
      }
      Triangle(point(a.t), left, right, wood);
      Triangle(point(a.t), right, point(b.t), wood);
      DrawLineEx(left, right, .85f * scale, kEdge);
    }
  }
  Triangle(point(.63f, -.8f), point(.63f, .6f), point(.93f), kSun);
  DrawLineEx(point(.6f), point(.64f), 3.7f * scale, trim);
  DrawLineEx(point(.64f, -1.6f), point(.64f, 1.6f), .85f * scale, kBrass);
}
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
    for (int i = 0; i < 18; ++i) {
      float x = (i * 89) % 308;
      DrawEllipse(x, 18 + (i * 37) % 57, 14 + i % 5 * 5, 2 + i % 4,
                  {255, 234, 189, 90});
    }
    for (int i = 0; i < 15; ++i) {
      float x = i * 23.f;
      float y = 66 + (i * 43) % 37;
      Triangle({x - 47, 120}, {x, y}, {x + 52, 120}, {106, 141, 147, 255});
      Triangle({x - 10, y + 12}, {x, y}, {x + 15, y + 13},
               {230, 219, 183, 210});
    }
    for (int i = 0; i < 10; ++i) {
      DrawEllipse(i * 33, 129, 42, 18 + (i * 11) % 34, {65, 116, 123, 255});
    }
    DrawRectangleGradientV(0, 128, 298, 34, {61, 141, 148, 255}, kNavy);
    for (int i = 0; i < 11; ++i) {
      const float x = 246 + std::sin(i * 4 + time) * 14;
      Line(x - 15, 129 + i * 3, x + 15, 129 + i * 3, 2, {255, 213, 132, 140});
    }
    DrawEllipse(149, 136, 113, 7, {17, 46, 54, 145});
  }
  rlPushMatrix();
  rlTranslatef(0, std::sin(time * 1.7f) * 1.5f, 0);
  if (sub) {
    for (int i = 0; i < 8; ++i) {
      const float x = i * 47.f;
      Triangle({x, 0}, {x + 19, 0}, {x - 55, 162}, {157, 239, 214, 21});
    }
    for (int i = 0; i < 24; ++i) {
      const float x = i * 14.f;
      const float y = 145 + std::sin(i * .7f) * 9;
      Triangle({x - 21, 162}, {x, y}, {x + 24, 162}, {18, 54, 70, 230});
    }
    DrawSubmarine({149, 101}, {1, 0}, {0, .2f}, 2.12f, time * 4, false);
  } else if (type == 2 || type >= 7) {
    SailingShip(type, time);
  } else {
    SmallCraft(type, time);
  }
  rlPopMatrix();
  for (int i = 0; !sub && i < 42; ++i) {
    const float x = (i * 107) % 300 + std::sin(time + i) * 4;
    const float y = 130 + (i * 13) % 31;
    Line(x, y, x + 15, y, 1.5f, {202, 236, 215, 128});
  }
  rlPopMatrix();
  EndScissorMode();
}
}  // namespace frontier
