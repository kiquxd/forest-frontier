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
}  // namespace frontier
