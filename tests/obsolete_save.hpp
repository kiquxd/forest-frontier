#ifndef FOREST_FRONTIER_TESTS_OBSOLETE_SAVE_HPP_
#define FOREST_FRONTIER_TESTS_OBSOLETE_SAVE_HPP_

#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

#include "world.hpp"

namespace frontier::testing {
inline void ExpectObsoleteSaveRejected(const std::filesystem::path& path) {
  std::ifstream input(path);
  const std::string before{std::istreambuf_iterator<char>(input), {}};
  bool rejected = false;
  try {
    (void)LoadSave(path);
  } catch (const std::runtime_error& error) {
    rejected = std::string(error.what()).find("Obsolete world format") !=
               std::string::npos;
  }
  std::ifstream after_input(path);
  const std::string after{std::istreambuf_iterator<char>(after_input), {}};
  if (!rejected || before != after) {
    throw std::runtime_error(
        "Obsolete save must be rejected without modification");
  }
}
}  // namespace frontier::testing
#endif  // FOREST_FRONTIER_TESTS_OBSOLETE_SAVE_HPP_
