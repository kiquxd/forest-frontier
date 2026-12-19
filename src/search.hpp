#ifndef FOREST_FRONTIER_SRC_SEARCH_HPP_
#define FOREST_FRONTIER_SRC_SEARCH_HPP_

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>

namespace frontier {
inline bool MatchesSearch(std::string text, const std::string& query) {
  auto lowercase = [](std::string value) {
    for (char& ch : value) {
      ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
  };
  text = lowercase(text);
  std::istringstream words(lowercase(query));
  for (std::string word; words >> word;) {
    if (text.find(word) == std::string::npos) {
      return false;
    }
  }
  return true;
}
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_SEARCH_HPP_
