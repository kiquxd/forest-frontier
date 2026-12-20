# Forest Frontier development checklist

This is the working backlog, not a release schedule. Checkboxes describe unfinished work. The first seven sections are in priority order. Supporting work and technical debt follow them.

Keep unfinished parts when splitting a task. Remove completed work only after validation. When behavior changes, update [Current limits](MANUAL.md#current-limits) and [the implementation audit](ai/PLACEHOLDERS.md) in the same change. Git history records completed work.

## Development order

1. [Governors and independent rulers](#1-governors-and-independent-rulers) — expand planning and review; correspondence deferred.
2. [Local production and logistics](#2-local-production-and-logistics) — supply chains, specialty markets and recurring road trade.
3. [People, professions and education](#3-people-professions-and-education) — careers and regional schools.
4. [Diplomacy and political memory](#4-diplomacy-and-political-memory) — supply agreements and relations between independent states.
5. [World history and state identity](#5-world-history-and-state-identity).
6. [Legends, dynasties and culture](#6-legends-dynasties-and-culture).
7. [Military campaigns](#7-military-campaigns) — deferred.

## 1. Governors and independent rulers

Governors propose named crews and one new project per turn. Plans include stock targets, workshop orders, direct-road purchases and active-area building sites. Five independent permissions last up to 20 turns. The player can edit, discuss, reopen or bulk-approve plans. Reviews compare crew, expenses, sales and net stock movements. Governors, treasurers and marshals hold persistent offices. Independent objectives have a 16-turn review horizon.

- [ ] Extend the municipal crew from aggregate yields to separate physical work sites and coordinated multi-project schedules. Negotiate custom supply terms.
- [ ] Link each forecast deviation to specific deliveries, missed shifts and competing sales. Distinguish external events from an official's forecast errors.
- [ ] Extend adviser preferences to personal political relationships and rival factions. Extend ruler objectives to competition for market share and alternative supply networks.
- [ ] **Deferred: correspondence.** Replace the single pending letter per sender with prioritized correspondence. Explain withdrawn offers and keep urgent requests visible. Test refusals, ignored letters and simultaneous requests from one town.

## 2. Local production and logistics

All eight regional crafts use staffed local workshops. Independent towns replenish their specialty up to two copies, including inbound supply. Governors and independent towns can buy inputs from independent neighbors on direct roads. Independent buyers can also bid on surplus native specialties through the road market.

### Staffed production

- [ ] Add illness to attendance checks and display linked inbound, production and outbound stages for a remote request.
- [ ] Trace a batch from reserved inputs through production, freight, exhibits and final allocation. Show who owns it and where it is without counting an allocation twice.
- [ ] Add underground rooms and passages to mines.
- [ ] Allow manual siting and removal of town claims. Relics have a port order but no domestic production chain.
- [ ] Extend workshop operations to local runners, per-job running costs beyond building upkeep and specialized tasks for scholars and engineers.
- [ ] Extend automatic work selection beyond equal-deadline priority ties. Support underwater jobs and cross-border hiring without silently replacing explicit targets.

### Moving people and goods

- [ ] Automate the journey before individual resettlement and add group relocation. Show travel time, destination housing, supplies and vacancies. Recheck eligibility at the destination warehouse.
- [ ] Link production and resupply requests to cart IDs. Show departure and estimated arrival, including waiting time.
- [ ] Add safe rerouting, road repair and a recall or settlement policy for blocked chartered wagons. Test ownership changes during a diversion. Ordinary carts already support returns; blocked cargo and escrow are retained.
- [ ] Support mixed loads, loading queues, traffic capacity, assigned drivers, animal care, wear, interception and losses. Track which shipment satisfied each request.
- [ ] Add automatic equipment procurement, local collection and replenishment for residents, work kits and guards. Remote transfers must travel before they become available. Preserve atomic group allocation.
- [ ] Validate a mine → smelter → workshop → buyer chain. Remove the artisan, close a bridge, save mid-delivery and reopen the route. Each finished piece must arrive once.

### Trade and town economies

- [ ] Extend stock and inbound-cargo pricing to expected consumption, route costs and individual merchant budgets and inventories.
- [ ] Generalize the staffed steel → seal chain to other intermediate recipes and demand-based recipe selection.
- [ ] Add maker marks, quality and physical galleries to regional goods. Keep exhibited copies unavailable for sale or shipment.
- [ ] Extend the paid sawmill modifier to staffed, physically placed foreign workshops.
- [ ] Trace sold output and consumed inputs to their producing facilities before reporting realized per-building profit. The two-period ledger currently provides activity, charges and a conditional mill estimate.
- [ ] Extend road matching beyond four staples, scrap and native specialties. Include exports and future jobs in reserve forecasts. Replace abstract regional exports where a physical buyer and route are known.
- [ ] Extend salvage beyond consumed specialties and wall/gate dismantling. Houses and workshops cannot yet be dismantled.
- [ ] Extend town-wide specialty consumption to individual household budgets and durable possessions. Keep player allocations explicit and protect exhibits.
- [ ] Add recurring caravan routes and trading companies with assigned carts, cargo limits, payment terms and explicit rules for missed deliveries.
- [ ] Add markets for crafted weapons, clothing, tools and supplies. Account for quality, actual local copies and pending deliveries when deciding what to buy.
- [ ] Extend building upkeep to structural decay and debt. Model wages and taxes as transfers between named accounts. Investigate long-term insolvency in towns cut off from trade.
- [ ] Forecast demand from food consumption, work orders, physical planting and harvests, workshop inputs and outputs, accepted orders and cargo already in transit. Distinguish estimates from usable stock. Multiple towns may legitimately need the same goods.
- [ ] Measure returns on starting capacity and idle buildings after the [auction and upkeep probe](ai/AUCTION_BENCH.md). Investigate missed bills on 100001, 100003 and 100004. Measure specialty profit and competition with road traffic enabled.
- [ ] Compare cash tiers with asset-based eligibility and scaled lot sizes. Check margins including input costs, buyer liquidity (Academy on 814013), missed deliveries and persistent access by poor towns on long runs. Test other privileges and concurrent competing buyers against the matched baseline.
- [ ] Model overseas extraction, raw inventories and vessels for port orders. Model households beyond pooled wages and firm replacement after insolvency without passive cash refills.
- [ ] Expand the single rotating tender, itemize miscellaneous account flows, negotiate credit schedules and support intercity lending beyond the two shipwright notes.
- [ ] Integrate external express charters with physical piers and crewed ships. Extend single foreign rowboat orders to standing contracts and more hulls. Extend bounded depot lines to quay endpoints and mixed cargo.
- [ ] Allow freight pickups along unrelated voyages beyond the current two-island jobs and optional reverse loads. Support combining consignments in a hold.

## 3. People, professions and education

Workshop attendance, lessons, tutors, personal practice and qualification thresholds are active. Research needs a scholar on site. A joining town keeps its artisan, practice and reserved order.

- [ ] Extend personal proficiency to gatherers, builders, dedicated teachers, engineers, healers and guards. Replace immediate military and service training with attended lessons.
- [ ] Add a career timeline joining employment, training, moves, injuries, captivity and deeds across changes of government.
- [ ] Make proficiency affect workshop productivity as well as eligibility. Add shifts, staffing forecasts and replacement planning.
- [ ] Connect research and state milestones to teaching and workshop achievements rather than generic activity counts.
- [ ] Support evolving town expertise, competing discoveries and negotiated knowledge exchange. Extend the dependency tree to recipe inputs, workstations and qualifications.
- [ ] Test replacement of a working artisan after death, dismissal or captivity, including a reload during the pause.

## 4. Diplomacy and political memory

Rulers initiate trade, relief, alliances and truces. Deliveries and defaults affect trust; repeated defaults can trigger war. A declined request is not a broken commitment.

- [ ] Keep structured memory for each state pair and each ruler. Link aid, gifts, refusals, deals, broken promises, aggression and peace to the original events. Distinguish personal grudges from state policy after succession.
- [ ] Extend contract memory to future prices, guarantees and willingness to cooperate. Compare otherwise identical neighbors with different histories.
- [ ] Extend two-round price counters to quantities, deadlines, concessions and guarantees.
- [ ] Extend timed truces to renewable agreements, breach terms, sanctions, embargoes, ultimatums and reparations. Show which routes, markets and obligations change.
- [ ] Let independent states change alliances, coordinate trade, establish joint policy and request mutual defense. Model foreign tribute, subjugation, surrender and political integration after a union.
- [ ] Turn cross-border visits and refusals into actual journeys and diplomatic incidents. Extend freight access rules to these journeys.
- [ ] Give rivals campaign objectives and reactions to progress toward Charter and League. Test competing victories and continued play.

## 5. World history and state identity

The chronicle retains recorded events and ownership snapshots. Search combines town, state, person and text filters. Discovery gates public town news.

- [ ] Generalize the commonwealth and town crowns to states with movable capitals, former names and multiple independent territories.
- [ ] Derive ownership intervals from sovereignty events and audit both sides of transfers, treaties and battles.
- [ ] Audit missing chronicle entries for population changes, education, construction, production milestones, shortages, deliveries and treasury transfers. Record each significant outcome once when it takes effect.
- [ ] Extend the two-state, two-town, one-person event format to participant lists, typed results and multiple causes. Preserve links between jobs, cargo and payments after queues are pruned.
- [ ] Index archive searches and add date ranges. Extend discovery checks to delayed news, private negotiations and military intelligence in history and model prompts.
- [ ] Extend the long chronicle test from an ownership transfer to a playable siege followed by liberation.

## 6. Legends, dynasties and culture

- [ ] Extend seeded founders, houses and traditions with former states, dynasties, explorers, inventors, commanders, wars and treaties. Reconcile them with the starting map and relationships.
- [ ] Extend personal renown from crafting, discoveries, deliveries and combat to verified historical firsts and collective deeds.
- [ ] Track family connections, succession, schools of thought and reputation across generations. Distinguish historical facts, local traditions and conflicting accounts.
- [ ] Extend factual resident profiles and filtered life stories to multiple perspectives grounded in linked events, without exposing hidden information.
- [ ] Extend town-hall dedications to ships, other buildings, towns and monuments. Link each dedication to the person and their deeds.
- [ ] Develop regional identities, beliefs, customs and cultural exchange. Show how conquest, migration, trade and shared history affect them.

## 7. Military campaigns

Deferred. Local guard companies, formation destinations, rations, personal ammunition, capture, ransom and persistent deaths already work.

- [ ] Connect marching companies to fire teams, group patrols and coordinated orders. Maintain formation during travel, not just at destination.
- [ ] Add sustained supply lines, replacements, readiness and transport. Account for civilian labor lost to mobilization.
- [ ] Let foreign rulers mobilize, invade, send allies, retreat and attempt recapture. Test a severed supply route.
- [ ] Extend local guard and hall capture into prolonged sieges, rebuilding, occupation, garrisons, resistance, liberation and territorial victory conditions.
- [ ] Add persistent injuries, prisoner transport, exchange and recovery beyond local encounters.
- [ ] Add naval battles, embarkation, convoy protection, interception and amphibious landings after independent vessels and cargo holds.
- [ ] Verify that mobilization and alliance intervention never create free troops, money, ammunition or cargo. Record both sides of combat.

## Supporting systems and longer-term gaps

- [ ] Extend the six-world delivery and crafting runs to more starts, including planting and expansion beyond the initial boundary. The journey test uses deterministic weather. Forecasts omit weather shocks and future deliveries.
- [ ] Extend readable, grouped layouts beyond Towns and the owned production catalogue. Check small windows, long labels and large text.
- [ ] Benchmark the optional Qwen adapter against the base model on held-out questions, including topic changes, inland starts and incomplete lessons. Improve multilingual manual retrieval beyond keyword matches.

### Population, construction and public services

- [ ] Connect residents to homes and households. Extend sponsored crisis migration to independent destinations and households. Model births, housing demand and district growth. Manual house placement already works: a completed house adds four places and an extension adds two.
- [ ] Make visitors travel from their origin rather than appear at the destination. Show expected arrivals and the effect of lost access, food or housing. Preserve declined, accepted, dismissed and dead identities correctly.
- [ ] Extend morale beyond food to safety, housing, employment and living conditions. Define the consequences of prolonged deprivation and how towns recover.
- [ ] Assign real builders to construction sites. Support founding and relocating towns, cancellation after payment with explicit recovery rules, building upgrades and additional residential expansion.
- [ ] Allow wall layout editing, free segment placement and gate relocation. Preserve shared collision and sight rules, occupied-gate safety, repair costs and road access.
- [ ] Add usable interiors and connect shops, schools, hospitals and workshops to individual providers, opening hours and queues.
- [ ] Replace wandering with destination-based routines and work animations. Represent distant activity through bounded simulation; reconcile positions and assignments when a town becomes visible.

### Projects, progression and equipment

- [ ] Expand supply, discovery, teaching and spare-item commissions into branching, multi-stage projects. Add objectives for more crafted goods and consequences for missed deadlines.
- [ ] Add route guidance to delivery targets without revealing undiscovered survey sites. Offer travel-time sorting and clearer comparisons of monetary and nonmonetary rewards.
- [ ] Separate completed task history from the live board. Prevent the 2,048-record limit from blocking new work without dropping escrow, pending contracts or permanent reward evidence.
- [ ] Improve winter resilience outside farm-first starts: 30/176 towns went hungry with one worker busy and no personal deliveries. Monitor short gaps between deliveries (3/178 six-person starts on Hold) and compare farm surpluses with demand and trade.
- [ ] Hide workforce capacity warnings and stalled-order hints by difficulty, respecting the Economy hints setting.
- [ ] Validate later guide goals and recovery after interruptions. In 60 farm-first starts nine made contact and one went hungry after danger interrupted farming. Extend guidance to road shipments, foreign contracts and victory.
- [ ] Replace tool and vessel ownership flags where separate copies need distinct locations or properties. Add item quality, garment and accessory slots without breaking counted inventory or consuming weapons on attack.
- [ ] Develop state traits through campaign choices while keeping shared bonuses distinct from individual backgrounds and professional skills.

### Encounters, survival and recovery

- [ ] Improve melee hit timing and weapon-specific moves. Evaluate blocking, parrying, stamina, combinations and status effects within the order-driven combat system.
- [ ] Coordinate wolves and hostile groups beyond individual chase, attack and return behavior. Support encounters aboard ships and underwater.
- [ ] Extend city food and personal healing with individual hunger, thirst, sleep, temperature, camp use and prolonged starvation consequences.
- [ ] Add staffed medical services, treatment queues, illness, persistent wounds and recovery time. Define rescue expeditions and the defeat or succession flow when no controllable resident remains.

### Vessels and underwater exploration

- [ ] Allow site selection and incoming berth choice at multi-pier ports. Route port roads around obstacles and connect them to the road network. Extend single-lot storage and single-cart handling. Reconcile local personal vessels with commissioned hulls.
- [ ] Extend fixed landings to free-roaming shore parties. Add general passenger service, custom freight courses and diversion around blocked lanes. Support strategic diving, underwater work and camp placement orders where appropriate.
- [ ] Add town water supplies and archived chart trading. Extend captain-only raft rescues, ordinary fishing hulls and fixed seasonal pod migrations to multi-person recovery, dedicated fishing vessels and population dynamics.
- [ ] Extend local vessel avoidance to reroute around blocked channels. Add inertia and buoyancy while preserving local 2D collision geometry.
- [ ] Investigate depth, ballast, pressure and camera presentation beyond the two current layers. Treat any change to the underlying geometry as a separate design decision.
- [ ] Extend sonar beyond loaded contacts and straight unobstructed rays. Account for terrain availability, acoustic reach, energy and noise. Add wreck exploration and underwater encounters.

### Terrain, navigation and maps

- [ ] Connect sea weather to local conditions. Explorer households track adoption through mentorship, not biological relationships. Voyage charts retain 128 reports.
- [ ] Expand three-settler colonies and mixed-home evacuation logistics. Extend the northern councils beyond eight postings, two hulls, one post, bilateral pilotage and three sailing manuals to mainland-scale government and technology markets.
- [ ] Extend persistent pioneer bases with expedition dispatch and supply lines. Add inland plotting and branching Caravel routes beyond bounded dry approaches. Rendered mountain relief is illustrative rather than surveyed.
- [ ] Extend local aid and caches to dispatched rescue, injury treatment, individual gear, repairs and regular ore freight into workshop production. Independent teams currently use one artisan.
- [ ] Extend single-round discovery counters, private exchange, information exclusivity and joint hoists to broader concessions, secondary trade and foreign publishing. Complete state chronicles and field translations.
- [ ] Model soil fertility. Replace abstract management-plot timers with staffed work while preserving exact harvesting and planting targets. Greenhouses currently apply town-wide.
- [ ] Extend town-level daily risks and seasonal yields to moving weather fronts, visible weather and a day/night cycle. Add persistent wildlife populations, breeding and predator-prey behavior. Explore caves and elevation without silently changing local collision rules.
- [ ] Design multi-leg travel beyond local movement range. Combine existing road routes and bounded local connectors; surface blocked destinations, transit rights and route changes.
- [ ] Preserve safe road replacement and bridge occupancy checks while adding maintenance, traffic limits, negotiated rights of way and controller plotting. Distinguish local scenery from usable freight roads.
- [ ] Stress-test off-camera work and freight beyond the service cache and event budget. Verify fair progress, no duplicate work and no time advance while required terrain is unavailable.
- [ ] Improve crowded movement, local separation, narrow gates and vessel contacts. Keep collision checks consistent with movement previews and actual route execution.
- [ ] Check waterfront sites and routes against regenerated lake shores in existing worlds. Lake centers remain fixed; atlas relief does not block ordinary travel.
- [ ] Scale regional geography beyond the fixed starting towns. Replace illustrative town paths and regional tree clusters with surveyed geometry. Show historical and current borders, supply routes, production forecasts, threatened roads and military movements subject to discovery and visibility.

### Local model and NPC conversations

- [ ] Retrieve relevant personal, diplomatic and historical facts instead of relying on the last two chat exchanges. Keep the bounded conversation cache separate from the durable world record.
- [ ] Extend Council's single recommendation to ranked alternatives with evidence, costs and risks. Recheck each option in C++ at approval time.
- [ ] Schedule proactive advice and ruler requests through the existing asynchronous inference slot. Prioritize player interactions, deduplicate requests and reject stale replies after a turn, ownership change or reload.
- [ ] Extend malformed and stale proposal tests to model outages, timeouts, fabricated terms in otherwise valid replies and contradictory advice. Check that direct diplomacy and turn resolution remain available.
- [ ] Exercise repeated Council and NPC conversations in one long session with a local model. Improve text entry, glyph coverage, truncation and recovery from interrupted replies.

### Presentation, controls and accessibility

- [ ] Finish Russian, French, Spanish, Italian and Portuguese translations for remaining management rows, reports, complex order messages, item descriptions, dialogue and the full manual beyond its 15 short guides. Check long labels, variable quantities and keyboard hints in each language.

- [ ] Extend architectural variation, interiors, profession-specific animation and interaction feedback. Make occupied workshops, waiting workers and stalled cargo distinguishable at a glance.
- [ ] Improve waves, tides and shoreline presentation. Expand the soundtrack and ambient mix while retaining independent volume controls and positional effects.
- [ ] Exercise free-camera movement, exact-target mouse orders, large text and nested menu dismissal beyond the Economy → Production smoke. Update old manual-control smoke workflows for strategy commands. Preserve keyboard focus, shortcut bindings and modal isolation.
- [ ] Complete controller navigation, remapping, text entry and map plotting. Add screen-reader support, configurable colors and alternatives to color-only status indicators.

### Persistence, balance and distribution

- [ ] Persist surviving enemies, active attacks, projectiles and relevant animal or NPC state across reload and chunk eviction. Compare interrupted battles with uninterrupted runs.
- [ ] Protect durable person and content references from roster or content reordering. Validate new historical links, ownership records and pending transactions on save and load.
- [ ] Extend the seeded 100-turn reload comparison beyond final nation state, event count, stocks, budgets and morale to blocked shipments, research, workforce bottlenecks and both victory routes. Report the first divergent turn.
- [ ] Validate foreground input and audio on Apple Silicon when explicitly arranged. Measure sustained model use alongside play on macOS and Linux. Keep automated game checks hidden and isolated from real saves and desktop input.
- [ ] Package relocatable Linux and macOS builds with assets and writable paths independent of the checkout. Complete macOS app signing and clean-machine installation checks.
- [ ] Pin the model revision and checksums for models, fonts and other downloads. Verify cached files, reject incomplete downloads and test interrupted installation without touching saved worlds.

## Intentional constraints

These are not missing features.

- Planning is untimed. Only explicit turns advance simulation: 300 steps of 0.1 game seconds. No offline catch-up or progress from time spent in menus.
- The visitor registry intentionally holds up to **128 visitor identities**. This is not a global population cap or a town's housing limit. Do not recycle accepted identities, including dead residents.
- Current worlds use atomic schema-20 saves only. Reject obsolete formats without migration, backups or silent resets. Preserve stable content IDs and persistent dead or dismissed identities.
- Local collision stays in 2D. Keep authoritative changes on the main thread, generation on the existing worker and distant simulation bounded. Broader simulation changes need an explicit design decision.
- The engine owns outcomes and the closed money ledger. Model text is optional, fallible and non-authoritative. The full chronicle must not depend on retaining every prompt or chat message.
- Use English as the default and fallback on macOS and Linux. Default to windowed mode.
