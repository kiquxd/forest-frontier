#ifndef FOREST_FRONTIER_SRC_WORLD_HPP_
#define FOREST_FRONTIER_SRC_WORLD_HPP_

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "content.hpp"
#include "exchange_state.hpp"

namespace frontier {
struct Vec {
  float x{};
  float y{};
};
Vec operator+(Vec a, Vec b);
Vec operator-(Vec a, Vec b);
Vec operator*(Vec a, float b);
float Length(Vec a);
Vec Normalized(Vec a);
Vec Project(Vec a);
Vec Unproject(Vec a);
constexpr float kTileSize = 48.f;
constexpr int kChunkTiles = 16;
constexpr float kChunkSize = kTileSize * kChunkTiles;
struct Coord {
  int x{};
  int y{};
  bool operator==(const Coord&) const = default;
};
struct CoordHash {
  size_t operator()(Coord coord) const;
};
Coord ChunkAt(Vec position);
uint64_t Hash(uint64_t n);
uint64_t ObjectId(int x, int y, uint64_t seed);
enum class ResourceKind {
  kTree,
  kStone,
  kBerry,
  kReed,
  kFish,
  kOre,
  kCrystal,
  kPearl,
  kSalvage,
  kCopperOutcrop,
  kCrystalOutcrop
};
enum class Terrain { kForest, kSand, kShallow, kDeep };
// Climate is independent of collision and object IDs in existing worlds.
enum class Biome {
  kWoodland,
  kMeadow,
  kSteppe,
  kMarsh,
  kHighlands,
  kTundra,
  kCoast,
  kOcean
};
// The inner northern sea is polar. Outer islands have individual climates.
inline constexpr float kPolarLatitude = -3800;
inline constexpr float kInitialTownRadius = 350;
inline constexpr float kWorkDangerRadius = 240;
Biome BiomeAt(Vec position, uint64_t seed);
float ElevationAt(Vec position, uint64_t seed);
const char* BiomeName(Biome biome);
Terrain TerrainAt(Vec position, uint64_t seed);
const char* TerrainName(Terrain terrain);
struct Resource {
  uint64_t id;
  Vec pos;
  ResourceKind kind;
  int variant;
};
// Deterministic forest tiles shared by generation and the distant atlas.
std::optional<Resource> ForestResource(Vec center, uint64_t id, Biome zone,
                                       uint64_t seed);
struct Animal {
  Vec pos;
  Vec home;
  float phase;
  Vec previous;
  float walk{};
};
struct Enemy {
  uint64_t id;
  Vec pos;
  Vec home;
  Vec previous;
  int hp{60};
  float cooldown{};
  float flash{};
  float walk{};
  float windup{};
  Vec attack_target{};
  int kind{};
  int city{-1};
  int target_npc{-1};
};
struct Tile {
  uint8_t variant;
  bool path;
  Terrain terrain{Terrain::kForest};
  Biome biome{Biome::kWoodland};
};
struct Chunk {
  Coord coord;
  std::vector<Tile> tiles;
  std::vector<Resource> resources;
  std::vector<Animal> animals;
  std::vector<Enemy> enemies;
  std::vector<Resource> underwater;
  double generation_ms{};
};
struct Settlement {
  std::string name;
  Vec pos;
  int type{};
  int rarity{};
  int attitude{20};
};
struct Npc {
  int id{};
  int settlement{};
  std::string name;
  std::string role;
  std::string personality;
  Vec pos;
  Vec home;
  float phase{};
  Vec previous;
  float walk{};
  int type{};
  int rarity{};
  bool ruler{};
  int origin_city{-1};
};
struct Building {
  Vec pos;
  int variant;
  bool hall{};
  std::string facility{};
  bool warehouse{};
};
const std::vector<Settlement>& Settlements();
std::vector<Settlement> GenerateSettlements(uint64_t seed);
std::vector<Npc> MakeNpcs(const std::vector<Settlement>& locations,
                          uint64_t seed);
void ConfigureWorld(uint64_t seed);
bool PathAt(Vec position);
std::vector<Npc> MakeNpcs();
std::vector<Building> MakeBuildings();
Chunk GenerateChunk(Coord coord, uint64_t seed);
struct Inventory {
  int wood{};
  int stone{};
  int berries{};
  int reeds{};
  int fish{};
  int leather{};
  int potions{};
  int campfires{};
  bool axe{};
  bool pickaxe{};
  bool sword{};
  bool rod{};
  bool boat{};
  bool armor{};
  std::array<int, kGoodTypes - 6> rare{};
  bool ship{};
  bool submarine{};
  bool sonar{};
  bool oxygen{};
  int ammo{};
  int repairs{};
  std::unordered_set<std::string> weapons{};
  std::string weapon_id{};
};
enum class Treaty { kPeace, kWar, kTruce, kAlliance, kUnion };
struct Relations {
  int opinion{20};
  Treaty treaty{Treaty::kPeace};
  bool discovered{};
};
struct Wall {
  int city;
  Vec a;
  Vec b;
  int hp{200};
  bool gate{};
  bool open{};
};
inline bool WallSolid(const Wall& wall) {
  return wall.hp > 0 && !(wall.gate && wall.open);
}
constexpr float kMapCellSize = 96;
Coord MapCell(Vec position);
bool ExploredAt(const std::unordered_set<Coord, CoordHash>& cells,
                Vec position);
struct QuestProgress {
  std::string id;
  bool completed{};
  int baseline{};
};
struct Citizen {
  int npc{};
  int city{};
  std::string job = "idle";
  std::string weapon;
  std::string outfit;
  bool trained{};
  int health{100};
  std::string state = "active";
  int captor{-1};
  int ransom{};
  Vec position{};
  Inventory cargo{};
  std::string background = "traveler";
  std::unordered_map<std::string, int> weapons{};
  std::unordered_map<std::string, int> clothes{};
  std::unordered_set<std::string> vessels{};
  bool underwater{};
  float air{100};
  double sonar_ready{};
  int hull{100};
  int vehicle{};
  int work_priority{1};  // Low 0, normal 1, high 2; equal-deadline work only.
  struct Order {
    std::string kind = "idle";
    int good{};
    std::string phase = "seek";
    std::string status = "Idle";
    uint64_t target{};
    bool planted{};
    Vec destination{};
    float progress{};
    // Routes are a disposable cache; rebuild against current geometry on load.
    std::vector<Vec> route;
    // Explicit player waypoints persist; route above is only the local cache.
    std::vector<Vec> waypoints;
    size_t waypoint{};
    bool exact{};
    Vec site{};
    float retry{};
    double next_update{-1};
  } order{};
  // Qualifications travel with the person, not the town or selected view.
  std::unordered_map<std::string, int> practice{};
  // Cosmetic only. Empty selects this person's everyday clothes.
  std::string skin{};
  uint64_t workplace{};
  std::string studying{};
  int lessons{};
  int teacher{-1};
  int navigation_mentor{-1};
  int explorer_parent{-1};
  int discoveries{};
  int commander{-1};
  int renown{};
  int reputation{};
  int origin{-1};
};
struct ResidentKit {
  std::string name;
  std::string outfit;
  std::vector<std::string> tools;
  std::string weapon{};
  std::unordered_map<std::string, int> quantities{};
  bool operator==(const ResidentKit&) const = default;
};
struct ChatExchange {
  std::string user;
  std::string assistant;
};
struct HistoryEntry {
  std::string kind;
  std::string description;
  int64_t timestamp{};
  int city{-1};
  int64_t turn{};
  int state{-1};
  int other_state{-1};
  int person{-1};
  uint64_t id{};
  uint64_t cause{};
  int amount{};
  int other_city{-1};
};
enum class CivicPlan {
  kReview,
  kHold,
  kBalanced,
  kFood,
  kTimber,
  kReeds,
  kIndustry
};
enum class Authority { kLabor, kSales, kWorkshop, kSupply, kBuilding, kCount };
struct CivicOrder {
  std::string recipe;
  uint64_t facility{};
  int artisan{-1};
  int supplier{-1};
  int good{-1};
  int quantity{};
  int price{};
  std::string building;
  float x{};
  float y{};
  bool operator==(const CivicOrder&) const = default;
};
struct Directives {
  std::array<int, kGoodTypes> targets{};
  std::array<int64_t, static_cast<int>(Authority::kCount)> until{};
  int product_target{2};
  bool purchases{true};
  bool building_allowed{};
  bool expand_housing{};
  std::string building;
  float x{};
  float y{};
  int rest{-1};
  std::string recipe;
};
struct Officer {
  int npc{-1};
  int64_t since{};
  bool vacant{};
};
enum class Hazard { kNone, kCropFailure, kFlood, kGale, kBreakdown };
struct DayConditions {
  Hazard hazard{Hazard::kNone};
  bool hit{};
};
struct TownQuote {
  int64_t turn{};
  int available{};
  int workers{};
  int wood{};
  int berries{};
  int reeds{};
  int fish{};
  int morale{};
  int overhead{};
  int export_good{-1};
  int proceeds{};
  bool build_sawmill{};
  CivicOrder order;
  std::vector<int> crew;
  std::array<int, kGoodTypes> opening{};
  std::array<int, kGoodTypes> projected{};
  int harvest{};
  int material{-1};
  int repairs{};
  bool operator==(const TownQuote&) const = default;
};
struct Cabinet {
  DayConditions day;
  int maintenance{};
  int paid{};
  Directives rules;
  std::array<Officer, 2> advisers{};
  std::string report;
  std::string objective;
  int64_t horizon{};
  int supplier{-1};
  bool vacant{};
  CivicPlan plan{CivicPlan::kReview};
  CivicPlan preference{CivicPlan::kBalanced};
  int spending_limit{20};
  bool allow_exports{true};
  bool allow_mill{true};
  int protected_good{-1};
  TownQuote approved_terms;
  int workforce{};
  int governor{-1};
  int64_t appointed{};
  int allowance{};
  int reserve{3};
  int fulfilled{};
  int broken{};
  int64_t next_contact{};
  int64_t treaty_until{};
  uint64_t last_event{};
  int memorial{-1};
  bool sawmill{};
  bool greenhouse{};
  int64_t mandate_until{};
  int64_t review_turn{};
  int forecast{};
};
struct Dispatch {
  uint64_t id{};
  int city{};
  std::string kind;
  uint64_t task{};
  int64_t expires{};
  int quantity{};
  int price{};
  int rounds{};
  uint64_t event{};
};
struct MapNote {
  Vec position;
  bool underwater{};
  std::string title;
  std::string text;
};
struct KnownDeposit {
  Vec position;
  int good;
  bool underwater;
};
struct Facility {
  int city;
  std::string kind;
  Vec position;
  uint64_t id{};
  bool placed{};
  bool mothballed{};
  int64_t active_turn{-1};
  int64_t shifts{};
  int64_t completed{};
  int64_t charges{};
};
struct BuildingProject {
  int city;
  std::string kind;
  Vec position;
  int remaining;
};
struct Road {
  int from;
  int to;
  std::vector<Vec> points;
};
struct Tribute {
  int city;
  int patron;
  int previous_owner;
  int amount{10};
  int buyout{300};
  double next_due{};
};
struct WorkshopJob {
  uint64_t id;
  uint64_t facility;
  int source;
  int destination;
  std::string recipe;
  double due;
  std::array<int, kGoodTypes> materials;
  int fee{};
  int artisan{-1};
};
struct Save;
void FoundBerryGarden(Save& save);
struct GrowingPlot {
  int city;
  int good;
  double due;
  bool ready{};
  // Zero ID preserves legacy abstract management plots without relocating them.
  Resource resource{};
};
struct CityTask {
  uint64_t id;
  int city;
  std::string kind;
  int good;
  int quantity;
  int price{};
  int escrow{};
  bool accepted{};
  bool completed{};
  std::string reward;
  int baseline{};
  double expires{};
  std::string product{};  // Nonempty for counted equipment commissions.
  uint64_t commitment{};
};
struct Shipment {
  uint64_t id;
  int from;
  int to;
  int good;
  int quantity;
  double due;
};
struct FreightWaypoint {
  Vec position;
  // Segment ending here follows this built road, or a local town connector.
  int road{-1};
  int city{-1};
};
struct FreightCart {
  uint64_t id{};
  int city{};
  Vec position{};
  Vec previous{};
  Vec facing{1, 0};
  int from{};
  int to{};
  int good{};
  int quantity{};
  bool returning{};
  std::string status = "Ready";
  std::vector<FreightWaypoint> route;
  size_t waypoint{};
  // Current local connector cache is rebuilt after loading.
  std::vector<Vec> local_route;
  float retry{};
  double next_update{-1};
  std::string
      product{};  // Empty means resource cargo; otherwise warehouse product.
  bool charter{};
  int payment{};
  int passenger{-1};
};
struct Traveler {
  int npc;
  std::string name;
  int city;
  bool accepted{};
  bool declined{};
};
// Survey hulls are distinct products, never a refit on a merchant ship.
constexpr int kFirstSurveyHull = 10;
constexpr int kLastHull = 15;
constexpr bool SurveyHull(int model) {
  return model >= kFirstSurveyHull && model <= kLastHull;
}
struct DockedHull {
  int model{};
  uint64_t ship_id{};
  int hull{};
  int64_t launched{};
  int voyages{};
  bool merchant{};
};
struct MerchantLine {
  int good{};
  int amount{};
  int back_good{};
  int back_amount{};
  int trips{};
};
struct PortWorks {
  int level{};
  bool upgrading{};
  bool exchanging{};
  DockedHull reserve;
  DockedHull inner;
  int annexes{};
  int building{-1};
  bool rotating{};
  int repairer{-1};
  int repair_turns{};
  std::vector<Vec> charts;
  // One bonded lot, either in the shed or on the port cart.
  int good{};
  int stored{};
  int load{};
  int worker{-1};
  Vec home{}, cart{};
  std::string trip;
  bool from_store{};
  bool to_store{};
};
struct SeaContract {
  int client{-1};
  int owner{-1};
  int berth{};
  int pickup{};
  int quantity{};
  int escrow{};
  int preparation{};
  int fee{};
  int goods{};
  int advance_percent{20};
  bool departed{};
};
struct FreightLot {
  int good{};
  int quantity{};
  int price{};
  int fee{};
  int transit_turns{};
  bool operator==(const FreightLot&) const = default;
};
struct FreightNotice {
  int source{-1};
  int buyer{-1};
  int source_owner{};
  int buyer_owner{};
  FreightLot outward, back;
  int64_t expires{};
  bool operator==(const FreightNotice&) const = default;
};
struct FreightJob {
  FreightNotice terms;
  int pickup{};
  int rounds{};
  int64_t due{};
  bool returning{};
  int escrow{};
  int advance_percent{20};
  bool departed{};
};
enum class Mission {
  kChart,
  kProspect,
  kNature,
  kContact,
  kRescue,
  kFish,
  kTrade,
  kColony,
  kCircumnavigate,
  kAccord,
  kEvacuate,
  kManual,
  kAscent,
  kCount
};
struct Logbook {
  Mission mission{};
  int64_t departure{};
  int storms{};
  int observations{};
  unsigned sightings{};
  int treaty_turns{};
  int distress{};
  uint64_t rescue{};
  int raft_turns{};  // Only on a wreck, while its captain awaits pickup.
  int survivor{-1};  // Passenger on the rescue vessel, never a new resident.
  int catch_count{};
  int iron{};
  int lot{-1};
  int quantity{};
  std::vector<Vec> track;
  int settler{-1};
  Vec settler_home{};
  int pickup{-1};
  bool kit{};
  int supply_trips{};
  int field_food{};
  int field_turns{};
  int acclimatization{};
  bool summit_reached{};
  Vec ridge_target{};
  std::array<int, 2> companions{-1, -1};
  bool Carries(int id) const {
    return id >= 0 &&
           (settler == id || companions[0] == id || companions[1] == id);
  }
};
// A northern resident's stable identity is (coast, role). These are not
// mainland visitors. Moving or losing a hull never replaces its crew.
enum class CoastRole {
  kPilot,
  kShipwright,
  kArtisan,
  kFactor,
  kRuler,
  kSecondPilot,
  kFisher,
  kForester,
  kCount
};
enum class Posting { kQuay, kShip, kPost, kLost };
struct CoastResident {
  int level{};
  Posting posting{Posting::kQuay};
  int lessons{};
  int shifts{};
  int64_t lost_turn{};
};
struct CoastalShip {
  int64_t sail_turn{-1};
  float allowance{};
  float sailed{};
  int64_t arrived{-1};
  int construction{};
  int hull{};
  int destination{-1};
  int cargo{};
  int rations{};
  int leg{};
  int deliveries{};
  bool exchanged{};
  bool returning{};
  bool lost{};
  bool founding{};
  Vec position{};
  std::vector<Vec> course;
};
struct CoastalFleet : CoastalShip {
  int timber{40};
  int reeds{18};
  int provisions{90};
  int imports{};
  int factor_post{-1};
  int factor_food{};
  int factor_stores{};
  int post_level{};
  std::array<int, 3> visits{};
  std::array<int64_t, 3> pilotage{};
  CoastalShip second;
  std::array<const CoastalShip*, 2> Ships() const {
    return {this, &second};
  }
};
struct Coast {
  std::array<CoastResident, static_cast<size_t>(CoastRole::kCount)> residents{
      {{}, {2}, {3}, {1}, {2}, {}, {1}, {1}}};
  CoastResident& Person(CoastRole role) {
    return residents.at(static_cast<size_t>(role));
  }
  const CoastResident& Person(CoastRole role) const {
    return residents.at(static_cast<size_t>(role));
  }
  std::array<std::string, 6> names;
  bool contact{};
  bool surveyed{};
  bool catalogued{};
  bool manual{};
  int manuscripts{};
  Vec summit{};
  int first_climber{-1};
  int64_t summit_turn{};
  int ascents{};
  int trust{};
  int64_t treaty_until{};
  int iron{};
  std::array<int, 3> market{6, 4, 2};
  std::vector<int> settlers;
  int food{};
  int morale{70};
  int stage{};
  int building{};
  int exports{};
  CoastalFleet fleet;
};
inline constexpr int kOceanPods = 32;
struct MarinePod {
  int animals{3};
  int condition{};
};
struct ImportHouse {
  std::array<int, 9> stock{};
  std::array<int, 9> sales{};
};
struct VoyageReport {
  std::string ship, crew, result;
  int64_t turn{};
  std::vector<Vec> track;
  std::vector<int> chart;
};
struct Port {
  int city{};
  Vec dock{};
  int construction{};
  int builder{-1};
  int model{};
  uint64_t ship_id{};
  int hull{};
  int64_t launched{};
  int voyages{};
  int captain{-1};
  int sailor{-1};
  Vec captain_home{}, sailor_home{};
  Vec position{};
  int destination{-1};
  int good{};
  int cargo{};
  int rations{};
  std::string phase = "berth";
  std::vector<Vec> course;
  int leg{};
  Vec consignment{};
  bool storm{};
  PortWorks works;
  SeaContract contract;
  bool merchant{};
  bool fitting{};
  MerchantLine line;
  FreightJob freight;
  int64_t sail_turn{-1};
  float allowance{};
  float sailed{};
  bool stopped{};
  bool ReturningGroup() const {
    return log.mission == Mission::kEvacuate && log.settler >= 0;
  }
  bool IsSurvey() const {
    return SurveyHull(model);
  }
  std::vector<int> stations;
  int spares{};
  int water_turns{};
  int specialist{-1};
  Vec specialist_home{};
  int soundings{};
  Logbook log;
};
// Calendar time is independent of the substeps used to resume a turn.
inline constexpr int kTurnsPerYear = 20;
inline constexpr int kDaysPerYear = 360;
inline constexpr int kDaysPerTurn = kDaysPerYear / kTurnsPerYear;
inline constexpr std::array kSeasons{"Spring", "Summer", "Autumn", "Winter"};
constexpr int SeasonIndex(int64_t turn) {
  return int(turn % kTurnsPerYear) * 4 / kTurnsPerYear;
}
constexpr int64_t CalendarYear(int64_t turn) {
  return turn / kTurnsPerYear + 1;
}
constexpr int CalendarDay(int64_t turn) {
  return int(turn % kTurnsPerYear) * kDaysPerTurn + 1;
}
struct PlanetSize {
  int turns;
  float half_circumference;
  int expedition_pace;
};
inline constexpr int kDefaultPlanet = 1;
inline constexpr std::array<PlanetSize, 6> kPlanets{{{1000, 27000, 10},
                                                     {10000, 32000, 8},
                                                     {20000, 36000, 7},
                                                     {50000, 41000, 6},
                                                     {100000, 46000, 5},
                                                     {250000, 52000, 4}}};
enum class Disclosure { kSecret, kHeadline, kLicensed, kOpen };
struct Edition {
  int publisher{};
  int writer{};
  int64_t turn{};
  bool coordinates{};
};
struct Finding {
  std::string subject;
  Vec site{};
  int city{};
  int author{-1};
  int state{};
  int64_t date{};
  Disclosure access{};
  std::map<int, int> readers;
  int64_t released{-1};
  int reporter{-1};
  std::vector<std::string> log;
  int exclusive{-1};
  int64_t until{};
  uint64_t ridge{};
  std::vector<Edition> editions;
  std::map<int, int> counters;
};
struct Registry {
  std::map<std::string, Finding> entries;
  std::map<int, int> trust;
  int prestige{};
  std::map<std::string, Disclosure> policies;
  std::map<std::string, Disclosure> queue;
};
struct Mountain {
  Vec summit{};
  int height{};
  uint64_t seed{};
};
struct RidgeRecord {
  Mountain peak{};
  int surveyed{};
  std::map<int, int> surveyed_by;
  std::map<int, int> provisions;
  std::array<int, 2> pioneers{-1, -1};
  int winter{-1};
  int first{-1};
  int state{-1};
  int64_t date{-1};
  int ascents{};
  int remaining{};
  std::array<uint64_t, 2> anchors{};
  bool hoist{};
  int partner{-1};
  int partner_state{-1};
  int64_t contract_end{};
  int proceeds{};
  std::map<int, int> camps;
  std::vector<std::string> events;
};
inline constexpr int kAlpineTools = 8;
struct RopeTeam {
  int city{};
  int state{};
  Mountain peak{};
  std::vector<int> members;
  std::vector<Vec> start;
  int lane{};
  int stage{};
  int progress{};
  int food{};
  int gear{};
  int fatigue{};
  int rest{};
  int exposure{};
  int cargo{};
  int extraction{};
  int64_t departure{};
  bool returning{};
  bool sheltered{};
  bool rescued{};
  bool cache_order{};
  int used_lanes{};
  uint64_t direct_pitches{};
  std::array<int, kAlpineTools> equipment{};
  std::string status;
};
struct BaseCamp {
  Mountain peak{};
  Vec position{};
  int state{};
  int64_t founded{};
  std::vector<int> founders;
  bool coastal{};
};
struct AlpineState {
  std::map<uint64_t, BaseCamp> bases;
  std::map<uint64_t, RidgeRecord> records;
  std::vector<RopeTeam> teams;
  std::map<int, std::array<int, 12>> samples;
  std::map<int, int> kits;
  std::map<int, std::array<int, 2>> orders;
  std::map<int, std::array<int, kAlpineTools>> tools;
};
struct Save {
  AlpineState alpine;
  Registry registry;
  int planet{kDefaultPlanet};
  float Meridian() const {
    return kPlanets.at(planet).half_circumference;
  }
  std::array<Coast, 3> coasts;
  std::unordered_map<uint64_t, int> fishing_pressure;
  std::array<MarinePod, kOceanPods> pods{};
  std::map<int, ImportHouse> imports;
  std::map<uint64_t, std::string> ship_names;
  std::vector<VoyageReport> reports;
  std::array<int, 3> circuits{-1, -1, -1};
  int circumnavigator{-1};
  int64_t circumnavigation_turn{};
  std::string circumnavigation_ship;
  // West, central and east northern coast. Keep the first captain's ID
  // even after death, dismissal or loss of the returning ship.
  std::array<int, 3> discoverers{-1, -1, -1};
  std::array<Vec, 3> survey_camps{};
  std::array<Vec, 3> freshwater{};
  std::vector<Port> ports;
  std::vector<Port> wrecks;
  std::vector<FreightNotice> freight_board;
  int freight_rating{};
  int64_t next_freight_board{};
  Exchange exchange;
  bool strategy_mode{};
  int64_t turn{};
  std::vector<int> city_morale;
  bool charter_victory{};
  int completed_commissions{};
  int turn_steps{};  // Persist unfinished resolution; no offline catch-up.
  Vec player{120, 140};
  Inventory inventory;
  uint64_t seed{742019};
  std::unordered_set<uint64_t> harvested;
  std::unordered_set<uint64_t> defeated;
  int health{100};
  int coins{20};
  std::vector<Vec> campfires;
  std::vector<std::array<int, kGoodTypes>> stocks{{40, 30, 25, 20, 12, 8},
                                                  {30, 40, 35, 20, 12, 8}};
  std::vector<int> treasury{150, 150};
  std::vector<Relations> relations;
  std::unordered_set<std::string> technologies;
  std::string research_topic;
  int research_left{};
  std::unordered_set<Coord, CoordHash> explored;
  std::unordered_set<Coord, CoordHash> explored_underwater;
  std::vector<Wall> walls;
  bool submerged{};
  float oxygen{100};
  double sonar_ready{};
  int hull{100};
  int vehicle{};
  bool campaign{};
  int home_city{-1};
  std::vector<int> owners;
  std::vector<std::vector<int>> city_opinions;
  std::unordered_set<std::string> skills;
  int gathered{};
  int crafted{};
  int caught{};
  int orders{};
  bool adventure{};
  std::string character_id = "traveler";
  std::string outfit_id = "traveler";
  std::unordered_map<std::string, int> weapon_copies;
  std::unordered_map<std::string, int> outfit_copies;
  std::unordered_map<int, QuestProgress> quests;
  std::unordered_set<std::string> known_recipes;
  std::vector<Citizen> citizens;
  float work_clock{};
  int tracked_quest{-1};
  int wolf_kills{};
  std::array<bool, kGoodTypes> known_goods{};
  std::vector<HistoryEntry> history;
  std::vector<HistoryEntry> history_archive;
  std::vector<Cabinet> cabinets;
  std::vector<Dispatch> dispatches;
  std::vector<ResidentKit> custom_kits;
  std::unordered_map<int, std::vector<ChatExchange>> npc_memory;
  std::vector<MapNote> map_notes;
  std::unordered_map<uint64_t, KnownDeposit> known_deposits;
  std::unordered_set<Coord, CoordHash> visible_surface;
  std::unordered_set<Coord, CoordHash> visible_underwater;
  std::unordered_set<std::string> vessels{};
  bool urban{};
  double game_time{};
  double craft_ready_at{};
  std::vector<float> city_radii;
  std::vector<int> previous_owners;
  std::vector<Facility> facilities;
  // Completed homes and extensions keep their site; finished workshops move
  // into facilities only when their final turn has resolved.
  std::vector<BuildingProject> buildings;
  std::vector<Road> roads;
  std::vector<Tribute> tributes;
  bool nation{};
  std::string state_trait = "traveler";
  int controlled_npc{-1};
  int region_fund{};
  int64_t money_supply{};
  uint64_t next_entity{1};
  int64_t economy_cycle{-1};
  std::vector<std::unordered_map<std::string, int>> city_products;
  std::vector<int> housing;
  double production_time{};
  std::vector<WorkshopJob> production;
  // Generated local teachers stay outside the player's controllable roster
  // until their town joins. Their work, position and practice are persistent.
  std::vector<Citizen> local_artisans;
  std::vector<GrowingPlot> plots;
  std::vector<CityTask> city_tasks;
  std::vector<Shipment> shipments;
  std::vector<FreightCart> freight_carts;
  std::vector<Traveler> travelers;
};
Save LoadSave(const std::filesystem::path& path);
void WriteSave(const std::filesystem::path& path, const Save& save);

// Only CPU generation runs on this worker. GPU resources stay on the render
// thread.
class World {
 public:
  explicit World(uint64_t seed);
  ~World();
  World(const World&) = delete;
  World& operator=(const World&) = delete;
  void Request(Vec player, int radius);
  // CPU-only service terrain does not activate ambient NPCs or combat.
  static constexpr size_t kMaxWorkChunks = 512;
  void RequestWork(const std::unordered_set<Coord, CoordHash>& requested);
  bool ActiveAt(Vec position) const;
  bool WorkTerrainRequested(Coord coord) const;
  int Integrate(int budget = 3);
  size_t Pending() const;
  void Tick(float dt, const Save& save, double time);
  const Resource* Nearest(Vec position,
                          const std::unordered_set<uint64_t>& removed,
                          float reach) const;
  const Resource* Nearest(Vec position, const Save& save, float reach) const;
  void BeginConversation(int id, const Save& save);
  int talking_npc{-1};
  bool Clear(Vec position, const Save& save, float radius = 12,
             bool boat = false, bool surface = false) const;
  void ResolvePlayerContacts(Save& save);
  void SyncInfrastructure(const Save& save);
  bool SightBlocked(Vec start, Vec end, const Save& save,
                    bool surface = false) const;
  Vec Move(Vec position, Vec displacement, const Save& save, float radius = 12,
           bool boat = false, bool surface = false) const;
  bool WalkableSegment(Vec from, Vec to, const Save& save) const;
  std::vector<Vec> Path(Vec start, Vec goal, const Save& save,
                        bool land_only = false, int local_city = -1,
                        bool pedestrian = false) const;
  std::unordered_map<Coord, Chunk, CoordHash> chunks;
  std::vector<Npc> npcs;
  std::vector<Building> buildings;
  double generated_ms{};
  double max_generation_ms{};
  size_t generated_count{};

 private:
  void Run();
  void ReconcileRequests();
  uint64_t seed_;
  mutable std::mutex mutex_;
  std::condition_variable wake_;
  bool stopping_{};
  std::deque<Coord> jobs_;
  std::deque<Chunk> ready_;
  std::unordered_set<Coord, CoordHash> desired_;
  std::unordered_set<Coord, CoordHash> view_desired_;
  std::unordered_set<Coord, CoordHash> work_desired_;
  Coord view_center_{};
  bool view_initialized_{};
  std::unordered_set<Coord, CoordHash> pending_;
  std::thread worker_;
};
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_WORLD_HPP_
