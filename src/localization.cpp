#include "localization.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace frontier {
namespace {
using Translations = std::array<std::string, kLanguages.size() - 1>;
using Catalog = std::unordered_map<std::string, Translations>;

Catalog ReadCatalog() {
  std::ifstream input(FRONTIER_ROOT "/content/interface.txt");
  if (!input) {
    throw std::runtime_error("Missing content/interface.txt");
  }
  Catalog result;
  for (std::string line; std::getline(input, line);) {
    if (line.empty() || line.starts_with('#')) {
      continue;
    }
    if (line.back() == '\r') {
      line.pop_back();
    }
    std::istringstream row(line);
    std::string source;
    std::getline(row, source, '|');
    Translations translations;
    for (auto& text : translations) {
      if (!std::getline(row, text, '|') || text.empty()) {
        throw std::runtime_error("Incomplete translations: " + source);
      }
    }
    if (!row.eof() || source.empty() ||
        !result.emplace(source, std::move(translations)).second) {
      throw std::runtime_error("Invalid or duplicate interface entry: " +
                               source);
    }
  }
  return result;
}
}  // namespace
int LanguageIndex(std::string_view code) {
  for (int i = 0; i < static_cast<int>(kLanguages.size()); ++i) {
    if (kLanguages[i].code == code) {
      return i;
    }
  }
  return 0;
}
std::string Translate(const std::string& source, int language) {
  if (language <= 0 || language >= static_cast<int>(kLanguages.size())) {
    return source;
  }
  static const Catalog catalog = ReadCatalog();
  const auto it = catalog.find(source);
  return it == catalog.end() ? source : it->second[language - 1];
}
// Saved statuses and action results remain in their original language.
// Only format known engine messages, never arbitrary names or dialogue.
std::string TranslateFeedback(const std::string& message, int language) {
  if (language <= 0 || language >= static_cast<int>(kLanguages.size())) {
    return message;
  }
  const std::string_view text(message);
  constexpr std::string_view control = "Controlling ";
  if (text.starts_with(control)) {
    return Translate("Selected resident", language) + ": " +
           message.substr(control.size());
  }
  constexpr std::string_view equipped =
      " kit equipped; profession and orders unchanged";
  if (text.ends_with(equipped)) {
    return message.substr(0, text.size() - equipped.size()) + " · " +
           Translate("Kit equipped; profession and orders unchanged", language);
  }
  for (std::string_view prefix : {"Learn the full ", "Learn the "}) {
    const std::string_view suffix =
        text.ends_with(" branch") ? " branch" : " branch first";
    if (text.starts_with(prefix) && text.ends_with(suffix)) {
      return Translate("Required skill branch", language) + ": " +
             Translate(
                 message.substr(prefix.size(),
                                text.size() - prefix.size() - suffix.size()),
                 language);
    }
  }
  constexpr std::string_view study = "Study started · ";
  constexpr std::string_view turns = " turns";
  if (text.starts_with(study) && text.ends_with(turns)) {
    return Translate("Study started", language) + " · " +
           Translate("Turns left", language) + ": " +
           message.substr(study.size(),
                          text.size() - study.size() - turns.size());
  }
  constexpr std::string_view assigned = "Assigned work to ";
  constexpr std::string_view residents = " residents";
  if (text.starts_with(assigned) && text.ends_with(residents)) {
    return Translate("Residents assigned", language) + ": " +
           message.substr(assigned.size(),
                          text.size() - assigned.size() - residents.size());
  }
  constexpr std::string_view sailing = "Sailing · ";
  if (text.starts_with(sailing)) {
    return Translate("Sail", language) + " · " +
           Translate(message.substr(sailing.size()), language);
  }
  constexpr std::string_view artisan = "Paused: needs ";
  constexpr std::string_view site = " on site";
  if (text.starts_with(artisan) && text.ends_with(site)) {
    return Translate("Required on site", language) + ": " +
           Translate(message.substr(artisan.size(),
                                    text.size() - artisan.size() - site.size()),
                     language);
  }
  if (text.starts_with("Waiting #")) {
    return Translate("Waiting", language) + message.substr(7);
  }
  // Group orders identify the first worker who cannot take the job.
  const auto separator = text.rfind(": ");
  if (separator != std::string_view::npos) {
    const auto reason = message.substr(separator + 2);
    if (reason.starts_with("Learn the full ") ||
        Translate(reason, language) != reason) {
      return message.substr(0, separator + 2) +
             TranslateFeedback(reason, language);
    }
  }
  return Translate(message, language);
}
}  // namespace frontier
