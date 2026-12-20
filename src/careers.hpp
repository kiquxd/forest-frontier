#ifndef FOREST_FRONTIER_SRC_CAREERS_HPP_
#define FOREST_FRONTIER_SRC_CAREERS_HPP_

#include <string>
#include <vector>

#include "gameplay.hpp"

namespace frontier {
std::string Profession(const std::string& kind);
inline constexpr int kPracticePerLevel = 4;
inline constexpr int kMasterLevel = 3;
// A missing qualification differs from a newly trained worker with zero XP.
int PracticePoints(const Citizen& resident, const std::string& kind);
void CreditPractice(Citizen& resident, const std::string& kind);
int Proficiency(const Citizen& resident, const std::string& kind);
std::vector<std::string> Qualifications(const Citizen& resident);
std::vector<std::string> UnlockedSkins(const Citizen& resident);
Action ChooseSkin(Save& save, int npc, const std::string& skin);
int RequiredLevel(const Recipe& recipe);
const Citizen* Artisan(const Save& save, const Facility& site,
                       const Recipe& recipe, int preferred = -1);
Action ReportToWork(const World& world, Save& save, int npc, uint64_t site);
bool FieldCourse(const std::string& kind);
bool TeachesCourse(const std::string& site, const std::string& course);
std::string CourseBranch(const std::string& kind);
Action Study(Save& save, int npc, uint64_t site,
             const std::string& course = {});
void FinishLessons(Save& save);
const Citizen* AttendingScholar(const Save& save);
void AdvanceResearch(Save& save);
void CreditDeed(Save& save, int npc, const std::string& deed, int points);
Action Dedicate(Save& save, int city, int npc);
std::string Biography(const Save& save, int npc, int language = 0);
}  // namespace frontier
#endif
