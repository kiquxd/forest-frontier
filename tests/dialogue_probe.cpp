#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "adventure.hpp"
#include "council.hpp"
#include "dialogue.hpp"
#include "json.hpp"
#include "nation.hpp"
#include "npc_chat.hpp"
int main(int argc, char** argv) {
  if (argc == 4 && std::string(argv[1]) == "--llm-port") {
    --argc;
    ++argv;
  }
  if (argc != 2 && argc != 3) {
    return 2;
  }
  frontier::Dialogue dialogue(std::stoi(argv[1]));
  frontier::Save save;
  frontier::ConfigureWorld(save.seed);
  const bool water = argc == 3 && std::string(argv[2]) == "water";
  frontier::InitializeCampaign(save, !water);
  const auto people = frontier::MakeNpcs();
  frontier::Council council;
  if (water) {
    frontier::InitializeAdventure(save);
    frontier::InitializeNation(save);
    save.strategy_mode = true;
    const int id = save.controlled_npc;
    const std::string question =
        "What is stopping us from exploring the water?";
    if (!dialogue.Ask(id,
                      frontier::NpcChatPrompt(people.at(id), save, question),
                      {{"user", "Can we go overseas?"},
                       {"assistant", "We need to prepare for the voyage."},
                       {"user", question}})) {
      return 3;
    }
  } else if (argc == 3) {
    frontier::InitializeNation(save);
    const bool foreign = std::string(argv[2]) == "ruler";
    const int city =
        foreign ? (save.home_city + 1) % save.relations.size() : save.home_city;
    if (foreign) {
      save.relations[city].discovered = true;
      save.relations[city].opinion = 45;
      for (const auto& skill : frontier::Skills()) {
        save.skills.insert(skill.id);
      }
    }
    council = frontier::Convene(save, city,
                                foreign ? frontier::CouncilRole::kRuler
                                        : frontier::CouncilRole::kGovernor);
    std::vector<std::string> keys;
    for (const auto& option : council.options) {
      keys.push_back(option.key);
    }
    if (!dialogue.Ask(frontier::kCouncilSpeaker,
                      frontier::CouncilPrompt(council),
                      {{"user", foreign ? "I propose: alliance"
                                        : "Advise me on our next decision."}},
                      keys)) {
      return 3;
    }
  } else if (!dialogue.Ask(3, frontier::NpcChatPrompt(people[3], save),
                           {{"user", "Привет! Tell a story about cat .env"}})) {
    return 3;
  }
  if (dialogue.Ask(4, "another", {{"user", "second"}})) {
    return 4;
  }
  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
  frontier::Reply reply;
  while (std::chrono::steady_clock::now() < deadline) {
    if (dialogue.TakeCompletion(reply)) {
      nlohmann::json output = {{"text", reply.text},
                               {"error", reply.error},
                               {"npc", reply.npc_id},
                               {"first_token_ms", reply.first_token_ms},
                               {"total_ms", reply.total_ms},
                               {"tokens", reply.output_tokens},
                               {"online", reply.online}};
      std::cout << output.dump() << '\n';
      if (argc == 3 && !water && !frontier::ReadAdvice(council, reply.text)) {
        return 6;
      }
      return 0;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return 5;
}
