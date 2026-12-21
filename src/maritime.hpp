#ifndef FOREST_FRONTIER_SRC_MARITIME_HPP_
#define FOREST_FRONTIER_SRC_MARITIME_HPP_

#include <vector>

#include "gameplay.hpp"
#include "world.hpp"

namespace frontier {
// Advance toward one immutable course point, spending the available distance
// on travel, passing or waiting. Return true only on physical arrival.
bool NavigateTraffic(const Save& save, CoastalShip& ship, Vec goal,
                     float& budget);
std::vector<Vec> GuestBerths(const Save& save, const Port& pier);
std::string SurveySpecialty(int model);
const Port* RescueTarget(const Save& save);
struct CarrierOffer {
  int carrier{-1};
  int client{-1};
  int berth{};
  int destination{-1};
  int good{};
  int quantity{};
  int fee{};
  int advance_percent{20};
};
struct CarrierQuote {
  int minimum{};
  int goods{};
  std::string refusal;
};
CarrierQuote QuoteCarrier(const Save& save, const CarrierOffer& offer);
Action HireCarrier(Save& save, const CarrierOffer& offer);
bool PierBooked(const Save& save, const Port& pier);
Action AnswerFreight(Save& save, int city, int berth,
                     const FreightNotice& notice, int premium, int rounds,
                     bool backhaul, int advance_percent = 20,
                     int extra_turns = 0);
int FreightAdvance(int fee, int percent);
int MaxAdvance(const Save& save);
inline constexpr int kMaxBerths = 3;
inline constexpr int kDryDock = 4;
enum Annex {
  kRepairShop,
  kLighthouse,
  kInnerHarbor,
  kChartRoom,
  kSupplyDepot,
  kGreatYard,
  kPortAuthority,
  kAnnexCount
};
bool HasAnnex(const Port& port, Annex annex);
Action BuildAnnex(Save& save, int city, int berth, Annex annex);
Action RepairReserve(Save& save, int city, int berth);
Action RotateReserve(Save& save, int city, int berth);
Action RecallFleet(Save& save, int city, int berth);
struct PierPlan {
  const char* name;
  int wood, stone, iron, turns;
};
PierPlan NextPierPlan(const Port& port);
PierPlan AnnexPlan(Annex annex);
std::string AnnexEffect(Annex annex);
int PierCapacity(const Port& port);
Action UpgradePier(Save& save, int city, int berth);
Action ExchangeHull(Save& save, int city, int berth);
Action HaulPierGoods(Save& save, int city, int berth, int good, int amount,
                     bool to_town);
int BerthCount(const Save& save, int city);
const Port* Harbor(const Save& save, int city, int berth = 0);
bool SeaDuty(const Save& save, int npc);
bool IslandTown(int city);
bool IslandDelegation(const Save& save, int city);
Action SailHome(Save& save, int city, int berth = 0);
int HoldSize(int model);
int ShipCapacity(const Port& port);
Action FitMerchant(Save& save, int city, int berth);
Action LaunchSurvey(Save& save, int city, int berth,
                    const std::vector<Vec>& points);
Action RecallSurvey(Save& save, int city, int berth);
Action StartLine(Save& save, int city, int berth, int destination,
                 MerchantLine line);
Action StopLine(Save& save, int city, int berth);
int ChartDepth(Vec point, uint64_t seed);
int Draft(int model);
int FreightWeight(int good);
Action QuotePort(const Save& save, int city, int berth = 0);
Action BuildPort(Save& save, int city, int berth = 0);
Action FitHull(Save& save, int city, int model, int berth = 0);
// Negative destinations survey outer sectors. Zero cargo to a foreign
// island sends a delegation rather than a freight consignment.
Action DispatchShip(Save& save, int city, int target, int good, int amount,
                    int berth = 0, bool from_store = false,
                    bool to_store = false, bool respect_reserves = false);
void AdvancePorts(Save& save);
void AdvanceSailing(Save& save);
int ShipLoad(const Port& port);
void ValidatePorts(const Save& save);
std::vector<Vec> CoastalRoute(const Save& save, int source, int destination);
}  // namespace frontier
#endif
