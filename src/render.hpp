#ifndef FOREST_FRONTIER_SRC_RENDER_HPP_
#define FOREST_FRONTIER_SRC_RENDER_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "audio.hpp"
#include "council.hpp"
#include "gameplay.hpp"
#include "raylib.h"
#include "strategy.hpp"
#include "summary.hpp"
#include "terrain_art.hpp"
#include "world.hpp"

namespace frontier {
inline constexpr int kConstructionTab = 8;
struct MealForecast;
std::string WorkforceHint(const Save& save, const MealForecast& plan);
struct SaveSlot;
enum class Skyline { kCastle, kMill, kHarbor, kNightWatch };
struct SummaryView {
  int tab{};
  int selected_node{-1};
  float scroll{};
  float horizontal{};
  bool underwater{};
  std::string caption;
  bool editable{};
  bool keyboard{true};
  bool history{};
  int selected_city{};
  int selected_resident{-1};
  int resident_job{};
  int resident_weapon{};
  int resident_outfit{};
  int resident_page{};
  std::string requested_node;
  bool requested_assignment{};
  int requested_ransom{-1};
  std::string status;
};
struct Ui {
  int field_page{-1};
  int field_direction{};
  Mountain field_peak{};
  int field_lane{};
  int field_person{};
  int field_team{};
  int field_partner{};
  int field_sample{};
  int field_tool{};
  int field_entry{};
  int field_issue{};
  int field_base{};
  int field_camper{-1};
  bool international{};
  float field_zoom{1};
  float field_pan{};
  float field_pan_x{};
  bool field_camp{};
  bool field_follow{true};
  int field_leader{-1};
  float field_from{};
  float field_to{};
  double field_since{};
  std::vector<int> field_members;
  std::string field_status;
  std::string build_kind;
  int build_city{-1};
  int build_here_city{-1};
  Vec build_point{};
  bool build_pinned{};
  Rectangle build_panel{};
  Action build_quote{};
  CommandTarget command_target;
  std::string strategy_quote_key;
  std::unordered_map<std::string, Action> strategy_quotes;
  double strategy_explored_time{-1};
  size_t strategy_explored_chunks{};
  int strategy_explored_npc{-1};
  bool strategy_goals{};
  bool opening_guide{};
  bool guide_dismissed{};
  bool shortcut_tip_seen{};
  int goal_index{};
  Rectangle advice_bounds{};
  bool shortcuts_open{};
  bool manual_open{};
  bool book_cover{};
  int chapter{};
  int book_page{};
  bool shortcuts_used{};
  double shortcut_start{};
  bool realm_open{};
  int vessel_preview{};
  bool port_open{};
  bool ocean_open{};
  int ocean_page{};
  int ocean_region{1};
  int ocean_choice{};
  int ocean_feature{};
  int ocean_report{};
  int ocean_term{240};
  size_t evacuee_index{};
  std::string ocean_name;
  std::string ocean_status;
  bool port_works{};
  bool annex_open{};
  int annex_index{};
  int chart_index{};
  bool freight_offer{};
  bool freight_board_open{};
  int freight_index{};
  int freight_extra{};
  std::string negotiating;
  int freight_percent{20};
  int freight_extension{};
  int hire_percent{20};
  int freight_rounds{1};
  bool backhaul{true};
  bool line_open{};
  uint64_t follow_ship{};
  int survey_city{-1};
  int survey_berth{};
  std::vector<Vec> survey_points;
  int return_good{};
  int return_amount{};
  int round_trips{2};
  int carrier_city{-1};
  int carrier_target{-1};
  int carrier_good{1};
  int carrier_amount{1};
  int carrier_bid{};
  bool quay_source{};
  bool quay_target{};
  int cart_good{};
  int cart_amount{1};
  int berth_city{-1};
  int berth{};
  int sea_target{-3};
  int sea_good{};
  int sea_quantity{1};
  int realm_city{-1};
  bool roster_folded{};
  bool work_picker{};
  Rectangle roster_bounds{};
  Rectangle order_bounds{};
  Rectangle dock_bounds{};
  Rectangle work_bounds{};
  Rectangle subject_bounds{};
  Rectangle turn_bounds{};
  std::array<Rectangle, 3> header_bounds{};
  int navigation_section{-1};
  int navigation_row{};
  Rectangle report_bounds{};
  bool strategy_camera_ready{};
  Vec strategy_camera;
  Vec strategy_cursor;
  bool strategy_cursor_ready{};
  int strategy_roster_page{};
  std::string strategy_status;
  int report_city{-1};
  int last_stock_city{-1};
  std::array<int, 3> stock_change{};
  std::array<int, 3> turn_encounters{};
  std::string damage_report;
  std::array<int, 3> opening_stock{};
  std::string strategy_hint;
  int wood{};
  int stone{};
  int berries{};
  int npc{-1};
  std::vector<int> discovered_towns;
  std::string hint;
  std::string notice;
  std::string pending_notice;
  std::string input;
  std::string reply;
  bool npc_chat{true};
  int advice_npc{-1};
  std::string advice_step;
  bool chat_editing{true};
  bool chat_send{};
  bool chat_enabled{true};
  bool chat_other_busy{};
  float chat_scroll{};
  std::vector<std::pair<std::string, std::string>> chat_messages;
  bool busy{};
  bool online{};
  bool debug{true};
  bool benchmark{};
  float harvest_progress{};
  float action_bar_top{};
  double fps{};
  double p95{};
  double p99{};
  double work_ms{};
  double time{};
  size_t chunks{};
  size_t pending{};
  size_t visible{};
  size_t animals{};
  bool government{};
  bool town_hall{};
  int gov_tab{};
  std::array<Rectangle, 9> state_tabs{};
  Rectangle council_button{};
  Rectangle plan_button{};
  Rectangle finish_plan_button{};
  Rectangle housing_button{};
  int gov_city{-1};
  Council council;
  bool council_open{};
  bool council_send{};
  bool council_pending{};
  bool model_busy{};
  int gov_page{};
  int gov_amount{1};
  int gov_good{};
  int civic_good{};
  int civic_authority{};
  int civic_building{};
  uint64_t gov_facility{};
  std::string gov_status;
  std::string production_search;
  bool ready_recipes_only{};
  std::string catalogue_filter;
  std::string catalogue_selection;
  std::unordered_map<std::string, bool> catalogue_folded;
  float catalogue_scroll{};
  float recipe_scroll{};
  std::unordered_map<std::string, bool> town_topics;
  std::string reveal_town_topic;
  float town_scroll{};
  int ledger_city{-1};
  void ShowTurnPlan() {
    town_topics["Turn plan"] = true;
    town_scroll = 0;
  }
  std::string resident_search;
  bool show_professions{};
  std::string warehouse_search;
  std::string board_search;
  int board_filter{};
  std::string regional_search;
  int news_article{-1};
  std::string expanded_offer;
  std::string offer_anchor;
  Rectangle first_offer{};
  int board_sort{};
  bool board_local{true};
  std::string history_search;
  int history_scope{};
  int history_person{-1};
  size_t history_offset{};
  std::string history_key;
  std::vector<int> selected_residents;
  int compare_resident{-1};
  int group_weapon{};
  int group_outfit{};
  int group_priority{1};
  int group_product{};
  int custom_kit{};
  ResidentKit kit_draft;
  ResidentKit kit_original;
  bool kit_draft_active{};
  bool kit_name_mode{};
  int kit_edit_index{-1};
  int kit_delete_candidate{-1};
  int freight_product{};
  size_t specialty_market{};
  int dismiss_candidate{-1};
  int group_kit{};
  int commission_product{};
  int remove_plant_candidate{-1};
  std::string remove_wall_candidate;
  std::string remove_road_candidate;
  bool state_search_focus{};
  int request_control{-1};
  int resident_order_choice{};
  bool crafting{};
  bool trading{};
  int selection{};
  int merchant{-1};
  bool civic{};
  bool equipment{};
  bool cartography{};
  bool progression{};
  bool wardrobe{};
  bool journal{};
  bool paused{};
  int pause_selection{};
  std::string pause_error;
  bool temporary_session{};
  bool settings_open{};
  std::vector<std::pair<std::string, std::string>> actions;
  bool map_journal{};
  bool map_keyboard_cursor{};
  bool road_edit{};
  int road_replacing{-1};
  int road_point_index{1};
  int resident_route_npc{-1};
  int planting_good{-1};
  std::vector<Vec> resident_route_points;
  int road_from{-1};
  int road_to{-1};
  std::vector<Vec> road_points;
  std::string road_status;
  int map_overlay{};
  int note_id{-1};
  int note_page{};
  float note_scroll{};
  bool note_edit{};
  bool note_body_focus{};
  bool note_select_all{};
  Vec note_position;
  bool note_underwater{};
  std::string note_title;
  std::string note_text;
  std::string note_error;
  SummaryView summary;
  int resident_job{};
  int resident_weapon{};
  int resident_outfit{};
  bool RouteEditing() const {
    return survey_city >= 0 || road_edit || resident_route_npc >= 0 ||
           planting_good >= 0;
  }
  bool Blocked() const {
    return navigation_section >= 0 || field_page >= 0 || ocean_open ||
           !discovered_towns.empty() || settings_open || map_journal ||
           RouteEditing() || government || paused || npc >= 0 || crafting ||
           trading || civic || equipment || cartography || progression ||
           wardrobe || journal;
  }
  Vec map_center;
  bool globe{};
  bool GlobeVisible() const {
    return cartography && globe && !RouteEditing() && !map_journal && !paused &&
           !settings_open && !government && discovered_towns.empty() &&
           !ocean_open;
  }
  Vec globe_angles;
  float globe_zoom{1};
  float map_range{4000};
  int map_layer_override{-1};
};
void OpenAtlas(const Save& save, Ui& ui);
Vec ClimbingOffset(const Save& save, const Port& ship, int npc);
float AtlasScale(const Save& save, float zoom);
Vector2 AtlasScreen(const Save& save, const Ui& ui, Vec point);
void RequestEndTurn(World& world, Save& save, Ui& ui);
void PlanCapitalRoad(const Save& save, Ui& ui, int town);
class Renderer {
 public:
  Renderer();
  ~Renderer();
  void FleetPreview(const Save& save, bool profiles, float time, bool science);
  void SubmarinePreview(float time);
  size_t DrawWorld(const World& world, const Save& save, const Gameplay& game,
                   const Camera2D& camera, double time, float alpha,
                   const Resource* highlighted, float gathering = 0);
  void DrawLabels(const World& world, const Save& save, const Ui& ui,
                  const Camera2D& camera) const;
  static Rectangle MenuBounds(int rows);
  static Rectangle ConversationBounds();
  void DrawNpcChat(const World& world, const Save& save, Ui& ui);
  static void PanelFrame(Rectangle box);
  static void LandscapePanel(Rectangle box, Skyline scene);
  void ResidentPortrait(const Save& save, int npc, Vector2 center, float radius,
                        bool selected = true);
  void Stationery(Rectangle box) const;
  void Badge(const std::string& id, Vector2 center, float radius,
             Color tint = WHITE, const std::string& fallback = "book") const;
  static Rectangle PauseBounds();
  static Rectangle PauseButton(int choice);
  void DrawPause(const Save& save, const Ui& ui);
  int DrawHome(int scene, const SaveSlot* slot, int& choice);
  enum class MenuMark {
    kPlay,
    kWorlds,
    kNew,
    kSettings,
    kQuit,
    kSave,
    kReturn
  };
  void DrawMenuEntry(Rectangle box, MenuMark mark, const std::string& label,
                     bool selected, bool enabled = true) const;
  static Rectangle PauseSummaryBounds();
  static Rectangle ProgressSummaryBounds();
  static Rectangle ProgressCloseButton();
  static int MenuPageRows();
  static constexpr float kMenuRowHeight = 50;
  static constexpr float kMenuListTop = 102;
  static constexpr float kMenuFooterHeight = 155;
  static float TextSize(float size);
  void DrawUi(World& world, Save& save, Ui& ui, const Camera2D& camera);
  void DrawManual(Ui& ui);
  void CloseManual();
  bool AudioReady() const {
    return audio_.Ready();
  }
  void UpdateAudio(const Save* save = nullptr, const Gameplay* game = nullptr,
                   bool paused = false, const World* world = nullptr) {
    audio_.Update(save, game, paused, world);
  }
  void DrawMapJournal(const World& world, Save& save, Ui& ui);
  void DrawNationPanel(World& world, Save& save, Ui& ui);
  void DrawCouncil(Save& save, Ui& ui, const std::vector<int>& cities);
  void DrawStrategyHud(World& world, Save& save, Ui& ui,
                       const Camera2D& camera);
  void DrawOceanDesk(Save& save, Ui& ui);
  void DrawFieldJournal(World& world, Save& save, Ui& ui);
  struct ShortcutAnchors {
    enum Destination {
      kState,
      kResidents,
      kResources,
      kProduction,
      kProjects,
      kHall,
      kGrowth,
      kHistory,
      kKnowledge,
      kAtlas,
      kRealm,
      kFleet,
      kGoals,
      kTutorial,
      kOrders,
      kWork,
      kTalk,
      kCount
    };
    std::array<Rectangle, kCount> boxes{};
  };
  void DrawShortcuts(Save& save, Ui& ui, const ShortcutAnchors& layout);
  void DrawStrategyOverlay(const World& world, const Save& save, const Ui& ui,
                           const Camera2D& camera) const;
  void UpdateStrategy(World& world, Save& save, Gameplay& game, Ui& ui,
                      Camera2D& camera, float dt);
  void DrawDiscovery(const World& world, const Save& save, const Ui& ui);
  void DrawSavedMap(const Save& save, Rectangle box, int layer = -1);
  void SummaryInput(SummaryView& view, Rectangle box,
                    bool keyboard = true) const;
  void DrawSummary(const Save& save, SummaryView& view, Rectangle box,
                   bool enabled = true, const std::vector<Npc>* npcs = nullptr);
  void Text(const std::string& s, float x, float y, float size,
            Color color) const;
  std::vector<std::string> WrapLines(const std::string& text, float width,
                                     float size) const;
  void Wrapped(const std::string& s, float x, float y, float width, float size,
               Color color, int max_lines = 8) const;
  float Measure(const std::string& s, float size) const;
  void LedgerText(const std::string& text, Rectangle box, float size,
                  Color color, bool centered = true) const;

 private:
  void DrawCamp(const Save& save, Ui& ui, Rectangle view, const Mountain& peak,
                int stage, const RopeTeam* team, const BaseCamp* base,
                int supplies);
  void ArchiveBinding(Rectangle cover, int index, int count,
                      const std::function<void()>& content);
  static void ArchivePlate(Vector2 center, float size, bool mine);
  void DrawSpread(float spine, float top, float half, float height);
  float book_width_{};
  float book_leading_{};
  int book_rows_{};
  std::string book_title_;
  std::vector<std::string> book_lines_;
  RenderTexture2D spread_{};
  RenderTexture2D previous_spread_{};
  int shown_chapter_ = -1;
  int shown_page_ = 0;
  double turn_started_ = 0;
  bool turn_forward_ = false;
  int biome_sprite_start_{};
  GroundMesh ground_;
  Texture2D atlas_{};
  struct ResidentArt {
    std::string skin;
    Texture2D strip{};
  };
  std::unordered_map<int, ResidentArt> resident_art_;
  struct LookPreview {
    int npc{-1};
    Texture2D texture{};
  };
  std::unordered_map<std::string, LookPreview> look_previews_;
  Texture2D LookThumbnail(int npc, const std::string& skin);
  Texture2D ResidentStrip(const Save& save, int npc);
  void DrawResident(const Save& save, int npc, Vec feet, int frame, bool flip,
                    Color tint, float height);
  Texture2D mines_{};
  Texture2D icons_{};
  Texture2D knowledge_{};
  Texture2D parchment_{};
  std::unordered_map<std::string, int> seal_ids_;
  void DrawSeal(const ProgressCard& card, Vector2 center, float radius,
                Color tint) const;
  void KnowledgeFrame(const Save& save);
  void KnowledgeScene(Rectangle area, const ProgressCard& card);
  std::unordered_map<std::string, int> icon_ids_;
  void Icon(const std::string& id, Rectangle box, Color tint = WHITE) const;
  struct SizedFont {
    int size;
    Font font;
    bool owned;
  };
  std::vector<SizedFont> fonts_;
  const Font& GetFont(float size) const;
  std::vector<Rectangle> sprites_;
  Soundscape audio_;
  struct Item {
    Vec pos;
    int sprite;
    Color tint;
    bool flip{};
    int worker{-1};
    int freight{-1};
    const Building* building{};
    int claim{-1};
    bool shoreline_tree{};
    int summit{-1};
    float climb_height{};
  };
  std::vector<Item> items_;
  struct GroundDetail {
    Vec position;
    uint64_t id;
    Terrain terrain;
    bool path;
    Biome biome;
    Color tint;
  };
  std::vector<GroundDetail> ground_details_;
  void Sprite(int index, Vec position, Color tint = WHITE,
              bool flip = false) const;
  bool Visible(Vec position, const Camera2D& c, float margin = 180) const;
  void Vehicle(const Save& save, int type, Vec facing, bool moving,
               Vec position, double time, bool crewed = true) const;
  struct MapCache {
    Texture2D texture{};
    int pixels{256};
    int overlay{};
    Vec center;
    float range{};
    double refresh{-1};
    bool submerged{};
    bool visibility_tint{};
    uint64_t seed{};
  };
  std::array<MapCache, 2> maps_{};
  Texture2D globe_texture_{};
  uint64_t globe_seed_{};
  int globe_planet_{-1};
  MapCache regional_map_{};
  void DrawGlobe(const World& world, const Save& save, const Ui& ui);
  void DrawAtlasTerrain(const Save& save, const Ui& ui, float blend);
  void DrawAtlasBuildings(const World& world, const Save& save, const Ui& ui,
                          float blend);
  void DrawAtlasDetail(const World& world, const Save& save, const Ui& ui,
                       float blend);
  void DrawSettlements(const Save& save, SummaryView& view, Rectangle body,
                       bool enabled, const std::vector<Npc>& npcs);
  void DrawMap(const Save& save, const Ui& ui, const Camera2D& camera,
               Rectangle box, bool large, bool viewport = true);
};
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_RENDER_HPP_
