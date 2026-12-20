#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "alpine.hpp"
#include "atlas_notes.hpp"
#include "construction.hpp"
#include "freight.hpp"
#include "gameplay.hpp"
#include "input.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "ocean.hpp"
#include "render.hpp"
#include "rlgl.h"
#include "settlement_system.hpp"
#include "terrain_art.hpp"

namespace frontier {
namespace {
Color LandColor(Vec position, const Save& save, bool submerged) {
  auto terrain = TerrainAt(position, save.seed);
  if (submerged) {
    if (terrain != Terrain::kDeep && terrain != Terrain::kShallow) {
      return {16, 24, 27, 255};
    }
    return terrain == Terrain::kDeep ? Color{48, 93, 106, 255}
                                     : Color{83, 132, 130, 255};
  }
  if (terrain == Terrain::kForest && PathAt(position)) {
    return {154, 127, 81, 255};
  }
  if (terrain == Terrain::kShallow && ChartDepth(position, save.seed) == 1) {
    return {119, 180, 158, 255};
  }
  return SurfaceColor(terrain, terrain == Terrain::kForest
                                   ? BiomeAt(position, save.seed)
                                   : Biome::kOcean);
}
}  // namespace

float AtlasScale(const Save& save, float zoom) {
  return (GetScreenHeight() - 168) * .5f * zoom * PI / save.Meridian();
}
namespace {
float DetailBlend(float zoom) {
  const float t = std::clamp((zoom - 4.f) / 4.f, 0.f, 1.f);
  return t * t * (3 - 2 * t);
}

// Fold the height field into narrow ridges. Both atlas scales light the same
// relief, without turning a cartographic summit into a collision obstacle.
float RidgeHeight(Vec p, uint64_t seed) {
  const float fold =
      ElevationAt(p * 2.8f, seed ^ 0x915a) + .24f * ElevationAt(p * 7.5f, seed);
  return std::max(0.f, 1 - 2.6f * std::abs(fold - .62f));
}

Color RockRelief(Color base, Vec p, uint64_t seed, float elevation,
                 Biome biome) {
  const float strength = std::clamp(
      (elevation - .54f) * 4 + (biome == Biome::kHighlands ? .46f : 0.f), 0.f,
      1.f);
  if (!strength || biome == Biome::kCoast) {
    return base;
  }
  const float ridge = RidgeHeight(p, seed);
  const float slope = ridge - RidgeHeight(p - Vec{58, 46}, seed);
  const Color rock =
      ColorLerp({110, 105, 89, 255}, {246, 243, 227, 255},
                std::clamp((ridge + elevation - 1.37f) * 2.4f, 0.f, 1.f));
  return ColorLerp(base,
                   ColorBrightness(rock, std::clamp(slope * .94f, -.46f, .36f)),
                   strength * (.36f + .63f * ridge));
}

void DrawMountainRange(Vector2 pos, float size, uint64_t key) {
  auto summit = [&](float dx, float dy, float height, float lean) {
    auto point = [&](float x, float y) {
      return Vector2{pos.x + size * (dx + x * height),
                     pos.y + size * (dy + y * height)};
    };
    const auto apex = point(lean, -1.23f);
    const auto left = point(-1, 0), right = point(1, .02f);
    const auto spur = point(-.43f, -.06f), foot = point(-.1f, .12f);
    const auto buttress = point(.48f, -.04f);
    const auto seam = point(lean * .55f - .09f, -.56f);
    DrawTriangle(apex, left, spur, {157, 132, 95, 255});
    DrawTriangle(apex, spur, seam, {238, 210, 157, 255});
    DrawTriangle(seam, spur, foot, {197, 167, 122, 255});
    DrawTriangle(apex, seam, buttress, {78, 83, 86, 255});
    DrawTriangle(seam, foot, buttress, {100, 100, 95, 255});
    DrawTriangle(apex, buttress, right, {61, 71, 73, 255});
    if (height < .72f) {
      return;
    }
    const auto snow = point(lean * .72f, -.91f);
    DrawTriangle(apex, point(lean * .62f - .38f, -.77f), snow,
                 {253, 248, 227, 255});
    DrawTriangle(apex, snow, point(lean * .62f - .05f, -.63f), WHITE);
    DrawTriangle(apex, point(lean * .62f - .05f, -.63f),
                 point(lean * .67f + .33f, -.81f), {176, 199, 210, 255});
  };
  DrawEllipse(pos.x, pos.y, size * 1.52f, size * .24f, {41, 49, 44, 90});
  const float lean = float((key >> 12) % 41) * .01f - .2f;
  if (key & 16) {
    summit(-.68f, -.08f, .50f + .06f * (key % 7), -.1f);
  }
  if (key & 32) {
    summit(.73f, -.04f, .55f + .05f * ((key >> 8) % 7), .12f);
  }
  summit(0, .04f, .85f + .05f * ((key >> 18) % 9), lean);
}
}  // namespace
Vector2 AtlasScreen(const Save& save, const Ui& ui, Vec point) {
  const auto a = GlobeAngles(save, point);
  const float tilt = ui.globe_angles.y, lon = a.x - ui.globe_angles.x;
  const float z = std::cos(a.y) * std::cos(lon);
  const float blend = DetailBlend(ui.globe_zoom);
  if (blend == 0 && z * std::cos(tilt) + std::sin(a.y) * std::sin(tilt) <= 0) {
    return {-10000, -10000};
  }
  const float r = (GetScreenHeight() - 168) * .5f * ui.globe_zoom;
  const Vec projected{
      std::cos(a.y) * std::sin(lon) * r,
      (z * std::sin(tilt) - std::sin(a.y) * std::cos(tilt)) * r};
  auto offset = point - AtlasPoint(save, ui.globe_angles);
  offset.x = std::remainder(offset.x, 2 * save.Meridian());
  const auto pixel = projected * (1 - blend) +
                     offset * (AtlasScale(save, ui.globe_zoom) * blend);
  return {GetScreenWidth() * .5f + pixel.x, GetScreenHeight() * .5f + pixel.y};
}

void Renderer::DrawAtlasTerrain(const Save& save, const Ui& ui, float blend) {
  const float w = GetScreenWidth(), h = GetScreenHeight();
  const float scale = AtlasScale(save, ui.globe_zoom);
  const auto center = AtlasPoint(save, ui.globe_angles);
  auto project = [&](Vec p) {
    if (blend == 1) {
      return Vector2{
          w / 2 + std::remainder(p.x - center.x, 2 * save.Meridian()) * scale,
          h / 2 + (p.y - center.y) * scale};
    }
    return AtlasScreen(save, ui, p);
  };
  // Keep a padded window of terrain samples. The window moves only when
  // the view leaves its central band; distant chunks never need activation.
  constexpr int kSide = 256;
  float step = 6;
  while (step * kSide * scale < std::max(w, h) * 1.5f) {
    step *= 2;
  }
  auto& cache = regional_map_;
  const float span = kSide * step;
  if (!cache.texture.id || cache.seed != save.seed || cache.range != span ||
      Length(cache.center - center) > span * .13f ||
      cache.overlay != save.planet) {
    cache.center = {std::round(center.x / step) * step,
                    std::round(center.y / step) * step};
    cache.range = span;
    cache.seed = save.seed;
    cache.overlay = save.planet;
    std::vector<Color> colors(kSide * kSide);
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        auto p =
            cache.center + Vec{x + .5f - kSide / 2, y + .5f - kSide / 2} * step;
        p.x = std::remainder(p.x, 2 * save.Meridian());
        auto& color = colors[y * kSide + x];
        color = {23, 48, 62, 255};
        auto terrain = TerrainAt(p, save.seed);
        const auto elevation = ElevationAt(p, save.seed);
        if (terrain == Terrain::kDeep) {
          color = {26, static_cast<unsigned char>(139 - 55 * elevation),
                   static_cast<unsigned char>(165 - 43 * elevation), 255};
        } else if (terrain == Terrain::kShallow) {
          color = {78, 179, 174, 255};
        } else {
          const auto biome = BiomeAt(p, save.seed);
          color = RockRelief(SurfaceColor(terrain, biome), p, save.seed,
                             elevation, biome);
          const float slope =
              elevation - ElevationAt(p - Vec{80, 80}, save.seed);
          const float grain = float(ObjectId(std::floor(p.x / 12),
                                             std::floor(p.y / 12), save.seed) %
                                    13) *
                                  .006f -
                              .036f;
          color = ColorBrightness(
              color, std::clamp(slope * 1.7f + grain, -.27f, .26f));
          if (terrain == Terrain::kForest && PathAt(p)) {
            color = ColorLerp(color, {196, 167, 106, 255}, .58f + grain * 2);
          }
        }
      }
    }
    if (!cache.texture.id) {
      Image image{colors.data(), kSide, kSide, 1,
                  PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
      cache.texture = LoadTextureFromImage(image);
      SetTextureFilter(cache.texture, TEXTURE_FILTER_BILINEAR);
    } else {
      UpdateTexture(cache.texture, colors.data());
    }
  }
  // The regional chart bends with the sphere and progressively flattens
  // into the same metric coordinates used for building placement.
  if (blend == 1) {
    const auto at = project(cache.center);
    const float side = span * scale;
    DrawTexturePro(cache.texture, {0, 0, kSide, kSide},
                   {at.x - side / 2, at.y - side / 2, side, side}, {}, 0,
                   WHITE);
  } else {
    rlSetTexture(cache.texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255, 255, 255, 255 * std::min(1.f, blend * 4));
    constexpr int kGrid = 40;
    auto corner = [&](int i, int j) {
      const float u = float(i) / kGrid, v = float(j) / kGrid;
      auto pos = project(cache.center + Vec{u - .5f, v - .5f} * span);
      rlTexCoord2f(u, v);
      rlVertex2f(pos.x, pos.y);
    };
    for (int j = 0; j < kGrid; ++j) {
      for (int i = 0; i < kGrid; ++i) {
        const auto middle =
            cache.center +
            Vec{(i + .5f) / kGrid - .5f, (j + .5f) / kGrid - .5f} * span;
        if (std::abs(middle.x - center.x) + span / kGrid >= save.Meridian()) {
          continue;
        }
        corner(i, j);
        corner(i, j + 1);
        corner(i + 1, j + 1);
        corner(i + 1, j);
      }
    }
    rlEnd();
    rlSetTexture(0);
  }
}
void Renderer::DrawAtlasDetail(const World& world, const Save& save,
                               const Ui& ui, float blend) {
  DrawAtlasTerrain(save, ui, blend);
  if (blend < .22f) {
    return;
  }
  const float w = GetScreenWidth(), h = GetScreenHeight();
  const float scale = AtlasScale(save, ui.globe_zoom);
  const auto center = AtlasPoint(save, ui.globe_angles);
  auto project = [&](Vec p) { return AtlasScreen(save, ui, p); };
  auto visible = [&](Vector2 p) {
    return p.x > -160 && p.x < w + 160 && p.y > -100 && p.y < h + 180;
  };
  // Use world-aligned clusters at regional scale. Individual resources
  // replace them at street scale; neither layer loads simulation chunks.
  if (blend <= .88f || scale <= .19f) {
    const int stride = scale < .14f ? 6 : 4;
    const float spacing = stride * kTileSize;
    const int rows = std::min(80, int(h / (scale * spacing)) + 3);
    const int cols = std::min(140, int(w / (scale * spacing)) + 3);
    const int cx = std::floor(center.x / spacing),
              cy = std::floor(center.y / spacing);
    for (int y = cy - rows; y <= cy + rows; ++y) {
      for (int x = cx - cols; x <= cx + cols; ++x) {
        const auto key = ObjectId(x, y, save.seed);
        const Vec at{(x + .2f + .006f * (key % 100)) * spacing,
                     (y + .2f + .006f * ((key >> 8) % 100)) * spacing};
        if (!visible(project(at)) ||
            TerrainAt(at, save.seed) != Terrain::kForest || PathAt(at)) {
          continue;
        }
        const auto biome = BiomeAt(at, save.seed);
        if (biome == Biome::kCoast || biome == Biome::kOcean) {
          continue;
        }
        const auto pos = project(at);
        const float size = std::clamp(scale * 52, 5.f, 12.f) *
                           (.72f + .006f * ((key >> 20) % 80));
        const float elevation = ElevationAt(at, save.seed);
        if (RockyPeak(at, save.seed)) {
          DrawMountainRange(pos, size * (1.12f + elevation * .75f), key);
        } else if (key % 5 < (biome == Biome::kWoodland ? 4 : 2)) {
          for (int i = 0; i <= int((key >> 27) % 3); ++i) {
            const float dx = (i - 1) * size * .62f;
            auto src = sprites_[biome_sprite_start_ + 18 + int(biome) * 3 + i];
            DrawTexturePro(
                atlas_, src,
                {pos.x + dx, pos.y + ((key >> (30 + 2 * i)) % 4) * size * .18f,
                 size * 1.35f, size * 1.7f},
                {size * .68f, size * 1.5f}, 0, Fade(WHITE, .88f));
          }
        }
      }
    }
  }
  auto stroke = [&](Vec a, Vec b, float width, Color color) {
    auto from = project(a), to = project(b);
    if (std::abs(from.x - to.x) > save.Meridian() * scale ||
        (!visible(from) && !visible(to))) {
      return;
    }
    DrawLineEx(from, to, width, Fade(color, blend * color.a / 255.f));
  };
  for (const auto& road : save.roads) {
    for (size_t i = 1; i < road.points.size(); ++i) {
      const auto a = road.points[i - 1], b = road.points[i];
      const int count = std::max(1, int(std::ceil(Length(b - a) / 40)));
      for (int j = 0; j < count; ++j) {
        auto start = a + (b - a) * (float(j) / count),
             end = a + (b - a) * (float(j + 1) / count);
        stroke(start, end, std::max(2.f, 44 * scale), {130, 96, 60, 255});
        stroke(start, end, std::max(1.f, 34 * scale), {202, 169, 112, 255});
      }
    }
  }
  for (const auto& wall : save.walls) {
    if (WallSolid(wall)) {
      stroke(wall.a, wall.b, std::max(3.f, 15 * scale), {68, 63, 54, 255});
      stroke(wall.a, wall.b, std::max(1.f, 9 * scale), {218, 205, 172, 255});
    }
  }
  for (const auto& town : Settlements()) {
    const auto at = project(town.pos);
    if (std::abs(at.x - w / 2) > w / 2 + 320 * scale ||
        std::abs(at.y - h / 2) > h / 2 + 320 * scale) {
      continue;
    }
    const Color tint{215, 182, 127, 245};
    for (int i = 0; i < 96; ++i) {
      auto loop = [&](int j) {
        return town.pos +
               Vec{std::cos(j * PI / 48), std::sin(j * PI / 48)} * 246;
      };
      const auto a = loop(i), b = loop(i + 1);
      stroke(a, b, 24 * scale, {102, 84, 54, 130});
      stroke(a, b, 19 * scale, tint);
    }
    for (const auto& b : world.buildings) {
      const auto d = b.pos - town.pos;
      if (b.hall || Length(d) > 290) {
        continue;
      }
      const auto end = b.pos + Vec{0, 14};
      const auto start = town.pos + Vec{0, 17};
      const auto bend = (start + end) * .5f + Vec{-d.y, d.x} * .09f;
      for (int i = 0; i < 12; ++i) {
        auto curve = [&](float t) {
          return start * ((1 - t) * (1 - t)) + bend * (2 * t * (1 - t)) +
                 end * (t * t);
        };
        auto a = curve(i / 12.f), c = curve((i + 1) / 12.f);
        stroke(a, c, 20 * scale, {129, 102, 65, 141});
        stroke(a, c, 15 * scale, tint);
      }
    }
    DrawCircleV(at, 52 * scale, Fade({148, 116, 76, 255}, blend));
    DrawCircleV(at, 48 * scale, Fade(tint, blend));
  }
  for (const auto& port : save.ports) {
    const auto axis = Normalized(FreightDepot(port.city) - port.dock);
    const Vec side{axis.y * 15, -axis.x * 15};
    for (int i = 0; i < 24; ++i) {
      const auto plank = port.dock + axis * (i * 7.f);
      stroke(plank - side, plank + side, std::max(1.f, 7.f * scale),
             i % 2 ? Color{154, 105, 63, 255} : Color{194, 149, 98, 255});
    }
  }
  DrawAtlasBuildings(world, save, ui, blend);
}
void Renderer::DrawAtlasBuildings(const World& world, const Save& save,
                                  const Ui& ui, float blend) {
  const float w = GetScreenWidth(), h = GetScreenHeight();
  const float scale = AtlasScale(save, ui.globe_zoom);
  const auto center = AtlasPoint(save, ui.globe_angles);
  auto project = [&](Vec p) { return AtlasScreen(save, ui, p); };
  auto visible = [&](Vector2 p) {
    const float margin = std::max(160.f, 140 * scale);
    return p.x > -margin && p.x < w + margin && p.y > -100 && p.y < h + margin;
  };
  struct Symbol {
    Vector2 pos;
    int sprite;
    float size;
    std::string title;
  };
  std::vector<Symbol> symbols;
  if (blend > .88f && scale > .19f) {
    const int stride = scale < .52f ? 2 : 1;
    int rows = int(h / (2 * scale * kTileSize)) + 4,
        cols = int(w / (2 * scale * kTileSize)) + 4;
    const int cx = std::floor(center.x / kTileSize),
              cy = std::floor(center.y / kTileSize);
    for (int y = cy - rows; y <= cy + rows; ++y) {
      for (int x = cx - cols; x <= cx + cols; ++x) {
        Vec p{(x + .5f) * kTileSize, (y + .5f) * kTileSize};
        const auto id = ObjectId(x, y, save.seed);
        const Vec jitter{static_cast<float>((id >> 16) % 21) - 10,
                         static_cast<float>((id >> 24) % 21) - 10};
        const auto pos = project(p + jitter);
        if (!visible(pos)) {
          continue;
        }
        const auto terrain = TerrainAt(p, save.seed);
        if (terrain == Terrain::kShallow || terrain == Terrain::kDeep) {
          if (id % 5 == 0) {
            DrawLineEx({pos.x - scale * 12, pos.y}, {pos.x + scale * 12, pos.y},
                       std::max(1.f, scale * 1.6f), {180, 235, 227, 139});
          }
          continue;
        }
        if (terrain != Terrain::kForest) {
          continue;
        }
        if (PathAt(p)) {
          DrawCircleV(pos, std::max(.7f, scale * 2), {100, 77, 51, 100});
          continue;
        }
        const int biome = int(BiomeAt(p, save.seed));
        if (biome >= 6 || !visible(pos)) {
          continue;
        }
        if (id % stride == 0 && id % 3 != 0) {
          auto src = sprites_[biome_sprite_start_ + biome * 3 + (id >> 9) % 3];
          DrawTexturePro(atlas_, src, {pos.x, pos.y, 88 * scale, 110 * scale},
                         {44 * scale, 94 * scale}, 0, Fade(WHITE, .66f));
        }
        const auto site =
            ForestResource(p, id, static_cast<Biome>(biome), save.seed);
        if (site && !save.harvested.contains(id) && !RoadAt(save, site->pos) &&
            std::none_of(world.buildings.begin(), world.buildings.end(),
                         [&](const Building& b) {
                           return Length(b.pos - site->pos) < 72;
                         })) {
          const auto& resource = *site;
          const int sprite =
              resource.kind == ResourceKind::kTree
                  ? biome_sprite_start_ + 18 + biome * 3 + resource.variant
              : resource.kind == ResourceKind::kStone          ? 11
              : resource.kind == ResourceKind::kBerry          ? 12
              : resource.kind == ResourceKind::kReed           ? 23
              : resource.kind == ResourceKind::kCrystalOutcrop ? 54
                                                               : 53;
          symbols.push_back({project(resource.pos), sprite, .61f * scale, {}});
        }
      }
    }
  }
  for (const auto& plot : save.plots) {
    if (plot.resource.id && visible(project(plot.resource.pos))) {
      const int art = plot.resource.kind == ResourceKind::kTree
                          ? 8 + plot.resource.variant % 3
                          : 12;
      symbols.push_back({project(plot.resource.pos),
                         art,
                         (plot.ready ? .55f : .28f) * scale,
                         {}});
    }
  }
  for (const auto& building : world.buildings) {
    const auto pos = project(building.pos);
    if (!visible(pos)) {
      continue;
    }
    const auto key = ObjectId(building.pos.x, building.pos.y, save.seed);
    int art = BuildingStyle(building, key);
    const auto* site = ProjectAt(save, building.pos);
    if (site && site->kind == "extension" && !site->remaining) {
      art = art == 5 ? 9 : 5;
    }
    if (BiomeAt(building.pos, save.seed) == Biome::kTundra) {
      art += kBuildingSet;
    }
    const auto* plan = BuildingPlan(building.facility);
    auto title = Tr(building.hall        ? "Town hall"
                    : building.warehouse ? "Warehouse"
                    : plan               ? plan->name
                                         : "House");
    if (site && site->remaining) {
      title = Tr(BuildingPlan(site->kind)->name) + " · " +
              std::to_string(site->remaining);
    }
    const int sprite = building.facility == "site"
                           ? -1
                           : biome_sprite_start_ - 2 * kBuildingSet + art;
    symbols.push_back({pos, sprite, std::max(.10f, scale * .79f), title});
  }
  if (scale > .48f) {
    for (const auto& person : save.citizens) {
      if (person.state != "active" || person.underwater || person.vehicle ||
          !visible(project(person.position)) || SeaDuty(save, person.npc)) {
        continue;
      }
      symbols.push_back({project(person.position),
                         person.job == "guard" ? 14 : 13, .65f * scale,
                         ResidentName(save, person.npc)});
    }
  }
  std::sort(symbols.begin(), symbols.end(),
            [](const auto& a, const auto& b) { return a.pos.y < b.pos.y; });
  std::string hover;
  for (const auto& item : symbols) {
    const float s = item.size;
    auto pos = item.pos;
    DrawEllipse(pos.x, pos.y, 38 * s, 12 * s, {21, 38, 28, 95});
    if (item.sprite >= 0) {
      DrawTexturePro(atlas_, sprites_[item.sprite],
                     {pos.x, pos.y, 128 * s, 160 * s}, {64 * s, 144 * s}, 0,
                     Fade(WHITE, std::min(1.f, blend * 1.7f)));
    } else {
      DrawRectangleLinesEx({pos.x - 37 * s, pos.y - 35 * s, 74 * s, 42 * s},
                           3 * s, GOLD);
    }
    if (!item.title.empty() &&
        CheckCollisionPointRec(
            GetMousePosition(),
            {pos.x - 42 * s, pos.y - 88 * s, 84 * s, 96 * s})) {
      hover = item.title;
    }
  }
  if (blend == 1) {
    auto mark = [&](Vec p, Color ink) {
      auto pos = project(p);
      if (visible(pos)) {
        DrawCircleV(pos, 6, {12, 32, 31, 255});
        DrawCircleV(pos, 4, ink);
      }
    };
    for (const auto& p : save.ports) {
      mark(p.dock, GOLD);
      if (p.hull && OwnsCity(save, p.city)) {
        mark(p.position, WHITE);
      }
    }
    for (auto p : save.survey_camps) {
      if (p.y) {
        mark(p, GOLD);
      }
    }
    mark(save.player, {82, 231, 211, 255});
    for (const auto& town : Settlements()) {
      auto at = project(town.pos);
      if (!visible(at)) {
        continue;
      }
      const float width = Measure(town.name, 18) + 26;
      const float y = at.y - std::min(180.f, 110 * scale) - 40;
      DrawRectangleRounded({at.x - width / 2, y, width, 29}, .3f, 6,
                           {12, 33, 35, 235});
      DrawRectangleRoundedLinesEx({at.x - width / 2, y, width, 29}, .3f, 6, 1,
                                  {213, 177, 106, 255});
      Text(town.name, at.x - width / 2 + 13, y + 4, 18, {255, 216, 145, 255});
    }
    const float units = scale > 1.5f  ? 50
                        : scale > .6f ? 100
                        : scale > .3f ? 250
                                      : 500;
    const float length = units * scale;
    DrawRectangleRounded({24, h - 145, length + 36, 54}, .2f, 6,
                         {9, 30, 36, 212});
    DrawLineEx({42, h - 105}, {42 + length, h - 105}, 2, RAYWHITE);
    for (float x : {42.f, 42 + length / 2, 42 + length}) {
      DrawLineEx({x, h - 110}, {x, h - 100}, 2, RAYWHITE);
    }
    Text(std::to_string(int(units)), 42, h - 139, 16, {255, 216, 145, 255});
  }
  if (!hover.empty()) {
    const float width = Measure(hover, 17) + 24;
    const float x = std::clamp(float(GetMouseX()) + 12, 4.f, w - width - 4),
                y = std::max(76.f, GetMouseY() - 40.f);
    DrawRectangleRounded({x, y, width, 32}, .3f, 6, {10, 29, 34, 245});
    Text(hover, x + 12, y + 6, 17, WHITE);
  }
}

void Renderer::DrawGlobe(const World& world, const Save& save, const Ui& ui) {
  const float w = GetScreenWidth(), h = GetScreenHeight();
  const float radius = (h - 168) * .5f * ui.globe_zoom;
  const Vector2 center{w / 2, h / 2};
  constexpr Color kBrass{231, 188, 112, 255};
  constexpr Color kSea{104, 204, 192, 255};
  DrawRectangleGradientV(0, 0, w, h, {8, 24, 34, 255}, {17, 46, 51, 255});
  for (int i = 0; i < 420; ++i) {
    const auto key = ObjectId(i, 4, save.seed);
    DrawCircle(key % int(w), (key >> 16) % int(h), i % 13 ? .65f : 1.35f,
               {197, 217, 203, 102});
  }
  // The planet texture depends only on geography, never on survey history.
  constexpr int kWidth = 1536, kHeight = kWidth / 2;
  if (globe_seed_ != save.seed || globe_planet_ != save.planet) {
    std::vector<Color> pixels(kWidth * kHeight);
    for (int row = 0; row < kHeight; ++row) {
      const auto y =
          AtlasPoint(save, {0, PI * (.5f - (row + .5f) / kHeight)}).y;
      for (int col = 0; col < kWidth; ++col) {
        Vec at{((col + .5f) * 2 / kWidth - 1) * save.Meridian(), y};
        const auto wave = std::sin(col * .036f + std::sin(row * .07f) * 3) +
                          std::cos(row * .093f + col * .013f);
        const int tint = int(4 * wave);
        Color color{static_cast<unsigned char>(29 + tint),
                    static_cast<unsigned char>(61 + tint),
                    static_cast<unsigned char>(78 + tint), 255};
        if (std::abs(y) < 100000) {
          auto terrain = TerrainAt(at, save.seed);
          if (terrain == Terrain::kDeep) {
            const float shelf = 1 - ElevationAt(at, save.seed);
            color = {24, static_cast<unsigned char>(83 + 59 * shelf),
                     static_cast<unsigned char>(125 + 44 * shelf), 255};
          } else if (terrain == Terrain::kShallow) {
            color = {81, 189, 181, 255};
          } else {
            const auto biome = BiomeAt(at, save.seed);
            color = SurfaceColor(terrain, biome);
            const auto elevation = ElevationAt(at, save.seed);
            const auto slope =
                elevation - ElevationAt(at - Vec{130, 130}, save.seed);
            const auto key = ObjectId(int(std::floor(at.x / 75)),
                                      int(std::floor(at.y / 75)), save.seed);
            const float grain = float(key % 101) * .0014f - .07f;
            const float ridge = biome == Biome::kHighlands ? 2.45f : 1.75f;
            color = ColorBrightness(
                color,
                std::clamp(slope * ridge + .38f * (elevation - .5f) + grain,
                           -.45f, .39f));
            color = RockRelief(color, at, save.seed, elevation, biome);
          }
        }
        pixels[row * kWidth + col] = color;
      }
    }
    if (!globe_texture_.id) {
      Image image{pixels.data(), kWidth, kHeight, 1,
                  PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
      globe_texture_ = LoadTextureFromImage(image);
      SetTextureFilter(globe_texture_, TEXTURE_FILTER_BILINEAR);
      SetTextureWrap(globe_texture_, TEXTURE_WRAP_REPEAT);
    } else {
      UpdateTexture(globe_texture_, pixels.data());
    }
    globe_seed_ = save.seed;
    globe_planet_ = save.planet;
  }
  const float tilt = ui.globe_angles.y;
  const float ct = std::cos(tilt), st = std::sin(tilt);
  auto normal = [&](float lon, float lat) {
    const float a = lon - ui.globe_angles.x;
    const float y = std::sin(lat), z = std::cos(lat) * std::cos(a);
    return Vector3{std::cos(lat) * std::sin(a), y * ct - z * st,
                   z * ct + y * st};
  };
  auto screen = [&](Vector3 v) {
    return Vector2{center.x + radius * v.x, center.y - radius * v.y};
  };
  BeginScissorMode(0, 70, w, h - 144);
  const float detail = DetailBlend(ui.globe_zoom);
  auto segment = [&](Vector3 a, Vector3 b, float width, Color color) {
    if (a.z >= 0 && b.z >= 0) {
      DrawLineEx(screen(a), screen(b), width, color);
    }
  };
  if (detail < 1) {
    for (int i = radius < std::hypot(w, h) / 2 ? 24 : 0; i > 0; --i) {
      DrawCircleV(center, radius + i, {40, 156, 169, 10});
    }
    // A unit sphere under an orthographic camera. Rotate the model instead
    // of the camera so the sun stays fixed above the left shoulder.
    Camera3D camera{
        {0, 0, 4}, {0, 0, 0}, {0, 1, 0}, h / radius, CAMERA_ORTHOGRAPHIC};
    BeginMode3D(camera);
    rlSetTexture(globe_texture_.id);
    rlBegin(RL_QUADS);
    constexpr int kSlices = 144, kBands = 72;
    // Align the mesh cut with the rear meridian before flattening. Otherwise
    // quads across the chart seam would stretch over the visible hemisphere.
    const int seam = int(std::round(ui.globe_angles.x * kSlices / (2 * PI)));
    auto vertex = [&](int i, int j) {
      float u = float(i + seam) / kSlices, v = float(j) / kBands;
      auto n = normal((u * 2 - 1) * PI, (.5f - v) * PI);
      if (detail > 0) {
        const auto offset = (float(i) / kSlices - .5f) * 2 * PI +
                            (seam * 2 * PI / kSlices - ui.globe_angles.x);
        const auto north = std::tan(std::clamp((.5f - v) * PI, -1.49f, 1.49f)) -
                           std::tan(tilt);
        n.x += (offset - n.x) * detail;
        n.y += (north - n.y) * detail;
      }
      const float light = std::clamp(
          .54f + .54f * (n.z * .8f + n.y * .5f - n.x * .45f), .32f, 1.f);
      rlColor4ub(255 * light, 255 * light, 255 * light, 255);
      rlTexCoord2f(u, v);
      rlVertex3f(n.x, n.y, n.z);
    };
    for (int j = 0; j < kBands; ++j) {
      for (int i = 0; i < kSlices; ++i) {
        vertex(i, j);
        vertex(i, j + 1);
        vertex(i + 1, j + 1);
        vertex(i + 1, j);
      }
    }
    rlEnd();
    rlSetTexture(0);
    EndMode3D();
    if (detail == 0) {
      constexpr Color kGrid{152, 201, 196, 65};
      for (int line = -12; line < 12; ++line) {
        const float angle = line * PI / 12;
        for (int i = -90; i < 90; ++i) {
          segment(normal(angle, i * DEG2RAD), normal(angle, (i + 1) * DEG2RAD),
                  1, kGrid);
          if (std::abs(line) < 6) {
            segment(normal(i * 2 * DEG2RAD, angle),
                    normal((i + 1) * 2 * DEG2RAD, angle), line ? 1 : 1.5f,
                    line ? kGrid : Color{245, 203, 109, 155});
          }
        }
      }
    }
  }
  if (detail > 0) {
    DrawAtlasDetail(world, save, ui, detail);
  }
  auto place = [&](Vec p) {
    auto a = GlobeAngles(save, p);
    return normal(a.x, a.y);
  };
  auto trail = [&](const std::vector<Vec>& points, Color color) {
    for (size_t i = 1; i < points.size(); ++i) {
      const auto a = points[i - 1], b = points[i];
      if (detail < 1 && (place(a).z < 0 || place(b).z < 0)) {
        continue;
      }
      const auto from = AtlasScreen(save, ui, a), to = AtlasScreen(save, ui, b);
      if (std::hypot(to.x - from.x, to.y - from.y) < radius) {
        DrawLineEx(from, to, 2, color);
      }
    }
  };
  if (!save.reports.empty()) {
    trail(save.reports.back().track, {243, 189, 97, 195});
  }
  auto pin = [&](Vec pos, Color color, float size) {
    const auto n = place(pos);
    if (detail < 1 && n.z <= 0) {
      return;
    }
    const auto point = AtlasScreen(save, ui, pos);
    DrawCircleV(point, size + 2, {10, 29, 39, 255});
    DrawCircleV(point, size, color);
  };
  for (const auto& town : Settlements()) {
    if (detail < 1 && place(town.pos).z > 0) {
      auto pos = AtlasScreen(save, ui, town.pos);
      DrawCircleV(pos, 5, {10, 29, 39, 255});
      DrawCircleV(pos, 3, kBrass);
    }
  }
  for (auto camp : save.survey_camps) {
    if (detail < 1 && camp.y) {
      pin(camp, kSea, 5);
    }
  }
  for (const auto& [id, ridge] : save.alpine.records) {
    pin(ridge.peak.summit, ridge.ascents ? GOLD : WHITE, 4);
  }
  for (const auto& [id, base] : save.alpine.bases) {
    if (!KnownBase(save, base) || (detail < 1 && place(base.position).z <= 0)) {
      continue;
    }
    const auto p = AtlasScreen(save, ui, base.position);
    if (p.x < 0 || p.y < 0 || p.x > w || p.y > h) {
      continue;
    }
    const float r = detail == 1 ? 10 : 6;
    DrawCircleV(p, r + 2, {10, 29, 39, 255});
    DrawTriangle({p.x, p.y - r}, {p.x - r, p.y + r * .6f},
                 {p.x + r, p.y + r * .6f}, kBrass);
    DrawTriangle({p.x, p.y - r * .5f}, {p.x - r * .36f, p.y + r * .6f},
                 {p.x + r * .36f, p.y + r * .6f}, {10, 29, 39, 255});
  }
  for (const auto& coast : save.coasts) {
    if (coast.summit.y) {
      if (detail == 1) {
        DrawMountainRange(
            AtlasScreen(save, ui, coast.summit),
            std::clamp(AtlasScale(save, ui.globe_zoom) * 140, 24.f, 86.f),
            save.seed);
      }
      pin(coast.summit, coast.ascents ? GOLD : WHITE, 4);
    }
  }
  for (const auto& p : save.ports) {
    if (p.hull && OwnsCity(save, p.city)) {
      trail(p.log.track, kBrass);
      if (detail < 1) {
        pin(p.position, WHITE, 4);
      }
    }
  }
  for (const auto& coast : save.coasts) {
    for (const auto* ship : coast.fleet.Ships()) {
      const auto& boat = *ship;
      if (coast.contact && boat.destination >= 0 && !boat.lost) {
        pin(boat.position, ORANGE, 4);
      }
    }
  }
  for (const auto& wreck : save.wrecks) {
    if (wreck.log.raft_turns) {
      pin(wreck.position, RED, 5);
    }
  }
  if (detail < 1) {
    pin(save.player, kSea, 5);
  }
  std::vector<Rectangle> labels;
  auto label = [&](Vec at, const std::string& name) {
    auto n = place(at);
    if (detail < 1 && n.z < .33f) {
      return;
    }
    auto pt = AtlasScreen(save, ui, at);
    Rectangle box{pt.x + 8, pt.y - 13, Measure(name, 15) + 16, 26};
    if (box.y < 74 || box.y + 26 > h - 74 || box.x + box.width > w ||
        std::any_of(labels.begin(), labels.end(), [&](Rectangle other) {
          return CheckCollisionRecs(box, other);
        })) {
      return;
    }
    labels.push_back(box);
    DrawRectangleRounded(box, .36f, 6, {7, 27, 34, 217});
    Text(name, box.x + 8, box.y + 4, 15, kBrass);
  };
  for (const auto& p : save.ports) {
    if (p.hull && p.phase != "berth" && OwnsCity(save, p.city)) {
      label(p.position, ShipName(save, p));
    }
  }
  for (int i = 0; i < 3; ++i) {
    const auto peak = save.coasts[i].summit;
    if (peak.y) {
      label(peak, FeatureName(save, i, 2) + " · " +
                      std::to_string(SummitHeight(save, peak)) + " m");
    }
    if (save.survey_camps[i].y) {
      label(save.survey_camps[i],
            FeatureName(save, i, save.coasts[i].stage ? 4 : 0));
    }
  }
  for (const auto& town : Settlements()) {
    if (detail < 1) {
      label(town.pos, town.name);
    }
  }
  if (radius < std::hypot(w, h) / 2) {
    DrawRing(center, radius - 1, radius + 1, 0, 360, 240, {112, 203, 219, 220});
    DrawRing(center, radius + 8, radius + 9, 0, 360, 240, kBrass);
    for (int i = 0; i < 120; ++i) {
      const Vec dir{std::cos(i * PI / 60), std::sin(i * PI / 60)};
      DrawLineEx(
          {center.x + dir.x * (radius + 9), center.y + dir.y * (radius + 9)},
          {center.x + dir.x * (radius + (i % 5 ? 13 : 18)),
           center.y + dir.y * (radius + (i % 5 ? 13 : 18))},
          1, kBrass);
    }
  }
  EndScissorMode();
  if ((w / 2 - radius) > 250) {
    const auto x = 36.f;
    const auto top = h * .37f;
    Text(Tr("Turn") + " " + std::to_string(save.turn), x, top, 21, kBrass);
    Text(Tr("Equator") + " · " + std::to_string(int(save.Meridian() * 2)), x,
         top + 37, 16, kSea);
    DrawLine(x, top + 72, x + 188, top + 72, {177, 147, 98, 170});
    if (!save.reports.empty()) {
      Text(Tr("Last voyage"), x, top + 92, 16, kSea);
      Wrapped(save.reports.back().ship, x, top + 120, 200, 18, kBrass, 3);
    }
    const float right = w - 222;
    Text(Tr("Coordinates"), right, top, 20, kBrass);
    auto coord = [](float angle, const char* positive, const char* negative) {
      return std::to_string(int(std::round(std::abs(angle) * RAD2DEG))) + "° " +
             (angle < 0 ? negative : positive);
    };
    Text(coord(tilt, "N", "S") + "  " + coord(ui.globe_angles.x, "E", "W"),
         right, top + 37, 17, kSea);
    DrawLine(right, top + 72, right + 185, top + 72, {177, 147, 98, 170});
    const auto at = AtlasPoint(save, ui.globe_angles);
    const bool known = std::abs(at.y) < 100000;
    Text(known ? Tr(BiomeName(BiomeAt(at, save.seed))) : Tr("Uncharted"), right,
         top + 92, 17, kBrass);
    if (known && ChartDepth(at, save.seed) > 0) {
      Text(std::to_string(ChartDepth(at, save.seed)) + " m", right, top + 122,
           16, kSea);
    }
  }
  DrawRing(center, 4, 5, 0, 360, 24, {249, 225, 171, 210});
  Text(Tr("Planet") + "  /  " +
           std::to_string(kPlanets.at(save.planet).turns / 1000) + "k " +
           Tr("turns"),
       32, 21, 24, kBrass);
  const auto hint = Tr(
      detail == 1 ? "Drag: pan · F6: nearest ridge · Wheel or +/-: zoom"
                  : "Drag or arrows: rotate · Click town or Enter · +/-: zoom");
  LedgerText(hint, {w * .32f, 12, w * .54f, 42}, 16, kSea, false);
  LedgerText(std::to_string(int(ui.globe_zoom * 100)) + " %",
             {w * .86f, 12, w * .13f, 42}, 18, kBrass);
  DrawLine(30, 62, w - 30, 62, {134, 140, 107, 185});
  DrawLine(30, h - 72, w - 30, h - 72, {134, 140, 107, 185});
}

void Renderer::DrawMap(const Save& save, const Ui& ui, const Camera2D&,
                       Rectangle box, bool large, bool show_viewport) {
  const bool submerged = ui.map_layer_override < 0
                             ? save.submerged
                             : static_cast<bool>(ui.map_layer_override);
  const bool visibility_tint = submerged && show_viewport && !large;
  auto& cache = maps_[large ? 1 : 0];
  Vec desired = large ? ui.map_center
                      : Vec{std::floor(save.player.x / 384) * 384,
                            std::floor(save.player.y / 384) * 384};
  float range = large ? ui.map_range : 2100;
  const int kPixels = large ? (range < 1800 ? 768 : 512) : 256;
  if (cache.seed != save.seed || cache.refresh < 0 ||
      ui.time - cache.refresh > .3 || cache.submerged != submerged ||
      cache.range != range || cache.pixels != kPixels ||
      cache.visibility_tint != visibility_tint ||
      cache.overlay != ui.map_overlay || Length(cache.center - desired) > 1) {
    if (cache.pixels != kPixels && cache.texture.id) {
      UnloadTexture(cache.texture);
      cache.texture = {};
    }
    cache.pixels = kPixels;
    cache.overlay = ui.map_overlay;
    cache.seed = save.seed;
    cache.center = desired;
    cache.range = range;
    cache.refresh = ui.time;
    cache.submerged = submerged;
    cache.visibility_tint = visibility_tint;
    Image image = GenImageColor(kPixels, kPixels, {11, 19, 22, 255});
    const auto& explored = save.explored_underwater;
    auto point = [&](Vec position) {
      return Vector2{
          (position.x - cache.center.x + range) / (2 * range) * kPixels,
          (position.y - cache.center.y + range) / (2 * range) * kPixels};
    };
    if (large) {
      constexpr int block = 4;
      for (int y = 0; y < kPixels; y += block) {
        for (int x = 0; x < kPixels; x += block) {
          Vec position{
              cache.center.x - range + (x + block * .5f) / kPixels * range * 2,
              cache.center.y - range + (y + block * .5f) / kPixels * range * 2};
          if (!submerged || ExploredAt(explored, position)) {
            ImageDrawRectangle(&image, x, y, block, block,
                               LandColor(position, save, submerged));
          }
        }
      }
    }
    auto low = MapCell(cache.center - Vec{range, range}),
         high = MapCell(cache.center + Vec{range, range});
    // At wide zoom the block raster above is sufficient. No cell-sized
    // decoration can be visible, even for an entire circumnavigation.
    const bool draw_cells =
        !large || (!submerged && kMapCellSize * kPixels > 4 * range);
    for (int y = low.y; draw_cells && y <= high.y; y++) {
      for (int x = low.x; x <= high.x; x++) {
        Coord coord{x, y};
        Vec world{(x + .5f) * kMapCellSize, (y + .5f) * kMapCellSize};
        if (submerged && !explored.contains(coord)) {
          continue;
        }
        auto a = point({x * kMapCellSize, y * kMapCellSize}),
             b = point({(x + 1) * kMapCellSize, (y + 1) * kMapCellSize});
        int left = static_cast<int>(std::floor(a.x)),
            top = static_cast<int>(std::floor(a.y)),
            right = static_cast<int>(std::ceil(b.x)),
            bottom = static_cast<int>(std::ceil(b.y));
        if (!large) {
          ImageDrawRectangle(&image, left, top, right - left, bottom - top,
                             LandColor(world, save, submerged));
        }
        auto terrain = TerrainAt(world, save.seed);
        if (!submerged && terrain == Terrain::kForest && !PathAt(world) &&
            ObjectId(x, y, save.seed) % 5 == 0 && right - left >= 4) {
          int cx = (left + right) / 2, cy = (top + bottom) / 2;
          ImageDrawTriangle(
              &image, {static_cast<float>(cx), static_cast<float>(cy - 2)},
              {static_cast<float>(cx - 2), static_cast<float>(cy + 2)},
              {static_cast<float>(cx + 2), static_cast<float>(cy + 2)},
              {41, 74, 48, 255});
        }
        // Neighboring cells share edges; shore boundaries follow the actual
        // terrain.
        if (!large &&
            (terrain == Terrain::kDeep || terrain == Terrain::kShallow)) {
          auto above = TerrainAt(world - Vec{0, kMapCellSize}, save.seed),
               side = TerrainAt(world - Vec{kMapCellSize, 0}, save.seed);
          if (above == Terrain::kForest || above == Terrain::kSand) {
            ImageDrawLine(&image, left, top, right, top, {220, 203, 154, 255});
          }
          if (side == Terrain::kForest || side == Terrain::kSand) {
            ImageDrawLine(&image, left, top, left, bottom,
                          {220, 203, 154, 255});
          }
        }
      }
    }
    if (!submerged) {
      for (const auto& road : save.roads) {
        for (size_t i = 1; i < road.points.size(); ++i) {
          ImageDrawLineEx(
              &image, point(road.points[i - 1]), point(road.points[i]),
              std::max(1, static_cast<int>(44 / (range * 2) * kPixels)),
              {171, 137, 88, 255});
        }
      }
      for (const auto& f : save.facilities) {
        auto p = point(f.position);
        ImageDrawRectangle(&image, static_cast<int>(p.x) - 2,
                           static_cast<int>(p.y) - 2, 5, 5,
                           {208, 175, 105, 255});
      }
    }
    if (!submerged) {
      for (size_t city = 0; city < Settlements().size(); city++) {
        auto& town = Settlements()[city];
        auto center = point(town.pos);
        if (center.x < -25 || center.y < -25 || center.x > kPixels + 25 ||
            center.y > kPixels + 25) {
          continue;
        }
        auto& type = GetContent().towns[town.type];
        Color roof{static_cast<uint8_t>(type.color[0]),
                   static_cast<uint8_t>(type.color[1]),
                   static_cast<uint8_t>(type.color[2]), 255};
        float unit = std::max(2.f, 190.f / (range * 2) * kPixels);
        ImageDrawRectangle(&image, static_cast<int>(center.x - unit * 2.5f),
                           static_cast<int>(center.y - 1),
                           static_cast<int>(unit * 5), 2, {181, 151, 101, 255});
        for (int i = 0; i < 5 + town.rarity; i++) {
          float angle = i * 6.2831853f / (5 + town.rarity);
          int x = static_cast<int>(center.x + std::cos(angle) * unit * 2),
              y = static_cast<int>(center.y + std::sin(angle) * unit * 2);
          ImageDrawRectangle(&image, x - 2, y, 5, 4, {202, 179, 137, 255});
          ImageDrawTriangle(
              &image, {static_cast<float>(x - 3), static_cast<float>(y)},
              {static_cast<float>(x + 2), static_cast<float>(y - 3)},
              {static_cast<float>(x + 5), static_cast<float>(y)}, roof);
        }
        ImageDrawRectangle(
            &image, static_cast<int>(center.x) - unit,
            static_cast<int>(center.y) - unit, unit * 2, unit * 2,
            OwnsCity(save, static_cast<int>(city)) ? Color{224, 204, 131, 255}
                                                   : roof);
        for (auto& wall : save.walls) {
          if (wall.city == static_cast<int>(city) && WallSolid(wall)) {
            ImageDrawLineV(&image, point(wall.a), point(wall.b),
                           {207, 193, 153, 255});
          }
        }
      }
    }
    // Sonar coverage applies only to the seabed.
    for (int y = 0; submerged && y < kPixels; y++) {
      for (int x = 0; x < kPixels; x++) {
        Vec world{cache.center.x - range + (x + .5f) / kPixels * range * 2,
                  cache.center.y - range + (y + .5f) / kPixels * range * 2};
        if (!ExploredAt(explored, world)) {
          ImageDrawPixel(&image, x, y, {11, 19, 22, 255});
        } else if (visibility_tint) {
          if (!VisibleAt(save, world, submerged)) {
            auto* colors = static_cast<Color*>(image.data);
            auto& color = colors[y * kPixels + x];
            color.r = static_cast<uint8_t>(color.r * .64f);
            color.g = static_cast<uint8_t>(color.g * .64f);
            color.b = static_cast<uint8_t>(color.b * .64f);
          }
        }
      }
    }
    if (cache.texture.id) {
      UpdateTexture(cache.texture, image.data);
    } else {
      cache.texture = LoadTextureFromImage(image);
      SetTextureFilter(cache.texture, TEXTURE_FILTER_POINT);
    }
    UnloadImage(image);
  }
  auto map_pos = [&](Vec position) {
    return Vector2{box.x + (position.x - cache.center.x + cache.range) /
                               (2 * cache.range) * box.width,
                   box.y + (position.y - cache.center.y + cache.range) /
                               (2 * cache.range) * box.height};
  };
  DrawTexturePro(cache.texture,
                 {0, 0, static_cast<float>(cache.pixels),
                  static_cast<float>(cache.pixels)},
                 box, {0, 0}, 0, WHITE);
  BeginScissorMode(static_cast<int>(box.x), static_cast<int>(box.y),
                   static_cast<int>(box.width), static_cast<int>(box.height));
  if (!submerged && large) {
    for (int city = 0; city < static_cast<int>(Settlements().size()); ++city) {
      for (int segment = 0; segment < 96; ++segment) {
        float a = segment * 6.2831853f / 96,
              b = (segment + 1) * 6.2831853f / 96;
        Vec p = Settlements()[city].pos +
                Vec{std::cos(a), std::sin(a)} * CityRadius(save, city);
        Vec q = Settlements()[city].pos +
                Vec{std::cos(b), std::sin(b)} * CityRadius(save, city);
        DrawLineEx(map_pos(p), map_pos(q), 1.5f,
                   OwnsCity(save, city) ? Color{194, 210, 126, 230}
                                        : Color{195, 158, 104, 210});
      }
    }
  }
  if (!submerged) {
    for (const auto water : save.freshwater) {
      if (water.y) {
        DrawCircleV(map_pos(water), 5, SKYBLUE);
      }
    }
    for (int region = 0; region < 3; ++region) {
      const auto camp = save.survey_camps[region];
      const auto& coast = save.coasts[region];
      for (const auto* ship : coast.fleet.Ships()) {
        const auto& fleet = *ship;
        if (fleet.hull && fleet.destination >= 0) {
          DrawCircleV(map_pos(fleet.position), 4, ORANGE);
        }
      }
      if (!camp.y) {
        continue;
      }
      const auto site = map_pos(camp);
      if (large) {
        Text(FeatureName(save, region, coast.stage ? 4 : 0) + " · " +
                 Tr(ColonyStage(coast)),
             site.x + 10, site.y - 12, 15, GOLD);
        if (coast.summit.y) {
          const auto peak = map_pos(coast.summit);
          Text(FeatureName(save, region, 2), peak.x, peak.y, 15, WHITE);
        }
        if (save.circuits[region] >= 0) {
          const auto strait = map_pos({camp.x - 6200, -34600});
          Text(FeatureName(save, region, 3), strait.x, strait.y, 15, SKYBLUE);
        }
        if (save.freshwater[region].y) {
          const auto river = map_pos(save.freshwater[region]);
          Text(FeatureName(save, region, 1), river.x + 8, river.y - 10, 15,
               SKYBLUE);
        }
      }
      DrawTriangle({site.x, site.y - 8}, {site.x - 7, site.y + 5},
                   {site.x + 7, site.y + 5}, GOLD);
    }
    for (const auto& p : save.ports) {
      if (!p.construction || p.hull) {
        const auto berth = map_pos(p.dock);
        DrawRectangleV({berth.x - 4, berth.y - 4}, {8, 8}, {219, 165, 83, 255});
      }
      if (p.hull) {
        const auto ship = map_pos(p.position);
        if (large && p.IsSurvey() && OwnsCity(save, p.city)) {
          for (int index : p.stations) {
            // Only show ordered stations, not hidden shoreline detours.
            DrawCircleV(map_pos(p.course.at(index)), 4, {248, 196, 86, 255});
          }
        }
        DrawTriangle({ship.x, ship.y - 7}, {ship.x - 5, ship.y + 4},
                     {ship.x + 5, ship.y + 4},
                     p.IsSurvey() ? Color{248, 196, 86, 255}
                                  : Color{133, 229, 226, 255});
      }
      if (p.cargo && (p.phase == "loading" || p.phase == "unloading" ||
                      p.phase == "ashore" || p.phase == "recall")) {
        DrawCircleV(map_pos(p.consignment), 3, {254, 220, 117, 255});
      }
    }
    for (const auto& wreck : save.wrecks) {
      const auto site = map_pos(wreck.position);
      if (wreck.log.raft_turns) {
        DrawCircleV(site, 7, GOLD);
        DrawCircleV(site, 4, {38, 69, 76, 255});
        if (large) {
          Text(Tr("Life raft") + " · " + std::to_string(wreck.log.raft_turns),
               site.x + 10, site.y - 8, 16, GOLD);
        }
        continue;
      }
      DrawLineEx({site.x - 4, site.y - 4}, {site.x + 4, site.y + 4}, 2, RED);
      DrawLineEx({site.x + 4, site.y - 4}, {site.x - 4, site.y + 4}, 2, RED);
    }
  }
  auto player = map_pos(save.player);
  DrawCircleV(player, 4, {248, 221, 141, 255});
  DrawCircleLines(static_cast<int>(player.x), static_cast<int>(player.y), 6,
                  {30, 39, 31, 255});
  if (submerged) {
    DrawCircleLines(static_cast<int>(player.x), static_cast<int>(player.y),
                    650 / (2 * cache.range) * box.width, {123, 208, 216, 180});
  }
  if (large && !submerged) {
    for (size_t i = 0; i < Settlements().size(); i++) {
      const bool contacted = save.relations[i].discovered || OwnsCity(save, i);
      auto point = map_pos(Settlements()[i].pos);
      Color color =
          ui.map_overlay == 1 && contacted
              ? (OwnsCity(save, i)               ? Color{166, 214, 124, 255}
                 : save.relations[i].opinion < 0 ? Color{229, 133, 116, 255}
                                                 : Color{236, 207, 143, 255})
              : Color{235, 227, 195, 255};
      std::string label = Settlements()[i].name;
      if (ui.map_overlay == 1 && contacted) {
        label +=
            " · " + std::string(OwnsCity(save, i)
                                    ? "yours"
                                    : TreatyName(save.relations[i].treaty));
      }
      if (ui.map_overlay == 2 && contacted) {
        const auto& type = GetContent().towns[Settlements()[i].type];
        label += " · " + type.name;
        for (int good : type.goods) {
          label += " / " + std::string(GoodName(good));
        }
      }
      DrawCircleV(point, 5, color);
      Wrapped(label, point.x + 10, point.y + 12, 270, 16, color, 2);
    }
  }
  if (large && ui.map_overlay == 2) {
    for (const auto& [id, site] : save.known_deposits) {
      if (site.underwater != submerged || save.harvested.contains(id)) {
        continue;
      }
      auto p = map_pos(site.position);
      Icon(save.known_goods[site.good] ? "good_" + std::to_string(site.good)
                                       : "good_1",
           {p.x - 8, p.y - 8, 16, 16});
    }
  }
  for (size_t i = 0; i < save.map_notes.size(); i++) {
    const auto& note = save.map_notes[i];
    if (note.underwater != submerged) {
      continue;
    }
    auto p = map_pos(note.position);
    DrawCircleV(p, 8, {221, 173, 92, 255});
    DrawCircleV(p, 3, {48, 59, 42, 255});
    if (large) {
      Wrapped(note.title, p.x + 12, p.y - 12, 190, 16, {240, 210, 151, 255}, 1);
    }
  }
  EndScissorMode();
  DrawRectangleLinesEx(box, 1, {146, 169, 145, 255});
}
void Renderer::DrawSavedMap(const Save& save, Rectangle box, int layer) {
  const bool submerged = layer < 0 ? save.submerged : static_cast<bool>(layer);
  const auto& cells = submerged ? save.explored_underwater : save.explored;
  Vec low = save.player, high = save.player;
  for (auto cell : cells) {
    Vec position{cell.x * kMapCellSize, cell.y * kMapCellSize};
    low.x = std::min(low.x, position.x);
    low.y = std::min(low.y, position.y);
    high.x = std::max(high.x, position.x + kMapCellSize);
    high.y = std::max(high.y, position.y + kMapCellSize);
  }
  Ui ui;
  ui.map_layer_override = layer;
  ui.map_center = (low + high) * .5f;
  ui.map_range =
      std::max(700.f, std::max(high.x - low.x, high.y - low.y) * .55f);
  ui.time = GetTime();
  Camera2D camera{};
  camera.zoom = 1;
  DrawMap(save, ui, camera, box, true, false);
}

}  // namespace frontier
