#include "terrain_art.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

#include "rlgl.h"

namespace frontier {
namespace {
// Periodic value noise. The surface repeats in world space, not per diamond.
float Grain(int x, int y, int period, int seed) {
  const int cell = 512 / period;
  auto smooth = [&](int value) {
    const float t = static_cast<float>(value % cell) / cell;
    return t * t * (3 - 2 * t);
  };
  auto sample = [&](int dx, int dy) {
    return static_cast<float>(ObjectId((x / cell + dx) % period,
                                       (y / cell + dy) % period, seed) %
                              256) /
               255 -
           .5f;
  };
  const float u = smooth(x);
  return std::lerp(std::lerp(sample(0, 0), sample(1, 0), u),
                   std::lerp(sample(0, 1), sample(1, 1), u), smooth(y));
}
unsigned char Channel(int value) {
  return static_cast<unsigned char>(std::clamp(value, 0, 255));
}
Color Shade(Color color, int delta) {
  return {Channel(color.r + delta), Channel(color.g + delta),
          Channel(color.b + delta), color.a};
}

// Coordinates are local to one 128x160 atlas cell. Clip each brush mark so
// even the widest crown cannot bleed into a neighboring sprite.
struct Brush {
  Image& image;
  int left;
  int top;
  uint64_t seed;
  int Pick(int range) {
    seed = Hash(seed);
    return static_cast<int>(seed % range);
  }
  void Stroke(int x, int y, int end_x, int end_y, Color color) const {
    ImageDrawLine(&image, left + std::clamp(x, 0, 127),
                  top + std::clamp(y, 0, 159), left + std::clamp(end_x, 0, 127),
                  top + std::clamp(end_y, 0, 159), color);
  }
  void Oval(int x, int y, int rx, int ry, Color color) const {
    for (int row = -ry; row <= ry; ++row) {
      const int span =
          static_cast<int>(rx * std::sqrt(1.f - float(row * row) / (ry * ry)));
      Stroke(x - span, y + row, x + span, y + row, color);
    }
  }
};
}  // namespace

int BuildingStyle(const Building& building, uint64_t key) {
  if (building.hall) {
    return kTownHall;
  }
  if (!building.facility.empty()) {
    constexpr std::array<std::string_view, static_cast<int>(Workshop::kCount)>
        kFacilities = {"workbench", "forge",   "tailor",    "school",
                       "shipyard",  "alchemy", "infirmary", "hospital"};
    for (size_t i = 0; i < kFacilities.size(); ++i) {
      if (building.facility == kFacilities[i]) {
        return kFirstWorkshop + static_cast<int>(i);
      }
    }
  }
  return static_cast<int>(key % kHouseStyles);
}
int ChimneyHeight(int style) {
  constexpr std::array<int, 4> kHeight = {106, 124, 97, 87};
  return kHeight[style % 4];
}
void PaintBuilding(Image& atlas, int x, int y, int style, bool snow) {
  Brush brush{atlas, x, y, ObjectId(style, 0, 914)};
  const bool hall = style == kTownHall;
  const int shape = style % 4;
  const bool tall = shape == 1 || hall;
  constexpr Color kTimber{78, 49, 39, 255};
  constexpr Color kOak{139, 84, 48, 255};
  constexpr Color kGold{246, 193, 90, 255};
  constexpr Color kGlass{255, 218, 122, 255};
  constexpr std::array<Color, 6> kRoofs = {{{188, 77, 43, 255},
                                            {47, 115, 119, 255},
                                            {183, 132, 59, 255},
                                            {84, 101, 132, 255},
                                            {136, 58, 51, 255},
                                            {74, 123, 95, 255}}};
  const Color roof = hall ? Color{166, 52, 40, 255} : kRoofs[style % 6];
  const Color plaster = hall         ? Color{243, 213, 154, 255}
                        : shape == 2 ? Color{187, 133, 75, 255}
                                     : Color{232, 194, 139, 255};
  // Both visible facades start at the near corner. Distances along each
  // wall include the isometric rise, so frames, bricks and braces line up.
  const int level = tall ? 62 : shape == 3 ? 37 : 44;
  const int left = shape == 2 ? 53 : 46, right = shape == 2 ? 36 : 48;
  constexpr int kFloor = 146;
  auto line = [&](int a, int b, int c, int d, Color color, int weight = 1) {
    for (int i = 0; i < weight; ++i) {
      brush.Stroke(a, b + i, c, d + i, color);
    }
  };
  auto block = [&](int a, int b, int width, int height, Color color) {
    line(a, b, a + width - 1, b, color, height);
  };
  brush.Oval(67, 129, 60, 25, {22, 38, 41, 47});
  brush.Oval(68, 125, 59, 22, {27, 39, 33, 83});
  brush.Oval(66, 126, 53, 18, {29, 31, 26, 91});
  for (int s : {-1, 1}) {
    const int length = s < 0 ? left : right;
    const int shade = s < 0 ? 0 : -41;
    auto wall = [&](int u, int z, int w, int h, Color color) {
      for (int i = u; i < u + w; ++i) {
        const int base = kFloor - i / 2 - z;
        line(64 + i * s, base, 64 + i * s, base - h + 1, color);
      }
    };
    wall(0, 0, length, level, Shade(plaster, shade));
    for (int z = 10; z < level; ++z) {
      const int u = brush.Pick(length - 6);
      wall(u, z, 3 + brush.Pick(4), 1,
           Shade(plaster, shade + brush.Pick(33) - 18));
    }
    for (int z = 0; z < 6; ++z) {
      wall(0, level - 1 - z, length, 1, Shade(plaster, shade - 55 + z * 8));
    }
    for (int i = 0; i < length; ++i) {
      for (int j = 0; j < 2; ++j) {
        const int seam = (i + j * 6) % 12;
        wall(
            i, j * 4, 1, 4,
            Shade({152, 147, 127, 255}, shade + (seam ? brush.Pick(14) : -43)));
      }
    }
    for (int z = 8; z < level; z += 26) {
      wall(0, z, length, 4, kTimber);
      wall(0, z + 3, length, 1, kOak);
      for (int u : {0, length / 2, length - 4}) {
        wall(u, z, 4, level - z, kTimber);
        wall(u + 1, z, 1, level - z, kOak);
      }
      for (int bay = 0; bay < 2; ++bay) {
        const int u = bay * length / 2 + 6;
        if (s == 1 && bay == 0 && z == 8) {
          wall(5, 1, 17, 31, kTimber);
          wall(7, 2, 13, 26, kOak);
          for (int i : {9, 13, 17}) {
            wall(i, 3, 1, 24, {99, 57, 38, 255});
          }
          wall(9, 21, 9, 5, kGlass);
          wall(15, 10, 3, 2, kGold);
          wall(3, 0, 21, 4, {172, 153, 119, 255});
          continue;
        }
        const int width = length / 2 - 8;
        wall(u, z + 6, width, 17, kTimber);
        wall(u + 2, z + 8, width - 4, 13, {54, 74, 79, 255});
        wall(u + 3, z + 9, width - 6, 11,
             (style + bay + s + z) % 3 ? kGlass : Color{122, 183, 186, 255});
        wall(u + width / 2, z + 8, 2, 13, kTimber);
        wall(u, z + 14, width, 2, kTimber);
        wall(u - 2, z + 5, width + 4, 3, kOak);
        if (!snow && s < 0 && z == 8) {
          for (int i = 0; i < width; ++i) {
            const int py = kFloor - (u + i) / 2 - z - 8;
            brush.Oval(64 - u - i, py, 2, 2, {56, 111, 59, 255});
            if (i % 4 == 0) {
              brush.Oval(64 - u - i, py - 2, 2, 2,
                         bay ? kGold : Color{231, 86, 71, 255});
            }
          }
        }
      }
    }
    wall(0, level - 4, length, 5, kTimber);
  }
  // A gable faces the street; individual courses run along the ridge.
  const int eave = kFloor - level;
  const int pitch = shape == 3 ? 22 : shape == 2 ? 28 : 34;
  const int peak = eave - right / 4 - pitch;
  for (int i = 0; i <= right; ++i) {
    const int rise = pitch * std::min(i, right - i) * 2 / right;
    line(64 + i, eave - i / 2 - rise, 64 + i, eave - i / 2,
         Shade(plaster, i % 7 ? -25 : -53));
  }
  line(64 + right / 2, peak, 64 + right / 2, eave - right / 4, kTimber);
  const int ridge = 64 + right / 2;
  brush.Oval(ridge, eave - right / 4 - 10, 7, 7, kTimber);
  brush.Oval(ridge, eave - right / 4 - 10, 4, 4, kGlass);
  for (int row = 0; row < 8; ++row) {
    const int offset = (8 - row) * (right / 2 + 5) / 8;
    const int px = ridge - offset,
              py = peak + (8 - row) * (pitch + right / 4 + 5) / 8;
    for (int i = -4; i < left + 6; ++i) {
      const int seam = (i + row * 5 + 10) % 10;
      const int course = (i + row * 5 + 10) / 10;
      const int variation =
          static_cast<int>(ObjectId(course, row, style) % 32) - 14;
      Color tile = Shade(roof, variation + row * 3 +
                                   (seam == 0   ? -45
                                    : seam == 1 ? 30
                                                : brush.Pick(10)));
      if (snow && (row > 0 || brush.Pick(5))) {
        tile = Shade({213, 231, 236, 255}, brush.Pick(19));
      }
      line(px - i, py - i / 2, px - i + 4, py - i / 2 - 7, tile, 2);
    }
    line(px + 4, py + 2, px - left - 5, py - (left + 5) / 2,
         snow ? Color{164, 192, 209, 255} : Shade(roof, -37));
    for (int shingle = 4 + (row % 2) * 5; shingle < left; shingle += 10) {
      line(px - shingle, py - shingle / 2, px - shingle - 5,
           py - shingle / 2 - 2, snow ? WHITE : Shade(roof, 44 + row * 2));
    }
  }
  line(ridge - left - 6, peak - (left + 6) / 2, ridge + 5, peak + 2,
       snow ? WHITE : Shade(roof, 45), 4);
  line(59 - left - 5, eave - (left + 5) / 2 + 5, 64, eave + 6, kTimber, 4);
  line(61, eave + 5, ridge + 4, peak, kTimber, 4);
  line(ridge + 4, peak, 69 + right, eave - right / 2 + 3, kTimber, 4);
  line(61, eave + 4, ridge + 4, peak - 1, snow ? WHITE : Shade(roof, 48), 2);
  line(ridge + 4, peak - 1, 69 + right, eave - right / 2 + 2,
       snow ? WHITE : roof, 2);
  if (hall) {
    block(37, 23, 29, 39, kTimber);
    block(39, 23, 16, 36, plaster);
    block(56, 23, 9, 35, Shade(plaster, -55));
    for (int i = 0; i < 24; ++i) {
      line(51 - i, 4 + i, 51 + i, 4 + i,
           snow ? WHITE : Shade(roof, i % 4 == 0 ? -55 : 0));
    }
    brush.Oval(48, 40, 10, 10, kTimber);
    brush.Oval(48, 40, 8, 8, kGold);
    line(48, 40, 48, 34, kTimber, 2);
    line(48, 40, 53, 42, kTimber, 2);
    line(73, 5, 73, 41, kTimber);
    for (int i = 0; i < 24; ++i) {
      line(74 + i, 6 + i / 5, 74 + i, 18 - i / 4, roof);
    }
    brush.Oval(80, 12, 3, 3, kGold);
  } else {
    const int top = 144 - ChimneyHeight(style);
    block(29, top, 12, 30, kTimber);
    for (int row = 0; row < 7; ++row) {
      block(30, top + row * 4, 7, 3, {169, 94, 63, 255});
      block(38, top + row * 4, 2, 3, {118, 74, 59, 255});
    }
    block(27, top - 3, 16, 5, snow ? WHITE : Color{197, 158, 111, 255});
    if (shape == 0 || shape == 1) {
      const int sill = eave - 14;
      block(46, sill - 16, 16, 17, kTimber);
      block(48, sill - 14, 12, 12, plaster);
      block(50, sill - 13, 8, 10, kGlass);
      block(53, sill - 14, 2, 12, kTimber);
      for (int i = 0; i < 12; ++i) {
        line(54 - i, sill - 27 + i, 54 + i, sill - 27 + i,
             snow ? WHITE : Shade(roof, -48));
      }
      block(43, sill - 16, 23, 2, kTimber);
    }
    if (shape == 3 || shape == 1) {
      for (int i = 0; i < 26; ++i) {
        const Color cloth = i % 10 < 5 ? roof : Color{250, 221, 158, 255};
        line(65 + i, 111 - i / 2, 79 + i, 119 - i / 2, cloth, 4);
        line(79 + i, 119 - i / 2, 79 + i, 124 - i / 2, Shade(cloth, -31));
      }
    }
  }
  if (style >= kFirstWorkshop) {
    // Workshop signs hang outside the door; they add no collision volume.
    const auto kind = static_cast<Workshop>(style - kFirstWorkshop);
    constexpr Color kIvory{255, 236, 181, 255};
    const Color field =
        (kind == Workshop::kInfirmary || kind == Workshop::kHospital)
            ? Color{173, 56, 48, 255}
            : Color{32, 83, 86, 255};
    block(98, 81, 21, 4, kTimber);
    block(115, 84, 2, 9, kTimber);
    brush.Oval(116, 100, 11, 11, kTimber);
    brush.Oval(116, 100, 10, 10, kGold);
    brush.Oval(116, 100, 9, 9, field);
    switch (kind) {
      case Workshop::kBench:
        line(112, 105, 119, 95, kIvory, 2);
        line(116, 94, 122, 98, kIvory, 3);
        break;
      case Workshop::kForge:
        block(109, 96, 14, 3, kIvory);
        block(114, 98, 6, 6, kIvory);
        block(111, 104, 10, 2, kIvory);
        break;
      case Workshop::kTailor:
        line(111, 95, 120, 105, kIvory, 2);
        line(121, 95, 112, 105, kIvory, 2);
        brush.Oval(112, 104, 2, 2, kGold);
        brush.Oval(120, 104, 2, 2, kGold);
        break;
      case Workshop::kSchool:
        block(110, 96, 5, 9, kIvory);
        block(117, 96, 5, 9, kIvory);
        break;
      case Workshop::kShipyard:
        block(115, 94, 3, 12, kIvory);
        line(110, 100, 116, 105, kIvory, 2);
        line(122, 100, 116, 105, kIvory, 2);
        block(112, 96, 9, 2, kIvory);
        break;
      case Workshop::kAlchemy:
        block(114, 94, 5, 6, kIvory);
        brush.Oval(116, 102, 5, 4, kIvory);
        brush.Oval(116, 103, 3, 2, {104, 178, 99, 255});
        break;
      case Workshop::kInfirmary:
      case Workshop::kHospital:
        block(114, 94, 5, 13, kIvory);
        block(110, 98, 13, 5, kIvory);
        break;
      case Workshop::kCount:
        break;
    }
  }
  for (int i = 0; i < 8; ++i) {
    const int px = 5 + i * 6, py = 129 + i * 3;
    brush.Oval(px, py, 5, 4,
               snow ? Color{179, 203, 209, 255} : Color{65, 103, 54, 255});
    brush.Oval(px - 1, py - 2, 4, 3, snow ? WHITE : Color{126, 154, 66, 255});
    line(px, py - 9, px, py + 2, kOak, 2);
    line(px + 1, py - 9, px + 1, py + 2, kTimber);
  }
  line(4, 123, 49, 146, snow ? WHITE : Color{215, 170, 102, 255}, 2);
  line(4, 126, 49, 149, kTimber, 2);
}

void PaintUnderstory(Image& atlas, int x, int y, Biome biome, int variant) {
  Brush brush{atlas, x, y, ObjectId(static_cast<int>(biome), variant, 384)};
  const bool marsh = biome == Biome::kMarsh;
  const bool meadow = biome == Biome::kMeadow;
  const bool steppe = biome == Biome::kSteppe;
  const bool alpine = biome == Biome::kHighlands;
  const bool snow = biome == Biome::kTundra;
  const Color grass = marsh    ? Color{39, 100, 81, 255}
                      : steppe ? Color{158, 111, 51, 255}
                      : snow   ? Color{120, 156, 165, 255}
                               : Color{61, 107, 53, 255};
  if (marsh && variant == 1) {
    brush.Oval(63, 125, 24, 7, {49, 118, 112, 255});
    brush.Oval(59, 127, 17, 5, {62, 132, 126, 255});
    brush.Stroke(54, 125, 66, 125, {127, 189, 155, 255});
  }
  for (int clump = 0; clump < 4 + variant; ++clump) {
    const int px = 39 + brush.Pick(50), py = 111 + brush.Pick(26);
    if (alpine || snow) {
      const int width = 3 + brush.Pick(7);
      brush.Oval(px + 1, py + 1, width, 2,
                 snow ? Color{149, 179, 187, 255} : Color{97, 116, 100, 255});
      brush.Oval(px, py - 1, width - 1, 2 + brush.Pick(3),
                 snow ? Color{227, 239, 235, 255} : Color{160, 167, 147, 255});
      brush.Stroke(px - width / 2, py - 3, px + 1, py - 3,
                   snow ? WHITE : Color{198, 194, 163, 255});
      continue;
    }
    brush.Oval(px + 2, py + 1, 9, 3, {26, 49, 32, 55});
    const int height = marsh ? 13 : steppe ? 10 : 7;
    for (int blade = 0; blade < 9; ++blade) {
      const int base = px + brush.Pick(10) - 5;
      const int tip = py - 2 - brush.Pick(height);
      const int lean = steppe ? 4 : brush.Pick(7) - 3;
      brush.Stroke(base + 1, py, base + lean, tip + 1, Shade(grass, -17));
      brush.Stroke(base, py, base + lean, tip, Shade(grass, brush.Pick(42)));
      brush.Stroke(
          base + lean, tip, base + lean + 1, tip - 1,
          steppe ? Color{247, 208, 112, 255} : Color{174, 196, 98, 255});
      if (marsh && blade == 1) {
        brush.Stroke(base + lean, tip, base + lean, tip - 4,
                     {136, 78, 43, 255});
      }
    }
    if (meadow || (!steppe && !marsh && clump == 1)) {
      const Color petal = variant == 0   ? Color{255, 240, 184, 255}
                          : variant == 1 ? Color{246, 165, 112, 255}
                                         : Color{194, 166, 224, 255};
      for (int bloom = 0; bloom < (meadow ? 3 : 1); ++bloom) {
        const int bx = px + bloom * 5 - 3, by = py - 7 - brush.Pick(4);
        brush.Stroke(bx + 1, py, bx, by, grass);
        brush.Oval(bx, by, 3, 1, petal);
        brush.Oval(bx, by, 1, 2, petal);
        brush.Stroke(bx - 1, by, bx, by, {255, 191, 55, 255});
      }
    }
  }
}

void PaintTree(Image& atlas, int x, int y, Biome biome, int variant) {
  Brush brush{atlas, x, y, ObjectId(static_cast<int>(biome), variant, 732)};
  const bool snow = biome == Biome::kTundra;
  const bool steppe = biome == Biome::kSteppe;
  const bool willow = biome == Biome::kMarsh;
  const bool pine =
      snow || biome == Biome::kHighlands || biome == Biome::kWoodland;
  brush.Oval(80, 144, 43, 13, {12, 35, 39, 41});
  brush.Oval(77, 144, 36, 9, {18, 40, 35, 74});
  brush.Oval(69, 143, 21, 5, {18, 38, 31, 96});
  for (int i = -5; i <= 5; ++i) {
    brush.Stroke(64 + i, 144, 64 + i / 2, 70,
                 Shade({103, 69, 40, 255}, -i * 5 + brush.Pick(13)));
  }
  for (int sign : {-1, 1}) {
    brush.Stroke(64, 130, 64 + sign * 13, 145, {88, 60, 37, 255});
  }
  if (pine) {
    const bool rock = biome == Biome::kHighlands;
    const Color shadow = rock ? Color{34, 70, 69, 255} : Color{23, 67, 55, 255};
    const Color green =
        rock ? Color{50, 101, 96, 255} : Color{40, 104, 72, 255};
    const Color sun =
        rock ? Color{112, 156, 129, 255} : Color{119, 164, 81, 255};
    const int rise = 15 + variant * 2;
    for (int layer = 0; layer < 6; ++layer) {
      const int base = 119 - layer * rise;
      const int width = 38 - layer * 5 + (variant == 0 ? 4 : 0);
      const int peak = base - 30;
      // Fill the shaded underside before the separate sprays of needles.
      for (int i = -width; i <= width; ++i) {
        const int run = std::abs(i);
        const int top = peak + run * 27 / width;
        const int bottom = base + 6 - run * 5 / width;
        const Color tone = i < 0 ? green : shadow;
        brush.Stroke(64 + i, top, 64 + i, bottom,
                     Shade(tone, -12 + brush.Pick(12)));
        if (snow) {
          brush.Stroke(
              64 + i, top, 64 + i, bottom - 5 - brush.Pick(3),
              i < 0 ? Color{204, 224, 231, 255} : Color{145, 182, 196, 255});
        }
      }
      for (int branch = -width; branch <= width; branch += 2) {
        const int run = std::abs(branch);
        const int tip = base + brush.Pick(9) - run / 9;
        const int start = peak + run * 12 / width;
        const Color mid = branch < 0 ? green : shadow;
        const Color light = snow         ? Color{219, 233, 229, 255}
                            : branch < 0 ? sun
                                         : green;
        brush.Stroke(64, start, 64 + branch, tip, mid);
        brush.Stroke(64, start + 1, 65 + branch, tip, mid);
        brush.Stroke(64, start - 2, 64 + branch, tip - 6,
                     Shade(light, brush.Pick(18) - 10));
        if (brush.Pick(snow ? 2 : 4) == 0) {
          brush.Oval(64 + branch, tip - 6, 4, 2, light);
          brush.Stroke(62 + branch, tip - 8, 65 + branch, tip - 9,
                       Shade(light, 26));
        }
      }
    }
    return;
  }
  const Color dark = steppe   ? Color{122, 72, 38, 255}
                     : willow ? Color{27, 85, 71, 255}
                              : Color{48, 93, 50, 255};
  const Color mid = steppe   ? Color{200, 117, 43, 255}
                    : willow ? Color{63, 137, 94, 255}
                             : Color{90, 146, 69, 255};
  const Color sun = steppe   ? Color{243, 186, 60, 255}
                    : willow ? Color{141, 185, 99, 255}
                             : Color{164, 195, 81, 255};
  const int base = steppe ? 91 : 82 - variant * 6;
  for (int sign : {-1, 1}) {
    for (int i = 0; i < 5; ++i) {
      brush.Stroke(64 + i, 121, 64 + sign * 28 + i, base - 3,
                   {98, 66, 43, 255});
    }
  }
  // Overlapping leaf masses, with a bright shoulder and a cool underside.
  for (int layer = 0; layer < 3; ++layer) {
    const int breadth = layer == 2 ? 1 : 2;
    for (int branch = breadth; branch >= -breadth; --branch) {
      const int cx = 64 + branch * 16 + brush.Pick(9) - 4;
      const int cy = base - layer * (steppe ? 10 : 17) + brush.Pick(12);
      const int radius = 15 + brush.Pick(8);
      const int height = steppe ? 13 : radius;
      brush.Oval(cx, cy, radius, height, dark);
      brush.Oval(cx - 2, cy - 5, radius - 1, height - 3, mid);
      for (int leaf = 0; leaf < 48; ++leaf) {
        const int dx = brush.Pick(radius * 2) - radius,
                  dy = brush.Pick(height * 2) - height;
        if (dx * dx + dy * dy > radius * radius) {
          continue;
        }
        const int bright = dx + dy + brush.Pick(12) - layer * 6 + branch * 4;
        const Color tone = bright < -9 ? sun : bright < 13 ? mid : dark;
        const int rx = 2 + brush.Pick(4);
        const int ry = 2 + brush.Pick(3);
        brush.Oval(cx + dx, cy + dy - 3, rx, ry,
                   Shade(tone, brush.Pick(23) - 11));
        if (willow && dy > 6) {
          brush.Stroke(cx + dx, cy + dy, cx + dx - 1, cy + dy + brush.Pick(25),
                       tone);
        }
      }
    }
  }
}

Color SurfaceColor(Terrain terrain, Biome biome) {
  switch (terrain) {
    case Terrain::kSand:
      return {225, 194, 132, 255};
    case Terrain::kShallow:
      return {60, 166, 166, 255};
    case Terrain::kDeep:
      return {39, 101, 142, 255};
    case Terrain::kForest:
      break;
  }
  static constexpr std::array<Color, 6> kLand = {{{80, 132, 78, 255},
                                                  {146, 174, 80, 255},
                                                  {207, 163, 80, 255},
                                                  {73, 144, 119, 255},
                                                  {132, 149, 130, 255},
                                                  {194, 215, 216, 255}}};
  return kLand[static_cast<int>(biome)];
}

GroundMesh::GroundMesh() {
  Image image = GenImageColor(512, 512, WHITE);
  auto* pixels = static_cast<Color*>(image.data);
  for (int y = 0; y < 512; ++y) {
    for (int x = 0; x < 512; ++x) {
      const float light = Grain(x, y, 8, 1) * 62 + Grain(x, y, 32, 2) * 41 +
                          Grain(x, y, 128, 3) * 29 + Grain(x, y, 256, 4) * 22;
      const float warmth = Grain(x, y, 16, 5) * 48 + Grain(x, y, 64, 6) * 22;
      const int base = 211 + static_cast<int>(light);
      pixels[y * 512 + x] = {Channel(base + light * .4f + warmth),
                             Channel(base),
                             Channel(base - light * .48f - warmth), 255};
    }
  }
  texture_ = LoadTextureFromImage(image);
  UnloadImage(image);
  GenTextureMipmaps(&texture_);
  SetTextureFilter(texture_, TEXTURE_FILTER_TRILINEAR);
  SetTextureWrap(texture_, TEXTURE_WRAP_REPEAT);
}
GroundMesh::~GroundMesh() {
  UnloadTexture(texture_);
}
void GroundMesh::Begin(const Camera2D& camera) {
  const Vec centre = Unproject({camera.target.x, camera.target.y});
  const int reach =
      static_cast<int>(
          std::ceil((GetScreenHeight() * .5f + GetScreenWidth() * .289f + 180) /
                    (camera.zoom * kTileSize))) +
      2;
  origin_ = {static_cast<int>(std::floor(centre.x / kTileSize)) - reach,
             static_cast<int>(std::floor(centre.y / kTileSize)) - reach};
  stride_ = 2 * reach + 2;
  corners_.assign(stride_ * stride_, {});
  tiles_.clear();
  shore_.clear();
}
void GroundMesh::Add(int x, int y, Color color, bool water, bool explored) {
  const int col = x - origin_.x, row = y - origin_.y;
  if (col < 0 || row < 0 || col + 1 >= stride_ || row + 1 >= stride_) {
    return;
  }
  const size_t start = row * stride_ + col;
  tiles_.push_back({start, color});
  unsigned bit = 1;
  for (int delta : {0, stride_, stride_ + 1, 1}) {
    auto& vertex = corners_[start + delta];
    vertex.red += color.r;
    vertex.green += color.g;
    vertex.blue += color.b;
    ++vertex.count;
    vertex.hidden |= !explored;
    if (water) {
      vertex.water |= bit;
    }
    bit <<= 1;
    if (vertex.count == 4 && !vertex.hidden && vertex.water != 0 &&
        vertex.water != 15) {
      shore_.push_back(start + delta);
    }
  }
}
Vec GroundMesh::Position(size_t index) const {
  return Project({(origin_.x + static_cast<int>(index % stride_)) * kTileSize,
                  (origin_.y + static_cast<int>(index / stride_)) * kTileSize});
}
void GroundMesh::Draw() const {
  if (tiles_.empty()) {
    return;
  }
  rlSetTexture(texture_.id);
  rlBegin(RL_QUADS);
  for (const auto& [start, color] : tiles_) {
    if (rlCheckRenderBatchLimit(4)) {
      rlSetTexture(texture_.id);
    }
    for (int delta : {0, stride_, stride_ + 1, 1}) {
      const size_t index = start + delta;
      const auto& vertex = corners_[index];
      const Vec p = Position(index);
      // Keep snow and sea distinct instead of washing both out at the coast.
      const float local =
          vertex.water != 0 && vertex.water != 15 && !vertex.hidden ? .55f
                                                                    : 0.f;
      const float gain = 1.21f * (1 - local) / vertex.count;
      rlColor4ub(Channel(vertex.red * gain + color.r * local * 1.21f),
                 Channel(vertex.green * gain + color.g * local * 1.21f),
                 Channel(vertex.blue * gain + color.b * local * 1.21f), 255);
      rlTexCoord2f(p.x / 908.f, p.y / 524.f);
      rlVertex2f(p.x, p.y);
    }
  }
  rlEnd();
  rlSetTexture(0);
}

void GroundMesh::DrawSurf(double time) const {
  // March around the four incident tile centres (south, east, north, west).
  // Each crossing lies halfway along the edge shared by land and water.
  constexpr float kDx = kTileSize * .4330127f, kDy = kTileSize * .25f;
  constexpr std::array<Vec, 4> kEdge = {
      {{kDx, kDy}, {kDx, -kDy}, {-kDx, -kDy}, {-kDx, kDy}}};
  for (size_t index : shore_) {
    const unsigned mask = corners_[index].water;
    const Vec origin = Position(index);
    std::array<Vec, 4> points{};
    int count = 0;
    for (int i = 0; i < 4; ++i) {
      if (((mask >> i) & 1) != ((mask >> ((i + 1) % 4)) & 1)) {
        points[count++] = kEdge[i];
      }
    }
    for (int i = 0; i < count; i += 2) {
      const Vec a = points[i], b = points[i + 1];
      Vec prev = origin + a;
      for (int step = 1; step <= 6; ++step) {
        const float u = step / 6.f;
        const Vec point = origin + a * ((1 - u) * (1 - u)) + b * (u * u);
        const float wave = std::sin(point.x * .08f + point.y * .13f +
                                    static_cast<float>(time) * 1.6f);
        DrawLineEx({prev.x, prev.y}, {point.x, point.y}, 8 + wave * 2,
                   {168, 226, 204, 82});
        DrawLineEx({prev.x, prev.y}, {point.x, point.y}, 2 + wave,
                   {233, 244, 215, Channel(157 + wave * 80)});
        prev = point;
      }
    }
  }
}
}  // namespace frontier
