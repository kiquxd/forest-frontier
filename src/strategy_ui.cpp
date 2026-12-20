#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <string>
#include <vector>

#include "adventure.hpp"
#include "alpine.hpp"
#include "careers.hpp"
#include "conditions.hpp"
#include "construction.hpp"
#include "content.hpp"
#include "fleet_art.hpp"
#include "geometry.hpp"
#include "input.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "ocean.hpp"
#include "politics.hpp"
#include "progress.hpp"
#include "render.hpp"
#include "resident_orders.hpp"
#include "settlement_system.hpp"
#include "strategy.hpp"
#include "vessels.hpp"

namespace frontier {
std::string WorkforceHint(const Save& save, const MealForecast& plan) {
  if (plan.stalled >= 0) {
    return ResidentName(save, plan.stalled) + " · " +
           Tr(plan.relief >= 0
                  ? "Low food. Stop this stalled order."
                  : "No reachable sites. Use Stop to free this worker.");
  }
  if (plan.relief >= 0) {
    return Tr("Under 3 turns of food. Consider Stop for") + " " +
           ResidentName(save, plan.relief);
  }
  if (plan.short_staffed) {
    return Tr("Too few free workers to replace each turn's meals.");
  }
  return {};
}
namespace {
constexpr Color kPaper{255, 247, 218, 255};
constexpr Color kSoft{197, 216, 205, 255};
constexpr Color kAccent{255, 208, 117, 255};
constexpr Color kSlate{14, 33, 40, 249};
constexpr Color kTeal{127, 230, 184, 255};
constexpr Color kBrass{192, 150, 87, 255};
constexpr Color kInk{11, 25, 29, 255};

void Panel(Rectangle box, float radius = 20) {
  radius = std::min(radius, 12.f);
  const float curve =
      std::min(1.f, 2 * radius / std::min(box.width, box.height));
  DrawRectangleRounded({box.x - 1, box.y + 3, box.width + 2, box.height + 2},
                       curve, 12, {7, 19, 23, 96});
  DrawRectangleRounded(box, curve, 12, kInk);
  DrawRectangleRounded({box.x + 2, box.y + 2, box.width - 4, box.height - 4},
                       curve, 10, kSlate);
  DrawRectangleGradientV(box.x + 6, box.y + 4, box.width - 12,
                         std::min(42.f, box.height - 8), {70, 123, 128, 64},
                         {25, 55, 61, 0});
  DrawRectangleRoundedLinesEx(box, curve, 12, 1.2f, kBrass);
  DrawRectangleRoundedLinesEx(
      {box.x + 3, box.y + 3, box.width - 6, box.height - 6}, curve, 12, 1,
      {136, 182, 155, 70});
  if (box.width >= 150) {
    const float mid = box.x + box.width * .5f;
    for (float y : {box.y, box.y + box.height}) {
      DrawLineEx({mid - 24, y}, {mid + 24, y}, 1.6f, kAccent);
      DrawPoly({mid, y}, 4, 4, 0, kBrass);
      DrawPoly({mid, y}, 4, 2, 0, kPaper);
    }
  }
}

void Medallion(Vector2 center, float r, Color fill, Color rim) {
  DrawCircleV({center.x, center.y + 2}, r + 1, {6, 19, 21, 160});
  DrawCircleV(center, r, rim);
  DrawCircleV(center, r - 1.6f, kInk);
  DrawCircleV(center, r - 3, fill);
  DrawRing(center, r - 6, r - 3, 24, 156, 22, {9, 24, 30, 65});
  DrawRing(center, r - 4, r - 3, 198, 325, 24, {255, 246, 195, 95});
}

// Draw a small heraldic icon in a 24-unit coordinate system.
enum class Mark {
  kCrown,
  kHall,
  kBook,
  kCompass,
  kAxe,
  kStop,
  kSpeech,
  kFood,
  kHeal,
  kPine,
  kSun
};
void Emblem(Mark mark, Vector2 c, float size, Color ink) {
  const float scale = size / 24;
  auto p = [&](float x, float y) {
    return Vector2{c.x + x * scale, c.y + y * scale};
  };
  auto line = [&](float x, float y, float u, float v) {
    DrawLineEx(p(x, y), p(u, v), 1.85f * scale, ink);
    DrawCircleV(p(x, y), .92f * scale, ink);
    DrawCircleV(p(u, v), .92f * scale, ink);
  };
  switch (mark) {
    case Mark::kCrown:
      line(-8, 8, 8, 8);
      line(-8, 5, 8, 5);
      for (int s : {-1, 1}) {
        line(8 * s, 5, 10 * s, -6);
        line(10 * s, -6, 5 * s, -1);
        line(5 * s, -1, 0, -9);
        DrawCircleV(p(10 * s, -6), 1.6f * scale, ink);
      }
      DrawCircleV(p(0, -9), 1.8f * scale, ink);
      break;
    case Mark::kHall:
      line(-10, -4, 0, -10);
      line(0, -10, 10, -4);
      line(-10, -4, 10, -4);
      for (int x : {-7, 0, 7}) {
        line(x, -1, x, 6);
      }
      line(-10, 9, 10, 9);
      break;
    case Mark::kBook:
      line(0, -5, 0, 9);
      for (int s : {-1, 1}) {
        line(0, -5, 6 * s, -8);
        line(6 * s, -8, 10 * s, -8);
        line(10 * s, -8, 10 * s, 6);
        line(10 * s, 6, 6 * s, 6);
        line(6 * s, 6, 0, 9);
      }
      break;
    case Mark::kCompass:
      DrawRing(c, 8 * scale, 9.5f * scale, 0, 360, 40, ink);
      line(-6, 6, -2, -2);
      line(-2, -2, 6, -6);
      line(6, -6, 2, 2);
      line(2, 2, -6, 6);
      break;
    case Mark::kAxe:
      line(-8, 9, 6, -9);
      line(-6, 10, 7, -7);
      line(-1, -5, 6, -9);
      line(-1, -5, 7, 3);
      line(7, 3, 10, -4);
      line(10, -4, 6, -9);
      break;
    case Mark::kStop:
      DrawRectangleRounded(
          {c.x - 7 * scale, c.y - 7 * scale, 14 * scale, 14 * scale}, .35f, 5,
          ink);
      break;
    case Mark::kSpeech:
      DrawRectangleRoundedLinesEx(
          {c.x - 10 * scale, c.y - 8 * scale, 20 * scale, 14 * scale}, .85f, 8,
          1.8f * scale, ink);
      line(-5, 6, -6, 10);
      line(-6, 10, 0, 6);
      for (int x : {-5, 0, 5}) {
        DrawCircleV(p(x, -1), 1.25f * scale, ink);
      }
      break;
    case Mark::kFood:
      for (int s : {-1, 1}) {
        DrawRing(p(3 * s, 2), 5.5f * scale, 7 * scale, s == 1 ? -110 : 70,
                 s == 1 ? 70 : 250, 24, ink);
      }
      line(-4, 8, 4, 8);
      line(0, -4, 3, -10);
      line(0, -5, -5, -9);
      break;
    case Mark::kHeal:
      DrawRectangleRec(
          {c.x - 3 * scale, c.y - 9 * scale, 6 * scale, 18 * scale}, ink);
      DrawRectangleRec(
          {c.x - 9 * scale, c.y - 3 * scale, 18 * scale, 6 * scale}, ink);
      break;
    case Mark::kPine:
      for (int layer = 0; layer < 3; ++layer) {
        const int half = 5 + layer * 2, y = layer * 5 - 3;
        DrawTriangle(p(0, y - 8), p(-half, y), p(half, y), ink);
      }
      line(0, 6, 0, 10);
      break;
    case Mark::kSun:
      DrawCircleV(c, 5 * scale, ink);
      for (int i = 0; i < 8; ++i) {
        const float x = std::cos(i * .785398f), y = std::sin(i * .785398f);
        line(x * 8, y * 8, x * 11, y * 11);
      }
      break;
  }
}

std::string TargetLabel(const CommandTarget& target) {
  if (target.kind == "resident") {
    return target.label;
  }
  if (target.kind == "town") {
    return Settlements()[target.city].name + " · " + Tr("Warehouse");
  }
  if (target.kind == "enemy") {
    return Tr(target.label) + " · " + std::to_string(target.hit_points) + " " +
           Tr("HP");
  }
  if (target.structure == "site") {
    return Tr(target.label) + " · " + Tr("Turns left") + ": " +
           std::to_string(target.turns_left);
  }
  return Tr(target.label);
}
std::string ShortOrder(const Citizen& resident) {
  if (resident.state != "active") {
    return Tr(resident.state);
  }
  const auto& order = resident.order;
  if (order.retry > 0 && order.kind != "idle") {
    return order.kind == "gather"
               ? Tr(GoodName(order.good)) + " · " + Tr("Waiting")
               : Tr("Waiting");
  }
  if (order.kind == "gather" || order.kind == "plant") {
    const std::string good = Tr(GoodName(order.good));
    if (order.phase == "deliver") {
      return Tr("Haul") + ": " + good;
    }
    return Tr(order.kind == "plant" ? "Plant" : "Gather") + ": " + good;
  }
  if (order.kind == "attack") {
    return Tr("Attack");
  }
  if (order.kind == "idle" && resident.job == "guard" && resident.trained) {
    return Tr("On guard");
  }
  if (order.kind == "route") {
    if (order.phase == "patrol") {
      return Tr("On patrol");
    }
    if (order.phase == "sail") {
      return Tr("Sail") + " · " + Vessel(static_cast<int>(order.target)).name;
    }
    if (order.phase == "survey") {
      return Tr("Sonar survey");
    }
    return Tr("Travel");
  }
  if (order.kind == "unload") {
    return Tr("Unload");
  }
  return Tr(order.status);
}

std::array<int, 3> SupplySnapshot(const Save& save, int city) {
  const auto& stock = save.stocks[city];
  return {stock[0], stock[1], stock[2] + stock[4]};
}
void EndTurn(World& world, Save& save, Ui& ui) {
  const auto result = BeginStrategyTurn(save, &world);
  ui.strategy_status = result.message;
  if (!result.ok) {
    if (PendingTown(save) >= 0) {
      ui.government = true;
      ui.gov_tab = 5;
      ui.gov_city = PendingTown(save);
      ui.ShowTurnPlan();
      ui.gov_page = 0;
      ui.gov_status = result.message;
      ClearUiFocus();
    }
    return;
  }
  const auto* resident = GetCitizen(save, save.controlled_npc);
  ui.report_city = resident ? resident->city : save.home_city;
  ui.turn_combat = {};
  ui.battle_report.clear();
  if (OwnsCity(save, ui.report_city)) {
    ui.opening_stock = SupplySnapshot(save, ui.report_city);
  } else {
    ui.report_city = -1;
  }
  ui.command_target = {};
  ui.work_picker = false;
}
std::string TurnReport(const Save& save, const Ui& ui) {
  if (ui.report_city < 0) {
    return "Turn complete";
  }
  const auto stock = SupplySnapshot(save, ui.report_city);
  auto change = [&](int i) {
    const int delta = stock[i] - ui.opening_stock[i];
    return (delta > 0 ? "+" : "") + std::to_string(delta);
  };
  const auto& office = save.cabinets[ui.report_city];
  const auto risk = office.day.hit ? DaySummary(office.day) + " · " : "";
  return risk + Settlements()[ui.report_city].name + "   ·   " + Tr("Wood") +
         " " + change(0) + "   " + Tr("Stone") + " " + change(1) + "   " +
         Tr("Food") + " " + change(2);
}
}  // namespace
void PlanCapitalRoad(const Save& save, Ui& ui, int town) {
  const auto start = Settlements()[save.home_city].pos;
  const auto finish = Settlements()[town].pos;
  ui.road_edit = true;
  ui.road_replacing = -1;
  ui.road_from = save.home_city;
  ui.road_to = town;
  ui.road_points = {start, finish};
  ui.road_status = "Backspace to reroute";
  ui.cartography = true;
  ui.map_layer_override = 0;
  ui.map_center = (start + finish) * .5f;
  ui.map_range = std::clamp(Length(finish - start) * .9f, 900.f, 18000.f);
}
namespace {
bool OnStrategyMap(Vector2 point, const Ui& ui) {
  return std::none_of(ui.header_bounds.begin(), ui.header_bounds.end(),
                      [&](Rectangle box) {
                        return CheckCollisionPointRec(point, box);
                      }) &&
         !CheckCollisionPointRec(point, ui.subject_bounds) &&
         !CheckCollisionPointRec(point, ui.turn_bounds) &&
         !CheckCollisionPointRec(point, ui.roster_bounds) &&
         !CheckCollisionPointRec(point, ui.order_bounds) &&
         !CheckCollisionPointRec(point, ui.report_bounds) &&
         !CheckCollisionPointRec(point, ui.advice_bounds) &&
         !CheckCollisionPointRec(point, ui.dock_bounds);
}
Vec GroundUnder(Vector2 point, const Camera2D& camera) {
  const auto projected = GetScreenToWorld2D(point, camera);
  return Unproject({projected.x, projected.y});
}
// Hit the visible body or canopy, not just the tile underneath it. Resolve
// the foremost silhouette first, then use the same world pick as Enter.
Vec SpriteUnder(const World& world, const Save& save, Vec ground,
                bool buildings) {
  const Vec cursor = Project(ground);
  Vec pick = ground;
  float depth = cursor.y - 1;
  auto test = [&](Vec base, float width, float height) {
    const Vec foot = Project(base);
    if (foot.y <= depth || foot.y - cursor.y > height ||
        std::abs(foot.x - cursor.x) > width) {
      return;
    }
    depth = foot.y;
    pick = base;
  };
  for (const auto& person : save.citizens) {
    if (person.state == "active" && !person.underwater &&
        OwnsCity(save, person.city)) {
      test(person.position, 14, 42);
    }
  }
  for (const auto& [coord, chunk] : world.chunks) {
    for (const auto& enemy : chunk.enemies) {
      if (!save.defeated.contains(enemy.id) && world.ActiveAt(enemy.pos) &&
          (!enemy.kind || save.relations[enemy.city].treaty == Treaty::kWar)) {
        test(enemy.pos, enemy.kind ? 15 : 28, enemy.kind ? 44 : 32);
      }
    }
    for (const auto& tree : chunk.resources) {
      if (tree.kind != ResourceKind::kTree ||
          save.harvested.contains(tree.id)) {
        continue;
      }
      const Vec delta = Project(tree.pos) - cursor;
      if (delta.y < 20 || delta.y > 123 || std::abs(delta.x) > 34 ||
          RoadAt(save, tree.pos) ||
          std::any_of(save.facilities.begin(), save.facilities.end(),
                      [&](const auto& f) {
                        return Length(tree.pos - f.position) < 75;
                      })) {
        continue;
      }
      test(tree.pos, delta.y > 90 ? 17 : 32, 123);
    }
  }
  if (buildings && depth < cursor.y) {
    for (const auto& b : world.buildings) {
      const Vec foot = Project(b.pos);
      if (foot.y < depth || foot.y - cursor.y > (b.hall ? 130 : 86) ||
          std::abs(foot.x - cursor.x) > 43 || !world.ActiveAt(b.pos) ||
          !OwnsCity(save, SurfaceCityAt(save, b.pos))) {
        continue;
      }
      depth = foot.y;
      pick = b.pos;
    }
  }
  return pick;
}
void AnchorZoom(Camera2D& camera, float wheel, Vector2 anchor) {
  // Adapted from raylib core_2d_camera_mouse_zoom.c, Jeffery Myers, 2022-2025.
  // Altered: retain a centred offset and compensate target after changing zoom.
  // See third_party/strategy-camera/LICENSE and README attribution.
  const auto before = GetScreenToWorld2D(anchor, camera);
  camera.zoom = std::clamp(camera.zoom * std::exp(wheel * .15f), .45f, 1.7f);
  const auto after = GetScreenToWorld2D(anchor, camera);
  camera.target.x += before.x - after.x;
  camera.target.y += before.y - after.y;
}
}  // namespace
void RequestEndTurn(World& world, Save& save, Ui& ui) {
  if (save.turn_steps) {
    return;
  }
  StoreControlled(save);
  ProposeHousing(world, save);
  ApplyMandates(save);
  const bool changed = RefreshTownDecisions(save);
  const int pending = PendingTown(save);
  if (pending >= 0) {
    ui.gov_tab = 5;
    ui.gov_city = pending;
    ui.ShowTurnPlan();
    ui.gov_page = 0;
    ui.council_open = false;
    ui.town_hall = false;
    ui.state_search_focus = false;
    ui.government = true;
    ui.gov_status = changed ? "Forecast changed · review updated town plans"
                            : "Review town plans · approve, change priority or "
                              "keep existing orders";
    ClearUiFocus();
    return;
  }
  ui.government = false;
  EndTurn(world, save, ui);
}
void Renderer::UpdateStrategy(World& world, Save& save, Gameplay& game, Ui& ui,
                              Camera2D& camera, float dt) {
  if (!save.strategy_mode) {
    return;
  }
  if (!ui.strategy_camera_ready) {
    ui.strategy_camera = save.player;
    if (const auto* local = GetCitizen(save, save.controlled_npc);
        local && Length(save.player - Settlements()[local->city].pos) < 280) {
      ui.strategy_camera = Settlements()[local->city].pos;
    }
    ui.strategy_cursor = save.player;
    ui.strategy_camera_ready = true;
  }
  camera.offset = {GetScreenWidth() * .5f, GetScreenHeight() * .5f};
  auto target = Project(ui.strategy_camera);
  camera.target = {target.x, target.y};
  bool map_click = false;
  if (!ui.Blocked()) {
    if (!UiFocusActive()) {
      Vec screen{static_cast<float>(ActionDown(InputAction::kRight) -
                                    ActionDown(InputAction::kLeft)),
                 static_cast<float>(ActionDown(InputAction::kDown) -
                                    ActionDown(InputAction::kUp))};
      ui.strategy_camera = ui.strategy_camera + Unproject(Normalized(screen)) *
                                                    (dt * 650 / camera.zoom);
      if (Length(screen) > 0) {
        if (!ui.build_kind.empty() && ui.build_kind != "extension") {
          ui.build_pinned = false;
        }
        ui.strategy_cursor = ui.strategy_camera;
        ui.strategy_cursor_ready = true;
      }
    }
    const auto mouse = GetMousePosition();
    const auto motion = UpdateMapDrag(
        ui.build_kind.empty() ? OnStrategyMap(mouse, ui)
                              : !CheckCollisionPointRec(mouse, ui.build_panel));
    map_click = motion.click;
    const auto delta = motion.delta;
    if (delta.x || delta.y) {
      ui.follow_ship = 0;
      ui.strategy_cursor_ready = false;
      ui.strategy_camera =
          ui.strategy_camera -
          Unproject({delta.x / camera.zoom, delta.y / camera.zoom});
    }
    if (ui.follow_ship) {
      const auto it = std::find_if(save.ports.begin(), save.ports.end(),
                                   [&](const Port& ship) {
                                     return ship.ship_id == ui.follow_ship &&
                                            ship.captain == save.controlled_npc;
                                   });
      if (it == save.ports.end()) {
        ui.follow_ship = 0;
      } else {
        const bool ashore = it->phase == "shore party" ||
                            it->phase == "embarking" || it->phase == "inland" ||
                            it->phase == "back to camp";
        ui.strategy_camera =
            ashore ? save.player +
                         Unproject(ClimbingOffset(save, *it, it->captain) * .6f)
                   : it->position;
      }
    }
    // Active local simulation remains anchored to the selected resident.
    // The atlas supplies the unrestricted strategic overview.
    Vec offset = ui.strategy_camera - save.player;
    if (Length(offset) > 1800) {
      ui.strategy_camera = save.player + Normalized(offset) * 1800;
    }
    target = Project(ui.strategy_camera);
    camera.target = {target.x, target.y};
    if (OnStrategyMap(GetMousePosition(), ui)) {
      AnchorZoom(camera, GetMouseWheelMove(), GetMousePosition());
      ui.strategy_camera = Unproject({camera.target.x, camera.target.y});
    }
  }
  world.Request(save.player, 4);
  world.Integrate();
  world.SyncInfrastructure(save);
  SyncNationActors(world, save);
  if (ui.npc >= 0) {
    world.talking_npc = ui.npc;
  }
  if (ui.Blocked() && !(ui.field_page >= 0 && save.turn_steps &&
                        !ui.government && ui.discovered_towns.empty())) {
    ui.strategy_quotes.clear();
    return;
  }
  if (save.turn_steps > 0) {
    const bool won = save.charter_victory;
    const int hits = game.hits, kills = game.kills, taken = game.damage_taken;
    // Slow the presentation of skirmishes, never the simulation clock.
    const bool fighting = !game.guard_strikes.empty() ||
                          !game.projectiles.empty() ||
                          !game.hit_effects.empty();
    const bool ready = AdvanceStrategyTurn(world, save, game, fighting ? 1 : 8);
    ui.turn_combat[0] += game.hits - hits;
    ui.turn_combat[1] += game.kills - kills;
    ui.turn_combat[2] += game.damage_taken - taken;
    if (ui.turn_combat[0] || ui.turn_combat[2]) {
      ui.battle_report = "Hits " + std::to_string(ui.turn_combat[0]) +
                         "   ·   Kills " + std::to_string(ui.turn_combat[1]) +
                         "   ·   Damage taken " +
                         std::to_string(ui.turn_combat[2]);
    }
    ui.strategy_status =
        ready ? "Resolving turn..." : "Preparing work terrain...";
    if (save.turn_steps == 0) {
      ui.last_stock_city = ui.report_city;
      if (ui.report_city >= 0) {
        const auto stock = SupplySnapshot(save, ui.report_city);
        for (int i = 0; i < 3; ++i) {
          ui.stock_change[i] = stock[i] - ui.opening_stock[i];
        }
      }
      ui.strategy_status = !won && save.charter_victory
                               ? "Victory! See State history for your route."
                               : TurnReport(save, ui);
      for (const auto& port : save.ports) {
        if (port.phase == "visiting" && !OwnsCity(save, port.destination)) {
          ui.strategy_status =
              Settlements()[port.destination].name +
              " · Captain ashore · World / Fleet / Port & voyages";
          break;
        }
      }
      if (!save.dispatches.empty()) {
        ui.strategy_status = "State / Towns · " +
                             std::to_string(save.dispatches.size()) +
                             " dispatches · " + ui.strategy_status;
      }
      if (!save.freight_board.empty() &&
          save.next_freight_board == save.turn + 20) {
        const auto& notice = save.freight_board.front();
        ui.strategy_status = Tr("Fleet") + " / " + Tr("Jobs") + " · " +
                             Settlements()[notice.buyer].name + " · " +
                             std::to_string(notice.outward.fee) + " " +
                             Tr("Gold") + " · " + ui.strategy_status;
      }
      ui.report_city = -1;
    }
  }
  if (ui.field_page >= 0) {
    return;
  }
  // Looking around cannot explore. Only physical resident positions reveal
  // land.
  if (save.game_time != ui.strategy_explored_time ||
      world.chunks.size() != ui.strategy_explored_chunks ||
      save.controlled_npc != ui.strategy_explored_npc) {
    auto discoveries = game.Explore(save, GetScreenWidth(), GetScreenHeight(),
                                    camera.zoom, &world);
    ui.discovered_towns.insert(ui.discovered_towns.end(), discoveries.begin(),
                               discoveries.end());
    ui.strategy_explored_time = save.game_time;
    ui.strategy_explored_chunks = world.chunks.size();
    ui.strategy_explored_npc = save.controlled_npc;
  }
  StoreControlled(save);
  SyncNationActors(world, save);
  if (save.turn_steps > 0 || !ui.discovered_towns.empty()) {
    return;
  }
  const bool quick = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
  if (!ui.build_kind.empty()) {
    const auto mouse = GetMousePosition();
    const bool over_panel = CheckCollisionPointRec(mouse, ui.build_panel);
    if (quick) {
      ui.build_kind.clear();
      return;
    }
    if (ui.build_kind != "extension") {
      const auto motion = GetMouseDelta();
      if (motion.x || motion.y) {
        ui.strategy_cursor_ready = false;
      }
      const bool keyboard = !UiFocusActive() && IsKeyPressed(KEY_ENTER);
      const bool click = !over_panel && map_click;
      if (click || keyboard || (!ui.build_pinned && !over_panel)) {
        ui.build_point = GroundUnder(
            keyboard || (!click && ui.strategy_cursor_ready) ? camera.offset
                                                             : mouse,
            camera);
        ui.build_point.x = std::round(ui.build_point.x / 8) * 8;
        ui.build_point.y = std::round(ui.build_point.y / 8) * 8;
        if (click || keyboard) {
          ui.build_pinned = true;
        }
      }
    }
    ui.build_quote = QuoteConstruction(world, save, ui.build_city,
                                       ui.build_kind, ui.build_point);
    return;
  }
  const bool mouse_pick =
      (map_click || quick) && OnStrategyMap(GetMousePosition(), ui);
  const bool keyboard_pick = !UiFocusActive() && IsKeyPressed(KEY_ENTER) &&
                             !IsKeyDown(KEY_LEFT_CONTROL) &&
                             !IsKeyDown(KEY_RIGHT_CONTROL);
  if (mouse_pick || keyboard_pick) {
    ui.strategy_cursor_ready = keyboard_pick;
    const Vec point = mouse_pick ? GroundUnder(GetMousePosition(), camera)
                                 : GroundUnder(camera.offset, camera);
    ui.strategy_quotes.clear();
    ui.work_picker = false;
    ui.command_target =
        PickCommandTarget(world, save, SpriteUnder(world, save, point, !quick));
    if (ui.command_target.npc >= 0) {
      const auto result = SelectResident(save, ui.command_target.npc);
      ui.strategy_status = result.message;
      ui.command_target = {};
    } else if (ui.command_target.kind == "building" && !quick) {
      const auto& target = ui.command_target;
      const auto& kind = target.structure;
      if (kind == "house" || kind == "extended" || kind == "site") {
        ui.strategy_status.clear();
      } else if (kind == "school") {
        ui.progression = true;
        ui.summary.tab = 4;
        ui.summary.editable = true;
        ui.command_target = {};
      } else {
        ui.government = true;
        ui.town_hall = kind == "hall";
        ui.gov_city = target.city;
        ui.gov_tab = kind == "hall"                                ? 5
                     : kind == "warehouse"                         ? 1
                     : (kind == "infirmary" || kind == "hospital") ? 0
                                                                   : 2;
        ui.gov_facility = ui.gov_tab == 2 ? target.resource : 0;
        ui.production_search.clear();
        ui.warehouse_search.clear();
        ui.resident_search.clear();
        ui.state_search_focus = false;
        ui.gov_page = 0;
        ui.gov_status.clear();
        ui.command_target = {};
      }
      return;
    } else if (mouse_pick && quick) {
      const auto& target = ui.command_target;
      const bool voyage =
          save.vehicle > 0 && OwnsVessel(save, save.vehicle) &&
          (OpenWater(save, save.player) || OpenWater(save, target.position));
      const std::string kind = voyage                      ? "sail"
                               : target.kind == "resource" ? "harvest"
                               : target.kind == "enemy"    ? "attack"
                                                           : "move";
      const auto result =
          OrderResidentAt(world, save, save.controlled_npc, kind,
                          target.position, target.resource, target.planted);
      ui.strategy_status = result.message;
      if (result.ok) {
        ui.command_target = {};
      }
    } else {
      ui.strategy_status.clear();
    }
  }
  if (IsKeyPressed(KEY_SPACE)) {
    RequestEndTurn(world, save, ui);
  }
}
void Renderer::DrawStrategyOverlay(const World& world, const Save& save,
                                   const Ui& ui, const Camera2D& camera) const {
  if (!save.strategy_mode || ui.Blocked()) {
    return;
  }
  auto screen = [&](Vec position) {
    const auto p = Project(position);
    return GetWorldToScreen2D({p.x, p.y}, camera);
  };
  for (int city = 0; city < static_cast<int>(Settlements().size()); ++city) {
    if (!OwnsCity(save, city)) {
      continue;
    }
    Vec previous = Settlements()[city].pos + Vec{CityRadius(save, city), 0};
    for (int step = 1; step <= 64; ++step) {
      const float angle = step * 6.2831853f / 64;
      const Vec next =
          Settlements()[city].pos +
          Vec{std::cos(angle), std::sin(angle)} * CityRadius(save, city);
      DrawLineEx(screen(previous), screen(next), 1.5f, {91, 187, 171, 105});
      previous = next;
    }
  }
  if (!ui.build_kind.empty()) {
    const Vec point = ui.build_point;
    const Color color = ui.build_quote.ok ? kTeal : Color{255, 119, 96, 255};
    const auto outline = BuildingOutline({point, 0});
    const auto anchor = screen(point);
    const auto key = ObjectId(static_cast<int>(point.x),
                              static_cast<int>(point.y), save.seed);
    const auto base = BuildingStyle({point, 0, false, ui.build_kind}, key);
    const auto style =
        ui.build_kind == "extension" ? (base == 5 ? 9 : 5) : base;
    const bool snow = BiomeAt(point, save.seed) == Biome::kTundra;
    auto source = sprites_[biome_sprite_start_ - 2 * kBuildingSet + style +
                           (snow ? kBuildingSet : 0)];
    if (key & 256) {
      source.width = -source.width;
    }
    DrawTexturePro(atlas_, source,
                   {anchor.x, anchor.y, std::abs(source.width) * camera.zoom,
                    source.height * camera.zoom},
                   {64 * camera.zoom, 144 * camera.zoom}, 0, Fade(color, .72f));
    for (size_t i = 0; i < outline.size(); ++i) {
      DrawLineEx(screen(outline[i]), screen(outline[(i + 1) % outline.size()]),
                 3, color);
    }
    return;
  }
  const auto* resident = GetCitizen(save, save.controlled_npc);
  if (resident) {
    auto origin = screen(resident->position);
    const auto lift = TeamOffset(save, resident->npc);
    origin.x += lift.x * camera.zoom;
    origin.y += lift.y * camera.zoom;
    for (const auto& ship : save.ports) {
      const auto offset = ClimbingOffset(save, ship, resident->npc);
      origin.x += offset.x * camera.zoom;
      origin.y += offset.y * camera.zoom;
    }
    DrawEllipseLines(origin.x, origin.y, 20 * camera.zoom, 10 * camera.zoom,
                     kAccent);
    const float top = origin.y - 44 * camera.zoom;
    DrawTriangle({origin.x - 6, top - 8}, {origin.x, top},
                 {origin.x + 6, top - 8}, kAccent);
    Vec previous = resident->position;
    const auto& order = resident->order;
    if (resident->trained && resident->job == "guard" &&
        !resident->weapon.empty() &&
        (order.kind == "attack" || ui.command_target.kind == "enemy")) {
      if (ui.command_target.kind == "enemy") {
        const auto aim = screen(ui.command_target.position);
        const Color color =
            world.SightBlocked(resident->position, ui.command_target.position,
                               save, true)
                ? Color{255, 119, 76, 230}
                : kAccent;
        DrawLineEx(origin, aim, 4, {29, 38, 33, 160});
        DrawLineEx(origin, aim, 1.7f, color);
        DrawRing(aim, 21, 24, 0, 360, 48, color);
      }
      const float reach = GuardReach(Weapon(resident->weapon));
      Vec previous_edge = resident->position + Vec{reach, 0};
      for (int i = 1; i <= 96; ++i) {
        const float angle = i * 6.2831853f / 96;
        const Vec edge =
            resident->position + Vec{std::cos(angle), std::sin(angle)} * reach;
        if (i % 2 == 0) {
          DrawLineEx(screen(previous_edge), screen(edge), 2,
                     {255, 211, 118, 180});
        }
        previous_edge = edge;
      }
    }
    const auto& route = order.route.empty() ? order.waypoints : order.route;
    size_t first = order.route.empty() ? order.waypoint : 0;
    if (first < route.size() &&
        (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT))) {
      const Vec cell{std::floor(previous.x / kTileSize) * kTileSize,
                     std::floor(previous.y / kTileSize) * kTileSize};
      for (int line = -16; line <= 16; ++line) {
        const float d = line * kTileSize;
        const float extent = 16 * kTileSize;
        const Color grid{245, 225, 164, 85};
        DrawLineEx(screen(cell + Vec{d, -extent}),
                   screen(cell + Vec{d, extent}), 1, grid);
        DrawLineEx(screen(cell + Vec{-extent, d}),
                   screen(cell + Vec{extent, d}), 1, grid);
      }
    }
    for (size_t i = first; i < route.size(); ++i) {
      const auto a = screen(previous), b = screen(route[i]);
      DrawLineEx(a, b, 5, Fade(kInk, .8f));
      DrawLineEx(a, b, 2, kAccent);
      DrawCircleV(b, 4, kInk);
      DrawCircleV(b, 2.5f, kAccent);
      if (i + 1 == route.size()) {
        DrawRing(b, 7, 10, 0, 360, 24, kAccent);
      }
      previous = route[i];
    }
    if (order.exact) {
      const auto site = screen(order.site);
      DrawCircleLines(site.x, site.y, 15, kTeal);
    }
  }
  if (ui.strategy_cursor_ready && !UiFocusActive()) {
    DrawCircleLines(camera.offset.x, camera.offset.y, 7, kPaper);
  }
  if (!ui.command_target.label.empty()) {
    const auto p = screen(ui.command_target.position);
    DrawEllipseLines(p.x, p.y, 24, 14, kTeal);
    DrawLineEx({p.x - 6, p.y}, {p.x + 6, p.y}, 1.5f, kTeal);
    DrawLineEx({p.x, p.y - 6}, {p.x, p.y + 6}, 1.5f, kTeal);
  }
}
namespace {
constexpr Color kLeather{86, 39, 29, 255};
constexpr Color kGilt{222, 177, 98, 255};
constexpr Color kSepia{100, 54, 30, 255};

void Binding(Rectangle cover) {
  const auto [x, y, w, h] = cover;
  DrawRectangleRounded({x + 6, y + 11, w, h}, .046f, 10, {4, 7, 9, 175});
  DrawRectangleRounded(cover, .046f, 10, kLeather);
  DrawRectangleRoundedLinesEx(cover, .046f, 10, 3, {46, 22, 18, 255});
  DrawRectangleRoundedLinesEx({x + 6, y + 6, w - 12, h - 12}, .032f, 10, 1.5f,
                              kGilt);
  for (float i = 18; i < w - 18; i += 9) {
    for (float edge : {y + 11, y + h - 11}) {
      DrawLine(i + x, edge, i + x + 5, edge, {171, 106, 65, 215});
    }
  }
  for (float edge : {x + 11, x + w - 11}) {
    for (float i = 18; i < h - 18; i += 9) {
      DrawLine(edge, i + y, edge, i + y + 5, {171, 106, 65, 215});
    }
    for (float end : {y + 11, y + h - 11}) {
      DrawPoly({edge, end}, 4, 9, 0, kGilt);
      DrawCircleV({edge, end}, 3, kLeather);
    }
  }
}

void PageStack(Rectangle page, bool left, int leaves) {
  auto [x, y, w, h] = page;
  const float dir = left ? -1 : 1;
  for (int i = leaves; i > 0; --i) {
    Rectangle sheet{x + dir * i * 2, y + i * 2, w, h};
    DrawRectangleRec(sheet, {238, 207, 151, 255});
    DrawRectangleLinesEx(sheet, 1, {119, 81, 49, 255});
  }
}
void Paper(Rectangle page, bool left) {
  auto [x, y, w, h] = page;
  const Color ivory{253, 241, 207, 255}, edge{226, 199, 151, 255};
  DrawRectangleGradientH(x, y, w, h, left ? edge : ivory, left ? ivory : edge);
  DrawRectangleGradientV(x, y, w, h * .16f, {139, 86, 42, 38}, BLANK);
  DrawRectangleGradientV(x, y + h * .83f, w, h * .17f, BLANK,
                         {139, 86, 42, 38});
  const float fold = std::min(w * .17f, 78.f);
  const float seam = left ? x + w : x;
  auto shade = [&](float start, float end, Color inner, Color outer) {
    DrawRectangleGradientH(left ? seam - end : seam + start, y, end - start, h,
                           left ? outer : inner, left ? inner : outer);
  };
  shade(0, fold, {86, 46, 16, 88}, {86, 46, 16, 0});
  shade(0, fold * .36f, {49, 23, 10, 152}, {49, 23, 10, 0});
  shade(fold * .38f, fold * .76f, {255, 249, 210, 0}, {255, 249, 210, 80});
  shade(fold * .76f, fold * 1.35f, {255, 249, 210, 80}, {255, 249, 210, 0});
  DrawRectangleLinesEx(page, 1, {139, 96, 59, 190});
  for (int i = 1; i <= 480; ++i) {
    const auto seed = Hash(i + (left ? 500 : 0));
    DrawCircleV({x + std::fmod(static_cast<float>(seed % 65536), w),
                 y + std::fmod(static_cast<float>((seed >> 16) % 65536), h)},
                i % 7 == 0 ? 1.5f : .65f, {119, 80, 40, 22});
  }
}
// The front of a turning sheet belongs to the old spread, its back to the
// new one. Project narrow strips so the printed text follows the paper.
void DrawLeaf(Texture2D texture, float spine, float top, float half,
              float height, bool left, float extent, float lift) {
  const float sign = left ? -1.f : 1.f;
  const float source_width = texture.width * .5f;
  const int strips = lift > 0 ? 112 : 1;
  for (int i = 0; i < strips; ++i) {
    const float u = float(i) / strips;
    const float v = float(i + 1) / strips;
    const float bend = std::sin(PI * (u + v) * .5f);
    auto project = [&](float distance) {
      return spine + sign * half * extent *
                         (distance + .12f * lift * std::sin(PI * distance));
    };
    const float a = project(u), b = project(v);
    const float rise = lift * (bend * 25 + u * 12);
    const float light = 1 - lift * (.29f - .26f * bend);
    DrawTexturePro(
        texture,
        {source_width * (left ? 1 - v : 1 + u), 0, source_width / strips,
         -float(texture.height)},
        {std::min(a, b), top - rise, std::abs(a - b), height + rise * 1.45f},
        {0, 0}, 0, ColorBrightness(WHITE, light - 1));
  }
}
void DrawGutter(float spine, float top, float bottom, float half) {
  const float width = std::min(half * .19f, 88.f);
  // The head and tail of the block dip where the paper meets the sewing.
  for (float sign : {-1.f, 1.f}) {
    for (int i = 0; i < width; ++i) {
      const float x = spine + sign * i;
      const float t = 1 - i / width;
      const float drop = 11 * t * t * t;
      DrawLineEx({x, top - 1}, {x, top + drop}, 1.5f, kLeather);
      DrawLineEx({x, bottom + 1}, {x, bottom - drop}, 1.5f,
                 {162, 119, 76, 255});
      DrawPixel(x, top + drop, kBrass);
      DrawPixel(x, bottom - drop, kBrass);
    }
  }
  DrawLineEx({spine, top + 10}, {spine, bottom - 10}, 2, {65, 33, 16, 215});
}
// A two-ink landscape in the empty lower margin of short chapters.
void Bookplate(Vector2 center, float size, bool mine) {
  const Color ink{99, 66, 41, 210};
  const Color wash{155, 109, 61, 110};
  auto point = [&](float x, float y) {
    return Vector2{center.x + x * size, center.y + y * size};
  };
  auto stroke = [&](float x, float y, float end_x, float end_y,
                    float weight = 1.5f) {
    DrawLineEx(point(x, y), point(end_x, end_y), weight, ink);
  };
  DrawCircleV(point(.33f, -.21f), size * .145f, wash);
  for (int i = 0; i < 7; ++i) {
    float x = -.72f + i * .21f;
    float peak = -.16f - (i % 3) * .10f;
    DrawTriangle(point(x, peak), point(x - .23f, .09f), point(x + .33f, .09f),
                 wash);
    for (int j = 0; j < 7; ++j) {
      stroke(x + j * .02f, peak + j * .02f, x - .18f + j * .018f, .09f, 1);
    }
  }
  for (int i = 0; i < 17; ++i) {
    const float x = -.88f + i * .11f;
    if (mine && std::abs(x) < .31f) {
      continue;
    }
    const float tree = .12f + .042f * ((i * 7) % 6);
    for (int j = 0; j < 3; ++j) {
      const float y = .17f - tree + j * tree * .23f;
      const float width = tree * (.15f + j * .04f);
      DrawTriangle(point(x, y), point(x - width, y + tree * .49f),
                   point(x + width, y + tree * .49f), ink);
    }
    stroke(x, .10f, x, .20f);
  }
  if (mine) {
    for (float side : {-1.f, 1.f}) {
      stroke(side * .2f, .19f, side * .09f, -.32f, 5);
      stroke(side * .17f, .08f, -side * .12f, -.22f, 3);
    }
    stroke(-.15f, -.32f, .15f, -.32f, 6);
    stroke(-.15f, -.23f, .15f, -.23f, 4);
    stroke(0, -.28f, 0, .03f);
    DrawRectangleRec({center.x - .06f * size, center.y + .03f * size,
                      .12f * size, .08f * size},
                     ink);
  }
  for (int i = 0; i < 8; ++i) {
    const float x = .95f - i * .095f;
    stroke(-x, .2f + i * .016f, x, .2f + i * .016f, i % 3 + 1);
  }
}
}  // namespace
void Renderer::ResidentPortrait(const Save& save, int npc, Vector2 center,
                                float radius, bool selected) {
  Medallion(center, radius, {46, 78, 78, 255}, selected ? kAccent : kBrass);
  const float r = radius - 3;
  DrawTexturePro(ResidentStrip(save, npc), {244, 2, 40, 40},
                 {center.x, center.y, 2 * r, 2 * r}, {r, r}, 0, WHITE);
}
void Renderer::ArchiveBinding(Rectangle cover, int index, int count,
                              const std::function<void()>& content) {
  Binding(cover);
  const float spine = cover.x + cover.width * .5f;
  const float half = cover.width * .5f - 28;
  const float top = cover.y + 17;
  const float height = cover.height - 44;
  const int leaves = count < 2 ? 0 : std::lround(5.f * index / (count - 1));
  const Rectangle left{spine - half, top, half, height},
      right{spine, top, half, height};
  PageStack(left, true, 1 + leaves);
  PageStack(right, false, 6 - leaves);
  // The archive and manual are mutually exclusive. Reuse the two sheets,
  // but refresh live quotes and keyboard highlights on each frame.
  constexpr int kArchive = -2;
  const float scale = std::min(float(GetRenderWidth()) / GetScreenWidth(), 2.f);
  const int pixels = std::lround(2 * half * scale);
  const int lines = std::lround(height * scale);
  if (shown_chapter_ != kArchive || spread_.texture.width != pixels ||
      spread_.texture.height != lines) {
    CloseManual();
  }
  if (!spread_.id || shown_page_ != index) {
    turn_forward_ = index > shown_page_;
    std::swap(previous_spread_, spread_);
    if (!spread_.id) {
      spread_ = LoadRenderTexture(pixels, lines);
      SetTextureFilter(spread_.texture, TEXTURE_FILTER_BILINEAR);
    }
    shown_chapter_ = kArchive;
    shown_page_ = index;
    turn_started_ = GetTime();
  }
  BeginTextureMode(spread_);
  ClearBackground(kPaper);
  BeginMode2D({{0, 0}, {left.x, top}, 0, scale});
  Paper(left, true);
  Paper(right, false);
  content();
  EndMode2D();
  EndTextureMode();
  DrawSpread(spine, top, half, height);
  const float ribbon = spine + half - 39;
  DrawRectangle(ribbon, top - 12, 20, 50, {130, 46, 34, 255});
  DrawTriangle({ribbon, top + 37}, {ribbon, top + 50}, {ribbon + 12, top + 37},
               {130, 46, 34, 255});
  DrawTriangle({ribbon + 8, top + 37}, {ribbon + 20, top + 50},
               {ribbon + 20, top + 37}, {130, 46, 34, 255});
  DrawPoly({ribbon + 10, top + 16}, 4, 6, 0, kGilt);
}
void Renderer::ArchivePlate(Vector2 center, float size, bool mine) {
  Bookplate(center, size, mine);
}
void Renderer::CloseManual() {
  for (auto* target : {&spread_, &previous_spread_}) {
    if (target->id) {
      UnloadRenderTexture(*target);
      *target = {};
    }
  }
  shown_chapter_ = -1;
}
namespace {
struct Chapter {
  std::string title;
  std::string body;
};
const std::vector<Chapter>& ManualChapters() {
  static const auto chapters = [] {
    std::ifstream file(FRONTIER_ROOT "/content/manual.md");
    std::vector<Chapter> book;
    for (std::string line; std::getline(file, line);) {
      if (line.starts_with("### ")) {
        book.push_back({line.substr(4), {}});
      } else if (!book.empty() && !line.starts_with("|---")) {
        if (line.empty() && book.back().body.empty()) {
          continue;
        }
        std::erase(line, '*');
        std::erase(line, '`');
        book.back().body += line + "\n";
      }
    }
    if (book.empty()) {
      book.push_back({"Manual", "Could not read content/manual.md."});
    }
    return book;
  }();
  return chapters;
}
}  // namespace
void Renderer::DrawManual(Ui& ui) {
  if (shown_chapter_ < -1) {
    CloseManual();
  }
  const auto& chapters = ManualChapters();
  const int count = static_cast<int>(chapters.size());
  const float w = GetScreenWidth(), h = GetScreenHeight();
  const float tab_width = std::clamp(w * .105f, 102.f, 175.f);
  const float half = std::floor(std::min(680.f, w / 2 - tab_width - 53));
  const float spine = std::floor(w / 2);
  const float left = spine - half, right = spine + half;
  const float top = 46, bottom = h - 106, height = bottom - top;
  const float pad = w < 1100 ? 20 : 32;
  const float width = half - 2 * pad;
  ClearBackground(kInk);
  DrawRectangleGradientV(0, 0, w, h, {32, 59, 55, 255}, kInk);
  auto button = [&](Rectangle box, const std::string& name) {
    DrawRectangleRounded(box, .2f, 8,
                         CheckCollisionPointRec(GetMousePosition(), box)
                             ? kBrass
                             : Color{35, 70, 68, 255});
    LedgerText(Tr(name), {box.x + 5, box.y, box.width - 10, box.height}, 16,
               kPaper);
    return UiActivate(box, true, "book:" + name);
  };
  if (button({w - 140, h - 58, 124, 39}, "Close · Esc")) {
    ui.manual_open = false;
  }
  if (ui.book_cover) {
    CloseManual();
    const float mid = w / 2;
    Binding({mid - half / 2, top - 18, half, height + 46});
    DrawRectangleGradientH(mid - half / 2 + 12, top, 27, height, kLeather,
                           {48, 22, 14, 226});
    DrawRectangleLinesEx(
        {mid - half / 2 + 47, top + 15, half - 76, height - 26}, 2, kGilt);
    LedgerText("FOREST FRONTIER",
               {mid - half / 2 + 62, top + height * .14f, half - 104, 55}, 34,
               kGilt);
    const Vector2 crest{mid + 9, top + height * .46f};
    DrawRing(crest, 80, 82, 0, 360, 80, kGilt);
    DrawRing(crest, 88, 89, 0, 360, 80, kGilt);
    Emblem(Mark::kPine, crest, 115, kGilt);
    LedgerText(Tr("Field manual"),
               {mid - half / 2 + 62, top + height * .72f, half - 104, 46}, 26,
               kGilt);
    if (button({mid - 116, h - 58, 232, 39}, "Open book") || MenuConfirm() ||
        MenuRight()) {
      ui.book_cover = false;
    }
    return;
  }
  Binding({left - 34, top - 24, 2 * half + 68, height + 62});
  auto select = [&](int index) {
    ui.chapter = (index + count) % count;
    ui.book_page = 0;
  };
  if (MenuDown()) {
    select(ui.chapter + 1);
  }
  if (MenuUp()) {
    select(ui.chapter - 1);
  }
  if (button({16, h - 58, 124, 39}, "Cover")) {
    ui.book_cover = true;
  }
  const bool translated = ActiveSettings().language != "en";
  const float leading = TextSize(16) + 6;
  const int rows = std::max(1, static_cast<int>((height - 128) / leading));
  auto layout = [&] {
    const auto& chapter = chapters[ui.chapter];
    const std::string key = chapter.title + ActiveSettings().language;
    if (book_width_ == width && book_leading_ == leading &&
        book_title_ == key && book_rows_ == rows) {
      return;
    }
    book_rows_ = rows;
    book_width_ = width;
    book_leading_ = leading;
    book_title_ = key;
    const auto guide = "Guide: " + chapter.title;
    const auto body = translated ? Tr(guide) : guide;
    const auto split = body.find('~');
    if (split == std::string::npos) {
      book_lines_ = WrapLines(chapter.body, width, 16);
    } else {
      book_lines_ = WrapLines(body.substr(0, split), width, 16);
      const auto facing = WrapLines(body.substr(split + 1), width, 16);
      if (static_cast<int>(book_lines_.size()) <= rows &&
          static_cast<int>(facing.size()) <= rows) {
        book_lines_.resize(rows);
      } else {
        book_lines_.push_back("");
      }
      book_lines_.insert(book_lines_.end(), facing.begin(), facing.end());
    }
    while (!book_lines_.empty() && book_lines_.back().empty()) {
      book_lines_.pop_back();
    }
  };
  layout();
  auto spreads = [&] {
    return std::max(
        1, (static_cast<int>(book_lines_.size()) + 2 * rows - 1) / (2 * rows));
  };
  ui.book_page = std::clamp(ui.book_page, 0, spreads() - 1);
  const float wheel = GetMouseWheelMove();
  const bool prev =
      UiActivate({left + pad, bottom - 41, 126, 31}, true, "book:previous");
  const bool next =
      UiActivate({right - pad - 126, bottom - 41, 126, 31}, true, "book:next");
  if (prev || wheel > 0 || MenuLeft() || IsKeyPressed(KEY_PAGE_UP)) {
    if (ui.book_page > 0) {
      --ui.book_page;
    } else if (ui.chapter > 0) {
      select(ui.chapter - 1);
      layout();
      ui.book_page = spreads() - 1;
    } else {
      ui.book_cover = true;
    }
  }
  if (next || wheel < 0 || MenuRight() || IsKeyPressed(KEY_PAGE_DOWN)) {
    if (ui.book_page + 1 < spreads()) {
      ++ui.book_page;
    } else if (ui.chapter + 1 < count) {
      select(ui.chapter + 1);
      layout();
    }
  }
  const float progress =
      ui.chapter + static_cast<float>(ui.book_page) / spreads();
  const float layers = 13.f / count;
  PageStack({left, top, half, height}, true, 1 + std::round(progress * layers));
  PageStack({spine, top, half, height}, false,
            1 + std::round((count - progress) * layers));
  // Keep the ribbon root on the sheet containing the chapter opening.
  // Its tail follows that sheet across the binding when it is turned.
  const float row = (height - 25) / count;
  constexpr std::array<Color, 5> ribbons = {Color{43, 95, 85, 255},
                                            {116, 61, 46, 255},
                                            {46, 75, 97, 255},
                                            {108, 77, 39, 255},
                                            {86, 66, 85, 255}};
  int chosen = -1;
  for (int i = 0; i < count; ++i) {
    const bool past = i < ui.chapter;
    const bool active = i == ui.chapter;
    const float direction = past ? -1 : 1;
    const float depth =
        active ? 0 : 2 * std::round(std::abs(i - progress) * layers);
    const float root = (past ? left : right) + direction * depth;
    const float y = top + 5 + i * row + depth;
    const float length = tab_width + 8 + (active ? 25.f : float((i * 11) % 17));
    const float thickness = std::min(42.f, row - 6);
    Rectangle strip{past ? root - length : root, y, length, thickness};
    const bool lit = active || UiFocused(strip) ||
                     CheckCollisionPointRec(GetMousePosition(), strip);
    const auto color = lit ? kGilt : ribbons[i % ribbons.size()];
    const float end = root + direction * length;
    DrawRectangleRec({strip.x, y + 4, length, thickness}, {0, 0, 0, 110});
    DrawRectangleGradientV(strip.x, y, length, thickness,
                           ColorBrightness(color, .1f),
                           ColorBrightness(color, -.18f));
    for (float edge : {y, y + thickness}) {
      DrawLineEx({root, edge}, {end, edge}, 1, kGilt);
      const Vector2 tip{end + direction * 10, edge}, corner{end, edge},
          notch{end, y + thickness / 2};
      if ((edge == y) != past) {
        DrawTriangle(corner, notch, tip, color);
      } else {
        DrawTriangle(notch, corner, tip, color);
      }
    }
    DrawRectangleGradientH(past ? root - 16 : root, y, 16, thickness,
                           past ? BLANK : Color{30, 12, 8, 186},
                           past ? Color{30, 12, 8, 186} : BLANK);
    DrawPoly({root + direction * 10, y + thickness / 2}, 4, 3, 0, kGilt);
    LedgerText(Tr(chapters[i].title),
               {strip.x + (past ? 4.f : 17.f), y, length - 21, thickness}, 16,
               lit ? kInk : kPaper);
    if (UiActivate(strip, true, "book:" + chapters[i].title)) {
      chosen = i;
    }
  }
  const float scale = std::min(float(GetRenderWidth()) / w, 2.f);
  const int pixels = std::round(half * 2 * scale);
  const int lines_high = std::round(height * scale);
  if (spread_.texture.width != pixels || spread_.texture.height != lines_high) {
    CloseManual();
  }
  if (shown_chapter_ != ui.chapter || shown_page_ != ui.book_page) {
    turn_forward_ = ui.chapter == shown_chapter_ ? ui.book_page > shown_page_
                                                 : ui.chapter > shown_chapter_;
    std::swap(previous_spread_, spread_);
    if (!spread_.id) {
      spread_ = LoadRenderTexture(pixels, lines_high);
      SetTextureFilter(spread_.texture, TEXTURE_FILTER_BILINEAR);
    }
    shown_chapter_ = ui.chapter;
    shown_page_ = ui.book_page;
    turn_started_ = GetTime();
    BeginTextureMode(spread_);
    ClearBackground(kPaper);
    BeginMode2D({{0, 0}, {left, top}, 0, scale});
    Paper({left, top, half, height}, true);
    Paper({spine, top, half, height}, false);
    for (int side = 0; side < 2; ++side) {
      const float x = (side ? spine : left) + pad;
      const auto& title = chapters[ui.chapter].title;
      LedgerText(side ? Tr(title) : Tr("Field manual"),
                 {x, top + 13, width, 36}, 23, kSepia);
      DrawLine(x, top + 55, x + width, top + 55, kBrass);
      DrawPoly({x + width / 2, top + 55}, 4, 5, 0, kSepia);
      const int page = 2 * ui.book_page + side;
      const int first = page * rows;
      int lines =
          std::clamp(static_cast<int>(book_lines_.size()) - first, 0, rows);
      while (lines && book_lines_[first + lines - 1].empty()) {
        --lines;
      }
      for (int i = 0; i < lines; ++i) {
        Text(book_lines_[first + i], x, top + 71 + i * leading, 16, kInk);
      }
      const float room = height - 128 - lines * leading;
      if (room > 104) {
        const Vector2 center{x + width / 2, bottom - 55 - room * .5f};
        if (side) {
          Bookplate(center, std::min(width * .44f, room), title == "Mining");
        } else {
          const float radius = std::min(66.f, room * .33f);
          DrawRing(center, radius - 2, radius, 0, 360, 72, kBrass);
          DrawRing(center, radius + 5, radius + 6, 0, 360, 72, kBrass);
          if (title == "Mining") {
            DrawLineEx({center.x - radius * .48f, center.y + radius * .55f},
                       {center.x + radius * .36f, center.y - radius * .40f},
                       radius * .13f, kSepia);
            DrawRing({center.x - radius * .26f, center.y + radius * .27f},
                     radius * .81f, radius * 1.04f, -87, -6, 32, kSepia);
          } else {
            Emblem(Mark::kBook, center, radius * 1.35f, kSepia);
          }
        }
      }
      DrawLine(x, bottom - 49, x + width, bottom - 49, kBrass);
      LedgerText(
          std::to_string(ui.chapter + 1) + "  ·  " + std::to_string(page + 1),
          {side ? x : x + width - 100, bottom - 41, 100, 31}, 16, kSepia);
      LedgerText(Tr(side ? "Next" : "Previous"),
                 {side ? x + width - 126 : x, bottom - 41, 126, 31}, 17,
                 kSepia);
    }
    EndMode2D();
    EndTextureMode();
  }
  DrawSpread(spine, top, half, height);
  DrawRectangle(spine + 12, top - 13, 17, 59, {144, 47, 38, 255});
  DrawLine(spine + 15, top - 13, spine + 15, top + 46, kGilt);
  DrawLine(spine + 25, top - 13, spine + 25, top + 46, kGilt);
  LedgerText(Tr("↑ ↓ Chapters   ·   ← → Pages   ·   Tab + Enter"),
             {150.f, h - 58, w - 300, 39}, 16, kPaper);
  if (chosen >= 0) {
    select(chosen);
  }
}
void Renderer::DrawSpread(float spine, float top, float half, float height) {
  constexpr double kTurnSeconds = .36;
  const float phase =
      previous_spread_.id
          ? std::clamp((GetTime() - turn_started_) / kTurnSeconds, 0., 1.)
          : 1.;
  for (bool is_left : {true, false}) {
    // Keep the landing page underneath until the moving leaf covers it.
    const bool waiting = phase < 1.f && is_left == turn_forward_;
    DrawLeaf(waiting ? previous_spread_.texture : spread_.texture, spine, top,
             half, height, is_left, 1, 0);
  }
  DrawGutter(spine, top, top + height, half);
  if (phase < 1) {
    const float angle = PI * phase * phase * (3 - 2 * phase);
    const bool front = phase < .5f;
    const bool is_left = front != turn_forward_;
    const float extent = std::abs(std::cos(angle));
    const float lift = std::sin(angle);
    const float shadow_width = std::min(half, half * extent + lift * 65);
    const Color shadow{45, 22, 10, static_cast<unsigned char>(lift * 119)};
    DrawRectangleGradientH(is_left ? spine - shadow_width : spine, top,
                           shadow_width, height, is_left ? BLANK : shadow,
                           is_left ? shadow : BLANK);
    DrawLeaf(front ? previous_spread_.texture : spread_.texture, spine, top,
             half, height, is_left, extent, lift);
  }
}
namespace {
void OpenTutorial(const Save& save, Ui& ui) {
  ui.realm_open = ui.strategy_goals = ui.work_picker = false;
  ui.command_target = {};
  ui.guide_dismissed = true;
  ui.opening_guide = save.turn < 50;
  if (!ui.opening_guide) {
    // The live checklist has ended; the opening lesson is still readable.
    ui.chapter = 0;
    ui.book_page = 0;
    ui.book_cover = false;
    ui.manual_open = true;
  }
}
}  // namespace
void Renderer::DrawShortcuts(Save& save, Ui& ui,
                             const ShortcutAnchors& layout) {
  using enum ShortcutAnchors::Destination;
  const auto& anchors = layout.boxes;
  const float w = GetScreenWidth(), h = GetScreenHeight();
  const int hidden = std::count_if(anchors.begin(), anchors.end(),
                                   [](Rectangle r) { return !r.width; });
  const int columns =
      std::max(1, w - 32 >= hidden * 155 ? hidden : (hidden + 1) / 2);
  const int lines = (hidden + columns - 1) / columns;
  const float cell = std::min(168.f, (w - 32) / columns);
  const float progress = std::clamp(
      static_cast<float>((ui.time - ui.shortcut_start) / .18), 0.f, 1.f);
  const float lift = 14 * (1 - progress) * (1 - progress);
  int next = 0;
  const auto& bindings = ActiveSettings().bindings;
  const auto* resident = GetCitizen(save, save.controlled_npc);
  const int city = resident ? resident->city : save.home_city;
  const bool beginner = !HasSkill(save, "gathering");
  auto row = [&](int i, const std::string& name, const std::string& key,
                 bool pressed, bool enabled = true) {
    const auto anchor = anchors[i];
    const bool attached = anchor.width > 0;
    const bool beside =
        attached && (i == kResidents || i == kGoals || i == kFleet);
    const bool above = anchor.y > h / 2;
    const float key_width =
        beside
            ? 30.f
            : std::clamp(MeasureTextEx(GetFont(17), key.c_str(), 17, 1).x + 18,
                         30.f, attached ? anchor.width - 4 : 90.f);
    Rectangle box;
    if (beside) {
      box = {anchor.x + anchor.width - 6, anchor.y, 30, 26};
    } else if (attached) {
      box = {anchor.x + (anchor.width - key_width) / 2,
             above ? anchor.y - 34 : anchor.y + anchor.height + 6, key_width,
             26};
    } else {
      const int line = next / columns;
      const int count = std::min(columns, hidden - line * columns);
      box = {(w - cell * count) / 2 + (next % columns) * cell + 3,
             h - 154 - (lines - line) * 42, cell - 6, 36};
      ++next;
    }
    const bool lit =
        enabled &&
        (UiFocused(box) || CheckCollisionPointRec(GetMousePosition(), box) ||
         (attached && CheckCollisionPointRec(GetMousePosition(), anchor)));
    // Keep focus geometry still while the key rises out of its control.
    auto visual = box;
    if (beside) {
      visual.x -= lift;
    } else {
      visual.y += (attached && !above ? -lift : lift);
    }
    const auto gold = lit ? kPaper : kAccent;
    auto cap = visual;
    if (beside) {
      DrawPoly({visual.x, visual.y + 13}, 4, 5, 0, gold);
    } else if (attached) {
      const float mid = visual.x + visual.width / 2;
      DrawPoly({mid, above ? visual.y + visual.height : visual.y}, 4, 6, 0,
               gold);
    } else {
      DrawRectangleRounded(visual, .48f, 8,
                           lit ? Color{36, 87, 78, 255} : kSlate);
      DrawRectangleRoundedLinesEx(visual, .48f, 8, 1, lit ? kAccent : kBrass);
      cap = {visual.x + 5, visual.y + 5, key_width, 26};
      LedgerText(Tr(name),
                 {cap.x + key_width + 8, visual.y,
                  visual.width - key_width - 19, visual.height},
                 17, enabled ? kPaper : kSoft, false);
    }
    DrawRectangleRounded({cap.x - 1, cap.y + 1, cap.width + 2, cap.height + 2},
                         .42f, 6, kInk);
    DrawRectangleRounded(cap, .42f, 6, enabled ? gold : kSoft);
    const auto primary = key.substr(0, key.find(" / "));
    const auto display =
        attached && key == "Tab + Enter" ? "Tab"
        : attached &&
                MeasureTextEx(GetFont(16), key.c_str(), 16, 1).x > cap.width - 4
            ? primary
            : key;
    LedgerText(display, cap, 18, kInk);
    if (lit) {
      ui.strategy_hint = key + "   ·   " + Tr(name);
    }
    const bool clicked =
        enabled && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        ((attached && CheckCollisionPointRec(GetMousePosition(), anchor)) ||
         CheckCollisionPointRec(GetMousePosition(), visual));
    if ((UiActivate(box, enabled, "shortcut:" + std::to_string(i)) || clicked ||
         (pressed && enabled)) &&
        !ui.shortcuts_used) {
      ui.shortcuts_used = true;
      ClearUiFocus();
      ui.work_picker = false;
      ui.command_target = {};
      ui.realm_open = false;
      ui.strategy_goals = false;
      ui.vessel_preview = 0;
      return true;
    }
    return false;
  };
  ui.strategy_hint =
      "Press a key or click   ·   Tab / arrows + Enter   ·   Release Option / "
      "Alt to close";
  // These rows share the player's configured keyboard bindings. Additional
  // guide-only keys yield to rebinding, including alternate keys.
  constexpr std::array actions = {
      InputAction::kResidents, InputAction::kInventory,   InputAction::kCraft,
      InputAction::kQuests,    InputAction::kQuestAction, InputAction::kNation,
      InputAction::kHall,      InputAction::kProgress,    InputAction::kMap,
      InputAction::kGather,    InputAction::kTalk};
  auto usable = [](int code) {
    return code && code != KEY_TAB && (code < KEY_RIGHT || code > KEY_UP);
  };
  auto guide_keys = [&](InputAction action) {
    const auto b = bindings[static_cast<int>(action)];
    if (!usable(b.primary)) {
      return usable(b.alternative) ? KeyName(b.alternative)
                                   : std::string{"Tab + Enter"};
    }
    return usable(b.alternative) ? BindingName(bindings, action)
                                 : KeyName(b.primary);
  };
  auto pressed = [&](InputAction action) {
    const auto b = bindings[static_cast<int>(action)];
    return (usable(b.primary) && IsKeyPressed(b.primary)) ||
           (usable(b.alternative) && IsKeyPressed(b.alternative));
  };
  auto bound = [&](int i, const std::string& name, InputAction action,
                   bool enabled = true) {
    return row(i, name, guide_keys(action), pressed(action), enabled);
  };
  auto extra = [&](int i, const std::string& name, int key) {
    const bool reserved =
        std::any_of(actions.begin(), actions.end(), [&](auto action) {
          const auto b = bindings[static_cast<int>(action)];
          return key == b.primary || key == b.alternative;
        });
    return row(i, name, reserved ? "Tab + Enter" : KeyName(key),
               !reserved && IsKeyPressed(key));
  };
  auto state = [&](int tab, bool hall = false) {
    StoreControlled(save);
    ui.government = true;
    ui.town_hall = hall;
    const int local = CityAt(save, save.player);
    ui.gov_city = local >= 0 ? local : save.home_city;
    ui.gov_tab = tab;
    ui.news_article = -1;
    ui.gov_page = 0;
    ui.gov_facility = 0;
    ui.state_search_focus = false;
    ui.gov_status.clear();
  };
  if (bound(kState, "Towns & diplomacy", InputAction::kNation)) {
    state(5);
  }
  if (bound(kResidents, "Residents", InputAction::kResidents)) {
    state(0);
  }
  if (bound(kResources, "Resources & cargo", InputAction::kInventory)) {
    state(1);
  }
  if (bound(kProduction, "Production", InputAction::kCraft)) {
    state(2);
  }
  const auto projects = guide_keys(InputAction::kQuests) + " / " +
                        guide_keys(InputAction::kQuestAction);
  if (row(kProjects, "Projects", projects,
          pressed(InputAction::kQuests) ||
              pressed(InputAction::kQuestAction))) {
    state(3);
  }
  if (bound(kHall, "Town hall", InputAction::kHall)) {
    state(3, true);
  }
  if (extra(kGrowth, "Growth", KEY_G)) {
    state(6);
  }
  if (extra(kHistory, "History", KEY_J)) {
    state(7);
  }
  if (bound(kKnowledge, "Knowledge", InputAction::kProgress)) {
    ui.progression = true;
    ui.summary.tab = 4;
    ui.summary.editable = true;
    ui.summary.status.clear();
  }
  if (bound(kAtlas, "Atlas", InputAction::kMap)) {
    OpenAtlas(save, ui);
  }
  const bool realm = extra(kRealm, "Diplomacy", KEY_R);
  const bool fleet = extra(kFleet, "Fleet", KEY_V);
  if (realm || fleet) {
    ui.realm_open = true;
    ui.realm_city = city;
    ui.vessel_preview = fleet ? 1 : 0;
    ui.roster_folded = false;
  }
  if (extra(kGoals, "Goals", KEY_B)) {
    ui.strategy_goals = true;
    ui.roster_folded = false;
  }
  if (extra(kTutorial, "First 50 turns", KEY_Z)) {
    OpenTutorial(save, ui);
  }
  if (extra(kOrders, "Trade", KEY_T)) {
    state(4);
  }
  if (bound(kWork, beginner ? "Learn Gathering" : "Work orders",
            InputAction::kGather, resident != nullptr)) {
    ui.work_picker = true;
  }
  if (bound(kTalk, "Talk to resident", InputAction::kTalk,
            resident != nullptr)) {
    ui.npc = save.controlled_npc;
    ui.npc_chat = ui.chat_editing = true;
    ui.input.clear();
    ui.chat_scroll = 0;
  }
  LedgerText(Tr(ui.strategy_hint), {12, h - 27, w - 24, 25}, 16, kPaper);
}
namespace {
void DrawClimbingRoute(float x, float y, float progress, bool reached) {
  auto point = [&](float a, float b) { return Vector2{x + a, y + b}; };
  DrawRectangleGradientV(x, y, 326, 177, {23, 59, 76, 255},
                         {213, 211, 172, 255});
  DrawCircleV(point(59, 43), 21, {251, 214, 139, 255});
  for (int i = 0; i < 6; ++i) {
    const float base = 44 + i * 47;
    const auto top = point(base, 54 + 28 * std::sin(i * 4.f));
    DrawTriangle(top, point(base - 44, 143), point(base + 44, 143),
                 {81, 117, 129, 255});
    DrawTriangle(top, point(base - 11, top.y - y + 23),
                 point(base + 10, top.y - y + 20), {190, 211, 209, 255});
  }
  const auto summit = point(240, 26);
  DrawTriangle(summit, point(39, 160), point(235, 160), {167, 139, 98, 255});
  DrawTriangle(summit, point(235, 160), point(326, 160), {49, 73, 83, 255});
  DrawTriangle(summit, point(111, 160), point(166, 160), {100, 98, 88, 255});
  DrawTriangle(summit, point(167, 74), point(205, 61), {249, 235, 202, 255});
  DrawTriangle(summit, point(205, 61), point(222, 83), RAYWHITE);
  DrawTriangle(summit, point(222, 83), point(251, 70), {223, 233, 233, 255});
  DrawTriangle(summit, point(251, 70), point(272, 76), {166, 193, 204, 255});
  DrawRectangle(x, y + 156, 326, 21, {30, 61, 56, 255});
  for (int i = 0; i < 14; ++i) {
    const float base = 12 + 22 * i;
    const float height = 12 + (i * 19) % 23;
    DrawTriangle(point(base, 164 - height), point(base - 9, 165),
                 point(base + 9, 165), {27, 58, 51, 255});
  }
  DrawTriangle(point(44, 131), point(23, 161), point(71, 161),
               {245, 181, 88, 255});
  DrawTriangle(point(44, 131), point(43, 161), point(71, 161),
               {166, 79, 44, 255});
  DrawLineEx(summit, point(240, 7), 2, kInk);
  DrawTriangle(point(240, 7), point(240, 18), point(258, 12),
               reached ? GOLD : MAROON);
  const std::array route{point(67, 151), point(114, 125), point(165, 113),
                         point(152, 97), point(209, 78),  point(199, 62),
                         summit};
  for (int i = 0; i < 6; ++i) {
    DrawLineEx(route[i], route[i + 1], 4, {30, 42, 45, 230});
    DrawLineEx(route[i], route[i + 1], 1.7f, kAccent);
    if (progress * 6 >= i && progress * 6 <= i + 1) {
      const auto a = route[i], b = route[i + 1];
      const float t = progress * 6 - i;
      const Vector2 marker{std::lerp(a.x, b.x, t), std::lerp(a.y, b.y, t)};
      DrawCircleV(marker, 7, kInk);
      DrawCircleV(marker, 4, kTeal);
    }
  }
}
}  // namespace
void Renderer::DrawOceanDesk(Save& save, Ui& ui) {
  const int city = ui.berth_city;
  const auto* port = Harbor(save, city, ui.berth);
  if (!port || (!port->model && ui.ocean_page != 3) || save.turn_steps) {
    ui.ocean_open = false;
    return;
  }
  const auto& p = *port;
  const int region = ui.ocean_region;
  const auto& coast = save.coasts[region];
  const bool idle = p.phase == "berth" && !p.construction;
  const float x = (GetScreenWidth() - 760) * .5f,
              y = (GetScreenHeight() - 490) * .5f;
  DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), {5, 17, 21, 172});
  Panel({x, y, 760, 490});
  auto line = [&](const std::string& value, float left, float top,
                  Color color = kPaper) {
    Wrapped(value, x + left, y + top, 332, 17, color, 2);
  };
  auto button = [&](const std::string& title, float left, float top,
                    float width, const std::string& key, bool enabled = true,
                    bool active = false) {
    Rectangle box{x + left, y + top, width, 34};
    DrawRectangleRounded(box, .32f, 6,
                         active && enabled ? kAccent : Color{49, 77, 69, 255});
    if (UiFocused(box) || CheckCollisionPointRec(GetMousePosition(), box)) {
      DrawRectangleRoundedLinesEx(box, .32f, 6, 2, kAccent);
    }
    auto text = Tr(title);
    float size = 17;
    while (size > 11 && Measure(text, size) > width - 12) {
      --size;
    }
    Text(text, box.x + (box.width - Measure(text, size)) / 2,
         box.y + (34 - size) / 2, size,
         enabled ? (active ? kInk : kPaper) : kSoft);
    return UiActivate(box, enabled, "ocean:" + key);
  };
  const std::array<std::string, 5> tabs = {"Expeditions", "Markets", "Names",
                                           "Reports", "Partners"};
  for (int i = 0; i < int(tabs.size()); ++i) {
    if (button(tabs[i], 24 + 144 * i, 21, 136, "page" + std::to_string(i),
               p.model || i == 3, i == ui.ocean_page)) {
      ui.ocean_page = i;
      ui.ocean_status.clear();
      return;
    }
  }
  DrawLineEx({x + 379, y + 73}, {x + 379, y + 386}, 1, kBrass);
  if (ui.ocean_page == 3) {
    if (save.reports.empty()) {
      line(Tr("No voyages recorded yet"), 25, 94, kAccent);
    } else {
      const int count = save.reports.size();
      ui.ocean_report %= count;
      const auto& report = save.reports[count - 1 - ui.ocean_report];
      line(report.ship + " · " + Tr("Turn") + " " + std::to_string(report.turn),
           24, 83, kAccent);
      line(report.crew, 24, 139, kTeal);
      Wrapped(report.result, x + 24, y + 198, 330, 17, kPaper, 5);
      if (button("Older", 24, 340, 155, "older", ui.ocean_report + 1 < count)) {
        ++ui.ocean_report;
      }
      if (button("Newer", 194, 340, 155, "newer", ui.ocean_report > 0)) {
        --ui.ocean_report;
      }
      DrawRectangle(x + 398, y + 80, 334, 294, {20, 52, 59, 255});
      for (int i = 1; i < 8; ++i) {
        DrawLine(x + 398 + i * 41, y + 80, x + 398 + i * 41, y + 374,
                 {44, 84, 86, 255});
      }
      auto project = [&](Vec v) {
        return Vector2{x + 565 + v.x * (154.f / save.Meridian()),
                       y + 315 + v.y * .0048f};
      };
      for (int cell : report.chart) {
        const auto pixel =
            project({(cell / 2 % kChartColumns - kChartColumns / 2) * 500.f,
                     (cell / 2 / kChartColumns - 98) * 500.f});
        DrawRectangleV(
            pixel, {2.5f, 2.5f},
            cell % 2 ? Color{142, 169, 114, 255} : Color{45, 102, 121, 255});
      }
      for (size_t i = 1; i < report.track.size(); ++i) {
        if (std::abs(report.track[i - 1].x - report.track[i].x) >
            save.Meridian()) {
          continue;
        }
        DrawLineEx(project(report.track[i - 1]), project(report.track[i]), 2,
                   kAccent);
      }
      if (!report.track.empty()) {
        DrawCircleV(project(report.track.front()), 4, kTeal);
      }
    }
  } else {
    DrawVesselProfile({x + 26, y + 78, 326, 177}, Vessel(p.model), GetTime());
    line(ShipName(save, p) + " · " + std::to_string(p.hull) + "%", 26, 266,
         kAccent);
    line(p.captain < 0 ? Settlements()[city].name
                       : ResidentName(save, p.captain) + " · " + p.phase,
         26, 302);
    if (button(FeatureName(save, region, 0) + "  >", 26, 343, 326, "region")) {
      ui.ocean_region = (region + 1) % 3;
      ui.ocean_status.clear();
      return;
    }
    if (ui.ocean_page == 0) {
      std::vector<Mission> choices =
          p.IsSurvey()
              ? std::vector<Mission>{Mission::kChart,  Mission::kProspect,
                                     Mission::kNature, Mission::kContact,
                                     Mission::kRescue, Mission::kCircumnavigate,
                                     Mission::kAccord, Mission::kAscent}
              : std::vector<Mission>{Mission::kFish, Mission::kTrade,
                                     Mission::kColony, Mission::kEvacuate,
                                     Mission::kManual};
      const auto mission = choices[ui.ocean_choice % choices.size()];
      if (button(Tr(MissionName(mission)) + "  >", 400, 80, 330, "mission")) {
        ui.ocean_choice = (ui.ocean_choice + 1) % choices.size();
        return;
      }
      const std::array<std::string, 9> hints = {
          "Ocean ship + Astronomy. Take two timber to establish a camp and "
          "search for fresh water.",
          "Give the captain a pickaxe to identify local exports.",
          "Record local species and habitats beyond camp.",
          "Meet a coastal delegation. Return to build trust.",
          "Two timber and four fish for the first ship in distress.",
          "A standard hull fishes nearby. Change coast to switch fishing "
          "grounds.",
          "Choose a lot in Markets. Bring four iron for barter.",
          "Carry settlers, tools and provisions to a surveyed camp.",
          "Expedition Barque + Astronomy. Sail east through all longitudes and "
          "return home."};
      const int passenger = mission == Mission::kColony && coast.stage < 3
                                ? ColonyPassenger(save, city, ui.berth)
                                : -1;
      const auto* signal =
          mission == Mission::kRescue ? RescueTarget(save) : nullptr;
      const int evacuee =
          coast.settlers.empty()
              ? -1
              : coast.settlers[ui.evacuee_index % coast.settlers.size()];
      if (mission == Mission::kRescue) {
        if (signal) {
          const bool raft = signal->log.raft_turns > 0;
          line(Tr(raft ? "Life raft" : "Distress") + " · " +
                   ShipName(save, *signal),
               400, 138, kAccent);
          line(ResidentName(save, signal->captain) + " · " +
                   std::to_string(raft ? signal->log.raft_turns
                                       : signal->log.distress) +
                   " " + Tr("turns"),
               400, 185);
          line(std::to_string(int(signal->position.x)) + ", " +
                   std::to_string(int(signal->position.y)),
               400, 226, kTeal);
          line(Tr(raft ? "Bring the survivor back to this port."
                       : "Repair the ship at sea."),
               400, 271);
        } else {
          line(Tr("No unassigned distress signals"), 400, 135, kTeal);
        }
      } else if (mission == Mission::kAccord) {
        Wrapped(Tr("Share storm forecasts for fog pilotage and first choice of "
                   "two common goods."),
                x + 402, y + 132, 324, 17, kPaper, 4);
        line(coast.contact ? CoastName(region, CoastRole::kRuler) + " · " +
                                 Tr("Trust") + " " + std::to_string(coast.trust)
                           : Tr("No contact"),
             400, 220, kTeal);
        if (coast.treaty_until > save.turn) {
          line(Tr("Chart treaty") + " · " +
                   std::to_string(coast.treaty_until - save.turn) + " " +
                   Tr("turns"),
               400, 277, kAccent);
        } else if (button(std::to_string(ui.ocean_term) + " " + Tr("turns") +
                              "  >",
                          400, 266, 330, "term")) {
          ui.ocean_term = 720 - ui.ocean_term;
          return;
        }
      } else if (mission == Mission::kCircumnavigate) {
        Wrapped(Tr(hints.back()), x + 402, y + 132, 324, 17, kPaper, 4);
        if (save.circumnavigator >= 0) {
          line(ResidentName(save, save.circumnavigator) + " · " +
                   save.circumnavigation_ship,
               400, 230, kAccent);
          line(Tr("Turn") + " " + std::to_string(save.circumnavigation_turn),
               400, 283, kTeal);
        }
      } else if (mission == Mission::kAscent) {
        if (!coast.summit.y) {
          line(Tr("Prospect first"), 400, 138, kAccent);
        } else {
          const bool active =
              p.log.mission == mission && p.destination == -7 - region;
          const auto camp = save.survey_camps[region];
          const auto peak = active ? ClimbTarget(save, p) : coast.summit;
          const bool custom = active && p.log.ridge_target.y;
          const auto* leader =
              active ? GetCitizen(save, p.specialist) : nullptr;
          const float progress =
              leader && (p.phase == "inland" || p.phase == "back to camp")
                  ? std::clamp(
                        Length(leader->position - camp) / Length(peak - camp),
                        0.f, 1.f)
                  : 0.f;
          DrawClimbingRoute(x + 26, y + 78, progress,
                            custom ? p.log.summit_reached : coast.ascents > 0);
          line((custom ? Tr("Atlas ridge") : FeatureName(save, region, 2)) +
                   " · " + std::to_string(MountainAt(save, peak).height) + " m",
               400, 132, kAccent);
          if (!custom && coast.first_climber >= 0) {
            line(Tr("First ascent") + " · " +
                     ResidentName(save, coast.first_climber),
                 400, 162, kTeal);
          }
          if (p.log.mission == Mission::kAscent &&
              p.destination == -7 - region) {
            line(ResidentName(save, p.specialist) + " · " + Tr(p.phase), 400,
                 194);
            line(
                Tr("Food") + " · " + std::to_string(p.log.field_food) + " / 10",
                400, 226);
            line(Tr("Turn") + " · " + std::to_string(p.log.field_turns) +
                     " · " + std::to_string(int(progress * 100)) + "%",
                 400, 258);
            if (leader && p.phase == "inland") {
              const auto rest = p.log.acclimatization;
              const auto status =
                  rest ? Tr("Acclimatization") + " · " + std::to_string(rest)
                  : ClimbingStorm(save, region, Proficiency(*leader, "climber"))
                      ? Tr("Sheltering from a storm")
                  : OceanConditions(leader->position, save.seed, save.turn)
                          .night
                      ? Tr("Night ascent")
                      : Tr("Clear route");
              line(status, 400, 298, kTeal);
            }
          } else {
            Wrapped(Tr("Caravel · Geology · Mountaineer with pickaxe. Bring 4 "
                       "reeds, 2 steel and 10 extra fish."),
                    x + 402, y + 205, 324, 17, kPaper, 5);
          }
        }
      } else if (mission == Mission::kManual) {
        if (!coast.contact) {
          line(Tr("No contact"), 400, 138, kTeal);
        } else {
          line(Tr(CoastManual(region)), 400, 124, kAccent);
          line(Tr(region == 0   ? "Ice: 75% speed"
                  : region == 1 ? "Storm: 1 less hull damage"
                                : "Fog: 90% speed"),
               400, 151, kTeal);
          line(Tr(CoastPolicy(coast)) + " · " +
                   std::to_string(coast.manuscripts),
               400, 177);
          Wrapped(Tr(coast.manual ? "Delivered to the admiralty"
                                  : "Trust 2 · Meteorology · Trading · Survey "
                                    "· 4 iron. Bring the book home."),
                  x + 402, y + 213, 324, 17, kPaper, 5);
        }
      } else if (mission == Mission::kEvacuate) {
        if (evacuee < 0) {
          line(Tr("No settlers"), 400, 138, kTeal);
        } else {
          if (button(ResidentName(save, evacuee) + "  >", 400, 138, 330,
                     "evacuee:" + std::to_string(region))) {
            ui.evacuee_index = (ui.evacuee_index + 1) % coast.settlers.size();
            return;
          }
          line(Settlements().at(GetCitizen(save, evacuee)->city).name, 400, 194,
               kAccent);
          Wrapped(Tr("Sail from the settler's home city. Leaving costs one "
                     "colony stage or cancels construction."),
                  x + 402, y + 235, 324, 17, kPaper, 5);
          if (coast.settlers.size() > 1 &&
              button("Evacuate all", 400, 298, 330, "group-evacuation", idle)) {
            ui.ocean_status =
                SendMission(save, city, ui.berth, region, mission, -2).message;
            return;
          }
        }
      } else if (mission == Mission::kColony) {
        line(Tr(ColonyStage(coast)) + " · " + Tr("Food") + " " +
                 std::to_string(coast.food) + " · " + Tr("Morale") + " " +
                 std::to_string(coast.morale),
             400, 134, kAccent);
        if (coast.settlers.size() > 1) {
          if (button(Tr("Governor") + ": " +
                         ResidentName(save, coast.settlers.front()) + "  >",
                     400, 162, 330, "governor:" + std::to_string(region))) {
            ui.ocean_status =
                ChooseGovernor(save, region, coast.settlers.back()).message;
            return;
          }
        } else {
          line(coast.settlers.empty()
                   ? Tr("No governor")
                   : Tr("Governor") + ": " +
                         ResidentName(save, coast.settlers.front()),
               400, 171);
        }
        line(coast.stage == 3 ? Tr("Supplies only · 10 fish")
             : passenger < 0  ? Tr("Send a separate dockworker")
                              : Tr("Settle permanently") + ": " +
                                    ResidentName(save, passenger),
             400, 213, kTeal);
        line(coast.stage == 3
                 ? Tr("Local exports") + ": " + std::to_string(coast.exports)
                 : Tr("Axe · 4 wood · 2 stone · 1 steel · 10 fish"),
             400, 254);
        if (p.log.supply_trips > 1 && p.destination == -7 - region) {
          if (button(
                  Tr("Stop line") + " · " + std::to_string(p.log.supply_trips),
                  400, 300, 330, "stop-colony")) {
            ui.ocean_status =
                SetSupplyLine(save, city, ui.berth, region, 0).message;
            return;
          }
        } else if (!coast.settlers.empty() &&
                   button("3 trips · 10 fish each", 550, 300, 180,
                          "supply-line:" + std::to_string(region), idle)) {
          ui.ocean_status =
              SetSupplyLine(save, city, ui.berth, region, 3).message;
          return;
        } else if (coast.stage < 3 && !coast.settlers.empty() &&
                   button("10 fish", 400, 300, 140,
                          "resupply:" + std::to_string(region), idle)) {
          ui.ocean_status =
              SendMission(save, city, ui.berth, region, mission, -2).message;
          return;
        }
      } else {
        Wrapped(Tr(hints.at(static_cast<int>(mission))), x + 402, y + 132, 324,
                17, kPaper, 4);
        line(coast.contact
                 ? CoastNation(region) + " · " + std::to_string(coast.trust)
                 : Tr("No contact"),
             400, 228, kTeal);
        line(save.discoverers[region] < 0
                 ? Tr("Uncharted")
                 : Tr("First landing") + ": " +
                       ResidentName(save, save.discoverers[region]),
             400, 271, kAccent);
      }
      if (mission == Mission::kAscent && p.log.mission == mission &&
          p.destination == -7 - region && p.phase == "inland") {
        if (button("Descend to camp", 400, 343, 330, "descend", true, true)) {
          ui.ocean_status = Descend(save, city, ui.berth).message;
        }
      } else if (button("Set sail", 400, 343, 330,
                        "sail" + std::to_string(int(mission)) + ":" +
                            std::to_string(region),
                        idle && (mission != Mission::kRescue || signal) &&
                            (mission != Mission::kAccord ||
                             coast.treaty_until <= save.turn) &&
                            (mission != Mission::kEvacuate ||
                             (evacuee >= 0 &&
                              GetCitizen(save, evacuee)->city == city)),
                        true)) {
        auto result =
            SendMission(save, city, ui.berth, region, mission,
                        mission == Mission::kColony     ? passenger
                        : mission == Mission::kEvacuate ? evacuee
                        : mission == Mission::kAccord   ? ui.ocean_term
                                                        : ui.ocean_feature % 3);
        ui.ocean_status = result.message;
        if (result.ok) {
          ui.ocean_open = false;
          ui.strategy_status = result.message;
        }
      }
    } else if (ui.ocean_page == 4) {
      if (!coast.contact) {
        line(Tr("No contact"), 400, 90, kAccent);
      } else {
        line(CoastNation(region), 400, 82, kAccent);
        const auto& yard = coast.fleet;
        DrawRectangle(x + 24, y + 78, 332, 255, {18, 43, 48, 255});
        line(Tr("Council") + " · " + Tr(CoastPolicy(coast)), 34, 90, kAccent);
        line(Tr("Food") + " " + std::to_string(yard.provisions) + " · " +
                 Tr("Wood") + " " + std::to_string(yard.timber) + " · " +
                 Tr("Reeds") + " " + std::to_string(yard.reeds),
             34, 124);
        line(Tr("Fleet") + " · " + std::to_string(yard.hull) + "% / " +
                 std::to_string(yard.second.hull) + "%",
             34, 165, kTeal);
        line(Tr("Deliveries") + " · " +
                 std::to_string(yard.deliveries + yard.second.deliveries),
             34, 194);
        int row = 0;
        for (int target = 0; target < 3; ++target) {
          if (target == region || !save.coasts[target].contact) {
            continue;
          }
          const auto remaining =
              std::max<int64_t>(0, yard.pilotage[target] - save.turn);
          line(FeatureName(save, target, 0) + " · " + Tr("Visits") + " " +
                   std::to_string(yard.visits[target]) + " · " +
                   Tr("Pilotage") + " " + std::to_string(remaining),
               34, 233 + row * 44, kTeal);
          ++row;
        }
        for (int i = 0; i < int(coast.residents.size()); ++i) {
          const auto role = static_cast<CoastRole>(i);
          const auto& person = coast.Person(role);
          const auto name = CoastName(region, role);
          const auto job = Tr(CoastJob(role));
          const float top = 112 + 35 * i;
          std::string status;
          if (person.posting == Posting::kLost) {
            status = Tr("Lost at sea") + " · " + Tr("Turn") + " " +
                     std::to_string(person.lost_turn);
          } else if (person.posting == Posting::kShip) {
            status = Tr("At sea") + " · " +
                     std::to_string(role == CoastRole::kSecondPilot
                                        ? coast.fleet.second.hull
                                        : coast.fleet.hull) +
                     "%";
          } else if (person.posting == Posting::kPost) {
            status = Tr(coast.fleet.post_level == 3   ? "Port town"
                        : coast.fleet.post_level == 2 ? "Settlement"
                                                      : "Trading post") +
                     " · " + std::to_string(coast.fleet.factor_stores);
          } else if ((role == CoastRole::kPilot ||
                      role == CoastRole::kSecondPilot) &&
                     !person.level) {
            status =
                Tr("Training") + " · " + std::to_string(person.lessons) + "/6";
          } else {
            status = Tr("Shifts") + " " + std::to_string(person.shifts);
          }
          LedgerText(name + " · " + job + " " + std::to_string(person.level),
                     {x + 400, y + top, 176, 28}, 16, kPaper);
          LedgerText(status, {x + 580, y + top, 152, 28}, 15,
                     person.posting == Posting::kLost ? kAccent : kTeal);
        }
      }
    } else if (ui.ocean_page == 1) {
      const int variety = ui.ocean_feature % 3;
      const int lot = 3 * region + variety;
      const auto store = save.imports.find(city);
      const int available =
          store == save.imports.end() ? 0 : store->second.stock[lot];
      line(coast.contact ? CoastNation(region) : Tr("No contact"), 400, 84,
           kAccent);
      if (button(coast.surveyed ? Tr(OceanGood(lot)) + "  >" : "Prospect first",
                 400, 127, 330, "lot", coast.surveyed)) {
        ui.ocean_feature = (variety + 1) % 3;
        return;
      }
      if (coast.contact && coast.surveyed) {
        line(std::to_string(coast.market[variety]) + " · " +
                 std::to_string(variety + 1) + " " + Tr("Iron") + " / " +
                 Tr(OceanGood(lot)),
             400, 179);
        line(Tr("Warehouse") + " · " + std::to_string(available) + " · " +
                 std::to_string(ImportPrice(save, city, lot)) + " " +
                 Tr("Gold"),
             400, 223, kTeal);
        line(Tr("Fleet") + " · " + std::to_string(coast.fleet.hull) + "% / " +
                 std::to_string(coast.fleet.second.hull) + "% · " +
                 std::to_string(coast.fleet.deliveries +
                                coast.fleet.second.deliveries) +
                 " " + Tr("Deliveries"),
             400, 252, kAccent);
        if (button("Barter · 4 iron", 400, 288, 330,
                   "barter" + std::to_string(lot), idle && !p.IsSurvey())) {
          ui.ocean_status = SendMission(save, city, ui.berth, region,
                                        Mission::kTrade, variety)
                                .message;
        }
        if (button("Sell one", 400, 343, 330, "sell" + std::to_string(lot),
                   available > 0)) {
          ui.ocean_status = SellImport(save, city, lot).message;
        }
      }
    } else {
      if (button(ui.ocean_feature == 0
                     ? "Ship"
                     : FeatureName(save, region, ui.ocean_feature - 1) + "  >",
                 400, 80, 330, "feature")) {
        ui.ocean_feature = (ui.ocean_feature + 1) % 7;
        ui.ocean_name.clear();
      }
      for (int code = GetCharPressed(); code; code = GetCharPressed()) {
        int size = 0;
        const char* bytes = CodepointToUTF8(code, &size);
        if (code >= 32 && ui.ocean_name.size() + size <= 48) {
          ui.ocean_name.append(bytes, size);
        }
      }
      if (!ui.ocean_name.empty() &&
          (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))) {
        int bytes = 0;
        GetCodepointPrevious(ui.ocean_name.c_str() + ui.ocean_name.size(),
                             &bytes);
        ui.ocean_name.resize(ui.ocean_name.size() - bytes);
      }
      line(Tr("Type a name") + ":", 400, 140);
      line(ui.ocean_name + "_", 400, 177, kAccent);
      if (button("Honour explorer", 400, 260, 330, "honour",
                 save.discoverers[region] >= 0)) {
        ui.ocean_name = ResidentName(save, save.discoverers[region]);
      }
      if (button("Name", 400, 343, 330, "name", !ui.ocean_name.empty(), true)) {
        ui.ocean_status = (ui.ocean_feature == 0
                               ? NameHull(save, city, ui.berth, ui.ocean_name)
                               : NameFeature(save, region, ui.ocean_feature - 1,
                                             ui.ocean_name))
                              .message;
      }
    }
  }
  Wrapped(
      ui.ocean_status.empty() ? "Tab / arrows · Enter · Esc" : ui.ocean_status,
      x + 26, y + 410, 520, 16, kAccent, 3);
  if (button("Close", 580, 411, 150, "close")) {
    ui.ocean_open = false;
  }
}
namespace {
enum class DestinationPage {
  kTowns,
  kResidents,
  kGoals,
  kResources,
  kProduction,
  kProjects,
  kTrade,
  kGrowth,
  kConstruction,
  kTree,
  kTutorial,
  kManual,
  kAtlas,
  kDiplomacy,
  kFleet,
  kExpeditions,
  kWatch,
  kHistory,
  kDiscoveries,
  kNewspapers
};
struct NavigationItem {
  DestinationPage page;
  const char* title;
  const char* icon;
  InputAction shortcut{InputAction::kCount};
};
struct NavigationSection {
  const char* title;
  Mark mark;
  Skyline illustration;
  std::vector<NavigationItem> items;
};
const auto& NavigationSections() {
  using enum DestinationPage;
  static const std::array<NavigationSection, 5> sections{
      {{"State",
        Mark::kCrown,
        Skyline::kCastle,
        {{kTowns, "Towns", "town", InputAction::kNation},
         {kResidents, "Residents", "person", InputAction::kResidents},
         {kGoals, "Goals", "book"}}},
       {"Economy",
        Mark::kHall,
        Skyline::kMill,
        {{kResources, "Resources", "chest", InputAction::kInventory},
         {kProduction, "Production", "pickaxe", InputAction::kCraft},
         {kConstruction, "Construction", "town"},
         {kGrowth, "Growth", "good_0"},
         {kTrade, "Trade", "coins"},
         {kProjects, "Projects", "book", InputAction::kQuests}}},
       {"Knowledge",
        Mark::kBook,
        Skyline::kCastle,
        {{kTree, "Skills & research", "book", InputAction::kProgress},
         {kManual, "Field manual", "chest", InputAction::kManual},
         {kTutorial, "First 50 turns", "book"}}},
       {"World",
        Mark::kCompass,
        Skyline::kHarbor,
        {{kAtlas, "Atlas", "book", InputAction::kMap},
         {kDiplomacy, "Diplomacy", "town"},
         {kFleet, "Fleet", "chest"},
         {kExpeditions, "Expeditions", "pickaxe"},
         {kWatch, "Mountain watch", "person"}}},
       {"Chronicles",
        Mark::kSpeech,
        Skyline::kNightWatch,
        {{kHistory, "History", "book"},
         {kDiscoveries, "Discoveries", "chest"},
         {kNewspapers, "Newspapers", "book"}}}}};
  return sections;
}
void OpenDestination(Save& save, Ui& ui, int city, DestinationPage page) {
  using enum DestinationPage;
  ui.navigation_section = -1;
  ClearUiFocus();
  auto town = [&](int tab) {
    StoreControlled(save);
    ui.government = true;
    ui.town_hall = false;
    ui.gov_tab = tab;
    ui.gov_city = city;
    ui.gov_page = 0;
    ui.gov_facility = 0;
    ui.news_article = -1;
    ui.state_search_focus = false;
    ui.gov_status.clear();
  };
  switch (page) {
    case kTowns:
      town(5);
      break;
    case kResidents:
      town(0);
      break;
    case kResources:
      town(1);
      break;
    case kProduction:
      town(2);
      break;
    case kProjects:
      town(3);
      break;
    case kTrade:
      town(4);
      break;
    case kGrowth:
      town(6);
      break;
    case kConstruction:
      town(kConstructionTab);
      break;
    case kHistory:
      town(7);
      break;
    case kGoals:
      ui.strategy_goals = true;
      ui.roster_folded = false;
      break;
    case kTree:
      ui.progression = true;
      ui.summary.tab = 4;
      ui.summary.editable = true;
      ui.summary.status.clear();
      break;
    case kTutorial:
      OpenTutorial(save, ui);
      break;
    case kManual:
      ui.manual_open = true;
      break;
    case kAtlas:
      OpenAtlas(save, ui);
      break;
    case kDiplomacy:
    case kFleet:
      ui.realm_open = true;
      ui.realm_city = city;
      ui.vessel_preview = page == kFleet ? 1 : 0;
      ui.roster_folded = false;
      break;
    case kExpeditions:
    case kWatch:
    case kDiscoveries:
    case kNewspapers:
      ui.field_page = page == kExpeditions   ? 0
                      : page == kWatch       ? 1
                      : page == kDiscoveries ? 2
                                             : 4;
      ui.field_status.clear();
      break;
  }
}
}  // namespace
void Renderer::DrawStrategyHud(World& world, Save& save, Ui& ui,
                               const Camera2D& camera) {
  if (!ui.government || ui.gov_tab != kConstructionTab) {
    ui.build_here_city = -1;
  }
  const float w = GetScreenWidth(), h = GetScreenHeight();
  const float side = 266, right = w - side - 12;
  const bool planning = save.turn_steps == 0;
  const auto* selected_person = GetCitizen(save, save.controlled_npc);
  const int city = selected_person ? selected_person->city : save.home_city;
  auto duty = [&](const Citizen& c) {
    if (Climbing(save, c.npc)) {
      return Tr("Expedition");
    }
    if (SettledAbroad(save, c.npc)) {
      return Tr("Settler");
    }
    for (const auto& p : save.ports) {
      if (p.log.settler == c.npc ||
          (p.ReturningGroup() && p.log.Carries(c.npc))) {
        return Tr("Settler");
      }
      if (p.builder == c.npc || p.works.repairer == c.npc) {
        return Tr("Shipwright");
      }
      if (p.works.worker == c.npc) {
        return Tr("Dockworker");
      }
      if (p.captain == c.npc) {
        return Tr("Captain");
      }
      if (p.sailor == c.npc) {
        return Tr("Sailor");
      }
      if (p.specialist == c.npc) {
        return Tr(Profession(p.log.mission == Mission::kAscent
                                 ? "climber"
                                 : SurveySpecialty(p.model)));
      }
    }
    return std::string{};
  };
  const bool narrow = w < 1120;
  ShortcutAnchors layout;
  using enum ShortcutAnchors::Destination;
  auto& anchors = layout.boxes;
  const auto mouse = ui.shortcuts_open ? Vector2{-1, -1} : GetMousePosition();
  auto label = [&](const std::string& value, float x, float y, float width,
                   float size, Color ink, bool center = false) {
    size *= ActiveSettings().text_scale;
    const auto& font = GetFont(size);
    auto measure = [&](const std::string& text) {
      return MeasureTextEx(font, text.c_str(), size, 1).x;
    };
    std::string text = value;
    if (measure(text) > width) {
      while (!text.empty() && measure(text + "…") > width) {
        int bytes = 0;
        GetCodepointPrevious(text.c_str() + text.size(), &bytes);
        text.resize(text.size() - std::max(1, bytes));
      }
      text += "…";
    }
    if (center) {
      x += (width - measure(text)) / 2;
    }
    DrawTextEx(font, text.c_str(), {std::round(x), std::round(y - size / 2)},
               size, 1, ink);
  };
  auto panel = [](Rectangle box) { Panel(box); };
  auto button = [&](const std::string& title, Rectangle box,
                    const std::string& id, bool enabled = true,
                    bool primary = false) {
    const bool hover = CheckCollisionPointRec(mouse, box) || UiFocused(box);
    const Color fill =
        primary ? (hover ? Color{255, 220, 137, 255} : kAccent)
                : (hover ? Color{76, 112, 90, 255} : Color{48, 73, 62, 255});
    DrawRectangleRounded(box, .42f, 8, enabled ? fill : Color{35, 53, 46, 255});
    if (hover && enabled) {
      DrawRectangleRoundedLinesEx(box, .42f, 8, 1.3f, kAccent);
    }
    label(Tr(title), box.x + 4, box.y + box.height / 2, box.width - 8, 16,
          enabled ? (primary ? kSlate : kPaper) : Color{144, 159, 145, 255},
          true);
    return !ui.shortcuts_open && UiActivate(box, enabled, "strategy:" + id);
  };
  const bool beginner = !HasSkill(save, "gathering");
  ui.advice_bounds = {};
  if (!ui.build_kind.empty()) {
    const auto& plan = *BuildingPlan(ui.build_kind);
    const float x = w / 2 - 300, y = h - 148;
    ui.build_panel = {x, y, 600, 136};
    Panel(ui.build_panel);
    label(Tr(plan.name) + "   ·   " + Settlements()[ui.build_city].name +
              "   ·   " + Tr("Turns left") + ": " +
              std::to_string(BuildTurns(plan.id)),
          x + 18, y + 20, 566, 19, kAccent);
    label(Tr("Wood") + " " + std::to_string(plan.wood) + "    " + Tr("Stone") +
              " " + std::to_string(plan.stone) + "    " + Tr("Gold") + " " +
              std::to_string(plan.coins) +
              (plan.id == "house"       ? "    " + Tr("Housing") + " +4"
               : plan.id == "extension" ? "    " + Tr("Housing") + " +2"
                                        : ""),
          x + 18, y + 46, 566, 16, kPaper);
    label(Feedback(ui.build_quote.message), x + 18, y + 70, 566, 16,
          ui.build_quote.ok ? kTeal : kAccent);
    label(Tr(ui.build_pinned ? "Tab / Enter to confirm   ·   Esc to cancel"
                             : "Click or Enter to pin   ·   Arrows to pan"),
          x + 18, y + 108, 305, 15, kSoft);
    if (button("Build", {x + 330, y + 90, 120, 36}, "confirm:" + plan.id,
               ui.build_pinned && ui.build_quote.ok, true)) {
      const auto result = StartConstruction(world, save, ui.build_city, plan.id,
                                            ui.build_point);
      ui.strategy_status =
          result.ok ? Tr(plan.name) + " · " + Tr("Under construction")
                    : result.message;
      if (result.ok) {
        ui.build_kind.clear();
        ui.strategy_quote_key.clear();
      }
    }
    if (button("Cancel", {x + 460, y + 90, 120, 36}, "cancel-build")) {
      ui.build_kind.clear();
    }
    return;
  }
  ui.strategy_hint = beginner
                         ? "First order: learn Gathering for free, then choose "
                           "Work or right-click a resource."
                         : "Click / Enter to inspect   ·   Right-click to "
                           "order   ·   Tab to focus   ·   Space to end turn";
  auto manage = [&](int town, int tab) {
    ui.government = true;
    ui.town_hall = false;
    ui.gov_facility = 0;
    ui.gov_city = town;
    ui.gov_tab = tab;
    ui.gov_page = 0;
  };
  DrawRectangleGradientV(0, 0, w, 115, {6, 19, 24, 128}, {6, 19, 24, 0});
  const float city_width = narrow ? 188 : 228;
  const float nav_width = std::clamp(w * .34f, 340.f, 520.f);
  const float resource_width = std::min(w - city_width - nav_width - 50, 580.f);
  const float start = std::clamp((w - resource_width) / 2, city_width + 24,
                                 w - nav_width - 24 - resource_width);
  const float action_x = w - nav_width - 12;
  ui.header_bounds = {Rectangle{12, 10, city_width, 54},
                      Rectangle{start, 12, resource_width, 50},
                      Rectangle{action_x, 10, nav_width, 54}};
  for (auto box : ui.header_bounds) {
    Panel(box, 30);
  }
  Medallion({44, 37}, 23, {37, 97, 82, 255}, kAccent);
  Emblem(Mark::kPine, {44, 37}, 30, kPaper);
  if (city >= 0 && city < static_cast<int>(save.stocks.size())) {
    const auto& stock = save.stocks[city];
    const int food = stock[2] + stock[4], people = CityPopulation(save, city);
    label(Settlements()[city].name, 74, 27, city_width - 121, 19, kAccent);
    LedgerText(
        std::to_string(people) + "/" + std::to_string(save.housing[city]),
        {city_width - 44, 17, 50, 20}, 15, kSoft);
    const auto season = Tr(kSeasons[SeasonIndex(save.turn)]);
    LedgerText(Tr("Turn") + " " + std::to_string(save.turn + 1) + " · " +
                   Tr("Year") + " " + std::to_string(CalendarYear(save.turn)) +
                   " · " + season,
               {74, 38, city_width - 84, 19}, 15, kSoft, false);
    if (CheckCollisionPointRec(mouse, ui.header_bounds[0])) {
      ui.strategy_hint =
          Tr("Year") + " " + std::to_string(CalendarYear(save.turn)) + " · " +
          season + " · " + Tr("Day") + " " +
          std::to_string(CalendarDay(save.turn)) + " · " +
          std::to_string(kDaysPerTurn) + " " + Tr("days per turn") + " · " +
          std::to_string(people) + "/" + std::to_string(save.housing[city]) +
          " " + Tr("housed");
    }
    const float slot = (resource_width - 16) / 5;
    auto stat = [&](int index, const std::string& icon,
                    const std::string& title, int value, Color color = kPaper) {
      const float x = start + 8 + index * slot;
      if (index > 0) {
        DrawLineEx({x, 22}, {x, 52}, 1, {172, 137, 77, 115});
        DrawPoly({x, 37}, 4, 2.4f, 0, kBrass);
      }
      const bool hover = CheckCollisionPointRec(mouse, {x, 12, slot, 50});
      const float diameter = slot < 72 ? 24 : slot < 92 ? 30 : 36;
      const float inset = slot < 92 ? 3 : 6;
      const float text_x = x + inset + diameter + 4;
      const float width = x + slot - text_x - 3;
      if (hover) {
        DrawRectangleRounded({x + 2, 17, slot - 4, 40}, 1, 8,
                             {104, 154, 137, 68});
      }
      const std::string number = std::to_string(value);
      const bool stacked = slot < 72 || (number.size() > 4 && width < 56);
      const bool reported = index < 3 && city == ui.last_stock_city && planning;
      const int change = reported ? ui.stock_change[index] : 0;
      const bool show_change = change != 0 && !stacked && slot >= 104 &&
                               std::abs(change) < 100 && value < 1000;
      if (stacked) {
        Icon(icon, {x + slot / 2 - 11, 15, 22, 22});
        LedgerText(number, {x + 2, 38, slot - 4, 19}, 17, color);
      } else {
        Icon(icon, {x + inset, 37 - diameter / 2, diameter, diameter});
        LedgerText(Tr(title), {text_x, 17, width, 16}, 15, kSoft, false);
        LedgerText(number, {text_x, 33, width - (show_change ? 28 : 0), 23}, 21,
                   color, false);
      }
      if (show_change) {
        LedgerText((change > 0 ? "+" : "") + std::to_string(change),
                   {x + slot - 31, 34, 28, 21}, 14,
                   change > 0 ? kTeal : Color{255, 153, 119, 255});
      }
      if (hover) {
        ui.strategy_hint = Tr(title) + "  " + std::to_string(value);
        if (reported) {
          ui.strategy_hint += "   ·   " + Tr("Last turn") + " " +
                              std::string(change > 0 ? "+" : "") +
                              std::to_string(change);
        }
        if (index == 2) {
          ui.strategy_hint += "   ·   " + Tr("Berries") + ": " +
                              std::to_string(stock[2]) + " + " + Tr("Fish") +
                              ": " + std::to_string(stock[4]);
          ui.strategy_hint += "   ·   -" + std::to_string(FoodDemand(people)) +
                              " " + Tr("per turn");
          if (people > 0) {
            ui.strategy_hint += "   ·   " + Tr("Turns left") + ": " +
                                std::to_string(food / FoodDemand(people));
          }
        } else if (index == 3) {
          ui.strategy_hint +=
              "   ·   " + Tr("Below 30, gathering takes 50% longer");
        } else if (index == 4) {
          ui.strategy_hint += "   ·   " + Tr("Town coins") + ": " +
                              std::to_string(save.treasury[city]);
        } else {
          ui.strategy_hint += "   ·   " + Tr("Carried") + ": " +
                              std::to_string(GoodCount(save.inventory, index));
        }
      }
    };
    stat(0, "good_0", "Wood", stock[0]);
    stat(1, "good_1", "Stone", stock[1]);
    stat(2, "good_2", "Food", food,
         food < FoodDemand(people) * 2 ? Color{255, 143, 109, 255} : kTeal);
    stat(3, "heart", "Morale", save.city_morale[city],
         save.city_morale[city] < 30 ? Color{255, 143, 109, 255} : kPaper);
    stat(4, "coins", "Gold", save.coins, kAccent);
  }
  const auto& sections = NavigationSections();
  const int previous_section = ui.navigation_section;
  const float unit = (nav_width - 20) / sections.size();
  anchors[kResources] = ui.header_bounds[1];
  if (ui.navigation_section >= 0 && (MenuLeft() || MenuRight())) {
    const int count = sections.size();
    ui.navigation_section =
        (ui.navigation_section + count + (MenuLeft() ? -1 : 1)) % count;
    ui.navigation_row = 0;
  }
  for (int index = 0; index < int(sections.size()); ++index) {
    const auto& section = sections[index];
    Rectangle box{action_x + 10 + unit * index, 16, unit, 42};
    const bool hover = UiFocused(box) || CheckCollisionPointRec(mouse, box);
    const bool active = index == ui.navigation_section;
    if (hover || active) {
      DrawRectangleRounded(box, .4f, 8, {48, 84, 76, 255});
    }
    if (index) {
      DrawLineEx({box.x, 24}, {box.x, 50}, 1, {170, 154, 109, 95});
    }
    const float middle = box.x + unit * .5f;
    Emblem(section.mark, {middle, 28}, 19, planning ? kAccent : kSoft);
    LedgerText(Tr(section.title), {box.x, 37, unit, 22}, 16,
               planning ? kPaper : kSoft);
    if (!ui.shortcuts_open &&
        UiActivate(box, planning, "section:" + std::string(section.title))) {
      ui.navigation_section = active ? -1 : index;
      ui.navigation_row = 0;
      ui.realm_open = ui.strategy_goals = ui.work_picker = false;
      ui.command_target = {};
      ClearUiFocus();
      if (active) {
        return;
      }
    }
  }
  if (ui.navigation_section >= 0) {
    const auto& section = sections.at(ui.navigation_section);
    const int count = section.items.size();
    if (MenuUp() || MenuDown()) {
      ui.navigation_row =
          (ui.navigation_row + count + (MenuUp() ? -1 : 1)) % count;
    }
    const Rectangle card{w - 354, 72, 342, 153.f + 46 * count};
    Panel(card, 16);
    LandscapePanel({card.x + 10, card.y + 10, card.width - 20, 78},
                   section.illustration);
    DrawRectangleRec({card.x + 10, card.y + 50, card.width - 20, 38},
                     Fade(kInk, .78f));
    LedgerText(Tr(section.title),
               {card.x + 22, card.y + 50, card.width - 44, 38}, 23, kAccent,
               false);
    for (int i = 0; i < count; ++i) {
      const auto& item = section.items[i];
      const Rectangle row{card.x + 12, card.y + 98 + 46 * i, card.width - 24,
                          41};
      const bool selected = !UiFocusActive() && ui.navigation_row == i;
      const bool lit = UiFocused(row) || CheckCollisionPointRec(mouse, row);
      DrawRectangleRounded(row, .23f, 6,
                           selected || lit ? Color{41, 86, 80, 255} : kSlate);
      if (lit || selected) {
        DrawRectangleRoundedLinesEx(row, .23f, 6, lit ? 2 : 1, kAccent);
      }
      Icon(item.icon, {row.x + 10, row.y + 7, 27, 27});
      LedgerText(Tr(item.title),
                 {row.x + 52, row.y, row.width - 90, row.height}, 19, kPaper,
                 false);
      const bool shortcut = item.shortcut != InputAction::kCount;
      LedgerText(shortcut ? ActionKey(item.shortcut) : ">",
                 {row.x + row.width - 40, row.y, 36, row.height}, 17, kAccent);
      if (UiActivate(row, true, "destination:" + std::string(item.title)) ||
          (shortcut && !UiFocusActive() && ActionPressed(item.shortcut)) ||
          (selected && previous_section == ui.navigation_section &&
           MenuConfirm())) {
        OpenDestination(save, ui, city, item.page);
        return;
      }
    }
    const float bottom = card.y + card.height - 44;
    LedgerText(Tr("Tab: focus · Enter: activate"),
               {card.x + 12, bottom, 198, 33}, 14, kSoft);
    if (button("Close · Esc", {card.x + 214, bottom, 116, 33},
               "close-navigation") ||
        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
         !CheckCollisionPointRec(mouse, card) &&
         !CheckCollisionPointRec(mouse, ui.header_bounds[2]))) {
      ui.navigation_section = -1;
      ClearUiFocus();
    }
    return;
  }
  auto draw_roster = [&] {
    const auto residents = FindResidents(save, "");
    const int rows = std::clamp(static_cast<int>((h - 268) / 46), 2, 9);
    const int pages =
        std::max(1, (static_cast<int>(residents.size()) + rows - 1) / rows);
    ui.strategy_roster_page = std::clamp(ui.strategy_roster_page, 0, pages - 1);
    const int shown = std::min(rows, static_cast<int>(residents.size()) -
                                         ui.strategy_roster_page * rows);
    const bool list = !ui.realm_open && !ui.strategy_goals;
    const bool compact = list && ui.roster_folded;
    ui.roster_bounds = {
        12, 70,
        compact         ? 48.f
        : ui.realm_open ? 318.f
                        : 196.f,
        list               ? 52.f + shown * 46 + (pages > 1 ? 38 : 0)
        : ui.roster_folded ? 46.f
        : ui.realm_open    ? (ui.port_open && ui.vessel_preview ? 360.f : 318.f)
                           : 415.f};
    if (compact) {
      Medallion({36, 93}, 20, kSlate, kBrass);
    } else if (list) {
      Panel(ui.roster_bounds);
      DrawLineEx({24, 112}, {196, 112}, 1, {185, 159, 102, 150});
    } else {
      panel(ui.roster_bounds);
    }
    const float edge = ui.roster_bounds.width;
    const Rectangle fold{compact ? 21.f : edge - 26, 78, 30, 30};
    if (UiFocused(fold) || CheckCollisionPointRec(mouse, fold)) {
      ui.strategy_hint = ui.roster_folded ? "Expand panel" : "Collapse panel";
    }
    if ((!ui.shortcuts_open || compact) &&
        button(ui.roster_folded ? "+" : "-", fold, "fold")) {
      ui.roster_folded = !ui.roster_folded;
      return;
    }
    if (!compact) {
      if (list) {
        anchors[kResidents] = {19, 80, 60, 26};
        anchors[kGoals] = {108, 80, 69, 26};
      } else {
        anchors[kResidents] = {edge - 96, 80, 72, 26};
      }
      label(Tr(ui.realm_open       ? "REALM"
               : ui.strategy_goals ? "GOALS"
                                   : "PEOPLE"),
            22, 93, ui.shortcuts_open && list ? 51.f : 76.f, 15, kAccent);
      if (button(ui.realm_open || ui.strategy_goals ? "People" : "Goals",
                 {ui.shortcuts_open && list ? 108.f : edge - 96, 78, 65, 30},
                 "goals")) {
        ui.strategy_goals = !ui.realm_open && !ui.strategy_goals;
        ui.realm_open = false;
        ui.roster_folded = false;
        return;
      }
      if (ui.roster_folded) {
        return;
      }
    }
    if (ui.realm_open) {
      if (!ui.vessel_preview) {
        anchors[kFleet] = {112, 80, 83, 26};
      }
      if (button(ui.vessel_preview ? "Towns" : "Fleet",
                 {112, 78, ui.shortcuts_open ? 78.f : 94.f, 30}, "fleet",
                 planning)) {
        ui.vessel_preview = ui.vessel_preview ? 0 : 1;
      }
      if (ui.vessel_preview) {
        const int count = static_cast<int>(Vessels().size());
        const int city =
            selected_person ? selected_person->city : save.home_city;
        if (ui.berth_city != city) {
          ui.berth_city = city;
          ui.freight_board_open = false;
          ui.line_open = false;
          ui.freight_offer = false;
          ui.berth = 0;
          ui.quay_source = false;
          ui.quay_target = false;
          ui.port_works = false;
        }
        const auto* port = Harbor(save, city, ui.berth);
        const bool works = ui.port_open && port && ui.port_works;
        const bool hiring = ui.port_open && port && ui.freight_offer;
        const bool jobs = ui.port_open && port && ui.freight_board_open;
        const bool fixed =
            ui.port_open && port && (port->model || works || hiring || jobs);
        if (button("<", {22, 119, 32, 31}, "prev-vessel", !fixed)) {
          ui.vessel_preview = (ui.vessel_preview + count - 2) % count + 1;
        }
        if (button(">", {287, 119, 32, 31}, "next-vessel", !fixed)) {
          ui.vessel_preview = ui.vessel_preview % count + 1;
        }
        const auto& vessel =
            Vessel(fixed && port->model ? port->model : ui.vessel_preview);
        label(jobs     ? Tr("Freight jobs") + " · " + Tr("Rating") + " " +
                             std::to_string(save.freight_rating)
              : hiring ? Tr("Hire carrier")
              : works  ? Tr("Guest berths") + " · " +
                             std::to_string(GuestBerths(save, *port).size())
                       : Tr(vessel.name),
              56, 134, 229, 19, kPaper, true);
        if (button(ui.port_open ? "Catalogue" : "Port & voyages",
                   {26, 158, ui.port_open ? 96.f : 144.f, 28}, "open-port")) {
          ui.port_open = !ui.port_open;
          ui.freight_board_open = false;
          ui.line_open = false;
          ui.port_works = false;
          ui.freight_offer = false;
          return;
        }
        if (ui.port_open) {
          const auto model = vessel.number;
          const auto id =
              std::to_string(city) + ":" + std::to_string(ui.berth) + ":";
          label(Settlements().at(city).name, 125, 172, 84, 15, kAccent, true);
          const int built = BerthCount(save, city);
          for (int i = 0; i < kMaxBerths; ++i) {
            const auto title = i < built    ? std::to_string(i + 1)
                               : i == built ? "+"
                                            : "–";
            if (button(
                    title, {213.f + 35 * i, 158, 31, 28},
                    "berth:" + std::to_string(city) + ":" + std::to_string(i),
                    i <= built, i == ui.berth)) {
              ui.berth = i;
              ui.line_open = false;
              ui.quay_source = false;
              ui.quay_target = false;
              ui.port_works = works && i < built;
              ui.annex_open = false;
              ui.freight_offer = hiring && i < built;
              ui.freight_board_open = jobs && i < built;
              ui.carrier_bid = 0;
              return;
            }
          }
          if (port && button(works ? "Voyages" : "Port works",
                             {26, 389, 98, 30}, "port-works:" + id)) {
            ui.freight_board_open = false;
            ui.port_works = !works;
            ui.annex_open = false;
            ui.line_open = false;
            ui.freight_offer = false;
            return;
          }
          const bool expanded = works && port->works.level == kDryDock;
          if (expanded && button(ui.annex_open ? "Dry dock" : "Facilities",
                                 {129, 389, 103, 30}, "annexes:" + id, true,
                                 ui.annex_open)) {
            ui.annex_open = !ui.annex_open;
            return;
          }
          if (!expanded && port &&
              button(hiring ? "Voyages" : "Hire carrier", {129, 389, 103, 30},
                     "hire:" + id)) {
            ui.freight_board_open = false;
            ui.freight_offer = !hiring;
            ui.line_open = false;
            ui.port_works = false;
            ui.carrier_bid = 0;
            return;
          }
          if (port &&
              button(jobs ? Tr("Voyages")
                          : Tr("Jobs") + " " +
                                std::to_string(save.freight_board.size()),
                     {237, 389, 77, 30}, "jobs:" + id, true,
                     !jobs && !save.freight_board.empty())) {
            ui.freight_board_open = !jobs;
            ui.negotiating.clear();
            ui.freight_offer = ui.port_works = ui.line_open = false;
            ui.freight_extra = 0;
            ui.freight_rounds = 1;
            ui.backhaul = true;
            return;
          }
          if (jobs) {
            const auto& active = port->freight;
            if (!active.rounds && save.freight_board.empty()) {
              label(Tr("No freight offers"), 26, 235, 288, 18, kAccent, true);
              label(Tr("Learn Trading"), 26, 277, 288, 16, kPaper, true);
              label(Tr("Visit two foreign ports"), 26, 310, 288, 16, kPaper,
                    true);
              return;
            }
            if (ui.freight_index >= int(save.freight_board.size())) {
              ui.freight_index = 0;
            }
            const auto terms = active.rounds
                                   ? active.terms
                                   : save.freight_board[ui.freight_index];
            const auto key = id + std::to_string(terms.source) + ":" +
                             std::to_string(terms.buyer) + ":" +
                             std::to_string(terms.expires);
            const auto route = Settlements()[terms.source].name + " → " +
                               Settlements()[terms.buyer].name;
            if (button(route + (save.freight_board.size() > 1 && !active.rounds
                                    ? "  >"
                                    : ""),
                       {26, 191, 288, 28}, "job:" + key,
                       !active.rounds && save.freight_board.size() > 1)) {
              ++ui.freight_index;
              ui.freight_extra = 0;
              ui.freight_rounds = 1;
              return;
            }
            auto lot_text = [&](const FreightLot& lot) {
              return Tr(GoodName(lot.good)) + " ×" +
                     std::to_string(lot.quantity) + " · " +
                     std::to_string(lot.fee) + " " + Tr("Gold") + " · " +
                     std::to_string(lot.transit_turns) + " " + Tr("turns");
            };
            if (active.rounds) {
              const auto& lot = active.returning ? terms.back : terms.outward;
              label(lot_text(active.returning ? terms.back : terms.outward), 26,
                    239, 288, 16, kAccent, true);
              label(Tr(port->phase) + " · " + Tr("Frozen") + " " +
                        std::to_string(active.escrow),
                    26, 267, 288, 16, kPaper, true);
              label(
                  Tr("Advance") + " " + std::to_string(active.advance_percent) +
                      "% · " + Tr("Paid") + " " +
                      std::to_string(
                          !active.escrow ? lot.fee
                          : active.departed
                              ? FreightAdvance(lot.fee, active.advance_percent)
                              : 0),
                  26, 296, 288, 16, kTeal, true);
              label(Tr("Round trips") + " · " + std::to_string(active.rounds) +
                        (active.due ? " · " + Tr("Due turn") + " " +
                                          std::to_string(active.due)
                                    : ""),
                    26, 326, 288, 16, kPaper, true);
              if (button("Finish trip", {26, 349, 288, 30}, "finish:" + key,
                         planning && active.rounds > 1)) {
                ui.strategy_status = StopLine(save, city, ui.berth).message;
              }
              return;
            }
            const bool back = ui.backhaul && terms.back.quantity;
            const bool editing = ui.negotiating == key;
            if (!editing) {
              ui.freight_extra = ui.freight_extension = 0;
              ui.freight_percent = 20;
            }
            const int fee = terms.outward.fee + ui.freight_extra +
                            (back ? terms.back.fee : 0);
            const int advance =
                FreightAdvance(terms.outward.fee + ui.freight_extra,
                               ui.freight_percent) +
                (back ? FreightAdvance(terms.back.fee, ui.freight_percent) : 0);
            if (editing) {
              auto adjust = [&](const std::string& title, int& value, int low,
                                int high, int step, float y) {
                if (button("-", {26, y, 32, 28}, "less:" + title + key,
                           value > low)) {
                  value -= step;
                  return true;
                }
                if (button("+", {282, y, 32, 28}, "more:" + title + key,
                           value < high)) {
                  value += step;
                  return true;
                }
                label(Tr(title) + " · " +
                          std::to_string(title == "Freight fee" ? fee : value) +
                          (title == "Advance" ? "%" : ""),
                      60, y + 14, 220, 15, kAccent, true);
                return false;
              };
              if (adjust("Freight fee", ui.freight_extra, 0, 10, 1, 222) ||
                  adjust("Advance", ui.freight_percent, 10, MaxAdvance(save),
                         10, 253) ||
                  adjust("Extra turns", ui.freight_extension, 0, 10, 5, 284)) {
                return;
              }
              label(Tr("On departure") + " " + std::to_string(advance) + " · " +
                        Tr("On delivery") + " " + std::to_string(fee - advance),
                    26, 328, 288, 15, kPaper, true);
              if (button("Back", {26, 344, 103, 34}, "back:" + key)) {
                ui.negotiating.clear();
                return;
              }
            } else {
              label(lot_text(terms.outward), 26, 233, 288, 15, kAccent, true);
              if (button(back ? "← " + lot_text(terms.back)
                              : Tr("Return cargo") + " · " + Tr("Empty"),
                         {26, 247, 288, 27}, "backhaul:" + key,
                         terms.back.quantity, back)) {
                ui.backhaul = !back;
                return;
              }
              label(Tr("Advance") + " 20% · " + std::to_string(fee) + " " +
                        Tr("Gold") + " · " + Tr("Offer ends") + " " +
                        std::to_string(terms.expires),
                    26, 287, 288, 15, kPaper, true);
              if (button("Negotiate", {26, 303, 141, 30}, "negotiate:" + key,
                         planning)) {
                ui.negotiating = key;
                return;
              }
              if (button(Tr("Round trips") + " ×" +
                             std::to_string(ui.freight_rounds),
                         {173, 303, 141, 30}, "rounds:" + key)) {
                ui.freight_rounds = 1 + ui.freight_rounds % 5;
                return;
              }
            }
            const bool decline =
                !editing && button("Decline", {26, 344, 103, 34},
                                   "decline:" + key, planning);
            if (decline ||
                button(editing ? "Counteroffer" : "Accept", {135, 344, 179, 34},
                       "sign:" + key + ":" + std::to_string(fee) + ":" +
                           std::to_string(ui.freight_rounds) + ":" +
                           std::to_string(ui.freight_percent) + ":" +
                           std::to_string(ui.freight_extension),
                       planning && port->model && !port->construction &&
                           port->phase == "berth",
                       true)) {
              ui.strategy_status =
                  AnswerFreight(save, city, ui.berth, terms, ui.freight_extra,
                                decline ? 0 : ui.freight_rounds, back,
                                ui.freight_percent, ui.freight_extension)
                      .message;
            }
            return;
          }
          if (hiring) {
            std::vector<int> carriers, targets{city};
            for (const auto& other : save.ports) {
              if (&other != Harbor(save, other.city)) {
                continue;
              }
              if (OwnsCity(save, other.city)) {
                if (other.city != city) {
                  targets.push_back(other.city);
                }
              } else if (save.relations[other.city].discovered) {
                carriers.push_back(other.city);
              }
            }
            if (carriers.empty()) {
              label(Tr("Visit a foreign shipyard"), 26, 249, 288, 17, kAccent,
                    true);
              label(Tr("Learn Trading"), 26, 284, 288, 16, kPaper, true);
              return;
            }
            auto cycle = [&](const std::vector<int>& choices, int& selected,
                             float y, const std::string& key) {
              auto it = std::find(choices.begin(), choices.end(), selected);
              if (it == choices.end()) {
                it = choices.begin();
                selected = *it;
              }
              const auto name =
                  key == "carrier"
                      ? Tr("Carrier") + " · " + Settlements()[selected].name
                  : selected == city
                      ? Tr("Import to") + " " + Settlements()[city].name
                      : Tr("Ship to") + " " + Settlements()[selected].name;
              if (button(name + "  >", {26, y, 288, 28}, key + ":" + id,
                         choices.size() > 1)) {
                selected = ++it == choices.end() ? choices.front() : *it;
                ui.carrier_bid = 0;
                return true;
              }
              return false;
            };
            if (cycle(carriers, ui.carrier_city, 192, "carrier")) {
              return;
            }
            const auto& carrier = *Harbor(save, ui.carrier_city);
            const auto& job = carrier.contract;
            if (job.client >= 0) {
              label(ResidentName(save, carrier.captain) + " · #" +
                        std::to_string(carrier.ship_id),
                    26, 245, 288, 16, kAccent, true);
              label(Tr(GoodName(carrier.good)) + " ×" +
                        std::to_string(job.quantity) + " → " +
                        Settlements()[carrier.destination].name,
                    26, 275, 288, 16, kPaper, true);
              label(job.preparation ? Tr("Shipyard") + " · " +
                                          std::to_string(job.preparation) +
                                          " " + Tr("turns")
                                    : Tr(carrier.phase) + " · " +
                                          std::to_string(carrier.hull) + "%",
                    26, 305, 288, 16, kTeal, true);
              label(Tr("Frozen") + " " + std::to_string(job.escrow) + " · " +
                        Tr("Advance") + " " +
                        std::to_string(job.advance_percent) + "%",
                    26, 342, 288, 17, kAccent, true);
              return;
            }
            if (cycle(targets, ui.carrier_target, 224, "carrier-target")) {
              return;
            }
            const bool purchase = ui.carrier_target == city;
            if (!purchase && port->works.stored) {
              ui.carrier_good = port->works.good;
            }
            const auto key = id + std::to_string(ui.carrier_city) + ":" +
                             std::to_string(ui.carrier_target);
            if (button(GoodName(ui.carrier_good), {26, 256, 140, 28},
                       "carrier-good:" + key, purchase)) {
              ui.carrier_good = (ui.carrier_good + 1) % kGoodTypes;
            }
            const int limit = HoldSize(1) / FreightWeight(ui.carrier_good);
            if (button("-", {172, 256, 31, 28}, "carrier-less:" + key,
                       ui.carrier_amount > 1)) {
              --ui.carrier_amount;
            }
            if (button("+", {283, 256, 31, 28}, "carrier-more:" + key,
                       ui.carrier_amount < limit)) {
              ++ui.carrier_amount;
            }
            ui.carrier_amount = std::clamp(ui.carrier_amount, 1, limit);
            label(
                std::to_string(ui.carrier_amount) + "/" + std::to_string(limit),
                204, 270, 78, 15, kPaper, true);
            CarrierOffer offer{ui.carrier_city, city,
                               ui.berth,        ui.carrier_target,
                               ui.carrier_good, ui.carrier_amount};
            const auto quote = QuoteCarrier(save, offer);
            if (!quote.refusal.empty()) {
              label(Tr(quote.refusal), 26, 321, 288, 15, kAccent, true);
              return;
            }
            if (button("-", {26, 289, 31, 28}, "bid-less:" + key,
                       quote.minimum + ui.carrier_bid > 1)) {
              --ui.carrier_bid;
            }
            if (button("+", {283, 289, 31, 28}, "bid-more:" + key,
                       ui.carrier_bid < 100)) {
              ++ui.carrier_bid;
            }
            offer.fee = std::max(1, quote.minimum + ui.carrier_bid);
            offer.advance_percent = ui.hire_percent;
            label(Tr("Freight fee") + " · " + std::to_string(offer.fee), 60,
                  303, 220, 16, kAccent, true);
            if (button(
                    Tr("Advance") + " " + std::to_string(ui.hire_percent) + "%",
                    {26, 319, 140, 26}, "hire-advance:" + key)) {
              ui.hire_percent = ui.hire_percent % 80 + 10;
              return;
            }
            label(Tr("Goods") + " " + std::to_string(quote.goods), 170, 332,
                  144, 15, kPaper, true);
            if (button(Tr("Propose") + " · " +
                           std::to_string(offer.fee + quote.goods),
                       {26, 348, 288, 32},
                       "carrier-offer:" + key + ":" +
                           std::to_string(offer.good) + ":" +
                           std::to_string(offer.quantity) + ":" +
                           std::to_string(offer.fee) + ":" +
                           std::to_string(offer.advance_percent),
                       planning, true)) {
              ui.strategy_status = HireCarrier(save, offer).message;
            }
            return;
          }
          if (works) {
            const auto& yard = port->works;
            const auto plan = NextPierPlan(*port);
            const bool idle =
                planning && !port->construction && port->phase == "berth";
            if (expanded && ui.annex_open) {
              const auto facility = static_cast<Annex>(ui.annex_index);
              const auto design = AnnexPlan(facility);
              const auto key = id + std::to_string(ui.annex_index);
              if (button("<", {26, 196, 32, 28}, "previous-annex:" + id)) {
                ui.annex_index =
                    (ui.annex_index + kAnnexCount - 1) % kAnnexCount;
                return;
              }
              if (button(">", {282, 196, 32, 28}, "next-annex:" + id)) {
                ui.annex_index = (ui.annex_index + 1) % kAnnexCount;
                return;
              }
              label(Tr(design.name), 60, 210, 220, 17, kAccent, true);
              label(Tr(AnnexEffect(facility)), 26, 243, 288, 15, kPaper, true);
              if (!HasAnnex(*port, facility)) {
                label(std::to_string(design.wood) + " " + Tr("Wood") + " · " +
                          std::to_string(design.stone) + " " + Tr("Stone") +
                          " · " + std::to_string(design.iron) + " " +
                          Tr("Iron"),
                      26, 272, 288, 15, kPaper, true);
                label(facility == kChartRoom ? "Navigation school + Cartography"
                      : facility == kGreatYard
                          ? "Navigation school + Shipbuilding"
                          : "Navigation school · Shipwright",
                      26, 302, 288, 15, kTeal, true);
                if (button(yard.building == facility
                               ? Tr("Building") + " · " +
                                     std::to_string(port->construction)
                               : Tr("Build") + " · " +
                                     std::to_string(design.turns) + " " +
                                     Tr("turns"),
                           {26, 343, 288, 32}, "annex-build:" + key, idle,
                           true)) {
                  ui.strategy_status =
                      BuildAnnex(save, city, ui.berth, facility).message;
                }
                return;
              }
              label(Tr("Complete"), 26, 270, 288, 15, kTeal, true);
              if (facility == kRepairShop || facility == kInnerHarbor) {
                auto ship = [](const DockedHull& hull) {
                  return hull.model ? Tr(Vessel(hull.model).name) + " #" +
                                          std::to_string(hull.ship_id) + " · " +
                                          std::to_string(hull.hull) + "%"
                                    : Tr("Empty");
                };
                label(Tr("Dry dock") + " · " + ship(yard.reserve), 26, 298, 288,
                      15, kPaper, true);
                if (facility == kInnerHarbor) {
                  label(Tr("Inner harbor") + " · " + ship(yard.inner), 26, 322,
                        288, 15, kPaper, true);
                  if (button("Move reserves", {26, 343, 288, 32},
                             "rotate:" + id,
                             idle && !yard.repair_turns &&
                                 (yard.inner.model || yard.reserve.model))) {
                    ui.strategy_status =
                        RotateReserve(save, city, ui.berth).message;
                  }
                } else if (button(
                               yard.repair_turns
                                   ? Tr("Repair") + " · " +
                                         std::to_string(yard.repair_turns)
                                   : Tr("Repair") + " · " +
                                         std::to_string(
                                             yard.reserve.model
                                                 ? (109 - yard.reserve.hull) /
                                                       10
                                                 : 0) +
                                         " " + Tr("Wood"),
                               {26, 343, 288, 32}, "reserve-repair:" + id,
                               planning && !yard.repair_turns &&
                                   yard.reserve.model &&
                                   yard.reserve.hull < 100 && !yard.rotating &&
                                   !yard.exchanging)) {
                  ui.strategy_status =
                      RepairReserve(save, city, ui.berth).message;
                }
              } else if (facility == kAdmiralty) {
                if (button("Recall expeditions", {26, 343, 288, 32},
                           "recall-all:" + id, planning)) {
                  ui.strategy_status =
                      RecallFleet(save, city, ui.berth).message;
                }
              } else if (facility == kChartRoom) {
                label(Tr("Charts") + " · " +
                          std::to_string(yard.charts.size()) + "/64",
                      26, 300, 288, 16, kPaper, true);
                if (!yard.charts.empty()) {
                  ui.chart_index %= int(yard.charts.size());
                  const auto pos = yard.charts[ui.chart_index];
                  if (button(std::to_string(int(pos.x)) + ", " +
                                 std::to_string(int(pos.y)) + " · " +
                                 std::to_string(ChartDepth(pos, save.seed)) +
                                 " m  >",
                             {26, 343, 288, 32}, "chart:" + id)) {
                    ++ui.chart_index;
                  }
                }
              }
              return;
            }
            if (port->construction) {
              label((yard.upgrading ? Tr(plan.name) : Tr("Shipyard")) + " · " +
                        std::to_string(port->construction) + " " + Tr("turns"),
                    26, 208, 288, 16, kAccent, true);
              label(ResidentName(save, port->builder), 26, 239, 288, 16, kPaper,
                    true);
            } else if (yard.level < kDryDock) {
              label(std::to_string(plan.wood) + " " + Tr("Wood") + " · " +
                        std::to_string(plan.stone) + " " + Tr("Stone") + " · " +
                        std::to_string(plan.iron) + " " + Tr("Iron"),
                    26, 204, 288, 15, kPaper, true);
              if (button(Tr(plan.name) + " · " + std::to_string(plan.turns) +
                             " " + Tr("turns"),
                         {26, 219, 137, 30},
                         "upgrade:" + id + std::to_string(yard.level),
                         idle && yard.trip.empty(), true)) {
                ui.strategy_status = UpgradePier(save, city, ui.berth).message;
                return;
              }
            } else {
              const auto& reserve = yard.reserve;
              label(Tr("Dry dock") + " · " +
                        (reserve.model
                             ? Tr(Vessel(reserve.model).name) + " #" +
                                   std::to_string(reserve.ship_id) + " · " +
                                   std::to_string(reserve.hull) + "%"
                             : Tr("Empty")),
                    26, 204, 288, 15, kAccent, true);
              if (button(!reserve.model ? "Lay up ship"
                         : port->model  ? "Swap ships"
                                        : "Launch reserve",
                         {26, 219, 137, 30},
                         "dock:" + id + std::to_string(reserve.ship_id),
                         idle && !yard.repair_turns &&
                             (port->model || reserve.model))) {
                ui.strategy_status = ExchangeHull(save, city, ui.berth).message;
                return;
              }
              if (button(port->merchant ? "Merchant hold" : "Fit hold +50%",
                         {168, 219, 146, 30}, "merchant:" + id,
                         idle && port->model && !port->merchant &&
                             !port->IsSurvey())) {
                ui.strategy_status = FitMerchant(save, city, ui.berth).message;
                return;
              }
            }
            const int capacity = PierCapacity(*port);
            if (!capacity) {
              label(Tr("Port road") + " · 360 → 540", 26, 276, 288, 16, kTeal,
                    true);
              label(Tr("Quay warehouse") + " · 20", 26, 304, 288, 16, kPaper,
                    true);
              label(Tr("Cargo crane") + " · 60", 26, 332, 288, 16, kPaper,
                    true);
              label(Tr("Dry dock") + " · " + Tr("Swap ships"), 26, 360, 288, 16,
                    kPaper, true);
              return;
            }
            label(Tr("Warehouse") + " · " +
                      std::to_string(yard.stored * FreightWeight(yard.good)) +
                      "/" + std::to_string(capacity) + " · " +
                      (yard.stored ? Tr(GoodName(yard.good)) + " ×" +
                                         std::to_string(yard.stored)
                                   : Tr("Empty")),
                  26, 268, 288, 15, kAccent, true);
            if (PierBooked(save, *port)) {
              label(Tr("Reserved for carrier"), 26, 325, 288, 16, kTeal, true);
              return;
            }
            if (!yard.trip.empty()) {
              label(Tr("Dockworker") + " · " + ResidentName(save, yard.worker),
                    26, 302, 288, 16, kTeal, true);
              label(!yard.load
                        ? Tr(yard.trip == "fetch" ? "Collecting cargo"
                                                  : "Returning to yard")
                        : Tr(yard.trip == "send" ? "To pier" : "To town") +
                              " · " + Tr(GoodName(yard.good)) + " ×" +
                              std::to_string(yard.load),
                    26, 337, 288, 16, kPaper, true);
              return;
            }
            if (yard.stored) {
              ui.cart_good = yard.good;
            }
            if (button(GoodName(ui.cart_good), {26, 285, 126, 30},
                       "cart-good:" + id, !yard.stored)) {
              ui.cart_good = (ui.cart_good + 1) % kGoodTypes;
              ui.cart_amount = 1;
            }
            const int free =
                capacity / FreightWeight(ui.cart_good) - yard.stored;
            if (button("-", {158, 285, 32, 30}, "cart-less:" + id,
                       ui.cart_amount > 1)) {
              --ui.cart_amount;
            }
            if (button("+", {282, 285, 32, 30}, "cart-more:" + id,
                       ui.cart_amount < free)) {
              ++ui.cart_amount;
            }
            ui.cart_amount = std::clamp(ui.cart_amount, 1, std::max(1, free));
            label(std::to_string(free ? ui.cart_amount : 0) + "/" +
                      std::to_string(free),
                  192, 300, 88, 16, kPaper, true);
            label(Tr("Dockworker") + " · " + Tr("Shipyard"), 26, 332, 288, 15,
                  kTeal, true);
            if (button("To pier", {26, 348, 140, 30}, "to-pier:" + id,
                       planning && !port->construction && free > 0)) {
              ui.strategy_status =
                  HaulPierGoods(save, city, ui.berth, ui.cart_good,
                                ui.cart_amount, false)
                      .message;
            } else if (button("To town", {174, 348, 140, 30}, "to-town:" + id,
                              planning && !port->construction && yard.stored)) {
              ui.strategy_status = HaulPierGoods(save, city, ui.berth,
                                                 yard.good, yard.stored, true)
                                       .message;
            }
            return;
          }
          const bool visiting = port && port->phase == "visiting";
          const int hold =
              port && port->model ? ShipCapacity(*port) : HoldSize(model);
          if (!visiting) {
            const bool log_available =
                port && (port->model || !save.reports.empty());
            if (log_available && button("Ocean log", {207, 189, 107, 25},
                                        "ocean:" + id, planning)) {
              ui.ocean_open = true;
              ui.ocean_page = port->model ? 0 : 3;
              ui.ocean_choice = ui.ocean_report = ui.ocean_feature = 0;
              if (port->destination <= -7) {
                ui.ocean_region = -port->destination - 7;
                if (port->log.mission == Mission::kAscent) {
                  ui.ocean_choice = 7;
                }
                if (port->log.mission == Mission::kColony) {
                  ui.ocean_choice = 2;
                }
              }
              ui.ocean_name.clear();
              ui.ocean_status.clear();
              return;
            }
            label((SurveyHull(model)
                       ? Tr("Survey ship")
                       : Tr("Hold") + " " +
                             std::to_string(port ? ShipLoad(*port) : 0) + "/" +
                             std::to_string(hold)) +
                      ((port && port->specialist >= 0) ||
                               !SurveySpecialty(model).empty()
                           ? " · 3 crew"
                       : hold >= 20 ? " · 2 crew"
                                    : " · 1 crew"),
                  26, 202, log_available ? 178 : 290, 15, kPaper);
          }
          if (!port) {
            label("Pier · 20 wood + 8 stone · 4 turns", 26, 232, 290, 15,
                  kAccent);
            label("Seamanship + staffed shipyard", 26, 257, 290, 15, kPaper);
            label("First coast within 3900 of depot", 26, 282, 290, 15, kPaper);
            if (button("Build pier", {26, 347, 288, 32}, "pier:" + id, planning,
                       true)) {
              ui.strategy_status = BuildPort(save, city, ui.berth).message;
            }
            return;
          }
          if (!visiting) {
            label((save.ship_names.contains(port->ship_id)
                       ? ShipName(save, *port)
                       : "#" + std::to_string(port->ship_id)) +
                      " · Hull " + std::to_string(port->hull) + "% · " +
                      (port->construction
                           ? "Yard: " + std::to_string(port->construction)
                       : port->storm ? "Storm"
                                     : port->phase),
                  26, 225, 290, 16, kAccent);
          }
          auto landfall = [&](int target) {
            if (target <= -7) {
              const int region = -target - 7;
              return (save.discoverers[region] >= 0
                          ? FeatureName(save, region, 0)
                          : Tr("Northern crossing") + " " +
                                std::to_string(region + 1)) +
                     (save.survey_camps.at(region).y ? " · " + Tr("Camp") : "");
            }
            if (target == -6) {
              if (port->log.mission == Mission::kCircumnavigate) {
                return Tr("World circuit") + " · " +
                       std::to_string(int(OrbitDegrees(save, *port))) +
                       "° / 360°";
              }
              if (port->log.mission == Mission::kFish) {
                return Tr("Sea fishing") + " · " +
                       std::to_string(port->log.catch_count);
              }
              return Tr("Custom survey");
            }
            if (target < 0) {
              return Tr("Survey sector") + " " + std::to_string(-target);
            }
            if (OwnsCity(save, target) || save.relations[target].discovered) {
              return Settlements()[target].name;
            }
            int number = 0;
            for (int i = 0; i <= target; ++i) {
              if (IslandTown(i)) {
                ++number;
              }
            }
            return Tr("Uncharted island") + " " + std::to_string(number);
          };
          if (visiting) {
            const int island = port->destination;
            const auto& relation = save.relations[island];
            const auto key = "island:" + id + std::to_string(island) + ":";
            const auto& town = Settlements()[island];
            const auto& type = GetContent().towns[town.type];
            label(landfall(island) + " · " + Tr(type.name), 26, 204, 290, 18,
                  kAccent, true);
            std::string resources;
            for (int good : type.goods) {
              if (!resources.empty()) {
                resources += " · ";
              }
              resources += Tr(GoodName(good));
            }
            label(resources, 26, 226, 290, 15, kTeal, true);
            if (OwnsCity(save, island)) {
              label(Tr("Joined your state"), 26, 280, 290, 16, kTeal, true);
              label(Tr("Residents") + " " +
                        std::to_string(CityPopulation(save, island)) + " · " +
                        Tr("Gold") + " " +
                        std::to_string(save.treasury[island]),
                    26, 310, 290, 16, kPaper, true);
            } else {
              const bool war = relation.treaty == Treaty::kWar;
              const bool allied = relation.treaty == Treaty::kAlliance;
              label(Tr(TreatyName(relation.treaty)) + " · " + Tr("Gold") + " " +
                        std::to_string(save.coins),
                    26, 248, 290, 15, kPaper, true);
              label(Tr("Trust") + " " + std::to_string(relation.opinion) +
                        (war      ? ""
                         : allied ? " / 70"
                                  : " / 30"),
                    26, 272, 290, 15, kPaper, true);
              if (button(war ? "Truce · 25" : "Gift · 20", {26, 290, 116, 36},
                         key + (war ? "truce" : "gift"), planning)) {
                ui.strategy_status =
                    Diplomacy(save, island, war ? 1 : 0).message;
                return;
              }
              if (button(allied ? "Union · 40" : "Alliance · 10",
                         {146, 290, 168, 36}, key + (allied ? "union" : "ally"),
                         planning && !war, true)) {
                ui.strategy_status =
                    Diplomacy(save, island, allied ? 4 : 3).message;
                return;
              }
            }
            if (button("Sail home", {26, 343, 288, 34}, key + "home",
                       planning)) {
              ui.strategy_status = SailHome(save, city, ui.berth).message;
            }
            return;
          }
          if (port->construction || port->phase != "berth") {
            label((port->IsSurvey()
                       ? Tr("Water") + " " + std::to_string(port->water_turns) +
                             " · " + Tr("Wood") + " " +
                             std::to_string(port->spares)
                       : "Cargo " + std::to_string(port->cargo) + " " +
                             GoodName(port->good)) +
                      " · " + Tr("Fish") + " " + std::to_string(port->rations),
                  26, 254, 290, 16, kPaper);
            label("Run " + std::to_string(int(port->sailed)) + "/" +
                      std::to_string(int(port->allowance)) + " · Depth " +
                      std::to_string(ChartDepth(port->position, save.seed)) +
                      " m",
                  26, 279, 290, 16, kPaper);
            if (port->captain >= 0) {
              label("Captain: " + ResidentName(save, port->captain), 26, 306,
                    290, 16, kPaper);
              label(landfall(port->destination), 26, 332, 290, 16, kAccent);
              const bool following = ui.follow_ship == port->ship_id;
              if (button(following ? "Unfollow" : "Follow", {26, 348, 130, 30},
                         "follow:" + id, planning, following)) {
                if (following) {
                  ui.follow_ship = 0;
                } else if (SelectResident(save, port->captain).ok) {
                  ui.follow_ship = port->ship_id;
                  ui.strategy_camera = port->position;
                }
                return;
              }
              if (port->IsSurvey() &&
                  button("Recall", {162, 348, 152, 30}, "recall:" + id,
                         planning && port->phase == "outbound")) {
                ui.strategy_status = RecallSurvey(save, city, ui.berth).message;
              }
              if (port->line.trips &&
                  button(Tr("Finish trip") + " · " +
                             std::to_string(port->line.trips),
                         {162, 348, 152, 30}, "stop-line:" + id,
                         planning && port->line.trips > 1)) {
                ui.strategy_status = StopLine(save, city, ui.berth).message;
              }
            }
            return;
          }
          if (!port->model) {
            label("Choose a surface hull above.", 26, 260, 290, 16, kPaper);
            label(HasAnnex(*port, kGreatYard) && hold >= 20
                      ? "Uses 1 warehouse copy · 1 turn"
                      : "Uses 1 warehouse copy · 2 turns",
                  26, 288, 290, 16, kPaper);
            if (button("Commission " + vessel.name, {26, 347, 288, 32},
                       "launch:" + id + vessel.id, planning && model != 3,
                       true)) {
              ui.strategy_status = FitHull(save, city, model, ui.berth).message;
            }
            return;
          }
          std::vector<int> targets;
          if (port->IsSurvey()) {
            targets = {-1, -2, -3, -4, -5};
            if (model != 10 && ResearchBranchKnown(save, "astronomy")) {
              targets.insert(targets.end(), {-7, -8, -9});
            }
          } else {
            for (int i = 0; i < int(save.relations.size()); ++i) {
              if (IslandTown(i) && !OwnsCity(save, i)) {
                targets.push_back(i);
              }
            }
            for (const auto& other : save.ports) {
              if (other.city != city && OwnsCity(save, other.city) &&
                  &other == Harbor(save, other.city)) {
                targets.push_back(other.city);
              }
            }
          }
          if (targets.empty()) {
            label("No reachable ports", 26, 275, 288, 16, kAccent, true);
            return;
          }
          auto it = std::find(targets.begin(), targets.end(), ui.sea_target);
          if (it == targets.end()) {
            ui.sea_target = targets.front();
          }
          if (ui.line_open && OwnsCity(save, ui.sea_target) &&
              ui.sea_target != city) {
            const auto key = id + std::to_string(ui.sea_target);
            label(landfall(ui.sea_target) + " · " + Tr(GoodName(ui.sea_good)) +
                      " ×" + std::to_string(ui.sea_quantity),
                  26, 250, 288, 16, kAccent, true);
            auto adjust = [&](int& value, int low, int high, float y,
                              const std::string& action) {
              value = std::clamp(value, low, high);
              if (button("-", {174, y, 30, 30}, action + "-:" + key,
                         value > low)) {
                --value;
              }
              if (button("+", {284, y, 30, 30}, action + "+:" + key,
                         value < high)) {
                ++value;
              }
              label(std::to_string(value), 205, y + 15, 78, 15, kPaper, true);
            };
            if (button(
                    Tr("Return cargo") + " · " + Tr(GoodName(ui.return_good)),
                    {26, 274, 141, 30}, "back-good:" + key)) {
              ui.return_good = (ui.return_good + 1) % kGoodTypes;
            }
            adjust(ui.return_amount, 0, hold / FreightWeight(ui.return_good),
                   274, "back-load");
            label(Tr("Round trips"), 26, 325, 141, 16, kPaper, true);
            adjust(ui.round_trips, 1, 10, 310, "rounds");
            if (button("Voyages", {26, 347, 100, 32}, "back:" + key)) {
              ui.line_open = false;
            }
            if (button("Start line", {132, 347, 182, 32}, "start-line:" + key,
                       planning, true)) {
              auto result =
                  StartLine(save, city, ui.berth, ui.sea_target,
                            {ui.sea_good, ui.sea_quantity, ui.return_good,
                             ui.return_amount, ui.round_trips});
              ui.strategy_status = result.message;
              ui.line_open = !result.ok;
            }
            return;
          }
          if (button(landfall(ui.sea_target) + "  >", {26, 241, 288, 30},
                     "destination:" + id)) {
            ui.sea_target = it == targets.end() || ++it == targets.end()
                                ? targets.front()
                                : *it;
            ui.quay_target = false;
          }
          const bool visit =
              ui.sea_target >= 0 && !OwnsCity(save, ui.sea_target);
          const bool lot = ui.sea_target >= 0 && !visit && port->works.stored &&
                           port->works.trip.empty();
          if (!lot) {
            ui.quay_source = false;
          }
          const auto* arrival = Harbor(save, ui.sea_target);
          const bool shed = arrival && !visit && PierCapacity(*arrival);
          if (!shed) {
            ui.quay_target = false;
          }
          if ((lot || shed) &&
              button(ui.quay_source ? "From pier" : "From town",
                     {26, 313, 140, 28}, "source:" + id, lot)) {
            ui.quay_source = !ui.quay_source;
          }
          if ((lot || shed) &&
              button(ui.quay_target ? "To pier" : "To town",
                     {174, 313, 140, 28}, "arrival:" + id, shed)) {
            ui.quay_target = !ui.quay_target;
          }
          if (port->IsSurvey()) {
            if (button("Plot survey", {26, 278, 288, 30}, "plot-survey:" + id,
                       planning)) {
              ui.survey_city = city;
              ui.survey_berth = ui.berth;
              ui.survey_points.clear();
              ui.road_status.clear();
              ui.cartography = true;
              ui.map_layer_override = 0;
              ui.map_center = port->dock + Vec{0, -7000};
              ui.map_range = 10000;
              ClearUiFocus();
              return;
            }
          } else if (visit) {
            label(Tr("Land and meet the ruler"), 26, 293, 290, 16, kAccent);
          } else if (ui.sea_target >= 0) {
            if (ui.quay_source) {
              ui.sea_good = port->works.good;
            }
            if (button(GoodName(ui.sea_good), {26, 278, 141, 30},
                       "commodity:" + id, !ui.quay_source)) {
              ui.sea_good = (ui.sea_good + 1) % kGoodTypes;
            }
            int limit = hold / FreightWeight(ui.sea_good);
            if (ui.quay_source) {
              limit = std::min(limit, port->works.stored);
            }
            if (button("-", {174, 278, 30, 30}, "less:" + id)) {
              --ui.sea_quantity;
            }
            if (button("+", {284, 278, 30, 30}, "more:" + id)) {
              ++ui.sea_quantity;
            }
            ui.sea_quantity = std::clamp(ui.sea_quantity, 1, limit);
            label(std::to_string(ui.sea_quantity) + "/" + std::to_string(limit),
                  205, 293, 78, 15, kPaper, true);
          } else {
            label("Outer islands · return voyage", 26, 293, 290, 16, kPaper);
          }
          if (!lot && !shed) {
            label(!SurveySpecialty(model).empty()
                      ? Tr("Navigator") + " + " + Tr("Sailor") + " + " +
                            Tr(Profession(SurveySpecialty(model)))
                  : port->IsSurvey() ? "Captain + Navigator training"
                                     : "Send trained crew to the shipyard",
                  26, 325, 290, 15, kPaper);
          }
          if (button("Repair", {26, 347, 100, 32}, "refit:" + id,
                     planning && port->hull < 100)) {
            ui.strategy_status = FitHull(save, city, model, ui.berth).message;
          }
          const bool line =
              arrival && !visit && !ui.quay_source && !ui.quay_target;
          if (line &&
              button("Line", {132, 347, 74, 32}, "line:" + id, planning)) {
            ui.line_open = true;
            return;
          }
          if (button("Set sail",
                     {line ? 212.f : 132.f, 347, line ? 102.f : 182.f, 32},
                     "sail:" + id + std::to_string(ui.sea_target), planning,
                     true)) {
            ui.strategy_status =
                DispatchShip(save, city, ui.sea_target, ui.sea_good,
                             ui.sea_target < 0 || visit ? 0 : ui.sea_quantity,
                             ui.berth, !port->IsSurvey() && ui.quay_source,
                             !port->IsSurvey() && ui.quay_target)
                    .message;
          }
          return;
        }
        DrawVesselProfile({22, 188, 298, 132}, vessel, ui.time);
        label(std::to_string(vessel.number) + " / " + std::to_string(count),
              252, 174, 48, 14, kPaper);
        label(SurveyHull(vessel.number)         ? Tr("Survey ship")
              : OwnsVessel(save, vessel.number) ? "Owned"
                                                : "Catalogue",
              26, 339, 110, 15, kAccent);
        label("View " + std::to_string(static_cast<int>(vessel.view)) +
                  "   ·   Prestige " + std::to_string(vessel.prestige),
              131, 339, 190, 15, kPaper, true);
        if (SurveyHull(vessel.number)) {
          label("Production → Commission at pier", 26, 368, 288, 15, kAccent,
                true);
          const auto role = SurveySpecialty(vessel.number);
          label(!role.empty() ? Tr("Navigator") + " + " + Tr("Sailor") + " + " +
                                    Tr(Profession(role))
                : HoldSize(vessel.number) >= 20 ? "Navigator captain + sailor"
                                                : "Navigator captain",
                26, 400, 288, 15, kPaper, true);
          return;
        }
        const bool aboard = OpenWater(save, save.player);
        const bool survey = aboard && vessel.number == 3 && save.vehicle == 3;
        const bool owned =
            selected_person && OwnsVessel(*selected_person, vessel.number);
        const Rectangle select{27, 352, 288, 29};
        auto missing =
            selected_person
                ? VesselRequirement(save, *selected_person, vessel.number)
                : "Choose a resident";
        if (survey && planning) {
          const auto quote = QuoteResidentAt(world, save, save.controlled_npc,
                                             "survey", save.player);
          if (!quote.ok) {
            missing = quote.message;
          }
        }
        const std::string title = survey   ? "Order sonar survey"
                                  : !owned ? "Issue at warehouse"
                                  : aboard ? "Land to switch vessel"
                                  : save.vehicle == vessel.number
                                      ? "Selected · choose water"
                                      : "Select for sailing";
        if (button(title, select, "select-vessel:" + vessel.id,
                   planning && owned && missing.empty() &&
                       (survey || (!aboard && save.vehicle != vessel.number)),
                   survey)) {
          auto result = survey
                            ? OrderResidentAt(world, save, save.controlled_npc,
                                              "survey", save.player)
                            : SelectVessel(save, vessel.number);
          ui.strategy_status = result.message;
          ui.strategy_quote_key.clear();
          if (result.ok) {
            ui.realm_open = false;
          }
        }
        if (UiFocused(select) || CheckCollisionPointRec(mouse, select)) {
          ui.strategy_hint =
              !missing.empty() ? Feedback(missing)
              : survey ? "Map unobstructed underwater contacts next turn"
                       : "Straight course up to 900 · launch or land within 96 "
                         "of shore";
        }
        return;
      }
      std::vector<int> known;
      for (int i = 0; i < static_cast<int>(save.relations.size()); ++i) {
        if (OwnsCity(save, i) || save.relations[i].discovered) {
          known.push_back(i);
        }
      }
      if (!known.empty()) {
        auto current = std::find(known.begin(), known.end(), ui.realm_city);
        int index = current == known.end()
                        ? 0
                        : static_cast<int>(current - known.begin());
        const int total = static_cast<int>(known.size());
        if (button("<", {22, 119, 32, 31}, "prev-town", total > 1)) {
          index = (index + total - 1) % total;
        }
        if (button(">", {287, 119, 32, 31}, "next-town", total > 1)) {
          index = (index + 1) % total;
        }
        ui.realm_city = known[index];
        const int town = ui.realm_city;
        const std::string key = "town:" + std::to_string(town) + ":";
        label(Settlements()[town].name, 58, 131, 225, 20, kPaper, true);
        const bool owned = OwnsCity(save, town);
        const auto& relation = save.relations[town];
        const int roads = std::count_if(
            save.roads.begin(), save.roads.end(), [&](const auto& road) {
              return road.from == town || road.to == town;
            });
        label(
            (owned ? "Your state" : std::string(TreatyName(relation.treaty))) +
                "   ·   Roads " + std::to_string(roads),
            24, 158, 293, 15, kTeal, true);
        DrawLineEx({34, 177}, {308, 177}, 1, {172, 137, 77, 145});
        DrawPoly({171, 177}, 4, 4, 0, kAccent);
        if (owned) {
          const auto& stock = save.stocks[town];
          const int people = CityPopulation(save, town);
          const int food = stock[2] + stock[4];
          auto metric = [&](int i, const std::string& icon,
                            const std::string& value, const std::string& name) {
            const float x = 26 + 98 * i;
            DrawRectangleRounded({x, 185, 92, 54}, .35f, 8, kInk);
            Icon(icon, {x + 4, 188, 28, 28});
            LedgerText(value, {x + 34, 189, 54, 24}, 18, kPaper);
            LedgerText(name, {x, 216, 92, 19}, 14, kSoft);
          };
          metric(
              0, "person",
              std::to_string(people) + "/" + std::to_string(save.housing[town]),
              "Housing");
          metric(1, "heart", std::to_string(save.city_morale[town]), "Morale");
          metric(2, "good_2", std::to_string(food), "Food");
          label(people
                    ? std::to_string(FoodDemand(people)) + " per turn   ·   " +
                          std::to_string(food / FoodDemand(people)) +
                          " turns left"
                    : "No food demand",
                24, 252, 292, 16, FoodDemand(people) > food ? kAccent : kTeal,
                true);
          if (button("Warehouse", {22, 277, 142, 34}, key + "stock",
                     planning)) {
            manage(town, 1);
          }
          if (button("Trade", {170, 277, 148, 34}, key + "trade", planning)) {
            manage(town, 4);
          }
        } else {
          label("Trust " + std::to_string(relation.opinion) +
                    "   ·   Treasury " + std::to_string(save.coins),
                24, 203, 290, 16, kPaper);
          const bool war = relation.treaty == Treaty::kWar;
          const bool allied = relation.treaty == Treaty::kAlliance;
          if (allied) {
            label(LinkedAlly(save, town)
                      ? (relation.opinion >= kLeagueTrust
                             ? "League partner"
                             : "Capital route: +1 trust per turn")
                      : "League requires a capital road and Diplomacy",
                  24, 322, 292, 13, kSoft);
          }
          auto treaty = [&](const std::string& title, int action, float y) {
            if (button(title, {22, y, 296, 34}, key + std::to_string(action),
                       planning)) {
              ui.strategy_status = Diplomacy(save, town, action).message;
            }
          };
          treaty(
              war ? "Truce   ·   25 gold" : "Gift   ·   20 gold for 15 trust",
              war ? 1 : 0, 234);
          if (!war) {
            treaty(allied ? "Union   ·   70 trust, 40 gold"
                          : "Alliance   ·   30 trust, 10 gold",
                   allied ? 4 : 3, 277);
          }
        }
        if (owned) {
          label(std::to_string(index + 1) + " / " + std::to_string(total) +
                    " towns",
                22, 324, 296, 13, kSoft, true);
        }
        if (button("Atlas", {22, 337, 78, 36}, key + "atlas", planning)) {
          ui.cartography = true;
          ui.map_center = Settlements()[town].pos;
        }
        if (button("Plan road", {105, 337, 112, 36}, key + "road",
                   planning && town != save.home_city &&
                       OwnsCity(save, save.home_city))) {
          PlanCapitalRoad(save, ui, town);
        }
        if (button("Council", {222, 337, 96, 36}, key + "council", planning)) {
          manage(town, 5);
          ui.council_open = true;
          ui.gov_status.clear();
        }
      }
    } else if (ui.strategy_goals) {
      const auto goals = StrategyObjectives(save);
      label("Frontier Charter", 24, 128, 171, 16, kTeal);
      float goal_y = 143;
      for (const auto& goal : goals) {
        label(goal.label, 24, goal_y + 9, 173, 15, kPaper);
        DrawRectangle(24, goal_y + 27, 116, 4, {68, 90, 72, 255});
        DrawRectangle(24, goal_y + 27,
                      116 * std::min(goal.current, goal.target) / goal.target,
                      4, kTeal);
        label(std::to_string(goal.current) + "/" + std::to_string(goal.target),
              146, goal_y + 28, 53, 14, kAccent);
        goal_y += 44;
      }
      label("Or: Frontier League", 24, 372, 171, 16, kTeal);
      label(std::to_string(LeaguePartners(save)) + " / 3 linked allies", 24,
            395, 171, 15, kAccent);
      label("70 trust + capital road", 24, 417, 171, 14, kPaper);
      if (button("F6 · Expeditions", {22, 439, 174, 32}, "field-journal",
                 planning)) {
        ui.field_page = 0;
        ui.field_status.clear();
      }
    } else {
      for (int row = 0; row < rows; ++row) {
        const int index = ui.strategy_roster_page * rows + row;
        if (index >= static_cast<int>(residents.size())) {
          break;
        }
        const int npc = residents[index];
        const auto* resident = GetCitizen(save, npc);
        const float y = 116 + row * 46;
        const bool selected = npc == save.controlled_npc;
        Rectangle box{15, y + 1, compact ? 42.f : 188.f, 41};
        const bool hover = UiFocused(box) || CheckCollisionPointRec(mouse, box);
        const Color fill = selected ? Color{36, 92, 83, 253}
                           : hover  ? Color{49, 73, 77, 255}
                                    : kSlate;
        DrawRectangleRounded(box, compact ? 1.f : .45f, 10, fill);
        if (selected || hover) {
          DrawRectangleRoundedLinesEx(box, compact ? 1.f : .45f, 10, 1.5f,
                                      selected ? kAccent : kSoft);
        }
        ResidentPortrait(save, npc, {compact ? 36.f : 40.f, y + 21}, 20,
                         selected);
        const bool waiting = resident->order.retry > 0;
        const Color status =
            resident->state != "active" || resident->health < 30
                ? Color{249, 120, 99, 255}
            : waiting ? kAccent
            : resident->order.kind == "idle" && !resident->trained
                ? Color{134, 158, 158, 255}
                : kTeal;
        if (!compact) {
          label(ResidentName(save, npc), 66, y + 12, 105, 18,
                selected ? kAccent : kPaper);
          const auto role = duty(*resident);
          label(role.empty() ? ShortOrder(*resident) : role, 66, y + 30, 103,
                15, waiting ? kAccent : kSoft);
          const Vector2 badge{184, y + 21};
          DrawCircleV(badge, 12, kInk);
          DrawRing(badge, 10, 12, -90,
                   -90 + 3.6f * std::clamp(resident->health, 0, 100), 30,
                   status);
          if (waiting || resident->health < 30) {
            Emblem(Mark::kHeal, badge, 13, status);
          } else if (resident->order.kind == "gather" ||
                     resident->order.kind == "plant") {
            Icon("good_" + std::to_string(resident->order.good),
                 {176, y + 13, 16, 16});
          } else if (resident->order.kind == "route" ||
                     resident->order.kind == "attack") {
            Emblem(Mark::kCompass, badge, 15, status);
          } else {
            DrawPoly(badge, 4, 4, 0, status);
          }
        } else {
          DrawCircleV({50, y + 35}, 5, kInk);
          DrawCircleV({50, y + 35}, 3.5f, status);
        }
        if (hover) {
          ui.strategy_hint =
              Settlements()[resident->city].name + "   ·   " +
              ResidentName(save, npc) + "   ·   " +
              std::to_string(resident->health) + " " + Tr("HP") + "   ·   " +
              (resident->state == "active"
                   ? (SeaDuty(save, npc)
                          ? duty(*resident)
                          : ResidentOrderLabel(*resident, ActiveLanguage()))
                   : Tr(resident->state));
        }
        if (!ui.shortcuts_open &&
            UiActivate(box, planning && resident->state == "active",
                       "strategy:resident:" + std::to_string(npc))) {
          ui.strategy_quotes.clear();
          ui.strategy_status = SelectResident(save, npc).message;
          ui.strategy_camera = save.player;
          ui.strategy_cursor = save.player;
          ui.command_target = {};
          ui.work_picker = false;
        }
      }
      const float roster_bottom = 116 + shown * 46;
      if (pages > 1 && button(compact ? "<" : "Previous",
                              compact ? Rectangle{12, roster_bottom, 23, 30}
                                      : Rectangle{21, roster_bottom, 86, 30},
                              "previous", planning)) {
        ui.strategy_roster_page = (ui.strategy_roster_page + pages - 1) % pages;
      }
      if (pages > 1 && button(compact ? ">" : "Next",
                              compact ? Rectangle{37, roster_bottom, 23, 30}
                                      : Rectangle{112, roster_bottom, 86, 30},
                              "next", planning)) {
        ui.strategy_roster_page = (ui.strategy_roster_page + 1) % pages;
      }
    }
  };
  draw_roster();
  if (planning && !ui.realm_open && OwnsCity(save, city) &&
      !ui.shortcuts_open) {
    const bool guide = ui.opening_guide && save.turn < 50;
    const bool offer =
        save.turn < 50 && (!ui.guide_dismissed || ui.strategy_goals);
    const bool hints = ActiveSettings().economy_hints;
    const bool show_goal = guide || ui.strategy_goals;
    const float span = std::min(610.f, w - 2 * (side + 24));
    const float x = (w - span) / 2;
    float top = 72;
    const bool shortcut_tip = guide && !ui.shortcut_tip_seen;
    const float height = (hints ? 58 : 0) + (offer || guide ? 39 : 0) +
                         (show_goal ? 64 : 0) + (shortcut_tip ? 30 : 0);
    if (height > 0 && span >= 300) {
      ui.advice_bounds = {x, top, span, height};
      panel(ui.advice_bounds);
      auto text = [&](const std::string& value, float offset, Color color) {
        LedgerText(value, {x + 10, top + offset, span - 20, 24}, 17, color);
      };
      if (hints) {
        const auto plan = ForecastMeals(save, city);
        const auto& stock = save.stocks[city];
        const int food = stock[2] + stock[4], demand = FoodDemand(plan.workers);
        const int harvest = plan.harvest;
        const int morale = save.city_morale[city];
        const int projected = plan.morale;
        const auto source =
            TownClimate(save, city).fishing ? "Fish" : "Berries";
        const auto tip = WorkforceHint(save, plan);
        text(Tr("Free crew") + " " + std::to_string(plan.available) + "/" +
                 std::to_string(plan.workers) + "  ·  " + Tr("Food") + " " +
                 std::to_string(food) + " − " + std::to_string(demand) + "   " +
                 Tr(source) + " +" + std::to_string(harvest) + "   ·   " +
                 Tr("Morale") + " " + std::to_string(morale) + " → " +
                 std::to_string(projected),
             4,
             plan.short_staffed || (plan.harvest < demand && food < 5 * demand)
                 ? Color{255, 164, 101, 255}
                 : kAccent);
        text(tip.empty() ? Tr(plan.advice) : tip, 29,
             tip.empty() ? kPaper : kAccent);
        top += 58;
      }
      if (offer || guide) {
        const float farm_width = guide ? std::min(152.f, span * .32f) : 0;
        if (button(guide ? "Stop tutorial" : "First 50 turns",
                   {x + 10, top + 3, span - 132 - farm_width, 30},
                   "opening-guide")) {
          ui.opening_guide = !guide;
          ui.guide_dismissed = true;
        }
        if (guide &&
            button("Farming",
                   {x + span - 114 - farm_width, top + 3, farm_width - 8, 30},
                   "farming-guide")) {
          const auto& chapters = ManualChapters();
          const auto chapter = std::find_if(
              chapters.begin(), chapters.end(),
              [](const auto& entry) { return entry.title == "Farming"; });
          ui.chapter = chapter == chapters.end()
                           ? 0
                           : static_cast<int>(chapter - chapters.begin());
          ui.book_page = 0;
          ui.book_cover = false;
          ui.manual_open = true;
        }
        if (button("Close", {x + span - 114, top + 3, 104, 30},
                   "dismiss-guide")) {
          ui.guide_dismissed = true;
          ui.opening_guide = false;
          ui.strategy_goals = false;
        }
        top += 39;
      }
      if (show_goal) {
        const auto goals = StateGoals(save, city);
        int index = ui.goal_index % goals.size();
        if (guide) {
          index = OpeningGoalIndex(goals);
        }
        const auto& goal = goals[index];
        const std::string status = Tr(goal.title) + "  " +
                                   std::to_string(goal.current) + "/" +
                                   std::to_string(goal.target);
        if (guide) {
          text(Tr("Turn") + " " + std::to_string(save.turn + 1) + "/50   ·   " +
                   status,
               4, kTeal);
        } else if (button(status + "  >", {x + 12, top + 2, span - 24, 28},
                          "cycle-goal")) {
          ui.goal_index = (index + 1) % goals.size();
        }
        const bool waiting =
            guide && goal.title == "Gather five times" && selected_person &&
            selected_person->order.kind == "gather" &&
            selected_person->order.status == kNoReachableResource;
        text(Tr(waiting ? "No reachable sites. Try wood or stone in Work."
                        : goal.step),
             32, kPaper);
        if (shortcut_tip) {
          text(Tr("Hold Option / Alt to see hotkeys. Press a key to jump "
                  "there."),
               62, kAccent);
        }
      }
    }
  }
  auto draw_orders = [&] {
    ui.order_bounds = {};
    const auto* resident = GetCitizen(save, save.controlled_npc);
    if (ui.work_picker && beginner) {
      ui.order_bounds = {right, h - 243, side, 125};
      panel(ui.order_bounds);
      label(Tr("FIRST LESSON"), right + 14, h - 219, side - 28, 16, kAccent);
      label(Tr("Unlock gathering and planting"), right + 14, h - 191, side - 28,
            15, kPaper);
      if (button("Learn Gathering   ·   Free",
                 {right + 12, h - 167, side - 24, 36}, "learn-gathering",
                 planning, true)) {
        ui.strategy_status = UnlockProgress(save, "gathering").message;
        ui.strategy_quotes.clear();
      }
    } else if (ui.work_picker) {
      const auto& work = WorkOrders();
      const float height = 59 + 37 * work.size();
      const float top = h - 118 - height;
      ui.order_bounds = {right, top, side, height};
      panel(ui.order_bounds);
      label(Tr("REPEATING WORK"), right + 14, top + 24, side - 60, 16, kAccent);
      if (button("X", {right + side - 40, top + 7, 32, 31}, "close-work")) {
        ui.work_picker = false;
      }
      float row = top + 49;
      for (const auto& order : work) {
        Icon("good_" + std::to_string(order.good),
             {right + 12, row + 3, 25, 25});
        if (button(order.name, {right + 44, row, side - 55, 32},
                   "repeat:" + order.kind + ":" + std::to_string(order.good),
                   planning && resident)) {
          const auto result =
              OrderResident(save, save.controlled_npc, order.kind, order.good);
          ui.strategy_status = result.message;
          ui.work_picker = !result.ok;
          ui.strategy_quote_key.clear();
        }
        row += 37;
      }
    } else if (!ui.command_target.label.empty()) {
      const auto& kind = ui.command_target.kind;
      const bool afloat = OpenWater(save, save.player);
      const bool voyage =
          afloat || ((kind == "ground" || kind == "resource") &&
                     OpenWater(save, ui.command_target.position));
      const bool garrison = kind == "enemy" && ui.command_target.city >= 0;
      const bool patrol = kind == "ground" && resident &&
                          resident->job == "guard" && resident->trained;
      const int site_city =
          kind == "ground" && !voyage
              ? SurfaceCityAt(save, ui.command_target.position)
              : -1;
      const bool can_build_here = site_city >= 0 && OwnsCity(save, site_city);
      const float height =
          (can_build_here ? 36.f : 0.f) +
          (voyage   ? 160
           : patrol ? (resident->commander == resident->npc ? 272 : 236)
           : kind == "enemy"    ? (garrison ? 217 : 181)
           : kind == "resource" ? 92
                                : 200);
      ui.order_bounds = {right, h - 118 - height, side, height};
      panel(ui.order_bounds);
      float y = ui.order_bounds.y + 8;
      label(TargetLabel(ui.command_target), right + 14, y + 15, side - 60, 18,
            kAccent);
      bool dismiss =
          button("X", {right + side - 40, y, 32, 30}, "close-target");
      y += 36;
      const auto& selected_target = ui.command_target;
      const std::string quote_key =
          std::to_string(save.controlled_npc) + ":" +
          std::to_string(save.game_time) + ":" +
          std::to_string(world.chunks.size()) + ":" + selected_target.kind +
          ":" + std::to_string(selected_target.resource) + ":" +
          std::to_string(selected_target.position.x) + ":" +
          std::to_string(selected_target.position.y) + ":" +
          std::to_string(save.turn_steps);
      if (quote_key != ui.strategy_quote_key) {
        ui.strategy_quotes.clear();
        ui.strategy_quote_key = quote_key;
      }
      auto command = [&](const std::string& label, const std::string& id) {
        const auto& target = ui.command_target;
        if (!ui.strategy_quotes.contains(id)) {
          ui.strategy_quotes.emplace(
              id, QuoteResidentAt(world, save, save.controlled_npc, id,
                                  target.position, target.resource,
                                  target.planted));
        }
        const auto quote = ui.strategy_quotes.at(id);
        Rectangle box{right + 12, y, side - 24, 30};
        const bool enabled = planning && !target.label.empty() && quote.ok;
        if (button(label, box, "order:" + id, enabled)) {
          const auto result =
              OrderResidentAt(world, save, save.controlled_npc, id,
                              target.position, target.resource, target.planted);
          ui.strategy_status = result.message;
          dismiss = result.ok;
        }
        if (UiFocused(box) || CheckCollisionPointRec(GetMousePosition(), box)) {
          ui.strategy_hint = Feedback(quote.message);
        }
        y += 36;
      };
      if (kind == "building") {
        const auto& target = ui.command_target;
        label(Settlements()[target.city].name + "   ·   " + Tr("Housing") +
                  " " + std::to_string(CityPopulation(save, target.city)) +
                  "/" + std::to_string(save.housing[target.city]),
              right + 14, y + 14, side - 28, 15, kPaper);
        y += 35;
        if (target.structure == "house" &&
            button("Extend house · +2 places", {right + 12, y, side - 24, 30},
                   "extend-house", planning)) {
          ui.build_kind = "extension";
          ui.build_city = target.city;
          ui.build_point = target.position;
          ui.build_pinned = true;
          dismiss = true;
          ClearUiFocus();
        }
        y += 36;
        if (button("Construction", {right + 12, y, side - 24, 30},
                   "town-construction", planning)) {
          manage(target.city, kConstructionTab);
          ui.gov_status.clear();
          ui.state_search_focus = false;
          dismiss = true;
        }
      } else if (voyage) {
        const bool ready = save.vehicle > 0 && OwnsVessel(save, save.vehicle);
        label(ready ? Tr(Vessel(save.vehicle).name)
                    : Tr("Select a vessel in World"),
              right + 14, y + 11, side - 28, 15, kTeal);
        y += 28;
        command(OpenWater(save, ui.command_target.position) ? "Sail here"
                                                            : "Land here",
                "sail");
        if (button("Open Fleet", {right + 12, y, side - 24, 30}, "open-fleet",
                   planning)) {
          ui.realm_open = true;
          ui.roster_folded = false;
          ui.vessel_preview = ready ? save.vehicle : 1;
        }
      } else if (ui.command_target.kind == "enemy") {
        const auto* guard = GetCitizen(save, save.controlled_npc);
        if (guard && guard->trained && guard->job == "guard" &&
            !guard->weapon.empty()) {
          const auto& weapon = Weapon(guard->weapon);
          const float reach = GuardReach(weapon);
          const auto target = ui.command_target.position;
          const float distance = Length(target - guard->position);
          const bool blocked =
              world.SightBlocked(guard->position, target, save, true);
          label(
              Tr(weapon.name) + "   ·   " + Tr("Damage") + " " +
                  std::to_string(GuardDamage(save, weapon)) +
                  (weapon.kind == "bow" ? "   ·   " + Tr("Ammo") + " " +
                                              std::to_string(guard->cargo.ammo)
                                        : ""),
              right + 14, y + 10, side - 28, 14, kPaper);
          label(Tr("Range") + " " + std::to_string(static_cast<int>(distance)) +
                    " / " + std::to_string(static_cast<int>(reach)) +
                    "   ·   " +
                    Tr(blocked            ? "Blocked"
                       : distance > reach ? "Approach"
                                          : "In reach"),
                right + 14, y + 32, side - 28, 15,
                blocked || distance > reach ? kAccent : kTeal);
        } else {
          label(Tr("Select a trained, armed guard"), right + 14, y + 10,
                side - 28, 15, kPaper);
          label(Tr("Requires the Militia branch"), right + 14, y + 32,
                side - 28, 14, kSoft);
        }
        y += 52;
        if (garrison) {
          command("Siege volley · 2 ammo", "siege");
        }
        command("Hold and strike · 2-4 guards", "volley");
        command("Attack selected target", "attack");
      } else if (ui.command_target.kind == "resource") {
        command("Harvest and deliver", "harvest");
      } else if (ui.command_target.kind == "town") {
        command("Move to town entrance", "move");
        command("Return and unload cargo", "unload");
        if (button("Manage town", {right + 12, y, side - 24, 30}, "manage-town",
                   planning)) {
          ui.government = true;
          ui.gov_city = ui.command_target.city;
          ui.gov_tab = 5;
        }
        y += 36;
        const int target_city = ui.command_target.city;
        if (button(OwnsCity(save, target_city) ? "Set resident's home here"
                                               : "Claim defeated town",
                   {right + 12, y, side - 24, 30}, "town-resident-action",
                   planning && resident)) {
          ui.strategy_quote_key.clear();
          ui.strategy_status =
              (OwnsCity(save, target_city)
                   ? ResettleResident(save, save.controlled_npc, target_city)
                   : CaptureTown(save, target_city))
                  .message;
        }
        y += 36;
      } else {
        command("Move / explore here", "move");
        if (can_build_here) {
          if (button("Build here", {right + 12, y, side - 24, 30}, "build-here",
                     planning)) {
            manage(site_city, kConstructionTab);
            ui.build_here_city = site_city;
            ui.build_point = ui.command_target.position;
            ui.gov_status.clear();
            ui.state_search_focus = false;
            ClearUiFocus();
            dismiss = true;
          }
          y += 36;
        }
        if (patrol) {
          command("Patrol and return", "patrol");
          if (resident->commander == resident->npc) {
            if (button("March company", {right + 12, y, side - 24, 30},
                       "march-company", planning)) {
              auto result = MarchUnit(world, save, save.controlled_npc,
                                      ui.command_target.position, true);
              ui.strategy_status = result.message;
              dismiss = result.ok;
            }
            y += 36;
          }
        }
        command("Plant tree here", "plant_tree");
        command("Plant berries here", "plant_berries");
        command("Plant reeds here", "plant_reeds");
      }
      if (dismiss) {
        ui.command_target = {};
      }
    }
  };
  if (!ui.shortcuts_open) {
    draw_orders();
  }
  // Capture and union can rebuild the roster during this frame.
  const auto* resident = GetCitizen(save, save.controlled_npc);
  const float middle = h - 68;
  DrawRectangleGradientV(0, h - 140, w, 140, {6, 19, 24, 0}, {6, 19, 24, 228});
  const float width = narrow ? 335 : 420;
  const float left = (w - width) / 2;
  const float subject_width = std::min(left - 26, 346.f);
  ui.subject_bounds = {14, middle - 36, subject_width, 72};
  Panel(ui.subject_bounds, 36);
  if (resident) {
    ResidentPortrait(save, save.controlled_npc, {51, middle}, 30);
  } else {
    Emblem(Mark::kCrown, {51, middle}, 36, kAccent);
  }
  const float text_width = subject_width - 90;
  const bool small = subject_width < 265;
  LedgerText(resident ? ResidentName(save, save.controlled_npc) : Tr("People"),
             {90, middle - 28, text_width - (small ? 39 : 62), 24}, 21, kPaper,
             false);
  if (resident) {
    LedgerText(std::to_string(save.health) + (small ? "" : " " + Tr("HP")),
               {90 + text_width - (small ? 36 : 60), middle - 26,
                small ? 36.f : 60.f, 20},
               16, save.health < 30 ? Color{244, 114, 89, 255} : kTeal);
    Rectangle track{90, middle, text_width, 4};
    DrawRectangleRounded(track, 1, 6, {63, 83, 75, 255});
    track.width *= std::clamp(save.health, 0, 100) / 100.f;
    if (track.width > 0) {
      DrawRectangleRounded(track, 1, 6,
                           save.health < 30 ? Color{244, 114, 89, 255} : kTeal);
    }
  }
  const auto port_role = resident ? duty(*resident) : std::string{};
  label(resident ? (port_role.empty() ? ShortOrder(*resident) : port_role)
                 : Tr("Choose a resident"),
        90, middle + 18, text_width, 16,
        resident && resident->order.retry > 0 ? kAccent : kSoft);
  if (resident && CheckCollisionPointRec(mouse, ui.subject_bounds)) {
    ui.strategy_hint = port_role.empty()
                           ? ResidentOrderLabel(*resident, ActiveLanguage())
                           : port_role;
  }
  ui.dock_bounds = {left, middle - 38, width, 76};
  Panel(ui.dock_bounds, 38);
  const float step = (width - 22) / 5;
  auto order_button = [&](int index, Mark mark, const std::string& title,
                          const std::string& id, const std::string& hint,
                          bool available = true) {
    const bool enabled = planning && resident && available;
    Rectangle box{left + 11 + index * step, middle - 33, step, 66};
    if (index == 0) {
      ui.work_bounds = box;
      anchors[kWork] = box;
    } else if (index == 2) {
      anchors[kTalk] = box;
    }
    const bool hover = UiFocused(box) || CheckCollisionPointRec(mouse, box);
    const bool primary = index == 0 && (ui.work_picker || beginner);
    const bool lit = enabled && (hover || primary);
    const Vector2 center{box.x + step * .5f, middle - 9};
    Medallion(center, 21, lit ? kAccent : Color{35, 61, 62, 255},
              !enabled ? Color{71, 93, 89, 255}
              : lit    ? kPaper
                       : kBrass);
    Emblem(mark, center, 24,
           lit       ? kInk
           : enabled ? kPaper
                     : Color{127, 149, 139, 255});
    label(Tr(title), box.x, middle + 21, step, 17,
          lit       ? kAccent
          : enabled ? kPaper
                    : kSoft,
          true);
    if (hover) {
      ui.strategy_hint = hint;
    }
    return !ui.shortcuts_open && UiActivate(box, enabled, "strategy:" + id);
  };
  if (order_button(0, beginner ? Mark::kBook : Mark::kAxe,
                   beginner ? "Learn" : "Work", "work",
                   beginner
                       ? "Learn Gathering for free"
                       : "Assign a repeating gathering or planting order")) {
    ui.work_picker = !ui.work_picker;
    ui.command_target = {};
  }
  const auto stop_key = ActionKey(InputAction::kStopOrder);
  const bool stop_pressed =
      planning && resident && !ui.Blocked() && !ui.shortcuts_open &&
      !ui.manual_open && !ui.work_picker && ui.build_kind.empty() &&
      !IsKeyDown(KEY_LEFT_SUPER) && !IsKeyDown(KEY_RIGHT_SUPER) &&
      !IsKeyDown(KEY_LEFT_CONTROL) && !IsKeyDown(KEY_RIGHT_CONTROL) &&
      ActionPressed(InputAction::kStopOrder);
  if (order_button(
          1, Mark::kStop, "Stop", "stop",
          stop_key + " · " + Tr("Cancel the order and keep carried goods")) ||
      stop_pressed) {
    ui.strategy_status = CancelResidentOrder(save, save.controlled_npc).message;
    ui.strategy_quote_key.clear();
  }
  if (order_button(2, Mark::kSpeech, "Talk", "talk",
                   "Talk to the selected resident")) {
    ui.npc = save.controlled_npc;
    ui.npc_chat = true;
    ui.chat_editing = true;
    ui.input.clear();
  }
  if (order_button(3, Mark::kFood, "Eat", "eat",
                   "Recover health using carried food", save.health < 100)) {
    ui.strategy_status = Consume(save, false).message;
    StoreControlled(save);
  }
  if (order_button(4, Mark::kHeal, "Heal", "heal",
                   "Recover health using a carried potion",
                   save.health < 100)) {
    ui.strategy_status = Consume(save, true).message;
    StoreControlled(save);
  }
  const bool valid_city =
      city >= 0 && city < static_cast<int>(save.stocks.size());
  const int people = valid_city ? FoodDemand(CityPopulation(save, city)) : 0;
  const int food = valid_city ? save.stocks[city][2] + save.stocks[city][4] : 0;
  const Vector2 sun{w - 66, middle};
  const float reserve = std::min(159.f, left - 133);
  ui.turn_bounds = {sun.x - reserve - 42, middle - 49, reserve + 91, 98};
  Panel({ui.turn_bounds.x, middle - 34, reserve + 42, 68}, 15);
  LedgerText(Tr("Food") + "  -" + std::to_string(people) +
                 (reserve < 120 ? "" : " " + Tr("per turn")),
             {ui.turn_bounds.x + 8, middle - 26, reserve - 22, 21}, 16, kPaper);
  if (people > 0 && reserve > 45) {
    const float unit = (reserve - 32) / 6;
    for (int i = 0; i < 6; ++i) {
      Rectangle block{ui.turn_bounds.x + 14 + i * unit, middle - 3, unit - 3,
                      4};
      DrawRectangleRounded(block, 1, 5, {65, 86, 80, 255});
      const float fraction =
          std::clamp(static_cast<float>(food) / people - i, 0.f, 1.f);
      if (fraction > 0) {
        block.width *= fraction;
        DrawRectangleRounded(block, 1, 5, food < people * 2 ? kAccent : kTeal);
      }
    }
  }
  LedgerText(people ? Tr("Turns left") + ": " + std::to_string(food / people)
                    : Tr("No demand"),
             {ui.turn_bounds.x + 8, middle + 4, reserve - 22, 22}, 17,
             food < people * 2 ? kAccent : kTeal);
  Rectangle end_box{sun.x - 48, sun.y - 48, 96, 96};
  const bool end_hover =
      UiFocused(end_box) || CheckCollisionPointRec(mouse, end_box);
  Medallion(sun, 49,
            planning ? (end_hover ? Color{255, 224, 142, 255}
                                  : Color{232, 174, 79, 255})
                     : kSlate,
            kAccent);
  DrawRing(sun, 39, 40, 0, 360, 60, {108, 68, 31, 190});
  Emblem(Mark::kSun, {sun.x, middle - 13}, 24, planning ? kInk : kAccent);
  LedgerText(Tr(planning ? "End turn" : "Resolving"),
             {sun.x - 41, middle + 1, 82, 20}, 16, planning ? kInk : kPaper);
  if (end_hover) {
    ui.strategy_hint = Tr("Space   ·   End turn") + " · " +
                       std::to_string(kDaysPerTurn) + " " + Tr("days per turn");
  }
  if (ui.shortcuts_open) {
    if (!ui.shortcuts_used) {
      DrawShortcuts(save, ui, layout);
    }
    return;
  }
  if (UiActivate(end_box, planning, "strategy:end-turn")) {
    RequestEndTurn(world, save, ui);
  }
  // Only run the full sprite pick when the pointer is over a known structure.
  if (planning && !ui.Blocked() && !UiFocusActive() &&
      OnStrategyMap(mouse, ui)) {
    const Vec ground = GroundUnder(mouse, camera);
    for (const auto& building : world.buildings) {
      const auto delta = Project(building.pos - ground);
      if (std::abs(delta.x) > 43 || delta.y < 0 ||
          delta.y > (building.hall ? 130 : 86) ||
          !world.ActiveAt(building.pos)) {
        continue;
      }
      const auto target = PickCommandTarget(
          world, save, SpriteUnder(world, save, ground, true));
      if (target.kind != "building") {
        break;
      }
      std::string action;
      if (target.structure == "house") {
        action = "Extend  +2";
      } else if (target.structure == "hall") {
        action = "Manage town";
      } else if (target.structure == "warehouse") {
        action = "View stock";
      } else if (target.resource && target.structure != "school" &&
                 target.structure != "hospital" &&
                 target.structure != "infirmary") {
        const auto jobs = std::count_if(
            save.production.begin(), save.production.end(),
            [&](const auto& job) { return job.facility == target.resource; });
        action = Tr("Jobs") + ": " + std::to_string(jobs) + " / 8";
      } else {
        action = "Inspect";
      }
      const auto foot = Project(target.position);
      const auto anchor = GetWorldToScreen2D({foot.x, foot.y}, camera);
      const float x = std::clamp(anchor.x - 110, 12.f, w - 232);
      const float y = std::clamp(
          anchor.y - (target.structure == "hall" ? 146 : 108) * camera.zoom -
              48,
          74.f, h - 204);
      Panel({x, y, 220, 48});
      LedgerText(TargetLabel(target), {x + 7, y + 3, 206, 23}, 18, kAccent);
      LedgerText(Tr(action), {x + 7, y + 25, 206, 19}, 15, kPaper);
      break;
    }
  }
  if (!planning) {
    DrawRing(sun, 39, 43, -90,
             -90 + 360.f * (kStrategyTurnSteps - save.turn_steps) /
                       kStrategyTurnSteps,
             64, kAccent);
  }
  LedgerText(Tr("Alt: keys"), {10, h - 26, 83, 24}, 15, kAccent);
  label(Tr(ui.strategy_hint), 100, h - 14, w - 235, 15, kPaper, true);
  LedgerText(ActionKey(InputAction::kManual) + ": " + Tr("manual"),
             {w - 133, h - 26, 123, 24}, 15, kAccent);
  const std::string message =
      !ui.notice.empty() ? ui.notice : ui.strategy_status;
  ui.report_bounds = {};
  if (!message.empty() || save.charter_victory) {
    const float span = std::min(
        540.f, w - 2 * (ui.order_bounds.width > 0
                            ? side + 24
                            : std::max(116.f, ui.roster_bounds.width + 20)));
    const float offset = (w - span) / 2;
    const float extra = ui.battle_report.empty() ? 0 : 23;
    ui.report_bounds = {offset, h - 162 - extra, span, 44 + extra};
    panel(ui.report_bounds);
    if (extra) {
      label(ui.battle_report, offset + 9, h - 162, span - 18, 15, kAccent,
            true);
    }
    LedgerText(
        message.empty() ? Tr("Victory · continue playing") : Feedback(message),
        {offset + 10, h - 152, span - 20, 25}, 18, kPaper);
  }
}
}  // namespace frontier
