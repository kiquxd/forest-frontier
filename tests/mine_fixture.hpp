#ifndef FOREST_FRONTIER_TESTS_MINE_FIXTURE_HPP_
#define FOREST_FRONTIER_TESTS_MINE_FIXTURE_HPP_

#include "exchange.hpp"
#include "nation.hpp"

namespace frontier {
// Aggregate economy probes skip gameplay ticks. Run the same 0.1s movement
// against generated terrain, without loading ordinary actors or combat.
inline void RunMineTravel(World& world, Save& save) {
  auto travel = [&](Citizen& c) {
    if (!MineTravel(save, c)) {
      return;
    }
    const auto center = Settlements()[c.city].pos;
    const auto lo = ChunkAt(center - Vec{410, 410});
    const auto hi = ChunkAt(center + Vec{410, 410});
    for (int y = lo.y; y <= hi.y; ++y) {
      for (int x = lo.x; x <= hi.x; ++x) {
        Coord coord{x, y};
        if (!world.chunks.contains(coord)) {
          world.chunks.emplace(coord, GenerateChunk(coord, save.seed));
        }
      }
    }
    for (int i = 0; i < 300; ++i) {
      c.order.retry = 0;
      TickMiner(world, save, c, .1f);
      if (c.order.retry) {
        break;
      }
    }
    if (c.npc == save.controlled_npc) {
      RefreshControlled(save);
    }
  };
  for (auto& c : save.citizens) {
    travel(c);
  }
  for (auto& c : save.local_artisans) {
    travel(c);
  }
}
}  // namespace frontier
#endif  // FOREST_FRONTIER_TESTS_MINE_FIXTURE_HPP_
