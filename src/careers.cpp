#include "careers.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "adventure.hpp"
#include "discoveries.hpp"
#include "exchange.hpp"
#include "localization.hpp"
#include "nation.hpp"
#include "ocean.hpp"
#include "progress.hpp"
#include "resident_orders.hpp"
#include "settlement_system.hpp"

namespace frontier {
namespace {
const Facility* Site(const Save& save, uint64_t id) {
  for (const auto& site : save.facilities) {
    if (site.id == id) {
      return &site;
    }
  }
  return nullptr;
}
bool OnSite(const Save& save, const Citizen& c, const Facility& site,
            bool local_craft = false) {
  const bool selected = c.npc == save.controlled_npc;
  return c.city == site.city && (local_craft || OwnsCity(save, c.city)) &&
         c.state == "active" && c.health > 0 && c.job != "guard" &&
         c.order.kind == "idle" &&
         !(selected ? save.submerged : c.underwater) &&
         Length((selected ? save.player : c.position) - site.position) <= 112;
}
bool Teaching(const Save& save, int id) {
  return std::any_of(
      save.citizens.begin(), save.citizens.end(), [id](const auto& c) {
        return c.state == "active" && c.teacher == id && c.lessons > 0;
      });
}
}  // namespace
bool FieldCourse(const std::string& kind) {
  if (kind == "farming") {
    return true;
  }
  if (kind == "guide" || kind == "porter" || kind == "weather" ||
      kind == "rescue") {
    return true;
  }
  return kind == "reporter" || kind == "climber" || kind == "geology" ||
         kind == "mining" || kind == "captain" || kind == "sailor" ||
         kind == "docker" || kind == "navigator" || kind == "cartographer" ||
         kind == "naturalist" || kind == "ship_doctor" ||
         kind == "ship_carpenter";
}
bool TeachesCourse(const std::string& site, const std::string& course) {
  return (site == "school" && FieldCourse(course)) ||
         (site == "workbench" && course == "farming");
}
std::string CourseBranch(const std::string& kind) {
  if (kind == "farming") {
    return "gathering";
  }
  if (kind == "reporter") {
    return "crafting";
  }
  if (kind == "climber" || kind == "guide" || kind == "porter" ||
      kind == "weather" || kind == "rescue") {
    return "geology";
  }
  return FieldCourse(kind) && kind != "geology" && kind != "mining" ? "sailing"
                                                                    : kind;
}
std::string Profession(const std::string& kind) {
  if (kind == "farming") {
    return "Farmer";
  }
  if (kind == "guide") {
    return "Mountain guide";
  }
  if (kind == "porter") {
    return "Porter";
  }
  if (kind == "weather") {
    return "Meteorologist";
  }
  if (kind == "rescue") {
    return "Mountain rescuer";
  }
  if (kind == "reporter" || kind == "press") {
    return "Correspondent";
  }
  if (kind == "climber") {
    return "Mountaineer";
  }
  if (kind == "cartographer") {
    return "Cartographer";
  }
  if (kind == "naturalist") {
    return "Naturalist";
  }
  if (kind == "ship_doctor") {
    return "Ship's doctor";
  }
  if (kind == "ship_carpenter") {
    return "Ship's carpenter";
  }
  if (kind == "navigator") {
    return "Navigator";
  }
  if (kind == "docker") {
    return "Dockworker";
  }
  if (kind == "captain") {
    return "Captain";
  }
  if (kind == "sailor") {
    return "Sailor";
  }
  if (kind == "geology") {
    return "Geologist";
  }
  if (kind == "mining") {
    return "Miner";
  }
  if (kind == "workbench") {
    return "Carpenter";
  }
  if (kind == "forge") {
    return "Smith";
  }
  if (kind == "shipyard") {
    return "Shipwright";
  }
  if (kind == "alchemy") {
    return "Apothecary";
  }
  if (kind == "tailor") {
    return "Tailor";
  }
  if (kind == "school") {
    return "Scholar";
  }
  return "";
}
namespace {
// A press apprenticeship and the school course teach the same profession.
// Keep both saved IDs readable without adding their overlapping progress.
std::string PracticeTrack(const Citizen& c, const std::string& kind) {
  if (kind != "press" && kind != "reporter") {
    return kind;
  }
  const auto press = c.practice.find("press");
  const auto reporter = c.practice.find("reporter");
  if (press == c.practice.end() && reporter == c.practice.end()) {
    return kind;
  }
  return reporter == c.practice.end() ||
                 (press != c.practice.end() && press->second > reporter->second)
             ? "press"
             : "reporter";
}
}  // namespace
int PracticePoints(const Citizen& c, const std::string& kind) {
  const auto it = c.practice.find(PracticeTrack(c, kind));
  return it == c.practice.end() ? -1 : it->second;
}
void CreditPractice(Citizen& c, const std::string& kind) {
  const auto it = c.practice.find(PracticeTrack(c, kind));
  if (it != c.practice.end()) {
    it->second = std::min(1000000, it->second + 1);
  }
}
int Proficiency(const Citizen& c, const std::string& kind) {
  const int xp = PracticePoints(c, kind);
  return xp < 0 ? 0 : std::min(kMasterLevel, 1 + xp / kPracticePerLevel);
}
std::vector<std::string> Qualifications(const Citizen& resident) {
  std::vector<std::string> skills;
  for (const auto& [skill, xp] : resident.practice) {
    if (xp >= 0 && !Profession(skill).empty()) {
      skills.push_back(skill == "press" ? "reporter" : skill);
    }
  }
  std::sort(skills.begin(), skills.end());
  skills.erase(std::unique(skills.begin(), skills.end()), skills.end());
  return skills;
}
std::vector<std::string> UnlockedSkins(const Citizen& resident) {
  auto skins = Qualifications(resident);
  skins.insert(skins.begin(), std::string{});
  return skins;
}

Action ChooseSkin(Save& save, int npc, const std::string& skin) {
  auto* person = GetCitizen(save, npc);
  if (!person || person->state != "active" || !OwnsCity(save, person->city) ||
      save.turn_steps) {
    return {false, "Choose an active resident during planning"};
  }
  const auto choices = UnlockedSkins(*person);
  if (std::find(choices.begin(), choices.end(), skin) == choices.end()) {
    return {false, "Learn this profession first"};
  }
  person->skin = skin;
  return {true, "Appearance updated"};
}
int RequiredLevel(const Recipe& recipe) {
  return 1 + std::clamp(RecipeRarity(recipe) - 1, 0, 2);
}
const Citizen* Artisan(const Save& save, const Facility& site,
                       const Recipe& recipe, int preferred) {
  if (site.mothballed ||
      (site.city >= 0 &&
       site.city < static_cast<int>(save.exchange.accounts.size()) && site.id &&
       save.exchange.accounts[site.city].deposit.furnace == site.id)) {
    return nullptr;
  }
  const Citizen* best = nullptr;
  const bool owned = OwnsCity(save, site.city);
  if (!owned) {
    const auto type = Settlements()[site.city].type;
    const bool native = !recipe.origin.empty() &&
                        TownType(recipe.origin) == type &&
                        recipe.workshop == site.kind;
    const bool alloy = recipe.id == "steel" && site.kind == "forge" &&
                       GetContent().towns[type].technology == recipe.technology;
    if (!native && !alloy) {
      return nullptr;
    }
  }
  auto consider = [&](const Citizen& c) {
    if (c.workplace != site.id || FieldWorker(save, c.city, c.npc) ||
        c.lessons || !OnSite(save, c, site, !owned) || Teaching(save, c.npc) ||
        (owned && save.cabinets.at(site.city).rules.rest == c.npc) ||
        (owned && save.research_left && Proficiency(c, "school")) ||
        Proficiency(c, site.kind) < RequiredLevel(recipe)) {
      return;
    }
    if (!best || c.npc == preferred ||
        (best->npc != preferred && c.npc < best->npc)) {
      best = &c;
    }
  };
  for (const auto& c : save.citizens) {
    consider(c);
  }
  if (!owned) {
    for (const auto& c : save.local_artisans) {
      if (c.city == site.city && !GetCitizen(save, c.npc)) {
        consider(c);
      }
    }
  }
  return best;
}
Action ReportToWork(const World& world, Save& save, int npc, uint64_t id) {
  const auto* site = Site(save, id);
  auto* c = GetCitizen(save, npc);
  if (!site || site->mothballed || !c || FieldWorker(save, c->city, npc) ||
      !save.strategy_mode || save.turn_steps || c->city != site->city ||
      !OwnsCity(save, c->city) || c->state != "active" || c->job == "guard" ||
      Profession(site->kind).empty() || Teaching(save, npc) ||
      (c->lessons && c->workplace != id)) {
    return {false, "Choose an available civilian from this town"};
  }
  if (c->order.kind != "idle") {
    return {false, "Stop the current order before reporting to work"};
  }
  if (!OnSite(save, *c, *site)) {
    bool routed = false;
    const auto offset =
        (npc == save.controlled_npc ? save.player : c->position) -
        site->position;
    const float facing = std::atan2(offset.y, offset.x);
    for (int i = 0; i < 16 && !routed; ++i) {
      // Try the near entrance first, alternating sides around the building.
      const float angle =
          facing + (i % 2 ? 1 : -1) * ((i + 1) / 2) * .39269908f;
      const auto goal =
          site->position + Vec{std::cos(angle), std::sin(angle)} * 87.f;
      routed = OrderResidentAt(world, save, npc, "move", goal).ok;
    }
    if (!routed) {
      return {false, "No safe approach. Move closer to the workshop first"};
    }
  }
  c->workplace = id;
  MarkTownOrder(save, c->city);
  RecordHistory(save, "employment",
                ResidentName(save, npc) + " assigned to " + site->kind, c->city,
                npc);
  return {true,
          c->order.kind == "idle" ? "On site" : "Walking to the work site"};
}
Action Study(Save& save, int npc, uint64_t id, const std::string& course) {
  auto* c = GetCitizen(save, npc);
  const auto* site = Site(save, id);
  if (!c || !site || site->mothballed || FieldWorker(save, c->city, npc) ||
      save.turn_steps || !save.strategy_mode || c->workplace != id ||
      !OnSite(save, *c, *site) || Profession(site->kind).empty() ||
      Teaching(save, npc)) {
    return {false, "Choose Approach first and wait for the resident to arrive"};
  }
  if (!course.empty() && !TeachesCourse(site->kind, course)) {
    return {false, "This site does not teach that course"};
  }
  const auto& subject = course.empty() ? site->kind : course;
  if (c->lessons) {
    if (subject != c->studying) {
      return {false, "End the current course first"};
    }
    c->lessons = 0;
    c->teacher = -1;
    c->studying.clear();
    return {true, "Course cancelled"};
  }
  const int level = Proficiency(*c, subject);
  if (level >= kMasterLevel) {
    return {false, "Already a master"};
  }
  const std::string branch = course.empty() ? "crafting" : CourseBranch(course);
  if (!HasSkill(save, branch) ||
      !MissingSkillPrerequisites(save, branch).empty()) {
    return {false, "Learn the " + SkillName(branch) + " branch first"};
  }
  int teacher = -1;
  for (const auto& tutor : save.citizens) {
    if (!FieldWorker(save, tutor.city, tutor.npc) && tutor.npc != npc &&
        tutor.workplace == id && !tutor.lessons && OnSite(save, tutor, *site) &&
        Proficiency(tutor, subject) > level && !Teaching(save, tutor.npc)) {
      teacher = tutor.npc;
      break;
    }
  }
  const bool school = std::any_of(
      save.facilities.begin(), save.facilities.end(),
      [&](const auto& f) { return f.city == c->city && f.kind == "school"; });
  if (level > 0 && !school && teacher < 0) {
    return {false,
            "Advanced study needs a local school or a senior tutor on site"};
  }
  c->studying = subject;
  MarkTownOrder(save, c->city);
  c->teacher = teacher;
  c->lessons = (teacher >= 0 ? 1 : 2) + level;
  RecordHistory(
      save, "education",
      ResidentName(save, npc) + " began " + Profession(subject) + " training",
      c->city, npc);
  return {true, "Study started · " + std::to_string(c->lessons) + " turns"};
}
const Citizen* AttendingScholar(const Save& save) {
  for (const auto& resident : save.citizens) {
    if (FieldWorker(save, resident.city, resident.npc) ||
        !Proficiency(resident, "school") || resident.lessons ||
        Teaching(save, resident.npc)) {
      continue;
    }
    const auto* site = Site(save, resident.workplace);
    if (site && site->kind == "school" && OnSite(save, resident, *site) &&
        ConnectedCities(save, save.home_city, site->city)) {
      return &resident;
    }
  }
  return nullptr;
}
void AdvanceResearch(Save& save) {
  if (save.research_topic.empty()) {
    return;
  }
  const auto* scholar = AttendingScholar(save);
  if (!scholar) {
    return;
  }
  for (const auto& node : ResearchNodes()) {
    if (node.id != save.research_topic ||
        !ResearchBranchKnown(save, node.prerequisite) ||
        !ResearchBranchKnown(save, node.second_prerequisite)) {
      continue;
    }
    save.research_left =
        std::max(0, save.research_left - Proficiency(*scholar, "school"));
    if (save.research_left) {
      return;
    }
    if (save.technologies.insert(node.id).second) {
      Discover(save, "Research: " + node.name, scholar->position, scholar->city,
               scholar->npc);
      RecordHistory(
          save, "research",
          ResidentName(save, scholar->npc) + " discovered " + node.name,
          scholar->city, scholar->npc);
      CreditDeed(save, scholar->npc, "Discovered " + node.name, 5);
      CreditPractice(*GetCitizen(save, scholar->npc), "school");
    }
    save.research_topic.clear();
    return;
  }
}
void FinishLessons(Save& save) {
  for (auto& c : save.citizens) {
    if (!c.lessons) {
      continue;
    }
    const auto* site = Site(save, c.workplace);
    const bool field = FieldCourse(c.studying);
    if (!site || site->mothballed ||
        (field ? !TeachesCourse(site->kind, c.studying)
               : site->kind != c.studying) ||
        !OnSite(save, c, *site) ||
        (field && (!HasSkill(save, CourseBranch(c.studying)) ||
                   !MissingSkillPrerequisites(save, CourseBranch(c.studying))
                        .empty()))) {
      continue;
    }
    if (c.teacher >= 0) {
      const auto* teacher = GetCitizen(save, c.teacher);
      if (!teacher || teacher->workplace != site->id ||
          !OnSite(save, *teacher, *site)) {
        continue;
      }
    }
    if (--c.lessons) {
      continue;
    }
    const int level = Proficiency(c, c.studying);
    if (c.studying == "navigator" && !level && c.teacher >= 0) {
      c.navigation_mentor = c.teacher;
      RecordHistory(save, "exploration",
                    ResidentName(save, c.npc) + " studied navigation under " +
                        ResidentName(save, c.teacher),
                    c.city, c.npc);
    }
    c.practice[PracticeTrack(c, c.studying)] = level * kPracticePerLevel;
    c.teacher = -1;
    RecordHistory(save, "graduation",
                  ResidentName(save, c.npc) + " qualified: " +
                      Profession(c.studying) + " " + std::to_string(level + 1),
                  c.city, c.npc);
    c.studying.clear();
  }
}
void CreditDeed(Save& save, int npc, const std::string& deed, int points) {
  auto* c = GetCitizen(save, npc);
  if (!c || points <= 0) {
    return;
  }
  const int old = c->renown;
  c->renown = std::min(1000000, old + points);
  if (old < 5 && c->renown >= 5) {
    RecordHistory(save, "legend",
                  ResidentName(save, npc) + " became renowned: " + deed,
                  c->city, npc, -1, 0, c->renown);
  }
}
Action Dedicate(Save& save, int city, int npc) {
  const auto* c = GetCitizen(save, npc);
  if (!c || c->renown < 5 || save.turn_steps || !OwnsCity(save, city) ||
      city >= static_cast<int>(save.cabinets.size()) ||
      save.cabinets[city].memorial == npc || save.stocks[city][1] < 5) {
    return {false, "Dedication needs 5 stone and a renowned person"};
  }
  save.stocks[city][1] -= 5;
  save.cabinets[city].memorial = npc;
  RecordHistory(save, "dedication",
                "Town hall dedicated to " + ResidentName(save, npc), city, npc);
  return {true, "The town hall bears their name"};
}
std::string Biography(const Save& save, int npc, int language) {
  const auto tr = [language](const std::string& text) {
    return Translate(text, language);
  };
  const auto* c = GetCitizen(save, npc);
  if (!c) {
    return ResidentName(save, npc);
  }
  std::string text = ResidentName(save, npc) + " · " + tr(c->state) + " · " +
                     tr("Renown") + " " + std::to_string(c->renown);
  if (c->origin >= 0) {
    text += " · " + tr("From") + ": " + Settlements()[c->origin].name;
  }
  if (c->navigation_mentor >= 0) {
    text += " · " + tr("Navigation mentor") + ": " +
            ResidentName(save, c->navigation_mentor);
  }
  if (c->discoveries) {
    const auto* founder = c;
    size_t generation = 1;
    while (founder->explorer_parent >= 0 &&
           generation <= save.citizens.size()) {
      founder = GetCitizen(save, founder->explorer_parent);
      if (!founder) {
        break;
      }
      ++generation;
    }
    if (founder) {
      text += " · " + tr("Explorer house") + ": " +
              ResidentName(save, founder->npc) + " · " + tr("Generation") +
              " " + std::to_string(generation) + " · " +
              tr("Voyages with discoveries") + ": " +
              std::to_string(c->discoveries);
    }
    for (const auto& heir : save.citizens) {
      if (heir.explorer_parent == npc) {
        text += " · " + tr("Heir") + ": " + ResidentName(save, heir.npc);
      }
    }
  }
  if (save.circumnavigator == npc) {
    text += " · " + tr("First world circuit") + ": " +
            save.circumnavigation_ship + " · " + tr("Turn") + " " +
            std::to_string(save.circumnavigation_turn);
  }
  for (const auto& [id, ridge] : save.alpine.records) {
    const auto height = std::to_string(ridge.peak.height) + " m";
    if (ridge.first == npc) {
      text += " · " + tr("First ascent") + ": " + height + " · " + tr("Turn") +
              " " + std::to_string(ridge.date);
    }
    if (ridge.winter == npc) {
      text += " · " + tr("First winter ascent") + ": " + height;
    }
    if (ridge.pioneers[0] == npc) {
      text += " · " + tr("Traverse pioneer") + ": " + height;
    }
    if (ridge.pioneers[1] == npc) {
      text += " · " + tr("Direct route pioneer") + ": " + height;
    }
  }
  for (int i = 0; i < 3; ++i) {
    if (save.coasts[i].first_climber == npc) {
      text += " · " + tr("First ascent") + ": " + FeatureName(save, i, 2) +
              " · " + tr("Turn") + " " +
              std::to_string(save.coasts[i].summit_turn);
    }
    if (save.discoverers[i] == npc) {
      text += " · " + tr("First landfall") + " " + std::to_string(i + 1);
    }
    if (save.circuits[i] == npc) {
      text += " · " + tr("Circumnavigation") + " " + std::to_string(i + 1);
    }
  }
  for (const char* type :
       {"workbench",  "forge",       "tailor",        "alchemy",
        "shipyard",   "school",      "guide",         "porter",
        "weather",    "rescue",      "reporter",      "geology",
        "farming",    "mining",      "climber",       "captain",
        "sailor",     "docker",      "navigator",     "cartographer",
        "naturalist", "ship_doctor", "ship_carpenter"}) {
    if (const int level = Proficiency(*c, type)) {
      text += " · " + tr(Profession(type)) + " " + std::to_string(level);
    }
  }
  return text;
}
}  // namespace frontier
