#ifndef FOREST_FRONTIER_SRC_EXCHANGE_HPP_
#define FOREST_FRONTIER_SRC_EXCHANGE_HPP_

#include <array>
#include <string>
#include <vector>

#include "gameplay.hpp"
#include "json.hpp"

namespace frontier {
void OpenExchange(Save& save);
void CloseAccounts(Save& save);
void FinishExchange(Save& save);
void PlanExchange(Save& save, int city);
bool FieldWorker(const Save& save, int city, int npc);
int64_t OutsideCash(const Save& save);
nlohmann::json WriteExchange(const Exchange& exchange);
void ReadExchange(const nlohmann::json& data, Save& save);
enum class Desk { kTender, kAccounts, kWorks, kTrade, kCredit, kCount };
struct ExchangeLine {
  std::string title, detail;
  std::string first{}, action{}, second{}, alternative{};
  Desk desk{Desk::kTender};
};
using Headlines = std::array<ExchangeLine, static_cast<int>(Desk::kCount)>;
Headlines ExchangeHeadlines(const Save& save, int city);
std::string MillOutlook(const Save& save, int city);
std::vector<ExchangeLine> ExchangeReport(const Save& save, int city);
Action ExchangeOrder(Save& save, int city, const std::string& action);
}  // namespace frontier
#endif
