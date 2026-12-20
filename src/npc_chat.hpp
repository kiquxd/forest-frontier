#ifndef FOREST_FRONTIER_SRC_NPC_CHAT_HPP_
#define FOREST_FRONTIER_SRC_NPC_CHAT_HPP_

#include <cstddef>
#include <string>

#include "world.hpp"

namespace frontier {
inline constexpr size_t kChatInputBytes = 512;
bool StoreChatExchange(Save& save, int npc, const std::string& user,
                       const std::string& assistant);
// Whitelisted game context only. Never attach files, environment or save JSON.
std::string NpcChatPrompt(const Npc& npc, const Save& save,
                          const std::string& question = "",
                          const std::string& previous = "",
                          std::string* next_step = nullptr);
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_NPC_CHAT_HPP_
