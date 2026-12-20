#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#include "gameplay.hpp"
#include "json.hpp"
#include "localization.hpp"
#include "resident_orders.hpp"
#include "save_slots.hpp"

namespace {
void Check(bool ok, const char* message) {
  if (!ok) {
    throw std::runtime_error(message);
  }
}

}  // namespace

int main() {
  auto root =
      std::filesystem::temp_directory_path() /
      ("frontier-slots-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    auto directory = root / "saves";
    Check(frontier::ScanSaveSlots(directory).empty(),
          "Missing save directory is empty");
    auto first = frontier::CreateSaveSlot(directory, "My world", 123),
         second = frontier::CreateSaveSlot(directory, "My world", 456,
                                           "traveler", 0);
    Check(first != second && std::filesystem::exists(first) &&
              std::filesystem::exists(second),
          "Named worlds never overwrite existing slots");
    auto save = frontier::LoadSave(first);
    Check(save.planet == frontier::kDefaultPlanet &&
              frontier::LoadSave(second).Meridian() == 27000,
          "Planet size must belong to the save slot");
    frontier::ConfigureWorld(save.seed);
    save.skills.insert("gathering");
    save.inventory.wood = 17;
    save.explored.insert(frontier::MapCell(save.player));
    int foreign =
        (save.home_city + 1) % static_cast<int>(save.relations.size());
    save.relations[foreign].discovered = true;
    frontier::WriteSave(first, save);
    {
      std::ofstream out(directory / "broken.json");
      out << "not json";
    }
    {
      std::ofstream out(directory / "ignored.json.tmp");
      out << "temporary";
    }
    std::filesystem::create_symlink(first, directory / "linked.json");
    auto slots = frontier::ScanSaveSlots(directory);
    Check(slots.size() == 3,
          "Only direct JSON slots are listed; temporary files and symlinks "
          "ignored");
    bool summary = false, invalid = false;
    for (auto& slot : slots) {
      if (slot.path == first) {
        summary = slot.save && slot.discovered == 2 && slot.owned == 1 &&
                  slot.save->inventory.wood == 17 &&
                  slot.save->skills.contains("gathering") &&
                  !slot.save->explored.empty() &&
                  slot.towns.size() == slot.save->relations.size();
      }
      if (slot.path.filename() == "broken.json") {
        invalid = !slot.save && !slot.error.empty();
      }
    }
    Check(summary && invalid,
          "Summary preserves explored towns, inventory, skills and map; "
          "corrupt saves do not break browser");
    frontier::Settings settings;
    settings.fps = 144;
    settings.zoom = 1.35f;
    settings.high_contrast = true;
    settings.economy_hints = false;
    settings.port = 8090;
    settings.language = "fr";
    settings.last_save = first.string();
    frontier::WriteSettings(root / "settings.json", settings);
    auto loaded = frontier::LoadSettings(root / "settings.json");
    Check(loaded.fps == 144 && loaded.zoom == 1.35f && loaded.high_contrast &&
              !loaded.economy_hints && loaded.port == 8090 &&
              loaded.last_save == first.string() && loaded.language == "fr",
          "Settings and last played slot persist");
    settings.language = "unknown";
    frontier::WriteSettings(root / "settings.json", settings);
    loaded = frontier::LoadSettings(root / "settings.json");
    Check(loaded.language == "en" && loaded.port == 8090,
          "Unknown locale keeps other preferences");
    for (int i = 1; i < static_cast<int>(frontier::kLanguages.size()); ++i) {
      Check(frontier::LanguageIndex(frontier::kLanguages[i].code) == i &&
                frontier::Translate("Settings", i) != "Settings" &&
                frontier::Translate("unlisted", i) == "unlisted",
            "Localized labels and English fallback");
      for (const auto& work : frontier::WorkOrders()) {
        frontier::Citizen resident;
        resident.order.kind = work.kind;
        resident.order.good = work.good;
        resident.order.status = frontier::kNoReachableResource;
        const auto label = frontier::ResidentOrderLabel(resident, i);
        Check(frontier::Translate(work.name, i) != work.name &&
                  label.starts_with(frontier::Translate(work.name, i)) &&
                  label.find(frontier::kNoReachableResource) ==
                      std::string::npos &&
                  resident.order.status == frontier::kNoReachableResource,
              "Work commands and their live statuses need localized labels");
      }
      const auto missing = frontier::TranslateFeedback(
          "Silas: Learn the full Gathering branch first", i);
      Check(frontier::TranslateFeedback("Controlling Stone", i)
                    .ends_with(": Stone") &&
                frontier::TranslateFeedback("Assigned work to 12 residents", i)
                    .ends_with(": 12") &&
                missing.starts_with("Silas: ") &&
                missing.find(frontier::Translate("Gathering", i)) !=
                    std::string::npos &&
                missing.find("branch first") == std::string::npos &&
                frontier::TranslateFeedback("Study started · 2 turns", i)
                    .ends_with(": 2"),
            "Dynamic order feedback preserves names, skills and lesson counts");
      std::ifstream manual(FRONTIER_ROOT "/content/manual.md");
      Check(manual.good(), "Readable field manual");
      for (std::string line; std::getline(manual, line);) {
        if (line.starts_with("### ")) {
          auto guide = frontier::Translate("Guide: " + line.substr(4), i);
          Check(guide.find('~') != std::string::npos,
                "Every chapter needs both guide pages");
        }
      }
    }
    {
      std::ofstream out(root / "settings.json");
      out << "{\"port\":0}";
    }
    Check(frontier::LoadSettings(root / "settings.json").port == 8080,
          "Invalid settings recover to safe defaults");
    auto outside = frontier::CreateSaveSlot(root / "outside", "Keep me", 789);
    bool rejected = false;
    try {
      frontier::DeleteSaveSlot(directory, outside);
    } catch (const std::exception&) {
      rejected = true;
    }
    Check(rejected && std::filesystem::exists(outside),
          "Deletion cannot target a file outside the slot directory");
    frontier::DeleteSaveSlot(directory, first);
    Check(!std::filesystem::exists(first) &&
              frontier::ScanSaveSlots(directory).size() == 2,
          "Deleted world disappears from browser");
    auto trash = std::filesystem::directory_iterator(directory / ".trash");
    Check(trash != std::filesystem::directory_iterator{} &&
              frontier::LoadSave(trash->path()).inventory.wood == 17,
          "Deleted world remains recoverable with progress intact");
    // Content shown to the model and player is now English, while IDs stay
    // unchanged.
    auto ascii = [](const std::string& s) {
      for (unsigned char c : s) {
        if (c >= 128) {
          return false;
        }
      }
      return true;
    };
    for (auto& npc : frontier::GetContent().npcs) {
      Check(ascii(npc.role) && ascii(npc.personality), "English NPC context");
      for (auto& name : npc.names) {
        Check(ascii(name), "English NPC names");
      }
    }
    for (auto& recipe : frontier::Recipes()) {
      Check(ascii(recipe.name) && ascii(recipe.effect), "English recipe text");
    }
    for (auto& town : frontier::GetContent().towns) {
      Check(ascii(town.name), "English settlement types");
    }
    std::filesystem::remove_all(root);
    std::cout << "slot browser, summary, settings, deletion recovery and "
                 "English content passed\n";
  } catch (const std::exception& e) {
    std::filesystem::remove_all(root);
    std::cerr << e.what() << '\n';
    return 1;
  }
}
