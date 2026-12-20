#ifndef FOREST_FRONTIER_SRC_DISCOVERIES_HPP_
#define FOREST_FRONTIER_SRC_DISCOVERIES_HPP_

#include "gameplay.hpp"

namespace frontier {
void Discover(Save& save, const std::string& subject, Vec site, int city,
              int author, int state = 0, uint64_t ridge = 0);
bool KnowsFinding(const Finding& finding, int state);
bool KnownState(const Save& save, int state);
std::string ReportCategory(const std::string& subject);
bool KnowsRoute(const Save& save, Vec summit, int state);
int InformationBid(const Save& save, const Finding& finding, int buyer);
Action CounterReport(Save& save, const std::string& key, int buyer, int ask);
Action ReleaseFinding(Save& save, const std::string& key, Disclosure access,
                      int buyer = -1, bool gift = false);
void AdvanceRegistry(Save& save);
Action InformationDeal(Save& save, const std::string& key, int partner,
                       bool exchange);
std::string ForeignOffer(const Save& save, int city);
Action BuyReport(Save& save, int city);
void ValidateRegistry(const Save& save);
}  // namespace frontier
#endif
