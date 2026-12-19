#include "mine_art.hpp"

#include <array>
#include <cmath>

#include "conditions.hpp"
#include "exchange.hpp"
#include "nation.hpp"

namespace frontier {
namespace {
constexpr Color kEdge{31, 29, 30, 255}, kBeam{133, 73, 40, 255},
    kSun{231, 169, 88, 255};
constexpr std::array<Color, 4> kVein{{{186, 197, 208, 255},
                                      {255, 132, 62, 255},
                                      {103, 241, 233, 255},
                                      {112, 112, 108, 255}}};
constexpr int kSize = 88;
// Each column is a construction stage. The last row hides unassayed ore.
void Paint(Image& image, int stage, int ore) {
  const int ox = stage * kSize, oy = ore * kSize;
  auto line = [&](int x, int y, int u, int v, Color color) {
    ImageDrawLine(&image, ox + x, oy + y, ox + u, oy + v, color);
  };
  auto post = [&](int x, int y, int u, int v) {
    for (int i = -2; i <= 2; ++i) {
      line(x + i, y, u + i, v,
           std::abs(i) == 2 ? kEdge
           : i == -1        ? kSun
                            : kBeam);
    }
  };
  auto beam = [&](int x, int y, int width) {
    for (int i = 0; i < 5; ++i) {
      line(x, y + i, x + width, y + i,
           i == 0 || i == 4 ? kEdge
           : i == 1         ? kSun
                            : kBeam);
    }
  };
  for (int y = -13; y <= 13; ++y) {
    int w = 40 - std::abs(y) * 2;
    line(44 - w, 68 + y, 44 + w, 68 + y, {69, 53, 41, 219});
  }
  auto rock = [&](int x, int y, int size, int seed) {
    for (int j = 0; j < size; ++j) {
      int w = size / 3 + (j < size * 3 / 4 ? j : size - j * 2 / 3);
      int a = x - w, b = x + w;
      line(a, y + j, b, y + j, kEdge);
      line(a + 1, y + j, b - 1, y + j, {62, 62, 66, 255});
      line(a + 1, y + j, x + j / 3, y + j, {103, 104, 101, 255});
      if (j < size / 3) {
        line(a + 1, y + j, b - 2, y + j, {155, 149, 134, 255});
      }
      const auto n = Hash(seed * 100 + j);
      if (n % 4 == 0) {
        line(a + 2, y + j, a + 3, y + j, {188, 174, 144, 255});
      }
      if (size >= 7 && j > size / 4 && j < size - 1) {
        int ridge = x + static_cast<int>(n % 3) - j / 3;
        line(ridge, y + j, ridge + 2, y + j, kVein[ore]);
      }
    }
  };
  rock(42, 34, 24, 1);
  rock(25, 46, 19, 2);
  rock(60, 43, 21, 3);
  rock(16, 57, 12, 4);
  rock(69, 54, 13, 5);
  if (stage == 0) {
    post(18, 33, 18, 60);
    for (int i = 0; i < 10; ++i) {
      line(20, 33 + i, 35 - i, 33 + i, {211, 67, 37, 255});
    }
    line(10, 48, 25, 48, kEdge);
    line(11, 47, 24, 47, kSun);
    return;
  }
  ImageDrawRectangle(&image, ox + 29, oy + 48, 25, 20, {19, 20, 24, 255});
  for (int j = 0; j < 7; ++j) {
    line(32 + j, 68 + j * 2, 53 + j, 68 + j * 2, {149, 98, 60, 255});
  }
  for (int x : {35, 49}) {
    line(x, 63, x + 9, 81, kEdge);
    line(x + 1, 63, x + 10, 81, {170, 172, 168, 255});
  }
  post(28, 46, 26, 69);
  post(55, 46, 57, 69);
  beam(23, 43, 37);
  post(28, 56, 36, 47);
  post(55, 56, 47, 47);
  if (stage == 2) {
    post(29, 12, 20, 57);
    post(54, 12, 63, 57);
    post(27, 20, 59, 42);
    post(56, 20, 24, 42);
    beam(20, 16, 43);
    beam(16, 39, 50);
    for (int i = 0; i < 10; ++i) {
      line(32 - i * 2, 5 + i, 52 + i, 5 + i,
           i % 3 ? Color{134, 56, 36, 255} : Color{203, 97, 52, 255});
    }
    line(40, 20, 40, 44, kEdge);
    ImageDrawCircle(&image, ox + 41, oy + 19, 7, kEdge);
    ImageDrawCircleLines(&image, ox + 41, oy + 19, 5, kSun);
    line(45, 17, 75, 60, kEdge);
    beam(65, 59, 14);
  }
  for (int i = 0; i < 15; ++i) {
    rock(9 + i * 7 % 19, 65 + i % 6, 3 + i % 4, i);
  }
  if (stage == 3) {
    post(19, 54, 53, 69);
    post(28, 68, 65, 48);
    for (int i = 0; i < 26; ++i) {
      const int x = 13 + i * 19 % 59;
      const int y = 43 + i % 6;
      line(x, y, x - 2, y + 5 + i % 13, {58, 85, 42, 255});
      line(x + 1, y, x, y + 4 + i % 6, {134, 158, 73, 255});
    }
  } else {
    ImageDrawRectangle(&image, ox + 29, oy + 53, 4, 6, kEdge);
    ImageDrawRectangle(&image, ox + 30, oy + 54, 2, 4, {255, 213, 94, 255});
  }
}
}  // namespace
Texture2D MineAtlas() {
  auto image = GenImageColor(4 * kSize, 4 * kSize, BLANK);
  for (int stage = 0; stage < 4; ++stage) {
    for (int ore = 0; ore < 4; ++ore) {
      Paint(image, stage, ore);
    }
  }
  auto atlas = LoadTextureFromImage(image);
  UnloadImage(image);
  SetTextureFilter(atlas, TEXTURE_FILTER_POINT);
  return atlas;
}
void DrawOreCart(Vec p, int good) {
  if (good >= 6) {
    for (int i = 0; i < 6; ++i) {
      DrawCircle(p.x + i * 4 - 10, p.y - 13 - i % 3 * 2, 3, kVein[good - 6]);
      DrawCircle(p.x + i * 4 - 11, p.y - 14 - i % 3 * 2, 1, kSun);
    }
  }
  DrawRectangle(p.x - 13, p.y - 13, 26, 10, kEdge);
  DrawRectangle(p.x - 11, p.y - 11, 22, 6, {88, 83, 79, 255});
  DrawRectangle(p.x - 12, p.y - 12, 24, 2, kSun);
  for (int x : {-8, 8}) {
    DrawRectangle(p.x + x - 1, p.y - 10, 2, 6, kEdge);
    DrawCircle(p.x + x, p.y - 3, 4, kEdge);
    DrawCircle(p.x + x, p.y - 3, 2, kSun);
  }
}
bool DrawMiningTool(Vec p, const Save& s, int npc) {
  if (!s.turn_steps) {
    return false;
  }
  for (int city = 0; city < static_cast<int>(s.exchange.accounts.size());
       ++city) {
    const auto& d = s.exchange.accounts[city].deposit;
    if (d.worker != npc || d.scrap || d.steps < 2) {
      continue;
    }
    const auto& site = d.sites[d.target - 6];
    const Vec delta = Project({site.x, site.y}) - p;
    if (Length(Unproject(delta)) > 70) {
      return false;
    }
    if (Interrupted(s, city, Hazard::kFlood) ||
        Interrupted(s, city, Hazard::kBreakdown)) {
      return false;
    }
    const float sign = delta.x > 0 ? 1.f : -1.f;
    const float angle = static_cast<float>(std::sin(s.game_time * 8)) - .35f;
    const Vector2 hand{p.x + sign * 8, p.y - 19};
    const Vector2 tip{hand.x + sign * 21 * std::cos(angle),
                      hand.y + 21 * std::sin(angle)};
    DrawLineEx(hand, tip, 4, kEdge);
    DrawLineEx(hand, tip, 2, kSun);
    const float dx = sign * 9 * std::sin(angle), dy = 9 * std::cos(angle);
    DrawLineEx({tip.x - dx, tip.y + dy}, {tip.x + dx, tip.y - dy}, 4, kEdge);
    DrawLineEx({tip.x - dx, tip.y + dy}, {tip.x + dx, tip.y - dy}, 2,
               {204, 215, 217, 255});
    return true;
  }
  return false;
}
void DrawMine(Texture2D atlas, Vec p, const Save& s, int claim) {
  const int city = claim / 3, index = claim % 3;
  const auto& d = s.exchange.accounts[city].deposit;
  const auto& site = d.sites[index];
  const int stage = Disused(s, site) ? 3
                    : !site.built    ? 0
                    : d.shaft[index] ? 2
                                     : 1;
  const int left =
      PrimaryOre(s, city) == index + 6 ? d.remaining : d.secondary[index];
  DrawTextureRec(atlas, {stage * 88.f, (left < 0 ? 3 : index) * 88.f, 88, 88},
                 {p.x - 44, p.y - 65}, WHITE);
  if (stage == 3) {
    return;
  }
  bool working = false;
  if (d.target == index + 6 && !d.scrap && d.steps > 1 && s.turn_steps &&
      !Interrupted(s, city, Hazard::kFlood) &&
      !Interrupted(s, city, Hazard::kBreakdown)) {
    const auto& workers = OwnsCity(s, city) ? s.citizens : s.local_artisans;
    for (const auto& worker : workers) {
      if (worker.npc == d.worker && MineTravel(s, worker) &&
          Length(worker.position - Vec{site.x, site.y}) <= 68) {
        working = true;
      }
    }
  }
  const float t = working ? static_cast<float>(std::fmod(s.game_time, 12.)) : 0;
  if (stage == 2) {
    const float h = p.y - 39 + 13 * (1 + std::sin(t * 3.141593f));
    DrawLine(p.x - 3, p.y - 46, p.x - 3, h, kEdge);
    DrawRectangle(p.x - 8, h, 11, 8, kEdge);
    DrawRectangle(p.x - 7, h + 1, 9, 4, kSun);
    DrawLine(p.x - 3, p.y - 46, p.x - 3 + 5 * std::cos(t * 6.283185f),
             p.y - 46 + 5 * std::sin(t * 6.283185f), kSun);
  }
  if (stage && !(d.target == index + 6 && d.load)) {
    DrawOreCart(p + Vec{24, 13}, working ? index + 6 : -1);
  }
  if (working) {
    for (int i = 0; i < 7; ++i) {
      const float f = std::fmod(t + i * .17f, 1.f);
      DrawCircle(p.x - 10 + i * 3 + f * 10, p.y - 25 * f, 2 + f * 5,
                 Fade({221, 192, 145, 255}, .58f * (1 - f)));
    }
  }
}
}  // namespace frontier
