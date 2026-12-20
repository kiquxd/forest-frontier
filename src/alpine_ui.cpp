#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "adventure.hpp"
#include "alpine.hpp"
#include "careers.hpp"
#include "discoveries.hpp"
#include "input.hpp"
#include "nation.hpp"
#include "ocean.hpp"
#include "politics.hpp"
#include "render.hpp"

namespace frontier {
namespace {
constexpr Color kCream{249, 236, 198, 255};
constexpr Color kGold{244, 187, 86, 255};
constexpr Color kSea{104, 212, 191, 255};
constexpr Color kInk{14, 35, 43, 255};
constexpr Color kSlate{35, 65, 71, 255};
void Tent(Vector2 p, float scale) {
  const Vector2 peak{p.x, p.y - 22 * scale};
  for (float sign : {-1.f, 1.f}) {
    const Vector2 stake{p.x + sign * 31 * scale, p.y + 2 * scale};
    DrawLineEx(peak, stake, 1, Fade(kCream, .74f));
    DrawCircleV(stake, scale * 1.35f, kInk);
  }
  DrawTriangle({p.x, p.y - 22 * scale}, {p.x - 24 * scale, p.y},
               {p.x + 27 * scale, p.y}, kGold);
  DrawTriangle({p.x, p.y - 22 * scale}, {p.x - 5 * scale, p.y},
               {p.x + 27 * scale, p.y}, {190, 82, 43, 255});
  DrawTriangle({p.x - 6 * scale, p.y - 12 * scale}, {p.x - 14 * scale, p.y},
               {p.x - 6 * scale, p.y}, kInk);
  DrawLineEx(peak, {p.x - 5 * scale, p.y}, 1.2f * scale, Fade(kInk, .6f));
  const Vector2 fire{p.x + 32 * scale, p.y - 3};
  const float flicker = std::sin(GetTime() * 7);
  DrawCircleGradient(fire.x, fire.y, scale * (19 + flicker), Fade(ORANGE, .6f),
                     BLANK);
  DrawTriangle({fire.x + flicker * scale, fire.y - 10 * scale},
               {fire.x - 4 * scale, fire.y + 2},
               {fire.x + 4 * scale, fire.y + 2}, ORANGE);
  DrawCircleV(fire, scale * 2.7f, kCream);
}
// Project a fan of spurs and gullies from the summit. The route and the
// relief share the same transform, including when inspecting a high camp.
struct RidgeCamera {
  Rectangle view;
  float zoom;
  float focus;
  float pan;
  float phase;
  float Trail(float t) const {
    return .55f + (1 - t) * (-.30f + .065f * std::sin(t * 16 + phase) +
                             .026f * std::sin(t * 34));
  }
  Vector2 Project(float u, float altitude) const {
    const float cx = std::lerp(.5f, Trail(focus) + pan, 1 - 1 / zoom);
    const float cy = std::lerp(.49f, focus, 1 - 1 / zoom);
    return {view.x + view.width * (.5f + (u - cx) * zoom),
            view.y + view.height * (.5f + (cy - altitude) * .82f * zoom)};
  }
};
void DrawRelief(const Mountain& peak, const RidgeCamera& camera, bool night) {
  constexpr int kRows = 26;
  constexpr int kFaces = 18;
  struct Vertex {
    Vector2 screen;
    float snow;
    float altitude;
  };
  const auto vertex = [&](int row, int col) {
    const auto key = ObjectId(row, col, peak.seed);
    const float t = float(row) / kRows;
    const float v = (col - kFaces * .5f) / (kFaces * .5f);
    const float spur = std::sin(col * 2.7f + camera.phase);
    const float bend =
        std::sin(12 * t + camera.phase) * .055f + std::sin(26 * t) * .018f;
    const float spread = std::pow(1 - t, .83f);
    const float jag = (int(key % 101) - 50) * .00072f;
    const float u = .55f + spread * (v * .68f + bend + jag);
    const float altitude =
        t + spread * (spur * .10f + jag - .15f * std::abs(v)) +
        std::sin(PI * t) * std::abs(v) * (.08f * std::sin(18 * t + col) - .1f);
    const float snow = altitude + .085f * spur + .0013f * ((key >> 9) % 100);
    return Vertex{camera.Project(u, altitude), snow, altitude};
  };
  const float snowline = std::clamp(3800.f / peak.height, .59f, 1.18f);
  const auto face = [&](Vertex a, Vertex b, Vertex c, float light,
                        uint64_t key) {
    const float altitude = (a.altitude + b.altitude + c.altitude) / 3;
    const bool snowy = (a.snow + b.snow + c.snow) / 3 > snowline;
    const bool forest = altitude < std::min(.34f, 1300.f / peak.height);
    Color shade = forest ? Color{47, 83, 70, 255} : Color{63, 77, 97, 255};
    Color lit = forest ? Color{159, 167, 95, 255} : Color{198, 164, 132, 255};
    if (snowy) {
      shade = {102, 143, 179, 255};
      lit = {255, 251, 232, 255};
    }
    Color ink = ColorLerp(shade, lit, std::clamp(light, 0.f, 1.f));
    if (night) {
      ink = ColorLerp(ink, {19, 35, 67, 255}, .54f);
    }
    auto p = a.screen, q = b.screen, r = c.screen;
    if ((q.x - p.x) * (r.y - p.y) > (q.y - p.y) * (r.x - p.x)) {
      std::swap(q, r);
    }
    DrawTriangle(p, q, r, ink);
    if (forest && key % 3 == 0) {
      const float size = (4 + key % 9) * std::sqrt(camera.zoom);
      const Vector2 root{(p.x + q.x + r.x) / 3, (p.y + q.y + r.y) / 3};
      DrawTriangle({root.x, root.y - size}, {root.x - size * .34f, root.y},
                   {root.x + size * .34f, root.y},
                   night ? kInk : Color{30, 65, 56, 255});
    }
  };
  std::array<Vertex, kFaces + 1> lower{};
  for (int row = -5; row <= kRows; ++row) {
    std::array<Vertex, kFaces + 1> upper;
    for (int col = 0; col <= kFaces; ++col) {
      upper[col] = vertex(row, col);
    }
    if (row > -5) {
      for (int col = 0; col < kFaces; ++col) {
        const auto key = ObjectId(row, col, peak.seed);
        const float aspect =
            .46f + .32f * std::sin(col * 2.7f + camera.phase + 1.4f) +
            (col < 9 ? .12f : -.15f) + .0018f * (int(key % 101) - 50);
        face(upper[col], lower[col], lower[col + 1], aspect, key);
        face(upper[col], lower[col + 1], upper[col + 1], aspect + .15f,
             key >> 11);
      }
    }
    lower = upper;
  }
}
void RidgeView(const Save& s, Ui& ui, Rectangle box, const Mountain& peak,
               const RopeTeam* team, float progress, int known) {
  BeginScissorMode(int(box.x), int(box.y), int(box.width), int(box.height));
  const bool night = OceanConditions(peak.summit, s.seed, s.turn).night;
  const int count = PitchCount(peak);
  const auto ridge = s.alpine.records.find(peak.seed);
  int camp = 0;
  if (team && team->rest) {
    camp = team->stage;
  } else if (team && ridge != s.alpine.records.end()) {
    for (auto [stage, state] : ridge->second.camps) {
      if (state == team->state && stage <= team->stage) {
        camp = std::max(camp, stage);
      }
    }
  }
  const float anchor = ui.field_camp ? float(camp) / count : progress;
  if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) {
    ui.field_zoom = std::min(5.f, ui.field_zoom + .25f);
  }
  if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) {
    ui.field_zoom = std::max(1.f, ui.field_zoom - .25f);
  }
  if (IsKeyPressed(KEY_PAGE_UP) || IsKeyPressed(KEY_PAGE_DOWN)) {
    if (ui.field_follow) {
      ui.field_pan = anchor;
    }
    ui.field_follow = false;
    ui.field_camp = false;
    ui.field_pan = std::clamp(
        ui.field_pan + (IsKeyPressed(KEY_PAGE_UP) ? .1f : -.1f), 0.f, 1.f);
  }
  if (CheckCollisionPointRec(GetMousePosition(), box)) {
    ui.field_zoom =
        std::clamp(ui.field_zoom + GetMouseWheelMove() * .2f, 1.f, 5.f);
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
      if (ui.field_follow) {
        ui.field_pan = anchor;
      }
      ui.field_follow = false;
      ui.field_camp = false;
      ui.field_pan_x = std::clamp(
          ui.field_pan_x - GetMouseDelta().x /
                               (box.width * std::max(1.f, ui.field_zoom - 1)),
          -.6f, .6f);
      ui.field_pan = std::clamp(
          ui.field_pan + GetMouseDelta().y / (box.height * .82f *
                                              std::max(1.f, ui.field_zoom - 1)),
          0.f, 1.f);
    }
  }
  const RidgeCamera camera{box, ui.field_zoom,
                           ui.field_follow ? anchor : ui.field_pan,
                           ui.field_pan_x, float(peak.seed % 5)};
  const float zoom = std::sqrt(ui.field_zoom);
  const auto point = [&](float t, float side = 0.f) {
    return camera.Project(camera.Trail(t) + side, t);
  };
  DrawRectangleGradientV(
      box.x, box.y, box.width, box.height,
      night ? Color{14, 26, 54, 255} : Color{45, 116, 146, 255},
      night ? Color{77, 104, 121, 255} : Color{246, 216, 157, 255});
  DrawCircleV({box.x + box.width * .18f, box.y + 76}, 31,
              night ? RAYWHITE : kGold);
  for (int i = 0; i < 16; ++i) {
    const auto key = ObjectId(i, 0, peak.seed);
    const float x = box.x + i * box.width / 14;
    const float y = box.y + box.height * (.34f + .0034f * (key % 97));
    const float floor = box.y + box.height;
    const Color rock =
        night ? Color{40, 60, 82, 255} : Color{102, 139, 151, 255};
    DrawTriangle({x, y}, {x - 164, floor}, {x + 126, floor}, rock);
    DrawTriangle({x, y}, {x - 164, floor}, {x - 26, floor}, Fade(kInk, .39f));
    DrawTriangle({x, y}, {x - 34, std::lerp(y, floor, .21f)},
                 {x + 28, std::lerp(y, floor, .23f)},
                 Fade(kCream, night ? .35f : .68f));
    DrawTriangle({x, y}, {x - 34, std::lerp(y, floor, .21f)},
                 {x - 6, std::lerp(y, floor, .26f)}, Fade(kInk, .3f));
  }
  for (int i = 0; i < 22; ++i) {
    const float x = box.x + i * box.width / 20;
    const float floor = box.y + box.height;
    const float rise = 95 + ObjectId(i, 1, peak.seed) % 100;
    DrawTriangle({x, floor - rise}, {x - 190, floor}, {x + 129, floor},
                 night ? Color{26, 49, 60, 255} : Color{55, 97, 103, 255});
  }
  DrawRelief(peak, camera, night);
  const auto bend = [&](int i) {
    return (i % 2 ? 1.f : -1.f) * std::min(box.width * .021f, 17.f) * zoom *
           std::min(1.f, (count - i) * .32f);
  };
  for (int i = count - 1; i >= 0; --i) {
    const auto pitch =
        MountainPitch(peak, i, team ? team->lane : ui.field_lane);
    const float t = float(i) / count;
    const auto a = point(t), b = point(float(i + 1) / count);
    const auto key = ObjectId(i, pitch.surface, peak.seed);
    for (int j = 0; i <= known && i < count - 2 && j < 4; ++j) {
      const auto seed = ObjectId(i, j, key);
      const float x = (a.x + b.x) * .5f + (j % 2 ? 1 : -1) * zoom *
                                              (22 + float(seed % 35)) * (1 - t);
      const float y = std::lerp(a.y, b.y, float((seed >> 10) % 85) / 100);
      const float width = 3 + ((seed >> 16) % 10);
      DrawTriangle({x, y - 6}, {x - width, y}, {x + width, y + 4},
                   Fade(seed % 3 ? kInk : kCream, .19f));
      if (i <= known && pitch.surface / 8 == 0 && j % 3 == 0) {
        DrawTriangle({x, y - 24}, {x - 9, y}, {x + 9, y}, {23, 66, 59, 255});
      } else if (i <= known && pitch.surface / 8 >= 3 && j % 4 == 0) {
        DrawLineEx({x, y}, {x + width, y - 12}, 2, Fade(kCream, .6f));
        DrawTriangle({x - 9, y}, {x + 1, y + 7}, {x + width, y - 12},
                     Fade(kInk, .6f));
      } else if (i <= known && j % 3 == 0) {
        DrawTriangle({x + 2, y - 14}, {x - 13, y + 1}, {x + 11, y},
                     Fade(kInk, .42f));
        DrawTriangle({x + 2, y - 14}, {x - 13, y + 1}, {x, y - 2},
                     Fade(kCream, .34f));
      }
    }
    if (i <= known) {
      const Vector2 fork{(a.x + b.x) * .5f + bend(i), (a.y + b.y) * .5f};
      DrawLineEx(a, fork, 2, Fade(kCream, .65f));
      DrawLineEx(fork, b, 2, Fade(kCream, .65f));
      const bool direct =
          team ? (i < team->stage ? ((team->direct_pitches >> i) & 1)
                                  : team->lane)
               : ui.field_lane;
      if (!direct) {
        DrawLineEx(a, fork, 5, kInk);
        DrawLineEx(fork, b, 5, kInk);
        DrawLineEx(a, fork, 3, kGold);
        DrawLineEx(fork, b, 3, kGold);
      } else {
        DrawLineEx(a, b, 5, kInk);
        DrawLineEx(a, b, 3, kGold);
      }
      DrawCircleV(a, 4, kInk);
      DrawCircleV(a, 2, kGold);
      if (!(team && team->rest && team->stage == i) &&
          (i == 0 || (ridge != s.alpine.records.end() &&
                      ridge->second.camps.contains(i)))) {
        Tent({a.x + 30 * zoom, a.y}, .72f * zoom);
      }
    }
  }
  if (ridge != s.alpine.records.end() && ridge->second.ascents) {
    const auto top = point(1);
    DrawLineEx(top, {top.x, top.y - 41}, 3, kInk);
    DrawTriangle({top.x, top.y - 41}, {top.x, top.y - 25},
                 {top.x + 27, top.y - 35}, RED);
  }
  if (team) {
    const int stage = std::min(count - 1, int(progress * count));
    const auto a = point(float(stage) / count),
               b = point(float(stage + 1) / count);
    const float t = std::clamp(progress * count - stage, 0.f, 1.f);
    const float offset =
        team->lane ? 0 : bend(stage) * (1 - std::abs(2 * t - 1));
    const Vector2 at{std::lerp(a.x, b.x, t) + offset, std::lerp(a.y, b.y, t)};
    if (team->rest) {
      const float pad = zoom * 48;
      DrawTriangle({at.x - 14, at.y + 3}, {at.x + pad, at.y + zoom * 25},
                   {at.x + pad * 2.4f, at.y + 4}, Color{52, 57, 72, 255});
      DrawEllipse(
          at.x + pad, at.y + 4, pad * 1.35f, zoom * 9,
          night ? Color{109, 121, 147, 255} : Color{178, 183, 181, 255});
      DrawEllipse(at.x + pad, at.y + 4, pad * 1.18f, zoom * 6,
                  Fade(kInk, .42f));
      Tent({at.x + pad * 1.44f, at.y - 6 * zoom}, .8f * zoom);
      Tent({at.x + pad * .86f, at.y + 3}, 1.13f * zoom);
    }
    Vector2 last{};
    for (size_t j = 0; j < team->members.size(); ++j) {
      const Vector2 p{at.x - 16 * float(j), at.y + 11 * float(j)};
      if (j) {
        DrawLineEx(last, p, 2, kCream);
      }
      last = p;
      DrawLineEx({p.x, p.y - 8}, {p.x, p.y + 6}, 9, j ? kSea : ORANGE);
      DrawCircleV({p.x, p.y - 14}, 5, kCream);
      DrawRectangle(p.x - 6, p.y - 20, 12, 5, j ? kGold : MAROON);
      DrawLineEx({p.x, p.y + 4}, {p.x - 6, p.y + 13}, 3, kInk);
      DrawLineEx({p.x, p.y + 4}, {p.x + 6, p.y + 13}, 3, kInk);
      DrawLineEx({p.x + 4, p.y - 5}, {p.x + 12, p.y - 12}, 3, kInk);
    }
  }
  for (const auto& other : s.alpine.teams) {
    if (&other == team || other.peak.seed != peak.seed ||
        (other.state && !KnownState(s, other.state))) {
      continue;
    }
    const auto at = point(TeamProgress(other), .055f);
    if (other.rest) {
      Tent(at, .75f);
    }
    Vector2 last = at;
    for (size_t i = 0; i < other.members.size(); ++i) {
      Vector2 p{at.x - 13 * i, at.y + 8 * i};
      DrawLineEx(last, p, 2, kCream);
      DrawLineEx(p, {p.x, p.y - 11}, 7, other.state ? MAROON : kSea);
      DrawCircleV({p.x, p.y - 14}, 4, kGold);
      last = p;
    }
  }
  const bool storm =
      ObjectId(team ? team->stage : 0, int(s.turn / 3), peak.seed) % 11 == 0;
  if (storm) {
    DrawRectangleRec(box, Fade(kInk, .32f));
  }
  if (storm || peak.height >= 3500) {
    for (int i = 0; i < (storm ? 355 : 96); ++i) {
      DrawCircleV(
          {box.x + std::fmod(i * 173.f + float(GetTime()) * (storm ? 160 : 18),
                             box.width),
           box.y + std::fmod(i * 37.f + float(GetTime()) * (storm ? 91 : 29),
                             box.height)},
          1.4f, Fade(WHITE, .7f));
    }
  }
  EndScissorMode();
}
}  // namespace
void Renderer::DrawFieldJournal(World& world, Save& s, Ui& ui) {
  const float width = std::min(1180.f, GetScreenWidth() - 24.f);
  const float height = std::min(720.f, GetScreenHeight() - 20.f);
  const float x = (GetScreenWidth() - width) / 2,
              y = (GetScreenHeight() - height) / 2;
  const float right = width - 337;
  const bool planning = !s.turn_steps;
  const auto* person = GetCitizen(s, s.controlled_npc);
  const int city = person ? person->city : s.home_city;
  DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(kInk, .88f));
  DrawRectangleRounded({x, y, width, height}, .035f, 8, kInk);
  DrawRectangleRoundedLinesEx({x, y, width, height}, .035f, 8, 2, kGold);
  auto line = [&](std::string value, float left, float top, float w,
                  Color color = kCream, float size = 17) {
    LedgerText(Tr(value), {x + left, y + top, w, 26}, size, color, false);
  };
  auto button = [&](std::string title, float left, float top, float w,
                    std::string id, bool enabled = true, bool active = false) {
    Rectangle box{x + left, y + top, w, 33};
    DrawRectangleRounded(box, .22f, 6, active ? kGold : kSlate);
    if (UiFocused(box) || CheckCollisionPointRec(GetMousePosition(), box)) {
      DrawRectangleRoundedLinesEx(box, .22f, 6, 2, kGold);
    }
    LedgerText(Tr(title), box, 16, active ? kInk : enabled ? kCream : GRAY);
    return UiActivate(box, enabled, "field:" + id);
  };
  const std::array tabs{"Expeditions", "Mountain watch", "Discoveries",
                        "Stores & records", "Newspapers"};
  const float tab = (width - 116) / tabs.size();
  for (int i = 0; i < int(tabs.size()); ++i) {
    if (button(tabs[i], 18 + i * tab, 16, tab - 6, "page" + std::to_string(i),
               true, i == ui.field_page)) {
      ui.field_page = i;
      ui.field_status.clear();
      return;
    }
  }
  if (button("Close", width - 94, 16, 76, "close")) {
    ui.field_page = -1;
    return;
  }
  line(ui.field_status.empty() ? "F6 / F7   ·   Tab / arrows   ·   Enter   ·   "
                                 "+/-   ·   PgUp/Dn   ·   Esc"
                               : ui.field_status,
       22, height - 48, width - 215, kGold, 15);
  if (button(planning ? "End turn" : "Resolving", width - 176, height - 51, 155,
             "turn", planning)) {
    RequestEndTurn(world, s, ui);
    if (ui.government) {
      ui.field_page = -1;
    }
    return;
  }
  auto act = [&](Action action) { ui.field_status = action.message; };
  if (ui.field_page == 4) {
    struct Story {
      const Finding* finding;
      Edition edition;
    };
    std::vector<Story> stories;
    for (const auto& [key, f] : s.registry.entries) {
      if (f.state) {
        continue;
      }
      if (!ui.international) {
        stories.push_back({&f, {f.city, f.author, f.date, true}});
      } else {
        for (const auto& edition : f.editions) {
          stories.push_back({&f, edition});
        }
      }
    }
    std::stable_sort(stories.begin(), stories.end(),
                     [](const auto& a, const auto& b) {
                       return a.edition.turn > b.edition.turn;
                     });
    DrawRectangle(x + 20, y + 65, width - 40, height - 134,
                  {226, 205, 158, 255});
    if (button(ui.international ? "International" : "Local edition", 40, 85,
               200, "edition")) {
      ui.international = !ui.international;
      ui.field_issue = 0;
      return;
    }
    if (stories.empty()) {
      line("No articles yet", 45, 160, width - 100, kInk);
      return;
    }
    ui.field_issue %= int(stories.size());
    const auto& story = stories[ui.field_issue];
    const auto& issue = story.edition;
    const auto& f = *story.finding;
    line(Settlements()[issue.publisher].name + " Herald", 265, 82, width - 325,
         kInk, 27);
    DrawLineEx({x + 40, y + 136}, {x + width - 40, y + 136}, 3, kInk);
    line(Tr("Turn") + " " + std::to_string(issue.turn) + "   /   " +
             std::to_string(ui.field_issue + 1) + " of " +
             std::to_string(stories.size()),
         44, 145, width - 90, kInk);
    line(f.subject, 44, 189, width - 90, kInk, 28);
    if (issue.writer >= 0) {
      ResidentPortrait(s, issue.writer, {x + 89, y + 278}, 38);
    }
    line("By " + ResidentName(s, issue.writer), 148, 248, width - 200, kInk,
         20);
    line("Field report · " + ResidentName(s, f.author) + " · Turn " +
             std::to_string(f.date),
         148, 282, width - 200, kInk);
    if (width > 800 && f.ridge) {
      DrawLineEx({x + width * .59f, y + 221}, {x + width * .59f, y + 365}, 1,
                 Fade(kInk, .45f));
      line("FROM THE HIGH COUNTRY", width * .62f, 223, width * .33f, kInk, 20);
      line("Surveyors found exposed rock halfway", width * .62f, 265,
           width * .34f, kInk);
      line("up the climb. A mining party will need", width * .62f, 292,
           width * .34f, kInk);
      line("a hoist to bring down more than a sample.", width * .62f, 319,
           width * .34f, kInk);
    }
    line(issue.coordinates
             ? "Survey location · " + std::to_string(int(f.site.x)) + " / " +
                   std::to_string(int(f.site.y))
             : "The expedition has withheld the location.",
         44, 335, width - 95, kInk, 19);
    if (height >= 595) {
      const float foot = y + height - 148;
      BeginScissorMode(int(x + 40), int(y + 380), int(width - 80),
                       int(height - 524));
      for (int i = 0; i < 24; ++i) {
        const float left = x + 40 + i * (width - 80) / 23;
        const float rise =
            25 + Hash(uint64_t(i) + issue.turn + issue.publisher) % 107;
        DrawTriangle({left, foot - rise}, {left - 92, foot}, {left + 93, foot},
                     i % 2 ? kSlate : kInk);
        DrawTriangle({left, foot - rise}, {left - 92, foot}, {left, foot},
                     Fade(kCream, .23f));
      }
      EndScissorMode();
    }
    if (button("<", 40, height - 119, 52, "older")) {
      ui.field_issue = (ui.field_issue + stories.size() - 1) % stories.size();
    }
    if (button(">", 105, height - 119, 52, "newer")) {
      ++ui.field_issue;
    }
    if (issue.coordinates &&
        button("Atlas", 175, height - 119, 105, "article-map")) {
      ui.field_page = -1;
      OpenAtlas(s, ui);
      ui.globe_angles = GlobeAngles(s, f.site);
      ui.globe_zoom = 18;
    }
    return;
  }
  if (ui.field_page == 2) {
    std::vector<std::string> entries;
    for (const auto& [key, f] : s.registry.entries) {
      if (!f.state || KnowsFinding(f, 0)) {
        entries.push_back(key);
      }
    }
    std::stable_sort(entries.begin(), entries.end(),
                     [&](const auto& a, const auto& b) {
                       const auto& left = s.registry.entries.at(a);
                       const auto& right = s.registry.entries.at(b);
                       if (left.released != right.released) {
                         return left.released > right.released;
                       }
                       return left.date > right.date;
                     });
    if (!entries.empty()) {
      ui.field_entry %= int(entries.size());
    }
    const float half = width * .5f;
    const float page = half - 102;
    const float margin = 62;
    const float foot = height - 140;
    const Color sepia{98, 50, 31, 255};
    ArchiveBinding(
        {x + 10, y + 60, width - 20, height - 131}, ui.field_entry,
        int(entries.size()), [&] {
          const float column = half + 40;
          const float spacing = std::min(1.13f, (foot - 98) / 392);
          auto row = [&](float at) { return 98 + (at - 72) * spacing; };
          auto action = [&](const std::string& title, float offset, float top,
                            float w, const std::string& id, bool enabled = true,
                            bool active = false) {
            Rectangle box{x + column + offset * page / 310, y + row(top),
                          w * page / 310, std::min(33.f, 34 * spacing)};
            const bool hover = UiFocused(box) ||
                               CheckCollisionPointRec(GetMousePosition(), box);
            const Color ink =
                enabled ? Color{33, 73, 66, 255} : Color{127, 103, 75, 255};
            DrawRectangleRounded(
                box, .15f, 5,
                active || hover ? ink : Fade(ink, enabled ? .105f : .035f));
            DrawRectangleRoundedLinesEx(box, .15f, 5, hover ? 2 : 1,
                                        Fade(ink, enabled ? .8f : .38f));
            LedgerText(Tr(title), box, 16, active || hover ? kCream : ink);
            return UiActivate(box, enabled, "field:" + id);
          };
          const std::string folio =
              entries.empty() ? ""
                              : std::to_string(ui.field_entry + 1) + " / " +
                                    std::to_string(entries.size());
          line(Tr("Field archive") + "    ·    " + folio, margin, 96, page,
               sepia, 20);
          DrawLineEx({x + margin, y + 132}, {x + margin + page, y + 132}, 1.5f,
                     sepia);
          DrawPoly({x + margin + page * .5f, y + 132}, 4, 5, 0, sepia);
          std::vector<int> contacts;
          for (int i = 0; i < int(s.owners.size()); ++i) {
            if (s.owners[i] > 0 && s.relations[i].discovered) {
              contacts.push_back(i);
            }
          }
          const int partner =
              contacts.empty() ? -1
                               : contacts[ui.field_partner % contacts.size()];
          const auto offer = ForeignOffer(s, partner);
          if (partner >= 0) {
            if (action(Settlements()[partner].name + "  >", 0, 238, 310,
                       "partner")) {
              ++ui.field_partner;
              return;
            }
            const auto& trust = s.registry.trust;
            const int score = trust.contains(s.owners[partner])
                                  ? trust.at(s.owners[partner])
                                  : 0;
            line("Press trust   ·   " + std::to_string(score) + " / 15", column,
                 row(273), page, sepia);
            if (!offer.empty()) {
              if (action(
                      "Buy · " + s.registry.entries.at(offer).subject + " · 12",
                      0, 416, 310, "buy:" + offer, planning)) {
                act(BuyReport(s, partner));
                return;
              }
            }
          }
          if (entries.empty()) {
            line("No findings yet", margin, 143, page, kInk);
            ArchivePlate({x + margin + page * .5f, y + height * .55f},
                         page * .39f, false);
            return;
          }
          const auto& key = entries[ui.field_entry];
          const auto& f = s.registry.entries.at(key);
          const std::array modes{"State secret", "Announced", "Restricted",
                                 "Open publication"};
          line(f.subject, margin, 149, page, kInk, 25);
          line(Tr(modes.at(int(f.access))) + "   ·   " + Tr("Turn") + " " +
                   std::to_string(f.date),
               margin, 187, page, sepia);
          line(KnownState(s, f.state)
                   ? (f.author >= 0 ? ResidentName(s, f.author) + "   /   "
                                    : "") +
                         StateName(s, f.state)
                   : "Independent discovery · original author unknown",
               margin, 220, page, kInk);
          line("X " + std::to_string(int(f.site.x)) + "    Y " +
                   std::to_string(int(f.site.y)),
               margin, 251, page, kInk);
          int total = 0;
          for (auto [state, paid] : f.readers) {
            total += paid;
          }
          line(f.state
                   ? "Private report · " +
                         std::to_string(f.readers.contains(0) ? f.readers.at(0)
                                                              : 0) +
                         " gold"
                   : "Licenses   ·   " + std::to_string(f.readers.size()) +
                         "     Income   ·   " + std::to_string(total) + " gold",
               margin, 283, page, kInk);
          std::string credits =
              f.reporter >= 0 ? "By " + ResidentName(s, f.reporter) : "";
          if (!f.state) {
            for (auto [state, paid] : f.readers) {
              if (KnownState(s, state)) {
                credits += " · " + StateName(s, state);
              }
            }
          }
          line(credits, margin, 315, page, sepia);
          int bottom = 349;
          for (int i = 0; i < int(f.log.size()) && bottom + 27 < foot; ++i) {
            line(f.log[f.log.size() - 1 - i], margin, bottom, page, kInk, 15);
            bottom += 28;
          }
          if (foot - bottom > 65) {
            ArchivePlate({x + margin + page * .5f, y + (foot + bottom) * .5f},
                         std::min(page * .44f, foot - bottom - 10),
                         f.ridge || f.subject.starts_with("Deposit:"));
          }
          const bool prev = button("<", margin, foot, 42, "prev") ||
                            IsKeyPressed(KEY_PAGE_UP);
          const bool next = button(">", margin + 48, foot, 42, "next") ||
                            IsKeyPressed(KEY_PAGE_DOWN);
          if (prev) {
            ui.field_entry =
                (ui.field_entry + entries.size() - 1) % entries.size();
          } else if (next) {
            ++ui.field_entry;
          }
          if (button("Atlas", margin + 96, foot, 78, "locate")) {
            ui.field_page = -1;
            OpenAtlas(s, ui);
            ui.globe_angles = GlobeAngles(s, f.site);
            ui.globe_zoom = 18;
            return;
          }
          if (f.subject == "Summit route" &&
              button("Plan ascent", margin + 180, foot,
                     std::min(140.f, page - 180), "plan:" + key, planning)) {
            ui.field_peak = MountainAt(s, f.site);
            ui.field_page = 0;
            return;
          }
          const bool queued = s.registry.queue.contains(key);
          const bool own = planning && !f.state &&
                           f.access != Disclosure::kOpen && !queued &&
                           f.until <= s.turn;
          line(Tr("Publication") + "   /   Prestige   ·   " +
                   std::to_string(s.registry.prestige),
               column, row(72), page - 24, sepia, 20);
          if (action(queued ? "Cancel publication" : "Announce only", 0, 110,
                     310, "announce:" + key,
                     planning && (queued || (own && f.released < 0)))) {
            act(ReleaseFinding(
                s, key, queued ? Disclosure::kSecret : Disclosure::kHeadline));
          }
          if (action("Publish coordinates", 0, 153, 310, "publish:" + key,
                     own)) {
            act(ReleaseFinding(s, key, Disclosure::kOpen));
          }
          const auto category = ReportCategory(f.subject);
          auto& policies = s.registry.policies;
          const auto mode = policies.contains(category) ? policies.at(category)
                                                        : Disclosure::kSecret;
          if (action("New " + category + " · " + Tr(modes.at(int(mode))) + " >",
                     0, 196, 310, "policy:" + category, planning,
                     mode != Disclosure::kSecret)) {
            if (mode == Disclosure::kOpen) {
              policies.erase(category);
            } else {
              policies[category] = mode == Disclosure::kSecret
                                       ? Disclosure::kHeadline
                                       : Disclosure::kOpen;
            }
          }
          if (contacts.empty()) {
            line("No foreign contacts", column, row(263), page, sepia);
            return;
          }
          const int state = s.owners[partner];
          const int bid = InformationBid(s, f, partner);
          const bool negotiate = own && bid && bid < 18 && f.readers.empty() &&
                                 !f.counters.contains(state);
          if (negotiate &&
              action("Ask " + std::to_string(std::min(18, bid + 3)), 219, 302,
                     91, "ask:" + key + ":" + std::to_string(partner))) {
            act(CounterReport(s, key, partner, std::min(18, bid + 3)));
            return;
          }
          if (action("Sell details · " + std::to_string(bid) + " gold", 0, 302,
                     negotiate ? 214 : 310,
                     "sell:" + key + std::to_string(partner), own && bid)) {
            act(ReleaseFinding(s, key, Disclosure::kLicensed, partner));
          }
          if (action(KnowsFinding(f, state) ? "Already informed"
                                            : "Share privately",
                     0, 340, 310, "share:" + key + std::to_string(partner),
                     own && !KnowsFinding(f, state))) {
            act(ReleaseFinding(s, key, Disclosure::kLicensed, partner, true));
          }
          if (action("Exclusive · 120 turns", 0, 378, 186, "exclusive:" + key,
                     own && bid && f.readers.empty())) {
            act(InformationDeal(s, key, partner, false));
          }
          if (action("Exchange", 191, 378, 119, "exchange:" + key,
                     own && !offer.empty() && !KnowsFinding(f, state))) {
            act(InformationDeal(s, key, partner, true));
          }
          if (f.ridge && !f.state) {
            const auto& ridge = s.alpine.records.at(f.ridge);
            const bool active = ridge.contract_end > s.turn;
            const std::string terms =
                active
                    ? "Joint sales · " + std::to_string(ridge.proceeds) +
                          " gold · until " + std::to_string(ridge.contract_end)
                    : "Joint hoist · 8 gold / 50% · 120 turns";
            if (action(terms, 0, offer.empty() ? 416 : 454, 310,
                       "joint:" + key + ":" + std::to_string(partner),
                       planning && !active && !ridge.hoist &&
                           KnowsFinding(f, state))) {
              act(JointMine(s, key, partner));
            }
          }
        });
    return;
  }
  if (ui.field_page == 3) {
    const int good = ui.field_sample % 12;
    const auto& store = s.alpine.samples;
    const int stock = store.contains(city) ? store.at(city)[good] : 0;
    line(Settlements()[city].name + "   /   Alpine store", 25, 82, right - 45,
         kGold, 23);
    if (button(MineralName(good) + " · " + std::to_string(stock) + "  >", 24,
               145, 255, "sample")) {
      ++ui.field_sample;
      return;
    }
    if (button("Sell · " + std::to_string(3 + good * 2) + " gold", 24, 192, 255,
               "trade" + std::to_string(good), planning && stock)) {
      act(SellSample(s, city, good));
    }
    const int tool = ui.field_tool;
    const auto& shelves = s.alpine.tools;
    const int ready =
        tool ? (shelves.contains(city) ? shelves.at(city)[tool - 1] : 0)
             : (s.alpine.kits.contains(city) ? s.alpine.kits.at(city) : 0);
    if (button(AlpineTool(tool) + " · " + std::to_string(ready) + "  >", right,
               75, 310, "tool")) {
      ui.field_tool = (tool + 1) % (kAlpineTools + 1);
      return;
    }
    line(ToolCost(tool), right, 115, 310, kSea, 15);
    std::vector<int> workers;
    for (const auto& c : s.citizens) {
      if (c.city == city && c.state == "active") {
        workers.push_back(c.npc);
      }
    }
    if (!workers.empty()) {
      const auto worker = workers[ui.field_person % workers.size()];
      if (button(ResidentName(s, worker) + "  >", right, 148, 310, "artisan")) {
        ++ui.field_person;
        return;
      }
      if (button("Order equipment", right, 190, 310,
                 "craft" + std::to_string(worker) + ":" + std::to_string(tool),
                 planning)) {
        act(AssembleKit(s, worker, tool));
      }
    }
    std::vector<const BaseCamp*> bases;
    for (const auto& [id, base] : s.alpine.bases) {
      if (KnownBase(s, base)) {
        bases.push_back(&base);
      }
    }
    if (!bases.empty()) {
      const auto& base = *bases[ui.field_base % bases.size()];
      if (button(Tr("Base camp") + " · " + std::to_string(base.peak.height) +
                     " m · " + ResidentName(s, base.founders.front()) + "  >",
                 24, 242, right - 40, "base-cycle")) {
        ++ui.field_base;
        return;
      }
      if (button("Inspect base", right, 242, 310,
                 "inspect-base:" + std::to_string(base.peak.seed))) {
        ui.field_peak = base.peak;
        ui.field_page = 5;
        ui.field_camp = true;
        ui.field_zoom = 3.5f;
        ui.field_pan_x = 0;
        ui.field_follow = true;
        ui.field_status.clear();
        return;
      }
    }
    int row = 0;
    for (const auto& [id, r] : s.alpine.records) {
      if (r.first < 0 || !KnownState(s, r.state)) {
        continue;
      }
      line(std::to_string(r.peak.height) + " m · " + ResidentName(s, r.first) +
               " · " + Tr("Turn") + " " + std::to_string(r.date) + " · " +
               std::to_string(r.ascents) + " ascents",
           24, 291 + 31 * row, width - 48);
      if (325 + 31 * ++row > height - 76) {
        break;
      }
    }
    return;
  }
  const RopeTeam* team = nullptr;
  std::vector<const RopeTeam*> teams;
  std::vector<RopeTeam> shore;
  std::vector<const Port*> ships;
  for (const auto& port : s.ports) {
    if (port.log.mission == Mission::kAscent &&
        (port.phase == "inland" || port.phase == "back to camp")) {
      shore.push_back(ShoreTeam(s, port));
      ships.push_back(&port);
    }
  }
  for (const auto& party : shore) {
    teams.push_back(&party);
  }
  for (const auto& t : s.alpine.teams) {
    if (!t.state || KnownState(s, t.state)) {
      teams.push_back(&t);
    }
  }
  if (ui.field_page == 1 && !teams.empty()) {
    team = teams[ui.field_team % teams.size()];
  }
  const auto peak = team ? team->peak
                    : ui.field_peak.height
                        ? ui.field_peak
                        : LocalMountain(s, city, ui.field_direction);
  const auto record = s.alpine.records.find(peak.seed);
  const int known =
      KnowsRoute(s, peak.summit, 0)
          ? PitchCount(peak)
          : std::max(team ? team->stage : 0, record == s.alpine.records.end()
                                                 ? 0
                                                 : record->second.surveyed);
  const auto progress = team ? TeamProgress(*team) : 0.f;
  const int subject = team ? team->members.front() : -1;
  if (ui.field_leader != subject || ui.field_to != progress) {
    ui.field_from = ui.field_leader == subject ? ui.field_to : progress;
    ui.field_leader = subject;
    ui.field_to = progress;
    ui.field_since = GetTime();
  }
  const float animated =
      std::lerp(ui.field_from, progress,
                std::clamp(float(GetTime() - ui.field_since) * 1.6f, 0.f, 1.f));
  const Rectangle view{x + 19, y + 66, right - 38, height - 175};
  const auto found = s.alpine.bases.find(peak.seed);
  const BaseCamp* base =
      found != s.alpine.bases.end() && KnownBase(s, found->second)
          ? &found->second
          : nullptr;
  const int base_stage = base && !base->coastal ? 1 : 0;
  int camp = base ? base_stage : -1;
  if (team && record != s.alpine.records.end()) {
    for (auto [stage, state] : record->second.camps) {
      if (stage <= team->stage && state == team->state) {
        camp = std::max(camp, stage);
      }
    }
  }
  if (team &&
      (team->rest || (!team->progress && team->status == "Camp · resting"))) {
    camp = team->stage;
  }
  const bool inspect = ui.field_camp && camp >= 0;
  if (inspect) {
    const auto* site = camp == base_stage ? base : nullptr;
    const RopeTeam* visitors = nullptr;
    for (const auto* party : teams) {
      if (party->peak.seed != peak.seed || party->stage != camp ||
          (party->progress && !party->rest)) {
        continue;
      }
      const auto* leader = GetCitizen(s, party->members.front());
      if (site && leader && Length(leader->position - site->position) > 120) {
        if (party == team && team->rest) {
          site = nullptr;
        } else {
          continue;
        }
      }
      visitors = party;
      if (party == team) {
        break;
      }
    }
    const int fish = record != s.alpine.records.end() &&
                             record->second.provisions.contains(camp)
                         ? record->second.provisions.at(camp)
                         : 0;
    DrawCamp(s, ui, view, peak, camp, visitors, site, fish);
  } else if (peak.height) {
    RidgeView(s, ui, view, peak, team, animated, known);
  }
  const float control = std::min(154.f, (view.width - 108) / 3);
  const float controls = right - 19 - 3 * control;
  line(peak.height ? std::to_string(peak.height) + " m   ·   " +
                         std::to_string(PitchCount(peak)) + " pitches"
                   : "No dry approach",
       22, height - 100, controls - 26, kSea);
  if (button("Whole mountain", controls, height - 101, control - 5, "overview",
             peak.height, ui.field_zoom == 1)) {
    ui.field_follow = true;
    ui.field_camp = false;
    ui.field_pan_x = 0;
    ui.field_zoom = 1;
  }
  if (button("Current camp", controls + control, height - 101, control - 5,
             "camp-view", peak.height, ui.field_camp && ui.field_zoom > 1)) {
    ui.field_follow = true;
    ui.field_camp = true;
    ui.field_pan_x = 0;
    ui.field_zoom = 3.5f;
  }
  if (button("Follow", controls + 2 * control, height - 101, control - 5,
             "follow", team,
             ui.field_follow && !ui.field_camp && ui.field_zoom > 1)) {
    ui.field_follow = true;
    ui.field_camp = false;
    ui.field_pan_x = 0;
    ui.field_zoom = std::max(2.5f, ui.field_zoom);
  }
  if (ui.field_page == 5 && base) {
    line(Tr("Base camp") + " · " + std::to_string(peak.height) + " m", right,
         76, 310, kGold, 22);
    line(StateName(s, base->state), right, 114, 310);
    line(Tr("Founders") + " · " + Tr("Turn") + " " +
             std::to_string(base->founded),
         right, 155, 310, kSea);
    int row = 0;
    for (int id : base->founders) {
      const float top = 193 + row++ * 39;
      ResidentPortrait(s, id, {x + right + 17, y + top + 12}, 16);
      line(ResidentName(s, id), right + 43, top, 267);
    }
    if (button("Stores & records", right, height - 104, 310, "back-to-bases")) {
      ui.field_page = 3;
      ui.field_peak = {};
      ui.field_camp = false;
      ui.field_zoom = 1;
    }
    return;
  }
  if (team) {
    const int leader = team->members.front();
    const auto pitch = MountainPitch(
        peak, std::min(team->stage, PitchCount(peak) - 1), team->lane);
    if (button(ResidentName(s, leader) + "  >", right, 70, 310, "team")) {
      ++ui.field_team;
      return;
    }
    line((team->rest ? Tr("Camp") : team->status) + "   ·   " +
             std::to_string(int(progress * 100)) + "%",
         right, 120, 308, kGold, 20);
    line(std::string(pitch.hazard) + " · Grade " +
             std::to_string(pitch.difficulty),
         right, 158, 305);
    line("Pitch " +
             std::to_string(std::min(team->stage + 1, PitchCount(peak))) +
             " · " + std::to_string(team->progress) + " / " +
             std::to_string(pitch.distance),
         right, 190, 305);
    line("Food " + std::to_string(team->food) + "   ·   Fatigue " +
             std::to_string(team->fatigue),
         right, 222, 306, kSea);
    line("Samples " + std::to_string(team->cargo) + "   ·   Team " +
             std::to_string(team->members.size()),
         right, 254, 306);
    if (ui.field_team % teams.size() < shore.size()) {
      const auto* port = ships[ui.field_team % teams.size()];
      line(ShipName(s, *port), right, 297, 310, kGold);
      if (button("Descend to camp", right, 352, 310, "shore-return",
                 planning && !team->returning)) {
        int berth = 0;
        for (const auto& p : s.ports) {
          if (&p == port) {
            break;
          }
          if (p.city == port->city) {
            ++berth;
          }
        }
        act(Descend(s, port->city, berth));
      }
      return;
    }
    int row = 0;
    for (std::string command :
         {"Camp", "Switch route", "Leave supplies", "Return", "Work outcrop"}) {
      if (command == "Work outcrop" && team->stage != PitchCount(peak) / 2) {
        continue;
      }
      if (button(command, right, 286 + row++ * 36, 310,
                 command + std::to_string(leader),
                 planning && !team->state && !team->returning)) {
        act(DirectTeam(s, leader, command));
      }
    }
    if (height >= 599) {
      for (size_t i = 0; i < team->members.size(); ++i) {
        const auto* c = GetCitizen(s, team->members[i]);
        if (c && 470 + i * 23 < height - 88) {
          line(ResidentName(s, c->npc) + " · " + std::to_string(c->health) +
                   " HP",
               right, 470 + i * 23, 300, kSea, 15);
        }
      }
    }
    return;
  }
  if (ui.field_page == 1) {
    line("No active expedition", right, 90, 305, kGold);
    return;
  }
  line(Settlements()[city].name, right, 70, 306, kSea, 22);
  if (button(
          ui.field_peak.height
              ? "Atlas · Local routes >"
              : "Route " + std::to_string(ui.field_direction + 1) + " / 8   >",
          right, 112, 310, "direction")) {
    if (ui.field_peak.height) {
      ui.field_peak = {};
    } else {
      ui.field_direction = (ui.field_direction + 1) % 8;
    }
    return;
  }
  if (button(ui.field_lane ? "Direct · difficult" : "Traverse · safer", right,
             154, 310, "lane")) {
    ui.field_lane = 1 - ui.field_lane;
  }
  std::vector<int> people;
  for (const auto& c : s.citizens) {
    if (c.city == city && c.state == "active") {
      people.push_back(c.npc);
    }
  }
  if (people.empty()) {
    return;
  }
  const int member = people[ui.field_person % people.size()];
  if (button(ResidentName(s, member) + "  >", right, 204, 310, "member")) {
    ++ui.field_person;
    return;
  }
  auto& roster = ui.field_members;
  const bool added =
      std::find(roster.begin(), roster.end(), member) != roster.end();
  if (button(added ? "Remove member" : "Add member", right, 245, 310,
             "add" + std::to_string(member), added || roster.size() < 6)) {
    if (added) {
      std::erase(roster, member);
    } else {
      roster.push_back(member);
    }
  }
  line(roster.empty() ? "Add the leader first"
                      : ResidentName(s, roster.front()) + " · " +
                            std::to_string(roster.size()) + " climbers",
       right, 289, 310);
  const int kits = s.alpine.kits.contains(city) ? s.alpine.kits.at(city) : 0;
  if (peak.height && !base && height > 570) {
    line("Pioneers leave one kit at the base", right, 478, 310, kGold, 15);
  }
  if (button("Order kit · " + std::to_string(kits) + " ready", right, 330, 310,
             "kit" + std::to_string(member), planning)) {
    act(AssembleKit(s, member));
  }
  if (button("Start ascent", right, 382, 310,
             "launch" + std::to_string(peak.seed),
             planning && !roster.empty() && peak.height, true)) {
    auto action = StartClimb(s, peak, roster, ui.field_lane);
    if (action.ok) {
      ui.field_page = 1;
      ui.field_team = int(teams.size());
      roster.clear();
    }
    act(action);
  }
  if (ui.field_peak.height && height > 520) {
    if (button("Send Caravel", right, 426, 310, "sail-ridge", planning)) {
      act(SailToRidge(s, city, peak));
    }
  } else if (height > 560) {
    line("Kit: 4 reeds · 2 leather · 2 steel", right, 430, 310, kSea, 15);
    line("At depot: 24 fish each · 36 with porter", right, 455, 310, kSea, 15);
    if (height > 650) {
      for (int i = 0; i < int(roster.size()); ++i) {
        line(ResidentName(s, roster[i]), right + (i % 2) * 155,
             500 + i / 2 * 25, 150, kCream, 15);
      }
    }
  }
}
}  // namespace frontier
