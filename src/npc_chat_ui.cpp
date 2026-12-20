#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "adventure.hpp"
#include "careers.hpp"
#include "content.hpp"
#include "input.hpp"
#include "npc_chat.hpp"
#include "render.hpp"

namespace frontier {
namespace {
void EraseChatCharacter(std::string& text) {
  if (text.empty()) {
    return;
  }
  size_t end = text.size() - 1;
  while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xc0) == 0x80) {
    --end;
  }
  text.resize(end);
}
}  // namespace

Rectangle Renderer::ConversationBounds() {
  const float width = std::min(1100.f, GetScreenWidth() - 64.f);
  const float height = std::min(660.f, GetScreenHeight() - 84.f);
  return {(GetScreenWidth() - width) / 2, (GetScreenHeight() - height) / 2,
          width, height};
}
void Renderer::DrawNpcChat(const World& world, const Save& save, Ui& ui) {
  const auto frame = ConversationBounds();
  PanelFrame(frame);
  const auto& npc = world.npcs.at(ui.npc);
  const auto* resident = GetCitizen(save, npc.id);
  const int city = resident ? resident->city : npc.settlement;
  const auto& town = Settlements().at(city);
  const auto& type = GetContent().towns.at(town.type).id;
  const int origin =
      resident && resident->origin >= 0 ? resident->origin : npc.origin_city;
  const float side = frame.width * .31f, mid = frame.x + side * .5f;
  const float horizon = frame.y + frame.height * .44f;
  LandscapePanel({frame.x + 8, frame.y + 8, side - 8, frame.height * .53f},
                 type == "port" || type == "divers" ? Skyline::kHarbor
                 : type == "village"                ? Skyline::kMill
                 : type == "raiders" || type == "ancients"
                     ? Skyline::kNightWatch
                     : Skyline::kCastle);
  ResidentPortrait(save, npc.id, {mid, horizon - 12},
                   std::min(93.f, side * .29f));
  const Color gold{243, 198, 119, 255}, cream{245, 232, 200, 255};
  auto caption = [&](const std::string& text, float y, float size,
                     Color color) {
    LedgerText(text, {frame.x + 17, horizon + y, side - 34, 33}, size, color);
  };
  caption(npc.name, 87, 27, gold);
  std::string occupation = Tr(npc.role);
  if (resident) {
    std::string specialty;
    int best = 0;
    for (const auto& [kind, practice] : resident->practice) {
      const auto name = Profession(kind);
      if (!name.empty() &&
          (practice > best || (practice == best && name < specialty))) {
        specialty = name;
        best = practice;
      }
    }
    if (!specialty.empty() && specialty != npc.role) {
      occupation += " · " + Tr(specialty);
    }
  }
  caption(occupation, 124, 19, cream);
  DrawLine(mid - side * .37f, horizon + 170, mid + side * .37f, horizon + 170,
           gold);
  DrawPoly({mid, horizon + 170}, 4, 6, 0, gold);
  caption(town.name, 181, 20, cream);
  if (origin >= 0 && origin < static_cast<int>(Settlements().size())) {
    caption(Tr("Origin") + ": " + Settlements()[origin].name, 216, 16, cream);
  }
  if (city < static_cast<int>(save.relations.size())) {
    caption(Tr("Town opinion") + ": " +
                std::to_string(save.relations[city].opinion),
            251, 16, gold);
  }
  Rectangle box{frame.x + side, frame.y, frame.width - side, frame.height};
  LedgerText(Tr("Conversation"), {box.x + 24, box.y + 13, box.width - 195, 48},
             25, gold, false);
  LedgerText(Tr("Close · Esc"), {box.x + box.width - 165, box.y + 13, 150, 48},
             16, cream);
  const float line_height = TextSize(17) * 1.3f;
  const float footer_height = std::max(32.f, TextSize(16) + 14);
  const float field_height = std::max(44.f, TextSize(17) + 20);
  const float status_height = TextSize(14) * 2.5f;
  const float input_y =
      box.y + box.height - footer_height - status_height - field_height - 32;
  Stationery({box.x + 14, box.y + 68, box.width - 32, input_y - box.y - 86});
  Rectangle transcript{box.x + 41, box.y + 94, box.width - 86,
                       input_y - box.y - 140};
  Rectangle field{box.x + 24, input_y, box.width - 170, field_height};
  Rectangle send{box.x + box.width - 130, field.y, 106, field_height};
  const bool activated = UiActivate(field, true, "npc-chat-input");
  if (activated) {
    ui.chat_editing = true;
    ClearUiFocus();
  } else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    ui.chat_editing = CheckCollisionPointRec(GetMousePosition(), field);
  }
  if (ui.chat_editing && !UiFocusActive()) {
    const bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) ||
                      IsKeyDown(KEY_RIGHT_CONTROL) ||
                      IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
    auto append = [&](int code) {
      // Match the Latin/Cyrillic font repertoire used by the other text fields.
      if (code < 32 || code > 0x45f) {
        return;
      }
      int size = 0;
      const char* encoded = CodepointToUTF8(code, &size);
      if (ui.input.size() + size <= kChatInputBytes) {
        ui.input.append(encoded, size);
      }
    };
    if (ctrl && IsKeyPressed(KEY_V)) {
      if (const char* clipboard = GetClipboardText()) {
        for (const char* p = clipboard; *p;) {
          int size = 0;
          int code = GetCodepointNext(p, &size);
          if (size <= 0) {
            break;
          }
          append(code == '\n' || code == '\r' || code == '\t' ? ' ' : code);
          p += size;
        }
      }
    }
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
      EraseChatCharacter(ui.input);
    }
    for (int code = GetCharPressed(); code; code = GetCharPressed()) {
      if (!ctrl) {
        append(code);
      }
    }
  }
  const bool can_send =
      ui.chat_enabled && !ui.busy && !ui.chat_other_busy &&
      ui.input.find_first_not_of(" \t\r\n") != std::string::npos;
  if (UiActivate(send, can_send, "npc-chat-send") ||
      (can_send && !activated && ui.chat_editing && MenuConfirm())) {
    ui.chat_send = true;
    ui.chat_scroll = 0;
  }
  DrawRectangleRounded(field, .2f, 8, {32, 49, 39, 255});
  if (ui.chat_editing && !UiFocusActive()) {
    DrawRectangleRoundedLinesEx(field, .2f, 8, 2, {231, 189, 115, 255});
  }
  DrawRectangleRounded(
      send, .2f, 8, can_send ? Color{73, 93, 57, 255} : Color{38, 49, 40, 255});
  LedgerText(Tr("Send"), send, 17, cream);
  const auto draft = WrapLines(ui.input, field.width - 24, 17);
  BeginScissorMode(field.x + 8, field.y + 3, field.width - 16,
                   field.height - 6);
  Text(ui.input.empty() ? Tr("Say something...")
                        : (draft.empty() ? ui.input : draft.back()),
       field.x + 10, field.y + 10, 17, {222, 231, 213, 255});
  EndScissorMode();
  std::string status = ui.busy              ? "Replying..."
                       : ui.chat_other_busy ? "Another resident is replying..."
                       : !ui.chat_enabled   ? "Chat disabled (--no-llm)."
                       : !ui.online
                           ? "Local model offline. Start scripts/run.sh."
                           : "Enter: send · Ctrl/Cmd+V: paste";
  if (ui.reply.starts_with("No reply received")) {
    status = "No reply received. Check the local model and retry your message.";
  }
  if (ui.busy || ui.chat_other_busy) {
    for (int i = 0; i < 3; ++i) {
      DrawCircleV(
          {send.x + 32 + i * 18,
           send.y + send.height + 19 + float(std::sin(GetTime() * 6 - i)) * 4},
          4, gold);
    }
  }
  Wrapped(Tr(status), field.x, field.y + field_height + 5, field.width, 14,
          {151, 174, 150, 255}, 2);

  std::vector<std::pair<std::string, bool>> lines;
  for (const auto& [role, text] : ui.chat_messages) {
    const bool player = role == "user";
    lines.push_back({player ? Tr("You") : npc.name, true});
    for (auto& line : WrapLines(text, transcript.width - 12, 17)) {
      lines.push_back({std::move(line), false});
    }
    lines.push_back({"", false});
  }
  if (ui.advice_npc == ui.npc && !ui.advice_step.empty()) {
    lines.push_back({Tr("Next"), true});
    for (auto& line :
         WrapLines(Tr(ui.advice_step), transcript.width - 12, 17)) {
      lines.push_back({std::move(line), false});
    }
  }
  if (lines.empty()) {
    Badge("civic_charter",
          {transcript.x + transcript.width / 2,
           transcript.y + transcript.height * .63f},
          transcript.height * .15f);
    for (auto& line : WrapLines(
             Tr("Ask about life in town. Use the map or State to give orders."),
             transcript.width - 12, 17)) {
      lines.push_back({std::move(line), false});
    }
  }
  float maximum = std::max(0.f, lines.size() * line_height - transcript.height);
  if (CheckCollisionPointRec(GetMousePosition(), transcript)) {
    ui.chat_scroll += GetMouseWheelMove() * line_height * 3;
  }
  if (IsKeyPressed(KEY_PAGE_UP)) {
    ui.chat_scroll += transcript.height * .75f;
  }
  if (IsKeyPressed(KEY_PAGE_DOWN)) {
    ui.chat_scroll -= transcript.height * .75f;
  }
  ui.chat_scroll = std::clamp(ui.chat_scroll, 0.f, maximum);
  float y = transcript.y - maximum + ui.chat_scroll;
  BeginScissorMode(transcript.x, transcript.y, transcript.width,
                   transcript.height);
  for (const auto& [text, heading] : lines) {
    if (y + line_height >= transcript.y &&
        y < transcript.y + transcript.height) {
      Text(text, transcript.x, y, 17,
           heading ? Color{132, 51, 24, 255} : Color{39, 43, 35, 255});
    }
    y += line_height;
  }
  EndScissorMode();
}
}  // namespace frontier
