#include <algorithm>
#include <cmath>
#include <exception>
#include <string>

#include "atlas_notes.hpp"
#include "input.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "ocean.hpp"
#include "render.hpp"
#include "resident_orders.hpp"
#include "settlement_system.hpp"
namespace frontier {
namespace {
std::string Utf8(int code) {
  if (code < 32 || code > 0x45f) {
    return {};
  }
  if (code < 128) {
    return std::string(1, static_cast<char>(code));
  }
  return {static_cast<char>(0xc0 | (code >> 6)),
          static_cast<char>(0x80 | (code & 63))};
}
void EraseCharacter(std::string& value) {
  if (value.empty()) {
    return;
  }
  size_t i = value.size() - 1;
  while (i > 0 && (static_cast<unsigned char>(value[i]) & 0xc0) == 0x80) {
    --i;
  }
  value.resize(i);
}
}  // namespace
void OpenAtlas(const Save& save, Ui& ui) {
  ui.cartography = true;
  ui.map_center = ui.strategy_camera;
  ui.globe = !save.submerged;
  ui.globe_angles = GlobeAngles(save, ui.map_center);
  ui.globe_zoom = 1;
  ui.globe_drag = false;
}
void Renderer::DrawMapJournal(const World& world, Save& save, Ui& ui) {
  float w = GetScreenWidth(), h = GetScreenHeight(),
        side = std::min(w - 120, h - 160);
  Rectangle map{(w - side) * .5f, (h - side) * .5f, side, side};
  auto button = [&](Rectangle r, const std::string& text,
                    bool selected = false) {
    DrawRectangleRounded(
        r, .4f, 8, selected ? Color{83, 107, 63, 255} : Color{36, 57, 43, 255});
    if (UiFocused(r)) {
      DrawRectangleRoundedLinesEx(r, .4f, 8, 2, GOLD);
    }
    Wrapped(Tr(text), r.x + 8, r.y + 6, r.width - 16, 16, {231, 231, 204, 255},
            1);
    return UiActivate(r, true, text);
  };
  const bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
  if (ui.RouteEditing() || ui.map_journal) {
    ui.globe = false;
  }
  if (ui.globe) {
    const float r = (h - 168) * .5f * ui.globe_zoom;
    auto shift = [&](float dx, float dy) {
      if (dx == 0 && dy == 0) {
        return;
      }
      if (ui.globe_zoom >= 8) {
        const auto point = AtlasPoint(save, ui.globe_angles) +
                           Vec{dx, dy} * (1 / AtlasScale(save, ui.globe_zoom));
        ui.globe_angles = GlobeAngles(save, point);
      } else {
        ui.globe_angles.x +=
            dx / (r * std::max(.25f, std::cos(ui.globe_angles.y)));
        ui.globe_angles.y -= dy / r;
      }
    };
    const auto mouse = GetMousePosition();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      ui.globe_drag =
          GetMouseY() > 72 && GetMouseY() < h - 80 &&
          CheckCollisionPointCircle(GetMousePosition(), {w / 2, h / 2}, r);
      if (ui.globe_drag) {
        ClearUiFocus();
        ui.globe_press = mouse;
        ui.globe_click = true;
      }
    }
    const bool select =
        ui.globe_drag && ui.globe_click &&
        IsMouseButtonReleased(MOUSE_BUTTON_LEFT) &&
        std::hypot(mouse.x - ui.globe_press.x, mouse.y - ui.globe_press.y) <= 4;
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
      ui.globe_drag = false;
    }
    if (ui.globe_drag) {
      const auto delta = GetMouseDelta();
      if (std::hypot(mouse.x - ui.globe_press.x, mouse.y - ui.globe_press.y) >
          4) {
        ui.globe_click = false;
      }
      if (!ui.globe_click) {
        shift(-delta.x, -delta.y);
      }
    }
    if (!UiFocusActive()) {
      const float step = std::min(.05f, GetFrameTime()) * 1.6f / ui.globe_zoom;
      shift((IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT)) * step * r,
            (IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP)) * step * r);
    }
    ui.globe_angles.x = std::remainder(ui.globe_angles.x, 2 * PI);
    ui.globe_angles.y = std::clamp(ui.globe_angles.y, -PI * .5f, PI * .5f);
    const float wheel = GetMouseWheelMove();
    const float zoom = wheel + IsKeyPressed(KEY_EQUAL) +
                       IsKeyPressed(KEY_KP_ADD) - IsKeyPressed(KEY_MINUS) -
                       IsKeyPressed(KEY_KP_SUBTRACT);
    const float old_zoom = ui.globe_zoom;
    ui.globe_zoom =
        std::clamp(ui.globe_zoom * std::pow(1.25f, zoom), .8f, 96.f);
    if (wheel && old_zoom >= 8 && ui.globe_zoom >= 8) {
      const float factor = ui.globe_zoom / old_zoom - 1;
      shift((mouse.x - w / 2) * factor, (mouse.y - h / 2) * factor);
    }
    if (ui.globe_zoom > 4) {
      auto angles = ui.globe_angles;
      angles.y = std::clamp(angles.y, -1.47f, 1.47f);
      auto at = AtlasPoint(save, angles);
      at.y = std::clamp(at.y, -54000.f, 20000.f);
      ui.globe_angles = GlobeAngles(save, at);
    }
    if (button({w / 2 - 328, h - 60, 132, 36}, "Home") ||
        IsKeyPressed(KEY_HOME)) {
      ui.globe_angles = GlobeAngles(save, save.player);
      ui.globe_zoom = 1;
    }
    const bool next = button({w / 2 - 186, h - 60, 180, 36}, "Next town · T") ||
                      IsKeyPressed(KEY_T);
    if (next || select || MenuConfirm()) {
      const auto target = select ? mouse : Vector2{w / 2, h / 2};
      const auto& towns = Settlements();
      float best = select ? 28.f : 100000.f;
      int closest = -1;
      for (int i = 0; i < int(towns.size()); ++i) {
        auto p = AtlasScreen(save, ui, towns[i].pos);
        if (p.x < 0 || p.y < 0 || p.x > w || p.y > h) {
          continue;
        }
        float distance = std::hypot(p.x - target.x, p.y - target.y);
        if (select && ui.globe_zoom < 8 && target.x >= p.x + 8 &&
            target.x < p.x + Measure(towns[i].name, 15) + 24 &&
            std::abs(target.y - p.y) < 14) {
          distance = 0;
        }
        if (select && ui.globe_zoom >= 8) {
          const float top =
              p.y - std::min(180.f, 110 * AtlasScale(save, ui.globe_zoom)) - 40;
          if (std::abs(target.x - p.x) <
                  Measure(towns[i].name, 18) * .5f + 13 &&
              target.y >= top && target.y <= top + 29) {
            distance = 0;
          }
        }
        if (distance < best) {
          best = distance;
          closest = i;
        }
      }
      if (next) {
        closest = (closest + 1) % towns.size();
      }
      if (closest >= 0) {
        ui.globe_angles = GlobeAngles(save, towns[closest].pos);
        ui.globe_zoom = std::clamp(save.Meridian() / (PI * 510.f), 8.f, 96.f);
        ClearUiFocus();
      }
    }
    if (button({w / 2 + 4, h - 60, 172, 36}, "Local map · G") ||
        IsKeyPressed(KEY_G)) {
      auto angles = ui.globe_angles;
      angles.y = std::clamp(angles.y, -1.38f, 1.38f);
      ui.map_center = AtlasPoint(save, angles);
      ui.map_center.y = std::clamp(ui.map_center.y, -49000.f, 16000.f);
      if (ui.globe_zoom >= 8) {
        ui.map_range = std::clamp(side / (2 * AtlasScale(save, ui.globe_zoom)),
                                  900.f, 18000.f);
      }
      ui.globe = false;
      ClearUiFocus();
    }
    if (button({w / 2 + 186, h - 60, 142, 36}, "Close · Esc")) {
      ui.cartography = ui.globe = false;
    }
    return;
  }
  bool map_click = false;
  Vector2 map_pointer = GetMousePosition();
  if (!ui.map_journal) {
    const Rectangle target{map.x, map.y, map.width,
                           map.height - (ui.road_replacing >= 0 ? 156
                                         : ui.RouteEditing()    ? 112
                                                                : 0)};
    const bool keyboard_focus = UiFocusActive();
    map_click = UiActivate(target);
    if (keyboard_focus && map_click) {
      ui.map_keyboard_cursor = true;
      ClearUiFocus();
    }
    if (!UiFocusActive()) {
      Vec direction{
          static_cast<float>(IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT)),
          static_cast<float>(IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP))};
      if (Length(direction) > 0) {
        ui.map_keyboard_cursor = true;
        ui.map_center =
            ui.map_center + Normalized(direction) *
                                (ui.map_range * std::min(GetFrameTime(), .05f));
      }
      if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) {
        ui.map_range = std::max(900.f, ui.map_range * .8f);
      }
      if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) {
        ui.map_range = std::min(18000.f, ui.map_range * 1.25f);
      }
      if (ui.map_keyboard_cursor && MenuConfirm() && !ctrl) {
        map_click = true;
      }
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(GetMousePosition(), target)) {
      ui.map_keyboard_cursor = false;
    }
    if (ui.map_keyboard_cursor) {
      map_pointer = {map.x + map.width / 2, map.y + map.height / 2};
      DrawLineEx({map_pointer.x - 10, map_pointer.y},
                 {map_pointer.x + 10, map_pointer.y}, 2, {245, 209, 127, 255});
      DrawLineEx({map_pointer.x, map_pointer.y - 10},
                 {map_pointer.x, map_pointer.y + 10}, 2, {245, 209, 127, 255});
    }
  }
  if (ui.survey_city >= 0) {
    const auto& cache = maps_[1];
    auto& points = ui.survey_points;
    const auto* port = Harbor(save, ui.survey_city, ui.survey_berth);
    if (!port) {
      ui.survey_city = -1;
      return;
    }
    if (map_click && points.size() < 6) {
      points.push_back(cache.center +
                       Vec{(map_pointer.x - map.x) / side - .5f,
                           (map_pointer.y - map.y) / side - .5f} *
                           (2 * cache.range));
      ui.road_status.clear();
    }
    if (!points.empty() && (IsKeyPressed(KEY_BACKSPACE) ||
                            IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))) {
      points.pop_back();
    }
    auto project = [&](Vec p) {
      return Vector2{
          map.x + side * (.5f + (p.x - cache.center.x) / (2 * cache.range)),
          map.y + side * (.5f + (p.y - cache.center.y) / (2 * cache.range))};
    };
    auto last = project(port->dock);
    BeginScissorMode(map.x, map.y, map.width, map.height);
    for (size_t i = 0; i < points.size(); ++i) {
      auto pos = project(points[i]);
      if (i && WrapSurvey(save, points[i - 1], points[i])) {
        const float edge = std::copysign(save.Meridian(), points[i - 1].x);
        DrawLineEx(last, project({edge, kWorldLane}), 2, {83, 195, 193, 240});
        last = project({-edge, kWorldLane});
      }
      DrawLineEx(last, pos, 2, {83, 195, 193, 240});
      DrawCircleV(pos, 6, {252, 195, 86, 255});
      Text(std::to_string(i + 1), pos.x + 8, pos.y - 10, 16, WHITE);
      last = pos;
    }
    EndScissorMode();
    const float top = map.y + side - 110;
    DrawRectangleRounded({map.x, top, side, 110}, .15f, 8, {18, 34, 32, 250});
    Wrapped("Survey stations " + std::to_string(points.size()) +
                "/6 · Click or arrows + Enter · Backspace: undo · Esc: cancel",
            map.x + 10, top + 5, side - 20, 15, WHITE, 2);
    Wrapped(ui.road_status, map.x + 10, top + 43, side - 20, 15, GOLD, 2);
    if (button({map.x + 12, top + 74, 135, 30}, "Cancel survey")) {
      ui.survey_city = -1;
      ui.cartography = false;
    } else if (!points.empty() &&
               button({map.x + side - 185, top + 74, 175, 30}, "Launch survey",
                      true)) {
      auto result = LaunchSurvey(save, ui.survey_city, ui.survey_berth, points);
      ui.road_status = result.message;
      if (result.ok) {
        ui.survey_city = -1;
        ui.cartography = false;
        ui.strategy_status = result.message;
      }
    }
    return;
  }
  if (!ui.map_journal && ui.resident_route_npc < 0 && ui.planting_good < 0 &&
      !save.submerged &&
      button({map.x + map.width - 390, map.y - 46, 190, 34},
             ui.road_edit ? "Cancel road" : "Plan road", ui.road_edit)) {
    ui.road_edit = !ui.road_edit;
    ui.road_replacing = -1;
    ui.road_from = ui.road_to = -1;
    ui.road_points.clear();
    ui.road_status.clear();
    return;
  }
  if (ui.planting_good >= 0) {
    const auto& cache = maps_[1];
    if (map_click) {
      Vec point{cache.center.x +
                    (map_pointer.x - map.x) / map.width * cache.range * 2 -
                    cache.range,
                cache.center.y +
                    (map_pointer.y - map.y) / map.height * cache.range * 2 -
                    cache.range};
      auto result = PlantSelectedAt(world, save, ui.planting_good, point);
      ui.road_status = result.message;
      if (result.ok) {
        ui.pending_notice = result.message;
        ui.planting_good = -1;
        return;
      }
    }
    Rectangle panel{map.x, map.y + map.height - 112, map.width, 110};
    DrawRectangleRounded(panel, .15f, 8, {18, 34, 25, 250});
    Wrapped(
        "Place " + std::string(GoodName(ui.planting_good)) +
            ": clear home-town land within 58 units. Carry wood 2 "
            "and berries 2. Arrows: cursor · Enter/click: plant · Esc: cancel.",
        panel.x + 10, panel.y + 5, panel.width - 20, 15, {236, 220, 183, 255},
        3);
    if (button({panel.x + 10, panel.y + 75, 160, 30}, "Cancel planting")) {
      ui.planting_good = -1;
    }
    Wrapped(ui.road_status, panel.x + 180, panel.y + 78, panel.width - 190, 14,
            {229, 184, 114, 255}, 1);
    return;
  }
  if (ui.resident_route_npc >= 0) {
    const auto& cache = maps_[1];
    auto project = [&](Vec point) {
      return Vector2{map.x + (point.x - cache.center.x + cache.range) /
                                 (2 * cache.range) * map.width,
                     map.y + (point.y - cache.center.y + cache.range) /
                                 (2 * cache.range) * map.height};
    };
    if ((IsKeyPressed(KEY_BACKSPACE) ||
         IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) &&
        !ui.resident_route_points.empty()) {
      ui.resident_route_points.pop_back();
    }
    if (map_click) {
      Vec point{cache.center.x +
                    (map_pointer.x - map.x) / map.width * cache.range * 2 -
                    cache.range,
                cache.center.y +
                    (map_pointer.y - map.y) / map.height * cache.range * 2 -
                    cache.range};
      if (ui.resident_route_points.size() < 16) {
        ui.resident_route_points.push_back(point);
      } else {
        ui.road_status = "Maximum 16 points";
      }
    }
    BeginScissorMode(map.x, map.y, map.width, map.height - 112);
    for (size_t i = 0; i < ui.resident_route_points.size(); ++i) {
      if (i > 0) {
        DrawLineEx(project(ui.resident_route_points[i - 1]),
                   project(ui.resident_route_points[i]), 3,
                   {178, 222, 141, 255});
      }
      DrawCircleV(project(ui.resident_route_points[i]), 5,
                  {178, 222, 141, 255});
    }
    EndScissorMode();
    Rectangle panel{map.x, map.y + map.height - 112, map.width, 90};
    DrawRectangleRounded(panel, .15f, 8, {18, 34, 25, 250});
    Wrapped("Route for " + ResidentName(save, ui.resident_route_npc) + " · " +
                std::to_string(ui.resident_route_points.size()) +
                "/16 points. Local active land only. Enter: point · Backspace: "
                "undo.",
            panel.x + 10, panel.y + 5, panel.width - 20, 16,
            {236, 220, 183, 255}, 2);
    if (button({panel.x + 10, panel.y + 51, 215, 32}, "Assign · Ctrl+Enter") ||
        (ctrl && IsKeyPressed(KEY_ENTER))) {
      const auto result = OrderResidentRoute(world, save, ui.resident_route_npc,
                                             ui.resident_route_points);
      ui.road_status = result.message;
      if (result.ok) {
        ui.pending_notice = result.message;
        ui.resident_route_npc = -1;
        ui.resident_route_points.clear();
      }
    }
    Wrapped(ui.road_status, panel.x + 240, panel.y + 55, panel.width - 250, 15,
            {229, 184, 114, 255}, 1);
    return;
  }
  if (ui.road_edit) {
    const auto& cache = maps_[1];
    if (ui.road_replacing >= 0) {
      // Endpoints stay fixed. Keyboard and mouse both feed map_click, so moving
      // a selected point shares the same validation/commit path.
      const bool has_points = ui.road_points.size() > 2;
      ui.road_point_index =
          has_points ? std::clamp(ui.road_point_index, 1,
                                  static_cast<int>(ui.road_points.size()) - 2)
                     : 1;
      if (has_points && (IsKeyPressed(KEY_BACKSPACE) ||
                         IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))) {
        ui.road_points.erase(ui.road_points.begin() + ui.road_point_index);
      }
      if (map_click && ui.road_points.size() > 2) {
        ui.road_point_index =
            std::clamp(ui.road_point_index, 1,
                       static_cast<int>(ui.road_points.size()) - 2);
        const Vec point{
            cache.center.x +
                (map_pointer.x - map.x) / map.width * cache.range * 2 -
                cache.range,
            cache.center.y +
                (map_pointer.y - map.y) / map.height * cache.range * 2 -
                cache.range};
        ui.road_points[ui.road_point_index] = point;
      }
      auto project = [&](Vec point) {
        return Vector2{map.x + (point.x - cache.center.x + cache.range) /
                                   (2 * cache.range) * map.width,
                       map.y + (point.y - cache.center.y + cache.range) /
                                   (2 * cache.range) * map.height};
      };
      BeginScissorMode(map.x, map.y, map.width, map.height - 156);
      for (size_t i = 0; i < ui.road_points.size(); ++i) {
        if (i) {
          DrawLineEx(project(ui.road_points[i - 1]), project(ui.road_points[i]),
                     3, {226, 183, 94, 255});
        }
        DrawCircleV(project(ui.road_points[i]),
                    static_cast<int>(i) == ui.road_point_index ? 8 : 4,
                    {243, 217, 144, 255});
      }
      EndScissorMode();
      const auto quote = QuoteRoad(save, ui.road_from, ui.road_to,
                                   ui.road_points, ui.road_replacing);
      Rectangle panel{map.x, map.y + map.height - 156, map.width, 140};
      DrawRectangleRounded(panel, .15f, 8, {18, 34, 25, 250});
      Wrapped(
          "Point " + std::to_string(ui.road_point_index) +
              " · Click/Enter moves it; Backspace removes it. Full rebuild: " +
              quote.message,
          panel.x + 8, panel.y + 5, panel.width - 16, 14, {236, 220, 183, 255},
          3);
      if (button({panel.x + 8, panel.y + 60, 145, 30}, "Next point")) {
        if (ui.road_points.size() > 2) {
          ui.road_point_index =
              ui.road_point_index % (ui.road_points.size() - 2) + 1;
        }
      }
      if (button({panel.x + 160, panel.y + 60, 170, 30}, "Insert midpoint")) {
        if (ui.road_points.size() < 64) {
          const size_t before =
              std::min(static_cast<size_t>(ui.road_point_index),
                       ui.road_points.size() - 1);
          ui.road_points.insert(
              ui.road_points.begin() + before,
              (ui.road_points[before - 1] + ui.road_points[before]) * .5f);
        }
      }
      if (button({panel.x + 8, panel.y + 98, 185, 30},
                 "Rebuild · Ctrl+Enter") ||
          (ctrl && IsKeyPressed(KEY_ENTER))) {
        // The saved endpoint pair must still identify the same road.
        const size_t index = static_cast<size_t>(ui.road_replacing);
        const auto result =
            index >= save.roads.size() ||
                    save.roads[index].from != ui.road_from ||
                    save.roads[index].to != ui.road_to
                ? Action{false, "Road changed; reopen its editor"}
                : ReplaceRoad(save, index, ui.road_points);
        ui.road_status = result.message;
        if (result.ok) {
          ui.pending_notice = result.message;
          ui.road_edit = false;
          ui.road_replacing = -1;
          maps_[0].refresh = maps_[1].refresh = -1;
        }
      }
      Wrapped(ui.road_status, panel.x + 205, panel.y + 98, panel.width - 215,
              13, {229, 184, 114, 255}, 2);
      return;
    }
    auto project = [&](Vec p) {
      return Vector2{map.x + (p.x - cache.center.x + cache.range) /
                                 (2 * cache.range) * map.width,
                     map.y + (p.y - cache.center.y + cache.range) /
                                 (2 * cache.range) * map.height};
    };
    BeginScissorMode(static_cast<int>(map.x), static_cast<int>(map.y),
                     static_cast<int>(map.width), static_cast<int>(map.height));
    for (size_t i = 0; i < ui.road_points.size(); ++i) {
      if (i > 0) {
        DrawLineEx(project(ui.road_points[i - 1]), project(ui.road_points[i]),
                   4, {226, 183, 94, 255});
      }
      DrawCircleV(project(ui.road_points[i]), 5, {243, 217, 144, 255});
    }
    EndScissorMode();
    if ((IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
         IsKeyPressed(KEY_BACKSPACE)) &&
        !ui.road_points.empty()) {
      ui.road_points.pop_back();
      ui.road_to = -1;
      if (ui.road_points.empty()) {
        ui.road_from = -1;
      }
    }
    if (map_click && ui.road_to < 0) {
      auto mouse = map_pointer;
      Vec point{
          cache.center.x + (mouse.x - map.x) / map.width * cache.range * 2 -
              cache.range,
          cache.center.y + (mouse.y - map.y) / map.height * cache.range * 2 -
              cache.range};
      int city = CityAt(save, point);
      if (ui.road_from < 0) {
        if (OwnsCity(save, city)) {
          ui.road_from = city;
          ui.road_points.push_back(Settlements()[city].pos);
        } else {
          ui.road_status = "Select your town to start the route";
        }
      } else if (city >= 0 && city != ui.road_from &&
                 save.relations[city].discovered) {
        ui.road_to = city;
        ui.road_points.push_back(Settlements()[city].pos);
      } else if (ui.road_points.size() < 63 &&
                 Length(point - ui.road_points.back()) >= 1) {
        ui.road_points.push_back(point);
      } else {
        ui.road_status = "Choose a distinct point; maximum 64 points";
      }
    }
    auto quote = QuoteRoad(save, ui.road_from, ui.road_to, ui.road_points);
    Rectangle panel{map.x, map.y + map.height - 112, map.width, 90};
    DrawRectangleRounded(panel, .15f, 8, {18, 34, 25, 250});
    Wrapped(ui.road_to >= 0
                ? quote.message
                : "Select your town, then route points and destination. "
                  "Arrows: cursor · Enter: point · Backspace: undo.",
            panel.x + 10, panel.y + 5, panel.width - 20, 16,
            {236, 220, 183, 255}, 2);
    if (button({panel.x + 10, panel.y + 51, 215, 32}, "Build · Ctrl+Enter") ||
        (ctrl && IsKeyPressed(KEY_ENTER))) {
      auto result = BuildRoad(save, ui.road_from, ui.road_to, ui.road_points);
      ui.road_status = result.message;
      if (result.ok) {
        ui.pending_notice = result.message;
        ui.road_edit = false;
        maps_[0].refresh = maps_[1].refresh = -1;
      }
    }
    Wrapped(ui.road_status, panel.x + 240, panel.y + 55, panel.width - 250, 15,
            {229, 184, 114, 255}, 1);
    return;
  }
  auto open = [&](int id, Vec point, bool underwater) {
    ui.map_journal = true;
    ui.note_edit = true;
    ui.note_id = id;
    ui.note_position = point;
    ui.note_underwater = underwater;
    ui.note_body_focus = false;
    ui.note_select_all = false;
    ui.note_error.clear();
    ui.note_scroll = 0;
    ui.note_title = id < 0 ? "New note" : save.map_notes[id].title;
    ui.note_text = id < 0 ? "" : save.map_notes[id].text;
  };
  if (!ui.map_journal) {
    if (button({map.x + map.width - 190, map.y - 46, 190, 34}, "Journal · J") ||
        IsKeyPressed(KEY_J)) {
      ui.map_journal = true;
      ui.note_edit = false;
      return;
    }
    const float slot = std::min(142.f, side / 4);
    if (!save.submerged &&
        (button({map.x + 3 * slot, map.y + side + 44, slot - 4, 34},
                "Globe · G") ||
         IsKeyPressed(KEY_G))) {
      ui.globe = true;
      ui.globe_angles = GlobeAngles(save, ui.map_center);
      ui.globe_drag = false;
      ClearUiFocus();
      return;
    }
    for (int i = 0; i < 3; i++) {
      if (button({map.x + i * slot, map.y + map.height + 44, slot - 4, 34},
                 std::string(i == 0   ? "Terrain"
                             : i == 1 ? "Politics"
                                      : "Economy") +
                     " · " + std::to_string(i + 1),
                 ui.map_overlay == i) ||
          IsKeyPressed(KEY_ONE + i)) {
        ui.map_overlay = i;
      }
    }
    if (map_click) {
      const auto& cache = maps_[1];
      auto mouse = map_pointer;
      Vec point{
          cache.center.x + (mouse.x - map.x) / map.width * cache.range * 2 -
              cache.range,
          cache.center.y + (mouse.y - map.y) / map.height * cache.range * 2 -
              cache.range};
      bool layer = ui.map_layer_override < 0
                       ? save.submerged
                       : static_cast<bool>(ui.map_layer_override);
      int selected = -1;
      for (size_t i = 0; i < save.map_notes.size(); i++) {
        if (save.map_notes[i].underwater == layer &&
            Length(save.map_notes[i].position - point) <
                cache.range * 2 / map.width * 14) {
          selected = i;
        }
      }
      if (selected >= 0) {
        open(selected, save.map_notes[selected].position, layer);
      } else if (!layer || ExploredAt(save.explored_underwater, point)) {
        open(-1, point, layer);
      }
    }
    return;
  }
  DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), {0, 0, 0, 195});
  Rectangle box{40, 70, w - 80, h - 130};
  DrawRectangleRounded(box, .04f, 12, {23, 37, 29, 255});
  Text(ui.note_edit ? "Map journal · edit note" : "Map journal", box.x + 20,
       box.y + 18, 24, {234, 196, 125, 255});
  if (button({w - 230, box.y + 16, 160, 36}, "Close · Esc")) {
    ui.map_journal = false;
    ui.note_edit = false;
    return;
  }
  if (ui.note_edit) {
    Text(std::string(ui.note_underwater ? "Seafloor" : "Surface") + " · " +
             std::to_string(static_cast<int>(ui.note_position.x)) + ", " +
             std::to_string(static_cast<int>(ui.note_position.y)),
         box.x + 20, box.y + 52, 16, {163, 181, 146, 255});
  }
  if (!ui.note_edit) {
    int rows = std::max(1, static_cast<int>((box.height - 150) / 64));
    int pages = std::max(
        1, (static_cast<int>(save.map_notes.size()) + rows - 1) / rows);
    ui.note_page = std::clamp(ui.note_page, 0, pages - 1);
    for (int i = ui.note_page * rows;
         i < std::min((ui.note_page + 1) * rows,
                      static_cast<int>(save.map_notes.size()));
         i++) {
      const auto& note = save.map_notes[i];
      float y = box.y + 78 + (i - ui.note_page * rows) * 64;
      if (button({box.x + 20, y, box.width - 40, 54},
                 note.title + " · " +
                     (note.underwater ? "Seafloor" : "Surface") + " · " +
                     std::to_string(static_cast<int>(note.position.x)) + ", " +
                     std::to_string(static_cast<int>(note.position.y)))) {
        open(i, note.position, note.underwater);
      }
    }
    if (save.map_notes.empty()) {
      Wrapped("Click a location on the map to write your first note.",
              box.x + 20, box.y + 90, box.width - 40, 18, {218, 226, 207, 255},
              2);
    }
    if (button({box.x + 20, box.y + box.height - 54, 140, 36}, "Previous") ||
        IsKeyPressed(KEY_PAGE_UP)) {
      ui.note_page = std::max(0, ui.note_page - 1);
    }
    if (button({box.x + 170, box.y + box.height - 54, 140, 36}, "Next") ||
        IsKeyPressed(KEY_PAGE_DOWN)) {
      ui.note_page = std::min(pages - 1, ui.note_page + 1);
    }
    return;
  }
  Rectangle title{box.x + 20, box.y + 80, box.width - 40, 48},
      body{box.x + 20, box.y + 144, box.width - 40, box.height - 244};
  const bool title_activated = UiActivate(title);
  if (title_activated) {
    ui.note_body_focus = false;
    ClearUiFocus();
  }
  const bool body_activated = UiActivate(body);
  if (body_activated) {
    ui.note_body_focus = true;
    ClearUiFocus();
  }
  auto& field = ui.note_body_focus ? ui.note_text : ui.note_title;
  size_t cap = ui.note_body_focus ? 2048 : 64;
  if (ctrl && IsKeyPressed(KEY_A)) {
    ui.note_select_all = true;
  }
  if (ctrl && IsKeyPressed(KEY_C)) {
    SetClipboardText(field.c_str());
  }
  auto append = [&](std::string text) {
    if (ui.note_select_all) {
      field.clear();
    }
    ui.note_select_all = false;
    if (field.size() + text.size() <= cap) {
      field += text;
    }
  };
  if (ctrl && IsKeyPressed(KEY_V)) {
    const char* text = GetClipboardText();
    if (text) {
      std::string value = text;
      while (value.size() > cap) {
        EraseCharacter(value);
      }
      append(value);
    }
  }
  if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
    if (ui.note_select_all) {
      field.clear();
    } else {
      EraseCharacter(field);
    }
    ui.note_select_all = false;
  }
  if (!ctrl) {
    for (int code = GetCharPressed(); code; code = GetCharPressed()) {
      append(Utf8(code));
    }
  }
  if (ui.note_body_focus && !body_activated && !title_activated &&
      !UiFocusActive() && !ctrl && IsKeyPressed(KEY_ENTER)) {
    append("\n");
  }
  for (auto r : {title, body}) {
    DrawRectangleRounded(r, r.height > 100 ? .025f : .12f, 8,
                         {34, 54, 40, 255});
  }
  DrawRectangleRoundedLinesEx(ui.note_body_focus ? body : title,
                              ui.note_body_focus ? .025f : .12f, 8, 2,
                              {207, 177, 108, 255});
  Wrapped(ui.note_title, title.x + 10, title.y + 9, title.width - 20, 18,
          {239, 226, 194, 255}, 1);
  int estimated_lines =
      static_cast<int>(ui.note_text.size() /
                       std::max(1.f, body.width / (TextSize(17) * .6f))) +
      static_cast<int>(
          std::count(ui.note_text.begin(), ui.note_text.end(), '\n')) +
      2;
  if (IsKeyPressed(KEY_PAGE_DOWN)) {
    ui.note_scroll += body.height * .8f;
  }
  if (IsKeyPressed(KEY_PAGE_UP)) {
    ui.note_scroll -= body.height * .8f;
  }
  ui.note_scroll = std::clamp(
      ui.note_scroll - GetMouseWheelMove() * 45, 0.f,
      std::max(0.f, estimated_lines * (TextSize(17) + 6) - body.height));
  BeginScissorMode(static_cast<int>(body.x), static_cast<int>(body.y),
                   static_cast<int>(body.width), static_cast<int>(body.height));
  Wrapped(ui.note_text, body.x + 10, body.y + 10 - ui.note_scroll,
          body.width - 20, 17, {219, 228, 206, 255}, 128);
  EndScissorMode();
  float bottom = box.y + box.height - 78;
  if (button({box.x + 20, bottom, 220, 36}, "Save · Ctrl+Enter") ||
      (ctrl && IsKeyPressed(KEY_ENTER))) {
    try {
      ui.note_id =
          StoreMapNote(save, ui.note_id, ui.note_position, ui.note_underwater,
                       ui.note_title, ui.note_text);
      ui.note_edit = false;
      ui.note_error = "Note saved";
    } catch (const std::exception& error) {
      ui.note_error = error.what();
    }
  }
  if (ui.note_id >= 0 &&
      button({box.x + 250, bottom, 160, 36}, "Delete note")) {
    DeleteMapNote(save, ui.note_id);
    ui.note_edit = false;
    ui.note_error = "Note deleted";
  }
  Wrapped(ui.note_error.empty() ? "Tab: focus · Enter: edit / activate · "
                                  "Ctrl+Enter: save · PgUp/PgDn: scroll"
                                : ui.note_error,
          box.x + 20, box.y + box.height - 32, box.width - 40, 16,
          {213, 190, 137, 255}, 1);
}
}  // namespace frontier
