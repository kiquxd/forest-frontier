#ifndef FOREST_FRONTIER_SRC_EXCHANGE_STATE_HPP_
#define FOREST_FRONTIER_SRC_EXCHANGE_STATE_HPP_

#include <array>
#include <cstdint>
#include <vector>

namespace frontier {
struct SeaCharter {
  int house{-1};
  int cargo{};
  int escrow{};
  int dock{};
  int leg{};
  int damage{};
  bool insured{};
  int64_t next{};
};
struct MineSite {
  float x{}, y{};
  int64_t serviced{-1};
  bool built{};
};
struct Deposit {
  std::array<MineSite, 3> sites{};
  std::array<float, 2> origin{};
  // The final shift includes unloading and the walk back to the workshop.
  int load{};
  bool returning{};
  int worker{-1};
  int steps{};
  int remaining{-1};
  // The original survey reveals the primary seam. The other two slots
  // represent targeted prospecting: -1 unexplored, -2 dry first bore.
  std::array<int, 3> secondary{-1, -1, -1};
  std::array<bool, 3> shaft{};
  std::array<int64_t, 3> mined{};
  int target{-1};
  int scrap{};
  uint64_t furnace{};
  std::array<int64_t, 4> recovered{};
  std::array<int64_t, 4> lost{};
  std::array<int64_t, 4> used{};
  std::array<int64_t, 4> opening{};
  std::array<int64_t, 4> last_use{};
};
struct Loan {
  int principal{};
  int rate{};
  int balance{};
  int installment{};
  int collateral{};
  int64_t due{};
  int64_t barred_until{};
  bool late{};
  bool extended{};
};
struct Statement {
  int64_t sales{};
  int64_t running{};
  int64_t investment{};
  int64_t upkeep{};
  int64_t trade{};
  int64_t financing{};
  int64_t repairs{};
  int64_t wood{};
  int64_t cash{};
  int64_t billed{};
  int64_t timber_sales{};
  int64_t kits{};
  int64_t timber_lots{};
  int64_t potential{};
};
struct TownAccounts {
  int opening{};
  int previous{};
  int change{};
  int64_t sales{};
  int64_t operations{};
  int64_t upkeep{};
  int64_t trade{};
  int64_t financing{};
  int bid{};  // Per-delivery ask, not a cash reservation.
  int reputation{};
  Loan loan{};
  Deposit deposit{};
  SeaCharter ship{};
  int maintenance_kit{-1};
  int kits_used{};
  std::array<int, 3> trust{};
  int tier{1};
  int64_t capital_sum{};
  int64_t repairs{};
  int64_t mill_wood{};
  int64_t timber_sales{};
  int64_t mill_cost{};
  int64_t timber_lots{};
  int64_t potential{};
  Statement boundary{};
  Statement latest{};
  Statement prior{};
  int import_request{-1};
};
constexpr int kKitCredit = 8;
struct SupplyAward {
  int city{-1};
  int house{};
  int price{};
  int remaining{};
  int64_t due{};
  int advance{};
  int bond{};
};
constexpr int kHouseCapital = 1200;
constexpr int kOutsideCapital = 3 * kHouseCapital;
struct TradingHouse {
  int cash{kHouseCapital};
  int delivered{};
  int missed{};
  int inventory{};
  int kits{};
  int64_t manufactured{};
  int64_t local_sales{};
  int64_t overseas_sales{};
  int64_t overseas_revenue{};
  int collections{};
  int last_lots{3};
  int64_t extra_paid{};
  int lost_orders{};
  int idle_value{};
  int partner{-1};
  int64_t priority_until{};
  int privileges{};
  int rebates{};
  int discounts{};
  int customer{-1};
  int cargo{-1};
  int shifts{};
  int64_t orders{};
};
enum class Urgency { kLow, kNormal, kHigh, kCritical, kEmergency };
struct Tender {
  int table{1};
  int floor{1};
  int bonus{};
  Urgency urgency{Urgency::kNormal};
  int idle_value{};
  int cover{};
  int supplier{-1};
  int signed_price{};
  int delivered{};
  int missed{};
};
struct Exchange {
  std::vector<TownAccounts> accounts;
  std::array<TradingHouse, 3> houses{};
  SupplyAward award;
  // The overseas population spends only wages actually paid by factories.
  int port_wages{};
  Tender tender;
};
}  // namespace frontier
#endif
