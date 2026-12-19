#ifndef FOREST_FRONTIER_SRC_TERRAIN_ART_HPP_
#define FOREST_FRONTIER_SRC_TERRAIN_ART_HPP_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "raylib.h"
#include "world.hpp"

namespace frontier {
Color SurfaceColor(Terrain terrain, Biome biome);
inline constexpr int kHouseStyles = 12;
inline constexpr int kTownHall = kHouseStyles;
enum class Workshop {
  kBench,
  kForge,
  kTailor,
  kSchool,
  kShipyard,
  kAlchemy,
  kInfirmary,
  kHospital,
  kCount
};
inline constexpr int kFirstWorkshop = kTownHall + 1;
inline constexpr int kBuildingSet =
    kFirstWorkshop + static_cast<int>(Workshop::kCount);
int BuildingStyle(const Building& building, uint64_t key);
int ChimneyHeight(int style);
void PaintBuilding(Image& atlas, int x, int y, int style, bool snow);
void PaintUnderstory(Image& atlas, int x, int y, Biome biome, int variant);
void PaintTree(Image& atlas, int x, int y, Biome biome, int variant);

// Only visible tiles contribute to this temporary mesh. Shared corners blend
// colors across chunk boundaries, without querying unexplored neighbors.
class GroundMesh {
 public:
  GroundMesh();
  ~GroundMesh();
  GroundMesh(const GroundMesh&) = delete;
  GroundMesh& operator=(const GroundMesh&) = delete;
  void Begin(const Camera2D& camera);
  void Add(int x, int y, Color color, bool water = false, bool explored = true);
  void Draw() const;
  void DrawSurf(double time) const;

 private:
  struct Corner {
    int red{}, green{}, blue{}, count{};
    unsigned water{};
    bool hidden{};
  };
  Vec Position(size_t index) const;
  Texture2D texture_{};
  Coord origin_{};
  int stride_{};
  std::vector<Corner> corners_;
  struct TileFace {
    size_t start;
    Color color;
  };
  std::vector<TileFace> tiles_;
  std::vector<size_t> shore_;
};
}  // namespace frontier
#endif  // FOREST_FRONTIER_SRC_TERRAIN_ART_HPP_
