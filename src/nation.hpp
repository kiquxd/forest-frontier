#ifndef FOREST_FRONTIER_SRC_NATION_HPP_
#define FOREST_FRONTIER_SRC_NATION_HPP_

#include <array>
#include <string>
#include <vector>

#include "gameplay.hpp"
#include "json.hpp"

namespace frontier {
void InitializeNation(Save& save);
void SeedWorkshopTeachers(Save& save, const std::vector<Settlement>& locations,
                          const std::vector<Npc>& npcs, bool founding);
void StoreControlled(Save& save);
void RefreshControlled(Save& save);
void SyncNationActors(World& world, const Save& save);
Action SelectResident(Save& save, int npc);
std::string ResidentName(const Save& save, int npc);
std::vector<int> FindResidents(const Save& save, const std::string& query);
bool HasControlled(const Save& save);
int64_t MoneySupply(const Save& save);
int CityPopulation(const Save& save, int city);
constexpr int FoodDemand(int population) {
  return population;
}
int ConsumeMeals(std::array<int, kGoodTypes>& stock, int population);
struct HouseholdUse {
  std::string slot;
  int morale{};
};
int HouseholdPeriod(int population);
int HouseholdMorale(const Recipe& item);
int IssueHouseholdPiece(Save& save, int city, int population);
Action ReserveHouseholdPiece(Save& save, int city, const std::string& product,
                             bool reserve);
struct ForeignPlan {
  HouseholdUse household;
  int food_capacity{};
  int mill_wood{};
  int potential{};
  int repairs{};
  CivicOrder order;
  std::vector<int> crew;
  int harvest{};
  int material{-1};
  int workers{};
  int unfed{};
  int morale{};
  std::array<int, kGoodTypes> stock{};
  std::string priority;
  int export_good{-1};
  bool build_sawmill{};
  int available{};
  int proceeds{};
  int overhead{};
};
Action SetDirectives(Save& save, int city, const Directives& rules);
bool Delegated(const Save& save, int city);
void ApplyMandates(Save& save);
Action CommitCivicOrders(Save& save, World* world);
CivicOrder FindSupplier(const Save& save, int city, int good, int quantity,
                        int limit);
void UpdateObjective(Save& save, int city);
std::string PlanName(CivicPlan plan);
CivicPlan GovernorChoice(const Save& save, int city);
std::string GovernorStyle(const Save& save, int city);
bool RefreshTownDecisions(Save& save);
Action SetTownRestrictions(Save& save, int city, bool mill, int protected_good);
void MarkTownOrder(Save& save, int city);
int PendingTown(const Save& save);
Action DecideTown(Save& save, int city, CivicPlan plan);
Action SetTownPolicy(Save& save, int city, CivicPlan preference, int budget,
                     bool exports);
void ApproveTowns(Save& save, bool keep_orders);
int MarketPrice(const Save& save, int city, int good, bool buy);
ForeignPlan PreviewTown(const Save& save, int city, CivicPlan plan);
struct MealForecast {
  int workers{};
  int available{};
  int harvest{};
  int morale{};
  std::string advice;
  int stalled{-1};
  int relief{-1};
  bool short_staffed{};
};
MealForecast ForecastMeals(const Save& save, int city);
ForeignPlan PlanForeignEconomy(const Save& save, int city,
                               const std::vector<Npc>& natives);
void FinishForeignEconomies(Save& save);
struct LocalCraft {
  const Recipe* recipe{};
  const Recipe* intermediate{};
  const Citizen* artisan{};
  const WorkshopJob* job{};
  int stock{};
  int missing{-1};
  std::string status;
  bool ready{};
};
LocalCraft InspectLocalCraft(const Save& save, int city);
void PlanIndependentWorkshops(Save& save);
int FacilityLimit(const Save& save, int city, const std::string& kind);
bool ConnectedCities(const Save& save, int from, int to);
Action TransferGoods(Save& save, int city, int good, int amount, bool deposit);
Action ExhibitSpecialty(Save& save, int city, const std::string& product,
                        bool display);
Action TransferProduct(Save& save, int city, const std::string& product,
                       bool deposit);
struct ProductionRequirement {
  std::string icon;
  std::string label;
  std::string detail;
  bool met{};
};
struct ProductionStatus {
  uint64_t facility{};
  int artisan{-1};
  double due{};
  int fee{};
  std::vector<std::string> missing;
  std::vector<ProductionRequirement> requirements;
};
// Read-only quote shared by the catalogue and authoritative queue action.
ProductionStatus CheckProduction(const Save& save, int recipe, int source,
                                 uint64_t facility = 0);
Action QueueProduction(Save& save, int recipe, int source = -1,
                       uint64_t facility = 0);
Action CancelProduction(Save& save, uint64_t id);
int WorkshopArtisan(const Save& save, const WorkshopJob& job);
void AssignWorkshopShifts(Save& save);
struct ProductionProgress {
  double fraction{};
  double remaining{};
  double starts_in{};
  int ahead{};
  std::string state;
};
ProductionProgress GetProductionProgress(const Save& save,
                                         const WorkshopJob& job);
// Active-world runtime only, supplied from steady_clock by the application.
// This is separate from paused simulation updates and never uses offline time.
int TickProduction(Save& save, double elapsed_seconds);
Action CheckPlantResource(const Save& save, int city, int good);
Action QuoteGreenhouse(const Save& save, int city);
Action BuildGreenhouse(Save& save, int city);
bool WinterGrowth(const Save& save, int city);
Action PlantResource(Save& save, int city, int good);
Action HarvestPlot(Save& save, int index);
Action OrderRareGoods(Save& save, int from, int to, int good, int quantity);
Action ShipGoods(Save& save, int from, int to, int good, int quantity);
Action AcceptCityTask(Save& save, uint64_t id);
Action FinishCityTask(Save& save, uint64_t id);
Action CancelCityTask(Save& save, uint64_t id);
int ForecastGoods(const Save& save, int city, int good);
void RefreshCityTasks(Save& save);
Action AcceptTraveler(Save& save, int npc);
Action MoveResident(Save& save, int npc, int city);
Action BuildHousing(Save& save, int city);
Action TreatResident(Save& save, int npc);
Action ResearchHospital(Save& save);
Action EquipResidents(Save& save, const std::vector<int>& residents, int city,
                      const std::string& weapon, const std::string& outfit);
Action AssignNationCitizen(Save& save, int npc, const std::string& job,
                           const std::string& weapon,
                           const std::string& outfit);
void TickNation(Save& save, float dt);
void ReadNation(const nlohmann::json& json, Save& save);
nlohmann::json WriteNation(const Save& save);
}  // namespace frontier
#endif  // FOREST_FRONTIER_SRC_NATION_HPP_
