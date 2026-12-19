#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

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
  const float width = std::min(720.f, GetScreenWidth() - 50.f);
  const float height = std::min(550.f, GetScreenHeight() - 112.f);
  return {(GetScreenWidth() - width) / 2, GetScreenHeight() - height - 96,
          width, height};
}
void Renderer::DrawNpcChat(const World& world, Ui& ui) {
  const auto box = ConversationBounds();
  const float line_height = TextSize(17) * 1.3f;
  const float footer_height = std::max(32.f, TextSize(16) + 14);
  const float field_height = std::max(44.f, TextSize(17) + 20);
  const float status_height = TextSize(14) * 2.5f;
  const float input_y =
      box.y + box.height - footer_height - status_height - field_height - 32;
  Rectangle transcript{box.x + 24, box.y + 88, box.width - 48,
                       input_y - box.y - 105};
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
  Text("Send", send.x + 23, send.y + 10, 17, {222, 231, 213, 255});
  const auto draft = WrapLines(ui.input, field.width - 24, 17);
  BeginScissorMode(field.x + 8, field.y + 3, field.width - 16,
                   field.height - 6);
  Text(ui.input.empty() ? "Say something..."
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
  Wrapped(status, field.x, field.y + field_height + 5, box.width - 48, 14,
          {151, 174, 150, 255}, 2);

  std::vector<std::pair<std::string, bool>> lines;
  for (const auto& [role, text] : ui.chat_messages) {
    const bool player = role == "user";
    lines.push_back({player ? "You" : world.npcs.at(ui.npc).name, true});
    for (auto& line : WrapLines(text, transcript.width - 12, 17)) {
      lines.push_back({std::move(line), false});
    }
    lines.push_back({"", false});
  }
  if (lines.empty()) {
    for (auto& line : WrapLines(
             "Say hello or ask about life in this town. Chat does not issue "
             "orders or change game state. Use State and map orders for "
             "gameplay actions.",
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
           heading ? Color{231, 189, 115, 255} : Color{222, 231, 213, 255});
    }
    y += line_height;
  }
  EndScissorMode();
}
}  // namespace frontier
