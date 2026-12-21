# Auction access and wealth concentration — 2026-12-19

## Surface shipping fixture

2026-12-20: after specialists, pier facilities and northern camps, the paired, holdout, stress, road market and industry campaign CSVs matched the research-hull baseline byte for byte. Repeated all five comparisons after adding inland provisions and freshwater searches; again identical. Across 503, 42, 742019, 814013, 12233 and 90321, upgraded ports delivered 45,680 stone. Paid freight completed eight rounds for 264 gross gold. These controls do not measure profitability of new facilities: the construction fixture checks exact local charges and reloads, then restores its pre-expansion state for the long run. Separate production tests cover all six hull recipes, worker attendance, missing inputs, knowledge and closed money supply.

The 40k loops in `exchange_tests --shipping-stress` resolve ports only. A rowboat carries five stone at a time from Pineford to Saltwater Wharf and gets a refit on every return. A qualified crew and a large starting inventory isolate transport from production and market demand. The test checks the money supply and the combined stone in both warehouses and in transit after every step. Delivery precedes the return, so one additional consignment can arrive by the cutoff.

The shorter foreign freight trials use the same seeds. Two independent island markets start with surpluses of wood and stone. The player requests one extra gold per outward load and signs for two rounds with backhaul. The following gross fees include departure advances and delivery balances, before provisions, wear and ship losses. These are controlled contract tests, not a profitability estimate.

| Seed | Paid rounds | Gross fees | Final hull |
| ---: | ---: | ---: | ---: |
| 503 | 2 | 62 | 34% |
| 42 | 2 | 66 | 48% |
| 742019 | 1 | 31 | 18% |
| 814013 | 1 | 33 | 53% |
| 12233 | 1 | 41 | 53% |
| 90321 | 1 | 31 | 27% |

Four automatic departures were suppressed below 60% hull. With the 10% full-load penalty the sample went from ten paid rounds (328 gold) to eight (264). Altered arrival dates change storm exposure. Upgraded piers delivered 45,680 stone instead of 45,965 across six 40k runs. Separate branches check refusal, failed pickup, late settlement, wrecks before and after the advance, and reload. A single-leg variant advances `FinishTurnEconomy` through return and checks the ledger each turn.

### Domestic shipping at 40k turns

| Seed | Returns at 40k | Stone delivered | Repair wood | Fish consumed |
| ---: | ---: | ---: | ---: | ---: |
| 503 | 1363 | 6815 | 1835 | 2128 |
| 42 | 1362 | 6815 | 1835 | 2097 |
| 742019 | 1363 | 6820 | 1805 | 2098 |
| 814013 | 1362 | 6815 | 1832 | 2109 |
| 12233 | 1346 | 6730 | 1766 | 2186 |
| 90321 | 1342 | 6715 | 1832 | 2154 |

## Physical road market

### Physical mine claims and haulage

Comparing the town-level model below with physical claims on the same six connected seeds. The market fixture keeps synthetic cart terrain, restores building collisions for miners and advances their movement in 0.1-second steps. Separate scheduler tests cover real service terrain and loading an ore cart from a save.

| Turn | Delivered before / now | Short bills before / now |
| ---: | ---: | ---: |
| 100 | 31 / 31 | 0 / 0 |
| 500 | 110 / 110 | 0 / 0 |
| 1,000 | 205 / 205 | 1 / 1 |
| 5,000 | 825 / 822 | 19 / 19 |
| 10,000 | 1,468 / 1,456 | 58 / 59 |
| 40,000 | 4,164 / 4,133 | 328 / 316 |

All 4,133 shipments arrived by 40k, including 808 scrap loads. No low-food observations in the connected sample. At 10k seed 42 had one additional short bill. At 40k the largest delivery decreases were 407 to 381 on 742019 and 574 to 557 on 90321. These are intercity shipments, not mine cart trips.

The first fine-grid implementation left miners blocked. A survey in town 11 on 100002 reproduced a repeated blocked step. Anchor the grid on the worker, test edge midpoints and enforce city bounds during search. The regional test now exercises a survey and extraction in every town on all 30 seeds. Roadless 10k hungry town-days fell from 14,142 in the failed implementation to the original 16. Short bills and defaults matched the town-level baseline at 10k (12,571 / 71) and 40k (12,163 / 15). Zero-cash days were 438,110 and 426,755 respectively. Global money and external flows reconciled.

### Mining, steel and secondary materials

Six seeds, same three towns and two fixture roads as below. `freight_tests --market-stress` also runs the matched disconnected controls. The intermediate 10k runs delivered 362 loads with prospecting, 1,070 after staffed steel production and 1,487 with scrap trading. The final rules also include the short iron charge, port orders and reserve policy.

| Turn | Delivered | Specialty | Scrap | Short bills without / with roads |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 31 | 20 | 0 | 0 / 0 |
| 500 | 110 | 93 | 6 | 0 / 0 |
| 1,000 | 205 | 168 | 25 | 5 / 1 |
| 5,000 | 825 | 644 | 146 | 34 / 19 |
| 10,000 | 1,468 | 1,139 | 277 | 92 / 58 |
| 40,000 | 4,164 | 3,281 | 815 | 436 / 328 |

Specialty and scrap counts are dispatches. One wagon was still traveling at 10k; all had arrived at 40k. No low-food observations. At 10k the disconnected control on 42 rose from 49 to 50 short bills. The connected case improved from 43 to 25 on 42 and stayed at 33 on 814013. At 40k those two worlds still had 150 and 178 short bills respectively. Availability of minerals does not guarantee solvency.

| Connected towns at 40k | Mined | Completed job inputs | Recovered | Remelting loss | Warehouse stock |
| --- | ---: | ---: | ---: | ---: | ---: |
| Iron | 783 | 3,655 | 2,720 | 544 | 136 |
| Copper | 180 | 82 | 0 | 0 | 21 |
| Crystal | 18 | 0 | 0 | 0 | 18 |
| Steel | 0 | 1,673 | 1,355 | 271 | 24 |

These are activity counters, not a material balance: starting stock, external flows, smelted steel, reserved inputs and products are separate. The fixture has no crystal-consuming craft. Global money and wagon counts are checked each turn.

Roadless economy controls: across 30 worlds at 10k, short bills moved from 12,573 to 12,571 and zero-cash town-days from 438,274 to 438,154. Across six at 40k, short bills moved from 12,165 to 12,163, zero-cash town-days from 426,831 to 426,779 and awards from 1,672 to 1,682. Hungry town-days, home misses and defaults were unchanged at both horizons.

### With household consumption

Same paired scenario as below, cumulative counts across six connected worlds:

| Turn | Delivered | Specialty loads | Partial bills before / after consumption |
| ---: | ---: | ---: | ---: |
| 100 | 31 | 20 | 0 / 0 |
| 500 | 115 | 95 | 1 / 0 |
| 1,000 | 196 | 156 | 5 / 1 |
| 5,000 | 327 | 275 | 34 / 23 |
| 10,000 | 346 | 293 | 91 / 76 |

231 deliveries after turn 500 versus four previously. All loads arrived; no low-food observations. Partial bills on 42 fell from 48 to 43 and on 814013 from 43 to 33. The other four seeds still had none. Only 19 deliveries after turn 5,000. At turn 10,000 all sampled towns had zero imported pieces. In each world town 3 retained one native piece, below the export threshold. Its next job lacked two iron in five worlds or one steel on 12233. These snapshots identify a production constraint, not a complete explanation of the slowdown.

### Before household consumption

`freight_tests --market` compares the same six seeds with and without two fixture roads linking towns 0, 1 and 3. It advances real cart ticks on synthetic terrain, checks money and cart counts each turn, and counts partial bills in those three towns. No player grant or migration acceptance is simulated. The separate campaign, paired, holdout and stress outputs matched their roadless baselines byte for byte.

| Turn | Delivered | Specialty loads | Partial bills without / with roads |
| ---: | ---: | ---: | ---: |
| 100 | 30 | 19 | 0 / 0 |
| 500 | 55 | 44 | 0 / 1 |
| 1,000 | 56 | 45 | 5 / 5 |
| 5,000 | 58 | 47 | 34 / 34 |
| 10,000 | 59 | 47 | 91 / 91 |

All 59 loads arrived. Seed 42 moved from 49 partial bills to 48; 814013 moved from 42 to 43. The other four had none. No low-food observations at the fixture threshold. Only four additional deliveries after turn 500: these runs do not establish sustainable demand. A stricter per-piece prior-surplus cap reduced traffic to 18 loads without improving aggregate bill counts.

## Industry and local repairs

Matched campaign runs, 30 worlds at 10k and six at 40k. Partial bills are town billing events. Leader share is the mean of each world's largest town share.

| Policy | Partial 10k | Partial 40k | Leader 40k |
|---|---:|---:|---:|
| Staged tenders baseline | 12,573 | 12,165 | 19.01% |
| One spare hand, directive floors | 12,723 | 12,300 | 14.80% |
| Spare pairs, ordinary reserves | 12,636 | 12,215 | 17.05% |
| Also protect another export lot | 12,628 | 12,212 | 17.18% |
| Also limit exporters to projected shortfalls | 12,573 | 12,165 | 19.01% |

The extra-lot variant cut 40k paid upkeep by 157,353 but lost 170,153 regional sales. Reject routine conversion for exporters. Final `campaign`, `--balance-paired`, `--balance-holdout` and `--balance-stress` output matched the pre-industry files byte for byte. This measures no aggregate benefit and does not exercise manual workshop closures. Focused fixtures cover surplus repairs with exports disabled, cash-short versus solvent export plans, persistence and workshop restart accounting.

## Campaign results

Build `cmake --build build-macos-arm64 --target auction_probe -j5`. Run `build-macos-arm64/auction_probe campaign` for the live rules and `build-macos-arm64/auction_probe base` for the original unrestricted baseline. The campaign arm observes opening and closing decisions without replacing bids or prices. All other modes below are historical counterfactuals. The home town is automated in the fixture only. The six long worlds overlap the 30 short worlds; do not add their cumulative totals. Awarded contracts can have collections pending at the cutoff.

| Metric | Base 10k | Campaign 10k | Base 40k | Campaign 40k |
|---|---:|---:|---:|---:|
| Awards | 2184 | 2149 | 1616 | 1672 |
| Winning towns per world | 7.53 | 21.17 | 19.50 | 27.00 |
| Largest supplier share | 30.73% | 13.19% | 12.67% | 9.68% |
| Bottom cohort's share after 1k | 12.13% | 19.04% | 14.03% | 11.38% |
| Top cohort's share after 1k | 40.45% | 32.48% | 28.76% | 31.06% |
| Largest town cash share | 9.59% | 9.98% | 18.43% | 19.01% |
| Warehouse lots collected | 6256 | 6159 | 4693 | 4835 |
| Missed collections | 215 | 207 | 143 | 169 |
| Minimum closing firm cash | 1132 | 1096 | 1051 | 883 |
| Combined closing firm cash | 105653 | 104142 | 20149 | 18773 |
| Partial upkeep payments | 12579 | 12573 | 12162 | 12165 |

Intermediate campaign runs after timed bidding, demand checks and priority respectively: 6,163 / 6,157 / 6,159 lots at 10k and 4,846 / 4,835 / 4,835 at 40k. The opening Small table, stock checks at phase boundaries and live supplier decisions differ from the earlier `history` simulation. At 10k the final automated home was in the upper half in 13/30 worlds, with 76 partial home bills and 16 insufficient-meal town-days across all towns. At 40k there were zero partial home bills and 15 insufficient-meal town-days. Simulation excludes expansion, active-area gameplay and moving road freight.

| Seed, 40k | Base lots | Campaign lots | Shipwrights / Weavers / Academy cash | Largest town cash share |
|---|---:|---:|---|---:|
| 42 | 733 | 772 | 1103 / 1084 / 940 | 24.64% |
| 742019 | 837 | 818 | 1097 / 1075 / 1053 | 15.08% |
| 814013 | 790 | 819 | 1098 / 1071 / 883 | 18.39% |
| 12233 | 823 | 829 | 1067 / 1088 / 1015 | 20.58% |
| 90321 | 778 | 811 | 1086 / 1071 / 932 | 19.36% |
| 503 | 732 | 786 | 1075 / 1080 / 955 | 16.02% |

At 40k, 363 raises yielded 27 original-tier and 273 lower-tier awards; 63 lapsed. Total incremental bonuses paid were 1,038 coins, excluding the existing public market premium. All 31 earned rights were used: 25 discounts and six rebates. Copper grew by 169 lots, reeds by seven, wood fell by 34. More towns participated in wins, but the early poor cohort's advantage did not persist. Firm liquidity remains lower, especially the Academy. The missed-sale cap excludes raw procurement costs and does not guarantee positive margins.

[Tender window](../artifacts/19_12_2026-18_39/tender.png) · [Supplier choice](../artifacts/19_12_2026-18_39/priority.png)

## Earlier experiments

These are counterfactuals, not campaign rules. Build `cmake --build build-macos-arm64 --target auction_probe -j5` and run `build-macos-arm64/auction_probe MODE`. Each CSV contains one row per town at turns 1,000 and 10,000, plus turn 40,000 on the original six seeds. The other seeds are 100001–100024. Use the same binary and event tape in every arm.

The fixture follows `strategy_tests --balance-paired`: automatic home approvals and exchange policy, no expansion, active-area gameplay or moving road freight. It checks conservation of money and nonnegative local stocks and cash every turn. Wealth means cash, including state coins for the home town. It excludes assets. Amounts are cumulative cash flows, not margins after valuing goods. The tender column is external trade less net insured charters plus kit purchases; the no-award arm checks that the residual is zero. Ranking by town cash at turn 1,000 defines the top and bottom floor(N/4) cohorts in each world for the subsequent 9,000 turns. Ties use city order.

For table eligibility only, use trailing mean cash over up to 90 turns, frozen at opening. Rotate tables with boundaries 100/250/500/1000. Keep prices, goods, frequency and bond unchanged. Strict uses one table, overlap admits neighbors, mixed reopens to all if under two nearby bids. Pair scores delivery trust per buyer, neutral excludes reputation from scoring, soft caps positive pair trust at +1 and retains penalties. Hybrid combines mixed and soft. Staged tries the exact tier first, expanding to adjacent tiers and then all until there are two bids or the pool is exhausted. The game still revalidates stock and awards the contract. Off removes all bids. Land suppresses new sea charters only. Flat adjusts the posted starting district charge to 10 after commitment; plans still quote normal upkeep. It is a sensitivity test, not a fully repriced campaign.

| Mode | Awards 10k | Winning towns/world | Largest award share | Rich/poor award shares after 1k | Awards 40k | Largest wealth share 40k |
|---|---:|---:|---:|---:|---:|---:|
| base | 2184 | 7.53 | 30.73% | 40.5/12.1% | 1616 | 18.43% |
| off | 0 | 0 | — | — | 0 | 20.06% |
| land | 2184 | 7.23 | 31.46% | 40.4/12.8% | 1725 | 18.94% |
| strict | 1542 | 12.13 | 18.60% | 29.7/25.7% | 1424 | 20.27% |
| overlap | 2032 | 9.63 | 23.70% | 36.6/17.0% | 1575 | 18.67% |
| mixed | 2184 | 9.87 | 25.55% | 36.3/15.4% | 1626 | 18.84% |
| pair | 2184 | 11.37 | 23.63% | 38.1/10.8% | 1618 | 18.83% |
| soft | 2184 | 16.00 | 16.23% | 32.2/12.3% | 1624 | 19.14% |
| hybrid | 2184 | 18.93 | 13.85% | 34.5/14.2% | 1615 | 19.69% |
| staged | 2184 | 21.17 | 13.03% | 32.8/18.3% | 1617 | 19.52% |
| neutral | 2184 | 24.60 | 9.30% | 26.9/14.9% | 1628 | 19.54% |
| flat | 2184 | 7.53 | 30.68% | 43.4/9.9% | 1616 | 12.64% |

Award counts are totals; largest shares are averages of per-world maxima, not necessarily the same town. On seed 42 Quiet Glade ends at 2016 with or without auctions. Base: opening 150 + regional sales 42574 − operations and mill 29785 − upkeep 10870 + tender 131 − imports 184. Runner-up Black Palisade sold 136 more but paid 1031 more upkeep. Flat reduces the peak share on this seed from 25.03% to 12.73% but raises 40k partial bills across six seeds from 12162 to 12610. Staged improves supplier access, not aggregate equality. The experiment does not simulate customized contracts or alternative rewards.

## Downward-only admission

Both variants keep staged scoring. At close, admit the named table and add one lower tier at a time until there are two submitted bids (`down`) or one (`vacant`), or Micro is reached. Never admit a higher tier, retry or compensate. One valid bid can win. The engine rechecks eligibility after filtering. The CSV's single-bid, missed-lot and excluded-round counters are cumulative world totals repeated on each town row; count them once per world.

| Mode | Awards 10k | Winners/world | Largest award share | Rich/poor shares | Single bids 10k | Missed lots 10k | Awards 40k | Largest wealth share 40k |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| staged | 2184 | 21.17 | 13.03% | 32.8/18.3% | 0 | 219 | 1617 | 19.52% |
| down | 2114 | 20.93 | 13.34% | 33.0/19.0% | 72 | 197 | 1606 | 19.48% |
| vacant | 2113 | 20.87 | 14.69% | 33.2/18.6% | 168 | 189 | 1603 | 20.27% |

At 10k `down` excluded every submitted bid in 70 rounds: 64 Micro (39 by turn 1,000), five Small and one Medium. At 40k the six worlds had 38 such rounds, not just 11: the net award difference also reflects changed subsequent bids and availability. On seed 42 the 40k leader held 24.99% staged, 25.26% down and 29.46% vacant. Prefer `down` for the next prototype if protecting lower tables is the goal. These findings do not establish lower wealth concentration.

## Timed procurement and urgency

These six probe modes use standing bids before weather instead of a single closing snapshot. Days 1–4 are reserved for the named tier. At day 5 the issuer may improve the price for all bids; days 5–8 remain exclusive. Days 9–12 admit one lower tier per day while fewer than two bids exist. No upward access or rescue. The same funded bonus follows the contract and is paid only for delivered lots, on top of existing market terms. The probe adjusts the award before collections, not campaign UI or history. It models suppliers willing to release one discretionary lot per extra coin, retaining the municipal stock target and three lots at bid time. No physical reservation before collection.

`clock` has no new premium. `scale` raises below two bids, `empty` only at zero, `price` uses scale without the supplier response. All three offer +1 for one or two lots of raw plus finished cover and +2 at zero. Every actual raise saw zero cover. `one` and `history` require zero bids and zero cover; `one` offers +1, `history` raises that to +2 if the same buyer's previous non-embargoed tender yielded fewer than three lots, including zero awards. World counters are repeated on each town row. Sum wood, reeds and copper for tender lots only; delivered also includes charters.

| Mode | Awards / lots / bonus 10k | Awards / lots / bonus 40k | Missed lots 40k | Lowest firm cash 40k |
|---|---:|---:|---:|---:|
| clock | 2118 / 6079 / 0 | 1606 / 4644 / 0 | 162 | 1069 |
| price | 2116 / 6073 / 4040 | 1603 / 4635 / 2420 | 162 | 848 |
| scale | 2123 / 6093 / 4060 | 1673 / 4843 / 2728 | 164 | 787 |
| empty | 2122 / 6087 / 3362 | 1672 / 4834 / 1624 | 170 | 884 |
| one | 2118 / 6083 / 1675 | 1652 / 4780 / 808 | 164 | 992 |
| history | 2120 / 6088 / 1966 | 1672 / 4837 / 1044 | 167 | 932 |

History vs clock at 40k: +193 lots across six worlds, +191 copper, +6 reeds, −4 wood. All six improved. Of 366 raises, 98 were +2; 46 had a bid by day eight, 34 ended with an original-tier winner, 262 with a lower-tier winner, 70 unawarded. Partial bills rose 12163 to 12167. At 10k the gain was only nine lots for 1966 bonus coins. This is gross bonus expenditure, not incremental procurement cost or profit. Test targeted scarcity and margin checks before applying the policy broadly. No evidence here that four exclusive turns are optimal.

## Proposed sequence

1. Attribute cash and stock costs per building, worker and shipment. Price opening capacity consistently in previews and settlement; test returns on additional capacity and idle-site costs separately.
2. Prototype an asset-aware rating resistant to treasury shuffling. Freeze eligibility at publication. Test staged access with scaled lot sizes, security and explicit reopening dates.
3. Keep supplier reliability per buyer separate from state diplomacy and credit. Compare capped bonuses, decay and penalties for non-delivery. Show bid rejection reasons.
4. Drive purchasing from outstanding commitments, stock cover, manufacturing and demand. Compare buyer budgets and empty tenders against the fixed rotation.
5. Add privilege tenders with limited slots and expiring benefits. Charge actual fees, reserve promised stock and value cash versus discounts, priority or credit. Test overlaps, breach and expiry.
6. Add competing buyers with partially overlapping needs and bilateral exclusivity only by agreement. Test competitive bidding, import substitution and loss of one supplier.

Repeat matched 30-world runs and six long runs per economic change. Track participation, signed versus fulfilled contracts, rich/poor access, city concentration, payment shortfalls, stocks and outside liquidity, then validate promising changes with physical freight and independent weather draws.
