#include "discoveries.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "adventure.hpp"
#include "careers.hpp"
#include "exchange.hpp"
#include "politics.hpp"
#include "progress.hpp"

namespace frontier {
namespace {
bool Contact(const Save& s, int city) {
  return city >= 0 && city < int(s.owners.size()) && s.owners[city] > 0 &&
         s.relations.at(city).discovered;
}
bool Available(const Save& s, const Citizen& c) {
  return c.state == "active" && !c.lessons && c.order.kind == "idle" &&
         !FieldWorker(s, c.city, c.npc) &&
         std::none_of(s.production.begin(), s.production.end(),
                      [&](const auto& job) { return job.artisan == c.npc; }) &&
         std::none_of(s.citizens.begin(), s.citizens.end(),
                      [&](const auto& pupil) {
                        return pupil.lessons && pupil.teacher == c.npc;
                      });
}
Action Print(Save& s, Finding& f, Disclosure access, bool quote = false) {
  for (auto& office : s.facilities) {
    if (office.kind != "press" || office.mothballed ||
        !OwnsCity(s, office.city) || office.active_turn == s.turn) {
      continue;
    }
    auto& stock = s.stocks[office.city];
    if (stock[3] < 2 || stock[0] < 1) {
      continue;
    }
    for (auto& c : s.citizens) {
      if (c.city != office.city || c.workplace != office.id ||
          !(Proficiency(c, "reporter") || Proficiency(c, "press")) ||
          !Available(s, c) ||
          Length((c.npc == s.controlled_npc ? s.player : c.position) -
                 office.position) > 112) {
        continue;
      }
      if (quote) {
        return {true, "Queued for the next available press shift"};
      }
      stock[3] -= 2;
      --stock[0];
      office.active_turn = s.turn;
      ++office.shifts;
      ++office.completed;
      f.reporter = c.npc;
      f.released = s.turn + 1;
      f.access = access;
      const bool open = access == Disclosure::kOpen;
      f.editions.push_back({office.city, c.npc, s.turn + 1, open});
      f.log.push_back(Settlements()[office.city].name + " Herald · " +
                      std::to_string(s.turn + 1) +
                      (open ? " · full report" : " · announcement"));
      if (open) {
        ++s.registry.prestige;
        std::unordered_set<int> credited;
        for (int i = 0; i < int(s.owners.size()); ++i) {
          const int other = s.owners[i];
          if (Contact(s, i) && !f.readers.contains(other) &&
              credited.insert(other).second) {
            auto& score = s.registry.trust[other];
            score = std::min(15, score + 1);
          }
        }
      }
      if (f.log.size() == 1 || open) {
        CreditDeed(s, c.npc, "Published: " + f.subject, 1);
      }
      RecordHistory(s, "exploration", f.log.back() + " · " + f.subject,
                    office.city, c.npc);
      return {true, f.log.back()};
    }
  }
  return {false,
          "Need a free press, a correspondent on site, 2 reeds and 1 wood"};
}
}  // namespace
bool KnowsFinding(const Finding& f, int state) {
  return f.state == state || f.readers.contains(state) ||
         f.access == Disclosure::kOpen;
}
bool KnownState(const Save& s, int state) {
  if (!state) {
    return true;
  }
  for (int city = 0; city < int(s.owners.size()); ++city) {
    if (s.owners[city] == state && Contact(s, city)) {
      return true;
    }
  }
  return false;
}
std::string ReportCategory(const std::string& subject) {
  return subject.substr(0, subject.find(':'));
}
namespace {
std::string ReportKey(const std::string& subject, Vec site) {
  return subject + ":" + std::to_string(std::lround(site.x)) + ":" +
         std::to_string(std::lround(site.y));
}
}  // namespace
bool KnowsRoute(const Save& s, Vec summit, int state) {
  auto record = s.registry.entries.find(ReportKey("Summit route", summit));
  return record != s.registry.entries.end() &&
         KnowsFinding(record->second, state);
}
void Discover(Save& s, const std::string& subject, Vec site, int city,
              int author, int state, uint64_t ridge) {
  if (!s.strategy_mode || city < 0 || city >= int(s.owners.size())) {
    return;
  }
  const auto key = ReportKey(subject, site);
  auto [it, added] = s.registry.entries.try_emplace(key);
  if (added) {
    it->second = {.subject = subject,
                  .site = site,
                  .city = city,
                  .author = author,
                  .state = state,
                  .date = s.turn + (s.turn_steps > 0)};
    it->second.ridge = ridge;
    const auto policy = s.registry.policies.find(ReportCategory(subject));
    if (!state && policy != s.registry.policies.end()) {
      s.registry.queue.emplace(key, policy->second);
    }
  } else if (!KnowsFinding(it->second, state)) {
    it->second.readers[state] = 0;
  }
}
int InformationBid(const Save& s, const Finding& f, int buyer) {
  if (!Contact(s, buyer) || f.state != 0 || f.released < 0 ||
      f.until > s.turn || KnowsFinding(f, s.owners[buyer])) {
    return 0;
  }
  const auto& trust = s.registry.trust;
  const int score =
      trust.contains(s.owners[buyer]) ? trust.at(s.owners[buyer]) : 0;
  const auto demand =
      ObjectId(buyer, int(f.date), s.seed + int(Length(f.site)));
  if ((demand + s.turn / 12) % 5 == 0 && score < 5) {
    return 0;
  }
  int price = std::max(1, (6 + int(demand % 13)) / (1 + int(f.readers.size())));
  if (auto counter = f.counters.find(s.owners[buyer]);
      counter != f.counters.end()) {
    price = std::max(price, counter->second / (1 + int(f.readers.size())));
  }
  return s.treasury.at(buyer) >= price + 60 ? price : 0;
}
Action CounterReport(Save& s, const std::string& key, int buyer, int ask) {
  auto entry = s.registry.entries.find(key);
  if (!s.strategy_mode || s.turn_steps || entry == s.registry.entries.end() ||
      s.registry.queue.contains(key)) {
    return {false, "Report unavailable"};
  }
  auto& report = entry->second;
  const int offer = InformationBid(s, report, buyer);
  if (!offer || ask <= offer || ask > 18 || !report.readers.empty() ||
      report.counters.contains(s.owners[buyer])) {
    return {false, "One counteroffer before first disclosure"};
  }
  const int state = s.owners[buyer];
  const int goodwill =
      s.registry.trust.contains(state) ? s.registry.trust.at(state) : 0;
  const int ceiling =
      offer + int(ObjectId(state, int(report.date), s.seed) % 4) + goodwill / 5;
  const int agreed = std::min({ask, ceiling, s.treasury[buyer] - 60});
  report.counters[state] = agreed;
  report.log.push_back(StateName(s, state) + " · asked " + std::to_string(ask) +
                       " · final " + std::to_string(agreed));
  return {true, report.log.back()};
}
Action ReleaseFinding(Save& s, const std::string& key, Disclosure access,
                      int buyer, bool gift) {
  auto it = s.registry.entries.find(key);
  if (!s.strategy_mode || s.turn_steps || it == s.registry.entries.end() ||
      it->second.state != 0 || it->second.access == Disclosure::kOpen) {
    return {false, "No private rights to disclose"};
  }
  auto& f = it->second;
  if (f.until > s.turn) {
    return {false, "Exclusive license still active"};
  }
  if (s.registry.queue.contains(key)) {
    if (access == Disclosure::kSecret) {
      s.registry.queue.erase(key);
      return {true, "Publication cancelled"};
    }
    return {false, "Already on the press schedule"};
  }
  if (access == Disclosure::kOpen ||
      (access == Disclosure::kHeadline && f.released < 0)) {
    auto result = Print(s, f, access, true);
    if (result.ok) {
      s.registry.queue[key] = access;
    }
    return result;
  }
  if (access != Disclosure::kLicensed || !Contact(s, buyer) ||
      KnowsFinding(f, s.owners[buyer])) {
    return {false, "Select an uninformed partner"};
  }
  const int price = gift ? 0 : InformationBid(s, f, buyer);
  if ((!gift && !price) || s.coins > 1000000 - price) {
    return {false, "No funded offer"};
  }
  const int state = s.owners[buyer];
  s.treasury[buyer] -= price;
  s.coins += price;
  f.readers[state] = price;
  f.access = Disclosure::kLicensed;
  f.log.push_back(StateName(s, state) + " · " + std::to_string(price) +
                  " gold · " + std::to_string(s.turn));
  RecordHistory(s, "exploration", "Shared " + f.subject + " · " + f.log.back(),
                s.home_city, f.author, state, 0, price, buyer);
  return {true, f.log.back()};
}
std::string ForeignOffer(const Save& s, int city) {
  if (!Contact(s, city)) {
    return {};
  }
  for (const auto& [key, f] : s.registry.entries) {
    if (f.state != s.owners[city] || KnowsFinding(f, 0) || f.until > s.turn) {
      continue;
    }
    // Independent states keep a subset of valuable sites confidential.
    if (ObjectId(int(f.site.x), int(f.site.y), s.seed) % 4) {
      return key;
    }
  }
  return {};
}
Action BuyReport(Save& s, int city) {
  const auto key = ForeignOffer(s, city);
  if (!s.strategy_mode || s.turn_steps || key.empty() || s.coins < 12 ||
      s.treasury[city] > 999988) {
    return {false, "No affordable report"};
  }
  auto& report = s.registry.entries.at(key);
  s.coins -= 12;
  s.treasury[city] += 12;
  report.readers[0] = 12;
  report.access = Disclosure::kLicensed;
  report.log.push_back("Purchased privately · " + std::to_string(s.turn));
  RecordHistory(s, "exploration", "Acquired " + report.subject, s.home_city, -1,
                report.state, 0, 12, city);
  return {true, report.subject};
}
Action InformationDeal(Save& s, const std::string& key, int partner,
                       bool exchange) {
  if (!Contact(s, partner) || !s.registry.entries.contains(key)) {
    return {false, "No partner"};
  }
  auto& f = s.registry.entries.at(key);
  if (!exchange) {
    if (!f.readers.empty() || !InformationBid(s, f, partner)) {
      return {false, "No exclusive bid"};
    }
    auto result = ReleaseFinding(s, key, Disclosure::kLicensed, partner);
    if (!result.ok) {
      return result;
    }
    f.exclusive = s.owners[partner];
    f.until = s.turn + 120;
    f.log.back() += " · exclusive to " + std::to_string(f.until);
    return {true, f.log.back()};
  }
  const auto other = ForeignOffer(s, partner);
  if (other.empty()) {
    return {false, "No report offered"};
  }
  auto result = ReleaseFinding(s, key, Disclosure::kLicensed, partner, true);
  if (!result.ok) {
    return result;
  }
  auto& incoming = s.registry.entries.at(other);
  incoming.readers[0] = 0;
  incoming.access = Disclosure::kLicensed;
  incoming.log.push_back("Exchanged for " + f.subject + " · " +
                         std::to_string(s.turn));
  f.log.back() += " · received " + incoming.subject;
  return {true, f.log.back()};
}
void AdvanceRegistry(Save& s) {
  if (s.turn_steps != 1) {
    return;
  }
  if ((s.turn + 1) % 120 == 0) {
    for (auto& [state, value] : s.registry.trust) {
      value = std::max(0, value - 1);
    }
  }
  for (auto it = s.registry.queue.begin(); it != s.registry.queue.end();) {
    auto& f = s.registry.entries.at(it->first);
    if (Print(s, f, it->second).ok) {
      it = s.registry.queue.erase(it);
    } else {
      ++it;
    }
  }
}
void ValidateRegistry(const Save& s) {
  const int states = s.owners.size();
  for (const auto& [category, mode] : s.registry.policies) {
    if (category.empty() || category.size() > 128 ||
        (mode != Disclosure::kHeadline && mode != Disclosure::kOpen)) {
      throw std::runtime_error("Invalid disclosure policy");
    }
  }
  for (const auto& [key, mode] : s.registry.queue) {
    const auto it = s.registry.entries.find(key);
    if (it == s.registry.entries.end() || it->second.state ||
        it->second.access == Disclosure::kOpen ||
        (mode != Disclosure::kHeadline && mode != Disclosure::kOpen) ||
        (mode == Disclosure::kHeadline && it->second.released >= 0)) {
      throw std::runtime_error("Invalid publication schedule");
    }
  }
  for (const auto& [state, value] : s.registry.trust) {
    if (state <= 0 || state > states || value < 0 || value > 15) {
      throw std::runtime_error("Invalid publication trust");
    }
  }
  int prestige = 0;
  for (const auto& [key, f] : s.registry.entries) {
    if (key.empty() || key.size() > 256 || f.subject.empty() ||
        f.subject.size() > 128 || !std::isfinite(Length(f.site)) ||
        Length(f.site) > 150000 || key != ReportKey(f.subject, f.site) ||
        (f.ridge && (!f.subject.starts_with("Outcrop:") ||
                     !s.alpine.records.contains(f.ridge))) ||
        f.state < 0 || f.state > states || f.city < 0 || f.city >= states ||
        f.date < 0 || f.date > s.turn + (s.turn_steps > 0) || f.until < 0 ||
        f.until > s.turn + 120 ||
        (f.until && (!f.readers.contains(f.exclusive) || f.exclusive <= 0)) ||
        f.access < Disclosure::kSecret || f.access > Disclosure::kOpen ||
        f.released < -1 || f.released > s.turn ||
        f.log.size() > size_t(2 * states + 3) || f.editions.size() > 2 ||
        f.editions.empty() != (f.released < 0) ||
        (f.released >= 0 &&
         (!GetCitizen(s, f.reporter) || f.released < f.date)) ||
        ((f.access == Disclosure::kOpen || f.access == Disclosure::kHeadline) &&
         f.released < 0)) {
      throw std::runtime_error("Invalid discovery record");
    }
    prestige += f.access == Disclosure::kOpen && !f.state;
    for (size_t i = 0; i < f.editions.size(); ++i) {
      const auto& edition = f.editions[i];
      if (f.state || edition.publisher < 0 || edition.publisher >= states ||
          !GetCitizen(s, edition.writer) || edition.turn < f.date ||
          edition.turn > f.released ||
          (i && edition.turn <= f.editions[i - 1].turn) ||
          edition.coordinates !=
              (i + 1 == f.editions.size() && f.access == Disclosure::kOpen) ||
          (i + 1 == f.editions.size() &&
           (edition.turn != f.released || edition.writer != f.reporter))) {
        throw std::runtime_error("Invalid newspaper issue");
      }
    }
    for (auto [state, price] : f.counters) {
      if (f.state || state <= 0 || state > states || price < 1 || price > 18) {
        throw std::runtime_error("Invalid counteroffer");
      }
    }
    for (const auto& [state, price] : f.readers) {
      if (state < 0 || state > states || state == f.state || price < 0 ||
          price > 18) {
        throw std::runtime_error("Invalid discovery license");
      }
    }
  }
  if (prestige != s.registry.prestige) {
    throw std::runtime_error("Invalid scientific prestige");
  }
}
}  // namespace frontier
