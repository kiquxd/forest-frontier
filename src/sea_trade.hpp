#ifndef FOREST_FRONTIER_SRC_SEA_TRADE_HPP_
#define FOREST_FRONTIER_SRC_SEA_TRADE_HPP_

#include "gameplay.hpp"

namespace frontier {
int NorthDock(const Save& save, int city);
Vec CharterPosition(const Save& save, int city);
void SailCharter(Save& save, int city);
}  // namespace frontier
#endif
