#ifndef FOREST_FRONTIER_SRC_FREIGHT_HPP_
#define FOREST_FRONTIER_SRC_FREIGHT_HPP_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "gameplay.hpp"

namespace frontier {
inline constexpr int kFreightCapacity = 40;
inline constexpr size_t kMaxFreightWaypoints = 4096;
Vec FreightDepot(int city);
bool FreightCityAccess(const Save& save, int city);
bool MerchantRouteOpen(const Save& save, int from, int to);
struct MarketLot {
  int from{-1};
  int to{-1};
  int good{};
  std::string product;
  int quantity{};
  int payment{};
  int freight{};
  int need{};
  int inbound{};
  int margin{};
  bool operator==(const MarketLot&) const = default;
};
std::vector<MarketLot> RoadMarket(const Save& save, int from, int to);
Action TradeLot(Save& save, const MarketLot& lot);
void MatchRoadMarket(Save& save);
int MigrationCandidate(const Save& save, int city);
Action SponsorMigration(Save& save, int city, int npc);
void ReceiveMigrants(Save& save);
std::vector<FreightWaypoint> PlanRoadFreight(const Save& save, int from,
                                             int to);
bool FreightSegmentValid(const Save& save, Vec start,
                         const FreightWaypoint& end,
                         bool geometry_only = false);
Action BuildFreightCart(Save& save, int city);
int SpecialtyPrice(const Save& save, int market, const std::string& product,
                   bool buy);
Action TradeSpecialty(Save& save, int home, int market,
                      const std::string& product, bool buy);
Action HireMerchant(Save& save, int from, int to, int good, int quantity,
                    int payment);
Action DispatchFreight(Save& save, int from, int to, int good, int quantity);
bool IsFreightProduct(const std::string& product);
Action DispatchProduct(Save& save, int from, int to, const std::string& product,
                       int quantity);
Action ReturnFreight(Save& save, uint64_t id);
void TickFreightCart(World& world, Save& save, FreightCart& cart, float dt);
void TickFreight(World& world, Save& save, float dt);
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_FREIGHT_HPP_
