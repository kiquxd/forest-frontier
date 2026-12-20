# Incomplete systems and placeholders

Current audit for the turn-based strategy redesign. These are actual remaining limits, not promised features. Use hidden raylib checks on macOS and Linux. Old world formats are intentionally unsupported.

Keep this inventory synchronized with [TODO.md](../TODO.md) and the full [manual limits](../MANUAL.md#current-limits).

## Strategic warfare

- Persistent companies issue local formation moves. There are no distant campaigns, sustained supply lines or prolonged sieges.
- Town capture requires defeating both persistent local guards and reaching the hostile hall entrance. Occupation resistance, garrisons, recapture AI and a strategic conquest campaign are absent.
- Rulers may declare war over defaults but do not mobilize, invade or send allied troops.
- There is no naval combat or transport of armies by ship.

## Defenders and resident training

- Military and service roles still use immediate assignment. Workshop qualifications and school studies take turns; beginner study allows self-instruction.
- Guards check for attacks every 1.5 seconds. Two-post patrols remain individual; fire teams are separate from marching companies.
- Casualties and captivity come from local encounters only. There is no campaign casualty simulation, prisoner transport/exchange or persistent injury model.
- Trained owned defenders can fire physical bow/crossbow projectiles using personal ammo, nearest visible hostile targeting and the complete Militia branch. They shoot only in the active area, stop when out of ammo or projectile slots, and do not restock automatically. Squad commands and strategic ranged formations remain absent.

## Population and settlement management

- Both farm-first routes reached expansion in 30 worlds. Nine of 60 runs made contact; one went hungry after danger interrupted farming. Dynamic obstacles and threats can still interrupt bounded local routes. With municipal harvesting disabled, three of 178 six-person starts missed meals between deliveries.
- Workforce and stalled-order hints use Economy hints only. Difficulty-based filtering is pending.
- Wild starter resources are equal except for four extra tundra mineral sites. Gardens are granted only at world creation. Without personal deliveries, seasonal tests found hunger in 30 of 176 towns with one worker busy. Forecasts exclude future deliveries and weather shocks. Towns and the owned production catalogue use scrolling panels; other ledger pages still use dense rows.

- Named municipal crews share aggregate yields rather than walking to individual harvest sites. A plan adds one project per turn, without multi-stage scheduling or custom contract terms. Reviews show net changes, not a transaction-by-transaction explanation. Officers have individual preferences, not factions or personal grudges.

- Houses, traditions, earned renown and hall dedications do not simulate family trees, generations, religious movements, cultural exchange or rival victory campaigns.

- Municipal production is an aggregate local activity, separate from individual gather orders and map resources. Births, households, wages, lethal starvation and deeper happiness policies remain absent. Dismissal preserves an inactive identity; wanderers are generated at towns rather than traveling there.
- Individual resettlement requires physical arrival. Group relocation, automatic gear collection and remote equipment transfers remain absent.
- Manual houses add four places and one extension adds two. Districts do not grow automatically.
- The visitor registry holds at most 128 identities. Declined unaccepted visitors can return, but accepted identities, including dead residents, are never recycled; unbounded immigration remains absent.

## Resident work and production

- Workshop attendance is checked within 112 units. Building upkeep covers workshops, but there are no shifts, local warehouse runners, productivity bonuses for artisans or separate running costs per job.
- Resident orders remain local to home-town land, with terrain loaded independently of the camera. Low/Normal/High work priority breaks equal-deadline work ties only; automatic task selection, other rare-material mining, underwater work, cross-border hiring and specialized scholar/engineer output remain absent.
- Governors can order inputs from eligible direct neighbors. Owned-town distribution remains manual outside approved orders. Independent craft targets two copies of the local specialty; only steelworking towns plan an intermediate steel batch. No general production chains or market monopolies.

## Trade, rare resources and town economy

- Prices omit route costs and individual merchant budgets. Exhibits are ledger entries, without physical gallery interiors or individual maker marks.
- Road carts lack drivers, animal care, wear, traffic queues, interception, losses and automatic rerouting. Chartered wagons wait through blockages and cannot be recalled.
- Foreign towns allocate labor and can invest in a sawmill every eighth turn until built. This is a town modifier, not a staffed physical workshop.
- The ledger keeps two complete statements. Timber sales mix hand-cut and mill output. Mill payback assumes extra buyers at recent prices and excludes construction materials. Workshop activity and charges do not establish profit per building.
- Road matching covers four staples, sorted scrap and surplus local specialties. Only consumed regional pieces yield scrap. Household use is town-wide, without individual wallets or durable belongings. Regional exports remain abstract; there are no standing caravan contracts or trading companies.
- Crisis migration covers non-ruling, non-artisan natives traveling to the player capital with sponsorship. No independent resettlement between foreign towns or household migration.
- Rare specialist orders still omit production inputs.
- Building upkeep transfers money to the regional fund. Shortfalls affect morale without persistent debt or structural decay. No wages, taxes or redistribution guarantee town liquidity.
- Outside demand uses three finite firms, one rotating tender and pooled wages. Tables measure cash only; lots are fixed. Missed sales estimate revenue less wages, not net profit. Supplier priority covers kits or a rebate only. Port orders model capacity, wages and delivery time, not overseas mines, input stocks or physical ships. No individual overseas households, firm replacement, negotiated bids beyond price, intercity banking or customizable loan schedules. Accounts group miscellaneous transfers. Long-run wealth concentration and external liquidity remain unresolved.
- Geologists survey fixed claims in the town clearing. Miners build, maintain and haul. Both professions have school courses and separate practice. There are no underground rooms, manual claim placement or claim removal. Deep output is renewable at a cost. Reserve forecasts use completed workshop inputs only, excluding exports and future orders.
- General trading lacks a complete market for crafted weapons and clothing. Owned-city road carts carry resource goods or one warehouse-product type per trip. Mixed cargo and autonomous equipment procurement remain absent.

## Diplomacy and relations between settlements

- Trade, alliance and truce offers use fixed decision rules. Other states do not negotiate alliances with each other.
- Price counters and twelve-turn truces work. Quantities, deadlines, surrender and alliance terms are fixed; sanctions and guarantees are absent.
- Tribute covers local player-controlled towns; there is no autonomous foreign subjugation or state-level political integration.
- Alliances do not establish shared defense, coordinated trade or joint policy. Unions transfer ownership without political integration.
- Visitors are generated residents with an origin town, not travelers arriving along routes. Hostility changes local positioning rather than simulating refusal or diplomatic incidents.

## City construction, walls and interiors

- Houses lack households and walkable interiors. Building animations are decorative; crafting separately checks real staff, construction does not.
- Walls and the optional eastern gate follow a predefined ring; free placement, layout editing and gate relocation remain absent. Gates use shared collision and sight rules. Dismantling a wall or gate with at least 200 HP returns four wood and one stone. Houses and workshops cannot be dismantled for salvage.
- New houses and facilities support manual placement within circular town limits. Town founding, relocation, cancellation after payment and upgrades beyond one house extension are unavailable.
- Wall damage supports local encounters, without a complete siege/destruction and rebuilding simulation.

## NPC behavior and services

- Independent artisans travel for mine work and otherwise stay at their workshops. Other foreign locals wander near home. There are no general daily schedules or workshop commutes.
- Movement updates are proximity-limited; distant foreign NPCs do not receive a full behavior simulation.
- Individual relationship memory, changing personal stories and reactions to ongoing world events are absent.
- Residents generally expose town services rather than fully separate personal shops, teachers and service economies.

## Quests and quest tracking

- The template set is small: supplies, knowledge, a town-discovery survey and five spare-item commissions (wood swords, traveler outfits, axes, potions, repair kits). Commissions consume two warehouse copies per town/type for trust; other crafted-item objectives, branching chains, multi-stage story projects and a complete balanced campaign remain absent.
- Need calculations use local stock, pending orders/shipments, accessible queued steel and abstract management-plot harvests. They do not forecast physical planting/gathering output, citizen consumption or the full production economy. Different towns can legitimately request the same goods.
- Task markers identify delivery towns, without route guidance or undiscovered survey targets. Distance sorting uses straight-line distance; rewards sort coins first and group nonmonetary rewards rather than estimating their value. Old completed/abandoned expiring tasks are pruned above 1536 records toward 1024; active escrow and permanent reward records are protected and can still fill the 2048-record cap.

## Skills, research and technology exchange

- Skills are unlocked flags, without levels, experience or specialization progression. Several milestones are generic activity counters.
- The research tree needs a scholar and six work units. State skill lessons, hospital upgrades and acquired technologies still resolve immediately. No competing discoveries or knowledge exchange.
- Town technologies are defined by type, without evolving discoveries, research competition or dynamic knowledge exchange.
- The dependency tree covers skills, research, milestones and town technologies. The Charter panel shows a five-objective victory condition. The opening guide does not cover the full campaign. A complete recipe dependency graph and multiple victory types remain absent.
- Unlock pacing and the new production/economy/population loop have functional checks, not comprehensive long-play balance validation.

## Crafting, equipment and character progression

- Tools/vessels are mostly per-resident ownership flags, not separate world instances. Duplicate copies can be stored in warehouses but one resident carries at most one of each flagged tool/vessel.
- Clothing is one full outfit, without independent garment/accessory slots. Equipment copies have no individual quality or instance properties.
- Warehouse transfers provide name search, atomic group gear/tool/vessel ownership allocation, consumable top-ups, four authored work kits and up to 16 editable saved custom kits. Kit drafts support names, weapon/clothes, up to 32 item types, individual consumable targets (1-1000) and deletion; automatic logistics/restocking remain absent. Warehouse products can ship physically between owned cities by road cart.
- State traits provide fixed modifiers, without evolving specialization or trait-specific progression.

## Player combat and enemy behavior

- Melee damage uses range/cone checks at a fixed attack phase, not collision with the animated blade throughout its trajectory.
- Enemies chase/attack/return locally, without wolf pack tactics or broader encounter coordination.
- Weapon variety mostly changes numbers and a few attack categories, without a complete distinct move set per weapon.
- There is no blocking, parrying, combo or stamina system, or complete injury/status-effect model.
- Combat aboard vessels and underwater is unavailable.

## Survival, healing and respawning

- Food supports per-turn city upkeep and personal healing/crafting. Individual hunger, thirst, sleep, temperature and lethal starvation are not simulated.
- Campfires provide local healing rather than a complete camping system.
- Medical treatment is immediate, without treatment queues, staffing, disease or persistent injuries. There is no recoverable corpse/recovery expedition or complete campaign defeat/recovery flow when no controllable residents remain.

## Boats, ships and submarines

- Local sailing and sonar still use resident equipment and shared personal hull health. Diving, underwater work and campfire placement lack strategic orders.
- Towns can have up to three automatically sited piers where the coast permits. Incoming voyages use the first pier only. The port road improves the straight depot approach without routing around local obstacles or joining the intercity road network. Each pier handles one stored resource and one cart at a time. A dry dock holds one reserve ship. Shipwrights work at the town shipyard.
- Merchant lines run 1–10 round trips between owned depots, with one resource per leg. Hiring a foreign carrier is a single order on one rowboat per eligible shipyard town. Paid jobs for your ships link two known foreign island ports for 1–5 rounds. Return loads use the same pair; no mixed cargo or pickups on unrelated routes. No player-to-player networking, general passenger service, custom freight courses or free-roaming shore parties. A blocked course waits without a diversion.
- Custom surveys cover northern waters only. Water tanks refill without a town water supply. Only the World circuit uses a wrapping sea lane. Archived charts cannot be sold. Only the captain of a timed-out expedition can escape on a raft. Fishing uses ordinary hulls. Whale and dolphin pods follow fixed seasonal paths without breeding or population loss.
- Wind, currents, soundings and storm damage affect commissioned vessels. There is no inertia, buoyancy, vessel traffic simulation or wreck recovery.

## Underwater exploration and camera

- Diving switches between two flat layers; there is no continuous depth, elevation, ballast, pressure or three-dimensional navigation/camera.
- The camera remains an isometric world view, rather than a separate depth-aware exploration system.
- Sonar reveals water cells within 1728 units along unobstructed water rays and identifies unharvested loaded rare-resource contacts. It does not propagate around land, request distant resource terrain or simulate acoustic depth, energy or noise.
- There are no walkable wreck interiors or a complete underwater ecosystem/encounter system.

## World generation, biomes and resources

- Each northern society has eight named residents, two ship slots and one foreign post. Councils manage stores, barter and pilotage rather than full mainland budgets. Knowledge trade covers three sailing manuals. Colonies hold three settlers; group evacuation requires a shared home port. Explorer houses use adoption through mentorship. The archive keeps 128 reports.
- Climbs need a dry approach within 3,000 units of a local party or 2,640 of a surveyed northern camp. Pioneer bases persist but cannot dispatch expeditions or run supply lines. Local routes branch at ledges; Caravel parties follow a single line. No free inland plotting. Mountain relief is illustrative.
- Local teams share equipment, can cache food and get help from nearby rescuers. No dedicated evacuation missions, lasting injury types, equipment repairs or regular ore freight. Hoists produce finite loads for local return and regional sale, not workshop inputs. Independent climbs use one town artisan.
- Discovery deals support a single counteroffer, private exchange, 120-turn information exclusivity and joint hoist investment. No general extraction leases, secondary trading or autonomous foreign publishers. Newspapers cover domestic discoveries and their international releases, not full state chronicles. Some field text is English only.
- Settlements occupy a finite seeded region around fixed landmarks. Distant exploration generates terrain, not an endlessly expanding settlement network.
- Lake outlines vary by world seed, but basin centers are fixed. Older worlds regenerate the new shores, so existing waterfront sites can change terrain. Atlas ridges illustrate elevation and do not block travel.
- Player roads/bridges are explicitly plotted complete routes, without maintenance, traffic capacity or territorial right-of-way negotiations. Local town paths remain generated scenery; inter-town roads are not generated automatically.
- Wild sites stay depleted. Farmers renew physical berry plots; warehouse-funded plots use timers and yield once. Greenhouses are town upgrades without a separate building. No soil fertility or warehouse spoilage; repeated harvests can accumulate large surpluses.
- Animals wander/flee locally, without breeding, food chains or persistent population simulation.
- Sea weather is separate from local daily disruptions. Express charters retain their abstract northern lanes. No visual weather, day/night cycle, caves or continuous elevation.

## Collision geometry

- Body contacts use local disc separation rather than a general rigid-body simulation. Vessels use radius footprints rather than a separate collision hull for each persistent craft.

## Map and exploration

- The globe projects surface terrain onto a sphere. Planet size changes the equatorial distance and campaign milestone, not the starting towns, victory thresholds or economic pace. Local movement and construction use flat charts.
- Close zoom flattens into a town plan. Buildings, piers, walls and built roads follow world coordinates; paths around the square and regional tree clusters are illustrative. Historical borders and strategic route overlays are missing.
- Political/economic layers show discovered towns and remembered deposits. The main view shows owned circular borders and selected orders; complete regional borders, production forecasts and army-scale strategic overlays are absent.
- Road planning supports mouse or keyboard plotting and editing existing intermediate points (move/insert/remove), with at most 64 points and 128 roads. Rebuilding requires an owned source, full exploration and the full new construction cost without refund; active freight and occupied supporting bridges block replacement. Endpoints stay fixed; controller plotting remains absent.

## Graphics, animation and audio

- Buildings have twelve facade/detail variants and fade when they occlude the player; interiors, more architectural styles and complete profession/interaction animation sets remain incomplete.
- Water has animated ripples, foam and vessel wakes; physical waves, tides and changing shores are not simulated.
- Audio provides three synthesized music loops with 1.5-second crossfades and event/ambient effects with independent volume controls and distance/pan for nearby hits, wolves and fires; a larger soundtrack and a full ambient mixing system are not implemented.

## Menus, controls and save management

- Localization is partial. Main menus, settings, core map controls, State navigation and the Knowledge tree have translations. All 15 chapters have short translated guides; the full manual remains in English. Detailed management rows, event reports, many orders, item descriptions and dialogue still use English.

- Towns stores one pending letter per sender. Trust follows town contracts, without a separate personal grudge model or comprehensive bilateral diplomatic history.

- Hidden raylib checks cover the first work order, approval, turn completion, navigation, Fleet, Option/Alt shortcuts, management tabs and a sample council proposal. Free-camera and exact-target mouse workflows, large text, longer campaigns and balance still need playtesting. Older manual-control smoke scripts require adaptation.

- The strategy HUD supports mouse and keyboard focus. A complete controller command workflow, controller remapping/text entry, screen-reader support and color customization are absent.
- History keeps all recorded events, with 512 recent entries and 32-result windows. Search scans the archive. Discovery gates town news; there is no intelligence network, complete participant graph or model-generated historical narrative.

## Persistence and content identity

- Living enemy health, position and attack state are transient; chunk regeneration/reload can reset a surviving enemy. Foreign NPC/animal movement and active projectiles are also transient.
- Each turn is one chronicle day (360 per year) and thirty seconds of simulation. Partial turns persist; transient enemies and projectiles can differ after reload. No offline progression.
- Fresh strategy worlds use schema 20 only. Older formats and development saves missing the new fleet, career or marine population records are rejected without conversion. Resident identities rely on stable NPC indices.

## Local model integration

- NPCs receive selected town facts, lesson progress for sailing questions and a keyword-matched manual excerpt. Retrieval can miss a topic. The optional Qwen LoRA is a local pilot, not bundled or validated for general use.

- Chat persists up to four completed exchanges per NPC for at most 128 NPC identities. It has no structured relationship/story memory, quest generation, authoritative negotiation or world actions. Model replies can be inaccurate; real-model conversation quality and the chat UI remain unvalidated in a game window.
- Council holds one model proposal until the turn changes. Persistent ruler initiatives use engine rules, not model inference.
- Chat input is limited to 512 UTF-8 bytes and the UI font's Latin/Cyrillic repertoire. Each request includes at most two previous exchanges; completed replies are saved up to 8192 bytes and four exchanges per NPC. There is one pending local-model request at a time; drafts, partial/failed replies and exchanges beyond the 128-NPC memory cap are not persisted.

## Release and distribution

- Apple Silicon foreground input and audio still need validation. The local server has been tested on M4 with short requests; sustained performance during play remains unverified. macOS app packaging/signing and a complete distribution workflow remain absent.
- Linux and macOS arm64 source setup are available, but there is no standalone relocatable package: assets/content/default writable paths remain bound to the checkout at build time. System packages must be installed separately.
- Downloads use HTTPS, curl success and a GGUF header check for the model, without pinned checksums or complete model validation. The model URL tracks upstream main. Existing dependencies and font files are reused without checksum verification.

## Navigation and autonomous movement

- Surface routes remain bounded to approximately 900 units per local plan, including company orders. No autonomous long-distance travel or road discovery.
- Collision-aware local connectors use bounded loaded-terrain searches. Freight selects a deterministic existing-road graph route, without general off-road or hierarchical world routing.
- There is no hierarchical routing or automatic handling of distant blocked destinations.
- Off-camera work/freight use a bounded cache of 512 service chunks and at most 256 queued events per simulation step. Missing admitted terrain delays turn preparation without advancing time; excess service demand waits and rotates during resolution. Work/freight advance only on turns; offline progression is absent.
