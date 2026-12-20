#ifndef FOREST_FRONTIER_SRC_LOCALIZATION_HPP_
#define FOREST_FRONTIER_SRC_LOCALIZATION_HPP_

#include <array>
#include <string>
#include <string_view>

namespace frontier {
struct Language {
  std::string_view code;
  std::string_view name;
};
inline constexpr std::array<Language, 6> kLanguages{{{"en", "English"},
                                                     {"ru", "Русский"},
                                                     {"fr", "Français"},
                                                     {"es", "Español"},
                                                     {"it", "Italiano"},
                                                     {"pt", "Português"}}};
int LanguageIndex(std::string_view code);
std::string Translate(const std::string& source, int language);
std::string TranslateFeedback(const std::string& message, int language);
}  // namespace frontier
#endif
