#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include "adventure.hpp"
#include "alpine.hpp"
#include "careers.hpp"
#include "discoveries.hpp"
#include "maritime.hpp"
#include "nation.hpp"
#include "strategy.hpp"

namespace frontier {
namespace {
void Check(bool ok, const std::string& message) {
  if (!ok) {
    throw std::runtime_error(message);
  }
}
Save Reload(Save s) {
  const auto file =
      std::filesystem::temp_directory_path() /
      ("ridge-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()) +
       ".json");
  WriteSave(file, s);
  auto copy = LoadSave(file);
  std::filesystem::remove(file);
  return copy;
}
void Step(Save& s) {
  s.turn_steps = 1;
  AdvanceAlpine(s);
  AdvanceRegistry(s);
  ++s.turn;
  s.turn_steps = 0;
  ValidateAlpine(s);
  ValidateRegistry(s);
  Check(MoneySupply(s) == s.money_supply, "Money drift");
}
Save Start() {
  Save s;
  s.seed = 742019;
  ConfigureWorld(s.seed);
  InitializeCampaign(s, false);
  InitializeAdventure(s);
  InitializeNation(s);
  s.strategy_mode = true;
  s.skills.insert({"gathering", "geology"});
  s.stocks[s.home_city].fill(400);
  return s;
}
void Hike() {
  auto s = Start();
  const int city = s.home_city;
  const int leader = s.controlled_npc;
  auto& c = *GetCitizen(s, leader);
  const auto bench = std::find_if(
      s.facilities.begin(), s.facilities.end(),
      [&](const auto& f) { return f.city == city && f.kind == "workbench"; });
  Check(bench != s.facilities.end(), "Missing workbench");
  c.position = s.player = bench->position;
  c.workplace = bench->id;
  c.practice["workbench"] = 1;
  const auto order = AssembleKit(s, leader);
  Check(order.ok, order.message);
  Check(s.stocks[city][10] == 400 && s.alpine.kits.empty(),
        "Planning manufactured a kit");
  Step(s);
  Check(s.stocks[city][10] == 398 && s.alpine.kits.at(city) == 1,
        "Unfunded kit");
  Check(!AssembleKit(s, leader, 2).ok && AssembleKit(s, leader, 3).ok &&
            !AssembleKit(s, leader, 0).ok,
        "Wrong workshop or two shifts in one turn");
  Step(s);
  Check(s.alpine.tools.at(city)[2] == 1, "No snowshoes");
  c.practice["climber"] = 8;
  c.practice["guide"] = 8;
  c.practice["geology"] = 1;
  c.practice["weather"] = 1;
  s.inventory.pickaxe = true;
  c.position = s.player = Settlements()[city].pos;
  auto partner =
      std::find_if(s.citizens.begin(), s.citizens.end(), [&](const auto& p) {
        return p.city == city && p.npc != leader && p.state == "active";
      });
  Check(partner != s.citizens.end(), "Need second hiker");
  partner->position = c.position;
  partner->practice["porter"] = 1;
  const int id = partner->npc;
  partner->practice["mining"] = 1;
  s.alpine.tools[city].back() = 1;
  Mountain peak;
  for (int direction = 0; direction < 8 && !peak.height; ++direction) {
    peak = LocalMountain(s, city, direction);
  }
  Check(
      !StartClimb(s, peak, {leader, leader}, 0).ok && s.alpine.kits[city] == 1,
      "Duplicate reservation");
  auto rescue = s;
  auto& rescuer = *GetCitizen(rescue, id);
  rescuer.practice["rescue"] = 3;
  rescuer.practice["climber"] = 8;
  rescuer.practice["guide"] = 8;
  rescuer.practice["weather"] = 1;
  rescuer.cargo.pickaxe = true;
  ++rescue.alpine.kits[city];
  Check(StartClimb(rescue, peak, {leader}, 0).ok &&
            StartClimb(rescue, peak, {id}, 0).ok,
        "Cannot assemble relief party");
  for (int n = 0; n < 40 && !rescue.alpine.teams.at(0).stage; ++n) {
    Step(rescue);
  }
  rescue.alpine.teams.front().exposure = 6;
  Check(DirectTeam(rescue, id, "Camp").ok, "Cannot wait beside casualty");
  rescue = Reload(rescue);
  const int food = rescue.alpine.teams[0].food;
  const int other_food = rescue.alpine.teams[1].food;
  const int ration = (rescue.turn - rescue.alpine.teams[0].departure) % 6 == 0;
  Step(rescue);
  Check(rescue.alpine.teams[0].rescued && rescue.alpine.teams[0].returning &&
            rescue.alpine.teams[0].food == food + 1 - ration &&
            rescue.alpine.teams[1].food == other_food - 1 - ration,
        "Rescue failed to transfer one ration");
  Check(Proficiency(*GetCitizen(rescue, id), "rescue") == 2 &&
            !Proficiency(*GetCitizen(rescue, leader), "rescue"),
        "Only the rescuing specialist earns practice");
  auto invalid = rescue;
  invalid.alpine.teams[1].members.front() = leader;
  bool rejected = false;
  try {
    ValidateAlpine(invalid);
  } catch (const std::runtime_error&) {
    rejected = true;
  }
  Check(rejected, "Accepted duplicate climber in save");
  const auto launch = StartClimb(s, peak, {leader, id}, 0);
  Check(launch.ok, launch.message);
  Check(!s.alpine.tools.at(city)[2] && s.alpine.teams.front().equipment[2],
        "Duplicate field gear");
  Check(SeaDuty(s, id) && s.stocks[city][4] == 328 &&
            !StartClimb(s, peak, {leader}, 1).ok,
        "Crew or food duplicated");
  Check(DirectTeam(s, leader, "Camp").ok, "No camp");
  Step(s);
  auto copy = Reload(s);
  Check(copy.alpine.teams.front().rest == 1, "Lost camp on reload");
  auto campaign = copy;
  for (int n = 0; n < 300 && !campaign.alpine.teams.empty(); ++n) {
    campaign.cabinets[city].plan = CivicPlan::kHold;
    Check(BeginStrategyTurn(campaign).ok, "Council blocked climb");
    campaign.turn_steps = 1;
    if (n == 16) {
      campaign = Reload(campaign);
    }
    const auto turn = campaign.turn;
    FinishTurnEconomy(campaign);
    FinishTurnEconomy(campaign);
    Check(campaign.turn == turn + 1 &&
              MoneySupply(campaign) == campaign.money_supply,
          "Turn settled twice");
    ValidateAlpine(campaign);
  }
  Check(campaign.alpine.teams.empty() &&
            Reload(campaign).alpine.samples.at(city)[Mineral(peak)] == 1,
        "Economic turn lost the field sample");
  Check(PracticePoints(*GetCitizen(campaign, id), "porter") == 2 &&
            PracticePoints(*GetCitizen(campaign, leader), "guide") > 8 &&
            !Proficiency(*GetCitizen(campaign, id), "guide"),
        "A returned sample and new ropes credit only trained participants");
  auto retreat = copy;
  for (int n = 0; n < 40 && retreat.alpine.teams.front().stage == 0; ++n) {
    Step(retreat);
  }
  Check(DirectTeam(retreat, leader, "Switch route").ok, "Ledge switch failed");
  for (int n = 0; n < 40 && retreat.alpine.teams.front().stage == 1; ++n) {
    Step(retreat);
  }
  retreat = Reload(retreat);
  Check(retreat.alpine.teams.front().direct_pitches == 2 &&
            retreat.alpine.records.at(peak.seed).anchors[0] == 1 &&
            retreat.alpine.records.at(peak.seed).anchors[1] == 2,
        "Cross-lane rope reuse");
  const auto ledge = retreat.player;
  Check(DirectTeam(retreat, leader, "Return").ok &&
            Length(retreat.player - ledge) < .01f,
        "Instant retreat");
  for (int n = 0; n < 40 && !retreat.alpine.teams.empty(); ++n) {
    Step(retreat);
  }
  Check(retreat.alpine.teams.empty() &&
            Length(retreat.player - Settlements()[city].pos) < 1 &&
            !retreat.alpine.records.at(peak.seed).ascents &&
            retreat.alpine.bases.empty() && retreat.alpine.kits.at(city) == 1,
        "Retreat credited a summit");
  auto mine = copy;
  for (int n = 0;
       n < 150 && mine.alpine.teams.at(0).stage < PitchCount(peak) / 2; ++n) {
    Step(mine);
  }
  const auto finding =
      std::find_if(mine.registry.entries.begin(), mine.registry.entries.end(),
                   [](const auto& pair) { return pair.second.ridge != 0; });
  Check(finding != mine.registry.entries.end(), "Missing outcrop");
  const auto report = finding->first;
  int investor = 0;
  while (!mine.owners.at(investor) || mine.treasury.at(investor) < 68) {
    ++investor;
  }
  mine.relations[investor].discovered = true;
  Check(!JointMine(mine, report, investor).ok &&
            ReleaseFinding(mine, report, Disclosure::kLicensed, investor, true)
                .ok &&
            JointMine(mine, report, investor).ok &&
            !JointMine(mine, report, investor).ok,
        "Investment rights");
  const int initial = mine.alpine.records.at(peak.seed).remaining;
  const int balance = mine.treasury[investor];
  Check(DirectTeam(mine, leader, "Work outcrop").ok &&
            mine.treasury[investor] == balance,
        "Premature investment");
  for (int n = 0; n < 40 && !mine.alpine.records.at(peak.seed).hoist; ++n) {
    Step(mine);
  }
  mine = Reload(mine);
  Check(mine.treasury[investor] == balance - 8 &&
            !mine.alpine.teams.at(0).equipment.back(),
        "Duplicated hoist");
  for (int n = 0; n < 40 && mine.alpine.teams.at(0).extraction; ++n) {
    Step(mine);
  }
  Check(mine.alpine.records.at(peak.seed).remaining == initial - 4 &&
            mine.alpine.teams.at(0).cargo == 5 &&
            !mine.alpine.samples.contains(city),
        "Ore not conserved");
  Check(DirectTeam(mine, leader, "Return").ok, "Cannot return ore");
  for (int n = 0; n < 100 && !mine.alpine.teams.empty(); ++n) {
    Step(mine);
  }
  const int sale = 5 * (3 + Mineral(peak) * 2);
  Check(Reload(mine).alpine.records.at(peak.seed).proceeds == sale &&
            mine.treasury[investor] == balance - 8 + sale / 2 &&
            !mine.alpine.samples.contains(city),
        "Joint settlement failed");
  for (int i = 0; i < 320 && !s.alpine.teams.empty(); ++i) {
    Step(s);
    Step(copy);
    Check(Length(copy.player - s.player) < .01f && copy.stocks == s.stocks,
          "Rerolled ascent");
  }
  Check(s.alpine.teams.empty() &&
            Length(s.player - Settlements()[city].pos) < 1 &&
            s.alpine.records.at(peak.seed).first == leader && !SeaDuty(s, id),
        "Ascent or descent stalled");
  Check(s.alpine.samples.at(city)[Mineral(peak)] > 0 &&
            s.alpine.tools.at(city)[2] == 1,
        "Geologist returned without samples or gear");
  auto revisit = Reload(s);
  const auto base = revisit.alpine.bases.at(peak.seed);
  Check(AtlasBase(revisit, base.position) ==
                &revisit.alpine.bases.at(peak.seed) &&
            base.founders == std::vector<int>{leader, id} &&
            base.founded > revisit.alpine.records.at(peak.seed).date &&
            !revisit.alpine.kits.at(city) &&
            !StartClimb(revisit, peak, {leader, id}, 0).ok,
        "Pioneer kit duplicated or base missing");
  ++revisit.alpine.kits[city];
  Check(StartClimb(revisit, peak, {leader, id}, 0).ok, "Cannot revisit base");
  for (int n = 0; n < 40 && !revisit.alpine.teams.front().stage; ++n) {
    Step(revisit);
  }
  Check(Length(revisit.player - base.position) < 1 &&
            !revisit.alpine.teams.front().fatigue &&
            DirectTeam(revisit, leader, "Leave supplies").ok,
        "Base unavailable on repeat ascent");
  Step(revisit);
  Check(Reload(revisit).alpine.records.at(peak.seed).provisions.at(1) == 6,
        "Base did not retain rations");
  for (int n = 0; n < 320 && !revisit.alpine.teams.empty(); ++n) {
    Step(revisit);
  }
  Check(revisit.alpine.kits.at(city) == 1 &&
            revisit.alpine.bases.at(peak.seed).founded == base.founded,
        "Repeat ascent charged another kit or replaced the founders");
  const int before = s.region_fund;
  Check(SellSample(s, city, Mineral(peak)).ok && s.region_fund < before &&
            MoneySupply(s) == s.money_supply,
        "Sample sale minted money");
  ValidateAlpine(Reload(s));
}
void DisclosureTerms() {
  auto s = Start();
  const int city = s.home_city;
  auto& c = *GetCitizen(s, s.controlled_npc);
  Discover(s, "Seam: copper", s.player, city, c.npc);
  const auto key = s.registry.entries.begin()->first;
  Check(!ReleaseFinding(s, key, Disclosure::kHeadline).ok, "No press");
  s.facilities.push_back({city, "press", s.player, s.next_entity++});
  c.workplace = s.facilities.back().id;
  Check(!ReleaseFinding(s, key, Disclosure::kOpen).ok, "No journalist");
  c.practice["press"] = 3;
  int buyer = -1;
  for (int i = 0; i < int(s.owners.size()); ++i) {
    if (s.owners[i] > 0) {
      s.relations[i].discovered = true;
    }
  }
  Check(ReleaseFinding(s, key, Disclosure::kHeadline).ok, "Cannot announce");
  Check(PracticePoints(c, "reporter") == 3 && !c.practice.contains("reporter"),
        "Press preview must not train a second qualification");
  Check(s.registry.entries.at(key).released < 0, "Printed in planning");
  s = Reload(s);
  Step(s);
  const auto& f = s.registry.entries.at(key);
  for (int i = 0; i < int(s.owners.size()); ++i) {
    if (InformationBid(s, f, i)) {
      buyer = i;
      break;
    }
  }
  Check(buyer >= 0 && !KnowsFinding(f, s.owners[buyer]),
        "Headline leaked details or no buyer");
  const int price = InformationBid(s, f, buyer);
  for (int i = 0; i < int(s.owners.size()); ++i) {
    const int bid = InformationBid(s, f, i);
    if (bid < 1 || bid >= 18) {
      continue;
    }
    auto negotiation = s;
    Check(CounterReport(negotiation, key, i, 18).ok &&
              !CounterReport(negotiation, key, i, 18).ok,
          "Rerolled terms");
    negotiation = Reload(negotiation);
    Check(InformationBid(negotiation, negotiation.registry.entries.at(key),
                         i) >= bid &&
              negotiation.treasury == s.treasury,
          "Counter charged buyer");
    break;
  }
  auto exclusive = s;
  Check(InformationDeal(exclusive, key, buyer, false).ok,
        "Exclusive offer refused");
  exclusive = Reload(exclusive);
  Check(!ReleaseFinding(exclusive, key, Disclosure::kOpen).ok,
        "Broke exclusivity");
  for (int i = 0; i < 120; ++i) {
    Step(exclusive);
  }
  Check(ReleaseFinding(exclusive, key, Disclosure::kOpen).ok,
        "License did not expire");
  const int before = s.treasury[buyer];
  Check(ReleaseFinding(s, key, Disclosure::kLicensed, buyer).ok &&
            !ReleaseFinding(s, key, Disclosure::kLicensed, buyer).ok &&
            s.treasury[buyer] == before - price &&
            MoneySupply(s) == s.money_supply,
        "License double charged");
  Check(ReleaseFinding(s, key, Disclosure::kOpen).ok, "Could not open record");
  Step(s);
  auto saved = Reload(s);
  const auto& issues = saved.registry.entries.at(key).editions;
  const auto& writer = *GetCitizen(saved, saved.controlled_npc);
  Check(PracticePoints(writer, "press") == 5 &&
            Proficiency(writer, "reporter") == 2,
        "Both physical editions count, licensing does not");
  Check(issues.size() == 2 && !issues.front().coordinates &&
            issues.back().coordinates && issues.front().publisher == city,
        "Open publication rewrote old headline");
  Check(!ReleaseFinding(saved, key, Disclosure::kOpen).ok &&
            saved.registry.prestige == 1 &&
            saved.registry.entries.at(key).readers.at(s.owners[buyer]) == price,
        "Lost publication rights or income");
  saved.registry.policies["Nature"] = Disclosure::kHeadline;
  Discover(saved, "Nature: ice arch", saved.player, city, saved.controlled_npc);
  Discover(saved, "Summit route", saved.player, city, saved.controlled_npc);
  saved = Reload(saved);
  Check(saved.registry.queue.size() == 1,
        "Policy queued unrelated discoveries");
  const auto nature = saved.registry.queue.begin()->first;
  const auto reeds = saved.stocks[city][3];
  saved.facilities.back().mothballed = true;
  Step(saved);
  Check(saved.stocks[city][3] == reeds && saved.registry.queue.contains(nature),
        "Idle office printed a report");
  saved.facilities.back().mothballed = false;
  Step(saved);
  Check(
      saved.stocks[city][3] == reeds - 2 && saved.registry.queue.empty() &&
          !KnowsFinding(saved.registry.entries.at(nature), saved.owners[buyer]),
      "Category publication leaked coordinates");
}
void Independent() {
  auto s = Start();
  for (const auto& worker : s.local_artisans) {
    s.stocks[worker.city].fill(100);
  }
  bool launched = false;
  for (int i = 0; i < 1200; ++i) {
    Step(s);
    if (!launched && !s.alpine.teams.empty()) {
      auto copy = Reload(s);
      launched = copy.alpine.teams.front().state > 0;
    }
  }
  Check(launched && !s.registry.entries.empty(),
        "Independent mountaineering did not start");
  for (int i = 0; i < int(s.owners.size()); ++i) {
    s.relations[i].discovered = true;
    const auto key = ForeignOffer(s, i);
    if (key.empty()) {
      continue;
    }
    s.coins += 12;
    s.region_fund -= 12;
    Check(BuyReport(s, i).ok && KnowsFinding(s.registry.entries.at(key), 0) &&
              MoneySupply(s) == s.money_supply,
          "Foreign report sale drift");
    return;
  }
  Check(false, "No independent reports offered");
}
}  // namespace
}  // namespace frontier
int main() {
  try {
    frontier::Hike();
    frontier::DisclosureTerms();
    frontier::Independent();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
  return 0;
}
