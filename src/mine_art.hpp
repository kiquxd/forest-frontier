#ifndef FOREST_FRONTIER_SRC_MINE_ART_HPP_
#define FOREST_FRONTIER_SRC_MINE_ART_HPP_

#include "raylib.h"
#include "world.hpp"

namespace frontier {
Texture2D MineAtlas();
void DrawMine(Texture2D atlas, Vec point, const Save& save, int claim);
void DrawOreCart(Vec point, int good);
bool DrawMiningTool(Vec point, const Save& save, int npc);
}  // namespace frontier
#endif  // FOREST_FRONTIER_SRC_MINE_ART_HPP_
