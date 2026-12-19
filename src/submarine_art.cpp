#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <iterator>

#include "fleet_art.hpp"
#include "rlgl.h"

namespace frontier {
namespace {
constexpr Color kDeep{19, 44, 55, 255};
constexpr Color kEnamel{52, 106, 108, 255};
constexpr Color kBronze{184, 102, 49, 255};
constexpr Color kGold{243, 178, 80, 255};
constexpr Color kGlass{21, 144, 167, 255};
constexpr Color kGlint{180, 246, 233, 255};
constexpr Color kLamp{255, 225, 137, 255};
constexpr int kSides = 32;

// Coordinates in the boat frame: bow, starboard, up. The profile and the
// world use the same sections with different projections; the mesh is visual.
struct Section {
  float x;
  float radius;
  float height;
  float lift;
  Color material;
};
struct Vertex {
  Vector2 screen;
  float depth;
};
class Boat {
 public:
  Boat(Vector2 origin, Vec forward, Vec side, float scale)
      : origin_(origin), forward_(forward), side_(side), scale_(scale) {
  }
  Vertex At(float x, float y, float z) const {
    const auto offset = forward_ * x + side_ * y;
    return {
        {origin_.x + offset.x * scale_, origin_.y + (offset.y - z) * scale_},
        -side_.x * x + forward_.x * y +
            (forward_.x * side_.y - side_.x * forward_.y) * z};
  }
  void Add(Vertex a, Vertex b, Vertex c, Color color) {
    const float area = (b.screen.x - a.screen.x) * (c.screen.y - a.screen.y) -
                       (c.screen.x - a.screen.x) * (b.screen.y - a.screen.y);
    if (std::abs(area) < .0001f) {
      return;
    }
    if (area > 0) {
      std::swap(a, b);
    }
    rlColor4ub(color.r, color.g, color.b, color.a);
    // Keep the entire hull inside raylib's orthographic [-1, 0] slab.
    for (const auto& v : {a, b, c}) {
      rlVertex3f(v.screen.x, v.screen.y, -.5f + v.depth / 256.f);
    }
  }
  void Quad(Vertex a, Vertex b, Vertex c, Vertex d, Color color) {
    Add(a, b, c, color);
    Add(a, c, d, color);
  }
  void Shell(std::initializer_list<Section> sections, float offset = 0) {
    std::array<Vertex, kSides> previous{};
    bool first = true;
    for (const auto& section : sections) {
      std::array<Vertex, kSides> ring;
      for (int i = 0; i < kSides; ++i) {
        const float angle = i * (2 * PI / kSides);
        ring[i] = At(section.x, offset + section.radius * std::cos(angle),
                     section.lift + section.height * std::sin(angle));
      }
      if (!first) {
        for (int i = 0; i < kSides; ++i) {
          const int next = (i + 1) % kSides;
          const float up = std::sin((i + .5f) * (2 * PI / kSides));
          const auto base = section.material;
          Color color = ColorBrightness(base, -.14f + .37f * up);
          if (ColorToInt(base) == ColorToInt(kGlass)) {
            color = ColorBrightness(base, -.26f + .51f * up);
            if (i % 8 == 4) {
              color = kBronze;
            } else if (i == 2 || i == 13) {
              color = kGlint;
            }
          } else if (ColorToInt(base) == ColorToInt(kEnamel)) {
            if (i == 1 || i == 14) {
              color = kGold;
            }
            if (i == 0 || i == 15 || i == 6 || i == 9) {
              color = kDeep;
            }
            if (i == 4 || i == 11) {
              color = {113, 169, 157, 255};
            }
          }
          Quad(previous[i], ring[i], ring[next], previous[next], color);
        }
      }
      previous = ring;
      first = false;
    }
  }

 private:
  Vector2 origin_;
  Vec forward_, side_;
  float scale_;
};

void PressureHull(Boat& boat) {
  // The aft cone narrows into the shaft. Each collar and the forward
  // observation bell share actual edges with the pressure hull.
  boat.Shell({{-60, 0, 0, 0, kDeep},      {-59, 3, 3, 0, kBronze},
              {-53, 3, 3, 0, kGold},      {-51, 5, 5, 0, kDeep},
              {-48, 6, 6, 0, kBronze},    {-42, 8, 7, 0, kEnamel},
              {-36, 11, 9, 0, kEnamel},   {-31, 14, 11, 0, kEnamel},
              {-30, 15, 12, 0, kGold},    {-28, 15, 12, 0, kBronze},
              {-27, 15, 12, 0, kDeep},    {-21, 17, 14, 0, kEnamel},
              {-14, 18, 15, 0, kEnamel},  {-7, 19, 16, 0, kEnamel},
              {0, 19, 16, 0, kEnamel},    {7, 19, 16, 0, kEnamel},
              {14, 19, 16, 0, kEnamel},   {21, 19, 16, 0, kEnamel},
              {27, 19, 16, 0, kEnamel},   {28, 20, 17, 0, kDeep},
              {30, 20, 17, 0, kGold},     {32, 20, 17, 0, kBronze},
              {33, 19, 16, 0, kDeep},     {38, 18, 15, 0, kEnamel},
              {41, 17, 14, 0, kEnamel},   {42, 17, 14, 0, kGold},
              {44, 16, 13, 0, kBronze},   {45, 15, 12, 0, kDeep},
              {49, 14, 11.5f, 0, kGlass}, {53, 12, 10, 0, kGlass},
              {56, 9, 7.5f, 0, kGlass},   {58, 6, 5, 0, kGlass},
              {59, 4, 3.5f, 0, kGold},    {60, 3, 2.5f, 0, kDeep},
              {61, 0, 0, 0, kLamp}});
  for (float sign : {-1.f, 1.f}) {
    // Long saddle tanks sit below the main strake.
    boat.Shell({{-32, 0, 0, -5, kDeep},
                {-25, 3, 3, -5, kBronze},
                {-20, 4, 4, -5, kGold},
                {-18, 4, 4, -5, kDeep},
                {-10, 4, 4, -5, kBronze},
                {-2, 4, 4, -5, kBronze},
                {6, 4, 4, -5, kBronze},
                {14, 4, 4, -5, kBronze},
                {20, 4, 4, -5, kBronze},
                {22, 4, 4, -5, kGold},
                {26, 3, 3, -5, kDeep},
                {30, 0, 0, -5, kBronze}},
               sign * 16);
    const auto root = boat.At(29, sign * 16, -2);
    const auto tip = boat.At(14, sign * 30, -4);
    boat.Quad(boat.At(27, sign * 16, -2), boat.At(12, sign * 30, -4),
              boat.At(7, sign * 29, -4), boat.At(12, sign * 16, -2), kDeep);
    boat.Quad(root, tip, boat.At(12, sign * 30, -4), boat.At(27, sign * 16, -2),
              kGold);
  }
}
void Stern(Boat& boat, float rotor) {
  for (float sign : {-1.f, 1.f}) {
    auto fin = [&](float x, float offset) {
      return boat.At(x, 0, sign * offset);
    };
    boat.Quad(fin(-48, 3), fin(-51, 15), fin(-45, 14), fin(-32, 5), kEnamel);
    boat.Quad(fin(-54, 17), fin(-47, 16), fin(-45, 14), fin(-51, 15), kGold);
    boat.Add(fin(-54, 17), fin(-51, 15), fin(-54, 15), kGold);
    boat.Quad(fin(-52, 2), fin(-54, 15), fin(-51, 15), fin(-48, 3), kDeep);
    boat.Quad(boat.At(-49, sign * 4, 0), boat.At(-52, sign * 19, 0),
              boat.At(-44, sign * 17, 0), boat.At(-35, sign * 6, 0), kBronze);
  }
  for (int i = 0; i < 4; ++i) {
    const float angle = rotor + i * PI * .5f;
    auto blade = [&](float x, float radius, float twist) {
      return boat.At(x, radius * std::cos(angle + twist),
                     radius * std::sin(angle + twist));
    };
    boat.Quad(blade(-59, 1, 0), blade(-62, 9, .17f), blade(-59, 13, .4f),
              blade(-56, 10, .6f), kGold);
    boat.Add(blade(-59, 1, 0), blade(-56, 10, .6f), blade(-56, 2, 0), kBronze);
  }
}
void Bridge(Boat& boat, bool submerged) {
  boat.Shell({{-25, 0, 0, 10, kDeep},
              {-15, 6, 4, 13, kDeep},
              {-8, 8, 7, 15, kEnamel},
              {0, 9, 8, 16, kEnamel},
              {9, 9, 8, 16, kEnamel},
              {14, 7, 6, 16, kEnamel},
              {21, 0, 0, 14, kDeep}});
  // Stepped coaming, glazed wheelhouse and recessed hatch.
  struct Level {
    float z, x, length, width;
    Color color;
  };
  const Level levels[] = {
      {15, 1, 16, 8, kDeep}, {20, 1, 13, 7, kEnamel}, {21, 2, 12, 7, kGold},
      {22, 2, 11, 6, kDeep}, {26, 3, 10, 6, kGlass},  {27, 3, 11, 7, kBronze},
      {28, 3, 11, 7, kGold}, {28.5f, 3, 9, 5, kDeep}, {29, 3, 0, 0, kEnamel}};
  auto point = [&](const Level& l, int i) {
    return boat.At(l.x + l.length * std::cos(i * PI / 10),
                   l.width * std::sin(i * PI / 10), l.z);
  };
  for (size_t row = 1; row < std::size(levels); ++row) {
    const auto& a = levels[row - 1];
    const auto& b = levels[row];
    for (int i = 0; i < 20; ++i) {
      Color tint = ColorBrightness(b.color, .18f * std::cos(i * PI / 10));
      if (row == 4) {
        tint = i % 3 == 0 ? kDeep : kGlint;
      }
      boat.Quad(point(a, i), point(b, i), point(b, i + 1), point(a, i + 1),
                tint);
    }
  }
  if (!submerged) {
    for (int i = 0; i < 8; ++i) {
      auto tube = [&](int n, float z) {
        return boat.At(-2 + 1.5f * std::cos(n * PI / 4),
                       1.5f * std::sin(n * PI / 4), z);
      };
      boat.Quad(tube(i, 28), tube(i + 1, 28), tube(i + 1, 39), tube(i, 39),
                i % 4 < 2 ? kBronze : kGold);
    }
    boat.Shell({{-4, 0, 0, 39, kDeep},
                {-3, 2, 2, 39, kBronze},
                {3, 2, 2, 39, kEnamel},
                {5, 2, 2, 39, kGold},
                {5.5f, 1, 1, 39, kDeep},
                {6, 0, 0, 39, kGlint}});
  }
}
}  // namespace
void DrawSubmarine(Vector2 center, Vec forward, Vec side, float scale,
                   float rotor, bool submerged) {
  Boat boat(center, forward, side, scale);
  // Intersecting tanks and fins need per-pixel depth. Flush on both sides
  // so ordinary map sprites retain their painter's order.
  rlDrawRenderBatchActive();
  rlEnableDepthTest();
  rlBegin(RL_TRIANGLES);
  PressureHull(boat);
  Stern(boat, rotor);
  Bridge(boat, submerged);
  rlEnd();
  rlDrawRenderBatchActive();
  rlDisableDepthTest();
}
}  // namespace frontier
