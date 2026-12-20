# Forest Frontier manual

[Field manual (F1)](content/manual.md) · [Illustrated tour](#illustrated-tour) · [Installation](#installation) · [Local model](#optional-local-model) · [Current limits](#current-limits) · [Developer reference](#developer-reference)

For step-by-step instructions, start with [First turns](content/manual.md#first-turns), [Farming](content/manual.md#farming) and [Town plans](content/manual.md#town-plans). The [controls](content/manual.md#controls) chapter lists the shortcuts.

## Illustrated tour

### Running a town

Take your time planning. When you end a turn, residents walk to work, workshops use local supplies and wagons carry goods between towns. A deal only helps if the cargo gets there.

Drag with the left or middle mouse button to pull the terrain along with the pointer. **Settings → Interface** adjusts drag sensitivity (25–200%) and optional inertia for the local view, flat atlas and globe. Choose **Apply** to save.

Each turn represents 18 days. Five turns make a season and twenty make a year. The six campaign lengths span 50, 500, 1,000, 2,500, 5,000 and 12,500 years. Survey ships and northern voyages cover more distance per turn in short campaigns. The six distance multipliers are 10, 8, 7, 6, 5 and 4, from shortest to longest. They also apply to inland surveys, but mountain parties climb and descend at walking pace. Weather, rest and food determine when they return.

Use **Stop** or **X** to cancel a selected resident's order. To train a Farmer, learn Gathering, select a workbench or school in Production and choose **Training → Approach**. Wait for arrival, then choose **Study Farmer**. Assign **Work → Gather berries** separately. The opening guide checks supplies before suggesting the next goal, so a shortage can bring an earlier reminder back.

The [top-right menu](screens/navigation.png) groups actions under **State**, **Economy**, **Knowledge**, **World** and **Chronicles**. Reopen the optional [First 50 turns](screens/opening.png) guide from **Knowledge** or with **Option / Alt + Z**. Hold **Option / Alt** for shortcuts and **Shift** for the route grid. Toggle forecasts in **Settings → Interface → Economy hints**.

**Economy → Construction** lists housing, town upgrades, ongoing construction and facilities. Select a card for its illustration, costs and missing requirements. On town land, **Build here** opens the catalogue with the location pinned for preview. Confirm the building on the map. The frost-proof greenhouse is a town-wide upgrade without a map site.

Expand **State → Residents → Professions** for personal practice counters and the work that advances each skill. **Production → Training** shows the same progress at the selected workplace. Four practice points advance one level, up to level 3 (Master). Use `--panel-smoke professions` to inspect a resident with several qualifications.

Give a resident a job. Open [Towns](screens/towns.png) with **N** to compare the plan and workforce, or **C** to inspect recipes by workshop. **Space** opens pending plans. On the last one, **Approve & end turn** starts the turn. **Keep orders** skips municipal production.

Watch **Free crew** after assigning work. A gatherer with no reachable sites still holds their job. Select them and use **Stop** to release them. Below three turns of food the town may suggest a worker to free. Only you can cancel their order.

Each resident eats one berry or fish per turn. New home towns start with two ripe cultivated bushes for up to six residents, three for seven or more. Open [Farming in the tutorial](screens/seven-lesson.png) for [training, harvests and winter care](content/manual.md#farming). Train before picking so the bushes regrow. Keep Balanced on and aim for five turns of food.

Select someone on the [map](screens/skin-world.png) and open [State → Residents → Appearance](screens/skin-gallery.png). Each resident keeps their own face and unlocks looks through personal training. Their choice also appears in [conversations](screens/skin-chat.png). Looks are cosmetic; equipment is separate.

### Maps and exploration

Choose a planet for a **1k, 10k, 20k, 50k, 100k or 250k** turn campaign. The target turn records a milestone; you can keep playing.

Press **M** to rotate the [3D globe](screens/survey-globe.png). Zoom in to see [mountain ranges and lakes](screens/survey-region.png) or click any town to inspect its [street plan](screens/survey-city.png). **Enter** opens the nearest town, **T** cycles towns and **G** opens the local chart. The surface map is open from turn one. Visits still matter for diplomacy and discoveries.

Every town starts with six trees, two stone sites, two wild berry bushes and an iron deposit. Tundra towns have two extra iron deposits, copper and crystal. Gather from five sites to learn Craftsmanship. Ore requires a pickaxe and the relevant technology.

### Ships and expeditions

Open **World → Fleet → Port & voyages** and use **+** to build up to three piers per town. **Port works** adds a road, warehouse, crane and dry dock in stages. Train dockworkers to move goods, swap ships or send a captain to negotiate an island union.

**Follow** tracks a ship through each turn. Full holds reduce sailing distance by 10%. Research **Navigation school**, train a captain as **Navigator** and build a dedicated survey ship. Plot up to six stations or sail north to make camp and search for fresh water.

Open **Ocean log** to meet [northern partners](screens/new-survey-partners.png), rescue a [stranded captain](screens/survey-raft.png) or send a barque [around the world](screens/survey-world.png). Ordinary ships can bring back sailing manuals, run colony supply lines and evacuate settlers together.

**Mountaineering.** Prospect from a northern camp, train a Mountaineer at school and send a Caravel on a [summit expedition](screens/new-survey-ascent.png). Watch the food reserve, order a descent or earn a [first ascent](screens/new-survey-summit.png).

Press **F6** to switch between the [whole mountain](screens/ridge.png) and [camp](screens/ridge-camp.png). Select climbers to see their health and skills. First ascents leave a [permanent base](screens/ridge-base.png) on the way down. **F7** opens the [illustrated discovery archive](screens/discoveries.png). Sell a survey, negotiate a joint hoist or publish an [announcement](screens/newspapers.png) without coordinates.

[Six research ships](screens/research-fleet.png) · [Two piers and a lighthouse](screens/port-works.png) · [Northern landfall](screens/camp.png)

With **Trading**, fit a larger hold, schedule return loads with **Line**, or use **Hire carrier** for imports and pier pickups. Visit two foreign ports and open **Jobs → Negotiate** to agree on freight, advance and deadline. Funds stay frozen until the ship moves with cargo. The carrier earns an advance then and the balance on delivery, even if late. The buyer bears cargo loss.

### Menus and keyboard controls

Choose a founding trait in **New game** to set your state's banner. Browse **Saved worlds** for a local map, or press **F2** for the full summary.

Choose **Settings → Language → Apply** for English, Russian, French, Spanish, Italian or Portuguese. PgUp/PgDn switch settings tabs. Press **F1** for the illustrated [field manual](content/manual.md). Turn the pages with ←/→ or jump between chapters with ↑/↓.

Press **K** for the Knowledge map. Select a seal with the arrow keys to highlight its connections and inspect requirements. Enter starts an available lesson or research project.

[![Knowledge map with skill seals and highlighted dependencies](screens/design-knowledge.png)](screens/design-knowledge.png)

| Main menu | Town planning |
| --- | --- |
| [![Start a new world](screens/readme-home.png)](screens/readme-home.png) | [![Review a governor's plan](screens/readme-towns.png)](screens/readme-towns.png) |
| **Production** | **Trade** |
| [![Choose a workshop recipe](screens/production.png)](screens/production.png) | [![Inspect a signed supply contract](screens/readme-award.png)](screens/readme-award.png) |
| **Founding a state** | **Field manual** |
| [![Choose a founding trait and banner](screens/readme-newgame.png)](screens/readme-newgame.png) | [![Read the mining chapter](screens/readme-manual.png)](screens/readme-manual.png) |

## Current limits

- Local routes are bounded. Changing obstacles or danger can interrupt travel and delay food deliveries.
- Staffing and stalled-order hints follow the Economy hints switch, without difficulty-based filtering.
- Forecasts exclude future deliveries and weather shocks. Towns and Production use scrolling panels; other ledger pages still use dense rows.

Development is ongoing. Combat is local, some trade is abstract and older save formats are unsupported.

<details>
<summary>All gameplay and technical limitations</summary>

#### Strategic warfare

- Persistent companies issue local formation moves. There are no distant campaigns, sustained supply lines or prolonged sieges.
- Town capture requires defeating both persistent local guards and reaching the hostile hall entrance. Occupation resistance, garrisons, recapture AI and a strategic conquest campaign are absent.
- Rulers may declare war over defaults but do not mobilize, invade or send allied troops.
- There is no naval combat or transport of armies by ship.

#### Defenders and resident training

- Military and service roles still use immediate assignment. Workshop qualifications and school studies take turns; beginner study allows self-instruction.
- Guards check for attacks every 1.5 seconds. Two-post patrols remain individual; fire teams are separate from marching companies.
- Casualties and captivity come from local encounters only. There is no campaign casualty simulation, prisoner transport/exchange or persistent injury model.
- Trained owned defenders can fire physical bow/crossbow projectiles using personal ammo, nearest visible hostile targeting and the complete Militia branch. They shoot only in the active area, stop when out of ammo or projectile slots, and do not restock automatically. Squad commands and strategic ranged formations remain absent.

#### Population and settlement management

- Named municipal crews share aggregate yields rather than walking to individual harvest sites. A plan adds one project per turn, without multi-stage scheduling or custom contract terms. Reviews show net changes, not a transaction-by-transaction explanation. Officers have individual preferences, not factions or personal grudges.

- Houses, traditions, earned renown and hall dedications do not simulate family trees, generations, religious movements, cultural exchange or rival victory campaigns.

- Municipal production is an aggregate local activity, separate from individual gather orders and map resources. Births, households, wages, lethal starvation and deeper happiness policies remain absent. Dismissal preserves an inactive identity; wanderers are generated at towns rather than traveling there.
- Individual resettlement requires physical arrival. Group relocation, automatic gear collection and remote equipment transfers remain absent.
- Manual houses add four places and one extension adds two. Districts do not grow automatically.
- The visitor registry holds at most 128 identities. Declined unaccepted visitors can return, but accepted identities, including dead residents, are never recycled; unbounded immigration remains absent.

#### Resident work and production

- Workshop attendance is checked within 112 units. Building upkeep covers workshops, but there are no shifts, local warehouse runners, productivity bonuses for artisans or separate running costs per job.
- Resident orders remain local to home-town land, with terrain loaded independently of the camera. Low/Normal/High work priority breaks equal-deadline work ties only; automatic task selection, other rare-material mining, underwater work, cross-border hiring and specialized scholar/engineer output remain absent.
- Governors can order inputs from eligible direct neighbors. Owned-town distribution remains manual outside approved orders. Independent craft targets two copies of the local specialty; only steelworking towns plan an intermediate steel batch. No general production chains or market monopolies.

#### Trade, rare resources and town economy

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

#### Diplomacy and relations between settlements

- Trade, alliance and truce offers use fixed decision rules. Other states do not negotiate alliances with each other.
- Price counters and twelve-turn truces work. Quantities, deadlines, surrender and alliance terms are fixed; sanctions and guarantees are absent.
- Tribute covers local player-controlled towns; there is no autonomous foreign subjugation or state-level political integration.
- Alliances do not establish shared defense, coordinated trade or joint policy. Unions transfer ownership without political integration.
- Visitors are generated residents with an origin town, not travelers arriving along routes. Hostility changes local positioning rather than simulating refusal or diplomatic incidents.

#### City construction, walls and interiors

- Houses lack households and walkable interiors. Building animations are decorative; crafting separately checks real staff, construction does not.
- Walls and the optional eastern gate follow a predefined ring; free placement, layout editing and gate relocation remain absent. Gates use shared collision and sight rules. Dismantling a wall or gate with at least 200 HP returns four wood and one stone. Houses and workshops cannot be dismantled for salvage.
- New houses and facilities support manual placement within circular town limits. Town founding, relocation, cancellation after payment and upgrades beyond one house extension are unavailable.
- Wall damage supports local encounters, without a complete siege/destruction and rebuilding simulation.

#### NPC behavior and services

- Independent artisans travel for mine work and otherwise stay at their workshops. Other foreign locals wander near home. There are no general daily schedules or workshop commutes.
- Movement updates are proximity-limited; distant foreign NPCs do not receive a full behavior simulation.
- Individual relationship memory, changing personal stories and reactions to ongoing world events are absent.
- Residents generally expose town services rather than fully separate personal shops, teachers and service economies.

#### Quests and quest tracking

- The template set is small: supplies, knowledge, a town-discovery survey and five spare-item commissions (wood swords, traveler outfits, axes, potions, repair kits). Commissions consume two warehouse copies per town/type for trust; other crafted-item objectives, branching chains, multi-stage story projects and a complete balanced campaign remain absent.
- Need calculations use local stock, pending orders/shipments, accessible queued steel and abstract management-plot harvests. They do not forecast physical planting/gathering output, citizen consumption or the full production economy. Different towns can legitimately request the same goods.
- Task markers identify delivery towns, without route guidance or undiscovered survey targets. Distance sorting uses straight-line distance; rewards sort coins first and group nonmonetary rewards rather than estimating their value. Old completed/abandoned expiring tasks are pruned above 1536 records toward 1024; active escrow and permanent reward records are protected and can still fill the 2048-record cap.

#### Skills, research and technology exchange

- Skills are unlocked flags, without levels, experience or specialization progression. Several milestones are generic activity counters.
- The research tree needs a scholar and six work units. State skill lessons, hospital upgrades and acquired technologies still resolve immediately. No competing discoveries or knowledge exchange.
- Town technologies are defined by type, without evolving discoveries, research competition or dynamic knowledge exchange.
- The dependency tree covers skills, research, milestones and town technologies. The Charter panel shows a five-objective victory condition. The opening guide does not cover the full campaign. A complete recipe dependency graph and multiple victory types remain absent.
- Unlock pacing and the new production/economy/population loop have functional checks, not comprehensive long-play balance validation.

#### Crafting, equipment and character progression

- Tools/vessels are mostly per-resident ownership flags, not separate world instances. Duplicate copies can be stored in warehouses but one resident carries at most one of each flagged tool/vessel.
- Clothing is one full outfit, without independent garment/accessory slots. Equipment copies have no individual quality or instance properties.
- Warehouse transfers provide name search, atomic group gear/tool/vessel ownership allocation, consumable top-ups, four authored work kits and up to 16 editable saved custom kits. Kit drafts support names, weapon/clothes, up to 32 item types, individual consumable targets (1-1000) and deletion; automatic logistics/restocking remain absent. Warehouse products can ship physically between owned cities by road cart.
- State traits provide fixed modifiers, without evolving specialization or trait-specific progression.

#### Player combat and enemy behavior

- Melee damage uses range/cone checks at a fixed attack phase, not collision with the animated blade throughout its trajectory.
- Enemies chase/attack/return locally, without wolf pack tactics or broader encounter coordination.
- Weapon variety mostly changes numbers and a few attack categories, without a complete distinct move set per weapon.
- There is no blocking, parrying, combo or stamina system, or complete injury/status-effect model.
- Combat aboard vessels and underwater is unavailable.

#### Survival, healing and respawning

- Food supports per-turn city upkeep and personal healing/crafting. Individual hunger, thirst, sleep, temperature and lethal starvation are not simulated.
- Campfires provide local healing rather than a complete camping system.
- Medical treatment is immediate, without treatment queues, staffing, disease or persistent injuries. There is no recoverable corpse/recovery expedition or complete campaign defeat/recovery flow when no controllable residents remain.

#### Boats, ships and submarines

- Local sailing and sonar still use resident equipment and shared personal hull health. Diving, underwater work and campfire placement lack strategic orders.
- Towns can have up to three automatically sited piers. Each has one home berth and up to five guest berths as works progress. Water and draft constrain access. Incoming warehouse deliveries still use pier 1. Port roads do not route around obstacles or join the intercity network. Each pier handles one stored resource and one cart at a time. A dry dock holds one reserve ship.
- Merchant lines run 1–10 round trips between owned depots, with one resource per leg. Hiring a foreign carrier is a single order on one rowboat per eligible shipyard town. Paid jobs for your ships link two known foreign island ports for 1–5 rounds. Return loads use the same pair; no mixed cargo or pickups on unrelated routes. No player-to-player networking, general passenger service, custom freight courses or free-roaming shore parties. A blocked course waits without a diversion.
- Custom surveys cover northern waters only. Water tanks refill without a town water supply. Only the World circuit uses a wrapping sea lane. Archived charts cannot be sold. Only the captain of a timed-out expedition can escape on a raft. Fishing uses ordinary hulls. Whale and dolphin pods follow fixed seasonal paths without breeding or population loss.
- Ships steer around nearby hulls and wait for suitable berths. Local avoidance cannot guarantee passage through a blocked channel. There is no inertia, buoyancy or wreck recovery.

#### Underwater exploration and camera

- Diving switches between two flat layers; there is no continuous depth, elevation, ballast, pressure or three-dimensional navigation/camera.
- The camera remains an isometric world view, rather than a separate depth-aware exploration system.
- Sonar reveals water cells within 1728 units along unobstructed water rays and identifies unharvested loaded rare-resource contacts. It does not propagate around land, request distant resource terrain or simulate acoustic depth, energy or noise.
- There are no walkable wreck interiors or a complete underwater ecosystem/encounter system.

#### World generation, biomes and resources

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

#### Collision geometry

- Body contacts use local disc separation rather than a general rigid-body simulation. Vessels use radius footprints rather than a separate collision hull for each persistent craft.

#### Map and exploration

- The globe projects surface terrain onto a sphere. Planet size changes the equatorial distance and campaign milestone, not the starting towns, victory thresholds or economic pace. Local movement and construction use flat charts.
- Close zoom flattens into a town plan. Buildings, piers, walls and built roads follow world coordinates; paths around the square and regional tree clusters are illustrative. Historical borders and strategic route overlays are missing.
- Political/economic layers show discovered towns and remembered deposits. The main view shows owned circular borders and selected orders; complete regional borders, production forecasts and army-scale strategic overlays are absent.
- Road planning supports mouse or keyboard plotting and editing existing intermediate points (move/insert/remove), with at most 64 points and 128 roads. Rebuilding requires an owned source, full exploration and the full new construction cost without refund; active freight and occupied supporting bridges block replacement. Endpoints stay fixed; controller plotting remains absent.

#### Graphics, animation and audio

- Buildings have twelve facade/detail variants and fade when they occlude the player; interiors, more architectural styles and complete profession/interaction animation sets remain incomplete.
- Water has animated ripples, foam and vessel wakes; physical waves, tides and changing shores are not simulated.
- Audio provides three synthesized music loops with 1.5-second crossfades and event/ambient effects with independent volume controls and distance/pan for nearby hits, wolves and fires; a larger soundtrack and a full ambient mixing system are not implemented.

#### Menus, controls and save management

- Localization is partial. Translations cover menus, settings, core map controls, State navigation, the Knowledge tree, resident work orders, routes and group priorities. All 15 chapters have short translated guides; the full manual remains in English. Some management rows, event reports, complex order messages, item descriptions and dialogue still use English.

- Towns stores one pending letter per sender. Trust follows town contracts, without a separate personal grudge model or comprehensive bilateral diplomatic history.

- Hidden raylib checks cover the first work order, approval, turn completion, navigation, Fleet, Option/Alt shortcuts, management tabs and a sample council proposal. Free-camera and exact-target mouse workflows, large text, longer campaigns and balance still need playtesting. Older manual-control smoke scripts require adaptation.

- The strategy HUD supports mouse and keyboard focus. A complete controller command workflow, controller remapping/text entry, screen-reader support and color customization are absent.
- History keeps all recorded events, with 512 recent entries and 32-result windows. Search scans the archive. Discovery gates town news; there is no intelligence network, complete participant graph or model-generated historical narrative.

#### Persistence and content identity

- Living enemy health, position and attack state are transient; chunk regeneration/reload can reset a surviving enemy. Foreign NPC/animal movement and active projectiles are also transient.
- Partial turns persist; transient enemies and projectiles can differ after reload. No offline progression.
- Fresh strategy worlds use schema 20 only. Older formats and development saves missing the new fleet, career or marine population records are rejected without conversion. Resident identities rely on stable NPC indices.

#### Local model integration

- NPCs receive selected town facts, lesson progress for sailing questions and a keyword-matched manual excerpt. Retrieval can miss a topic. The optional Qwen LoRA is a local pilot, not bundled or validated for general use.

- Chat persists up to four completed exchanges per NPC for at most 128 NPC identities. It has no structured relationship/story memory, quest generation, authoritative negotiation or world actions. Model replies can be inaccurate; real-model conversation quality and the chat UI remain unvalidated in a game window.
- Council holds one model proposal until the turn changes. Persistent ruler initiatives use engine rules, not model inference.
- Chat input is limited to 512 UTF-8 bytes and the UI font's Latin/Cyrillic repertoire. Each request includes at most two previous exchanges; completed replies are saved up to 8192 bytes and four exchanges per NPC. There is one pending local-model request at a time; drafts, partial/failed replies and exchanges beyond the 128-NPC memory cap are not persisted.

#### Release and distribution

- Apple Silicon foreground input and audio still need validation. The local server has been tested on M4 with short requests; sustained performance during play remains unverified. macOS app packaging/signing and a complete distribution workflow remain absent.
- Linux and macOS arm64 source setup are available, but there is no standalone relocatable package: assets/content/default writable paths remain bound to the checkout at build time. System packages must be installed separately.
- Downloads use HTTPS, curl success and a GGUF header check for the model, without pinned checksums or complete model validation. The model URL tracks upstream main. Existing dependencies and font files are reused without checksum verification.

#### Navigation and autonomous movement

- Surface routes remain bounded to approximately 900 units per local plan, including company orders. No autonomous long-distance travel or road discovery.
- Collision-aware local connectors use bounded loaded-terrain searches. Freight selects a deterministic existing-road graph route, without general off-road or hierarchical world routing.
- There is no hierarchical routing or automatic handling of distant blocked destinations.
- Off-camera work/freight use a bounded cache of 512 service chunks and at most 256 queued events per simulation step. Missing admitted terrain delays turn preparation without advancing time; excess service demand waits and rotates during resolution. Work/freight advance only on turns; offline progression is absent.

</details>

## Installation

Install a C++20 compiler, CMake 3.20+, Make, Python 3 and curl. On Apple Silicon, use Xcode Command Line Tools and a native terminal.

```sh
git clone https://github.com/kiquxd/forest-frontier.git
cd forest-frontier
./scripts/install.sh
./scripts/run.sh --no-model
```

Setup downloads dependencies and runs the tests. You can play offline afterwards.

<details>
<summary>Platform setup, optional local dialogue model and troubleshooting</summary>

### Requirements

**Linux x86_64 is the previously tested setup; a native macOS arm64 source build is also provided.** You need a C++20 compiler, CMake 3.20+, a build tool such as Make, Bash, curl, tar and Python 3. Optional model setup also needs Git and a C compiler. Playing requires a working graphical session and OpenGL drivers; this is a desktop game.

For example, install the basic tools on Ubuntu/Debian:

```sh
sudo apt install build-essential cmake curl git python3
```

Or on Fedora:

```sh
sudo dnf install gcc gcc-c++ make cmake curl git python3
```

The setup script downloads the official raylib 5.5 Linux x86_64 binary. On macOS it downloads raylib 5.5 sources and builds them against the native Apple frameworks. On other platforms (including Linux ARM), provide a native raylib 5+ installation discoverable by CMake; those setups have not been validated here. The installer does not run sudo or install system packages.

### Build and play

Clone the repository:

```sh
git clone https://github.com/kiquxd/forest-frontier.git
cd forest-frontier
```

For the complete setup, including the local model:

```sh
./scripts/install.sh --with-model
./scripts/run.sh
```

This downloads the game dependencies, builds the game and local inference server, downloads Qwen, and runs the game tests. The launcher then starts both processes. System tools listed above must already be installed.

For a smaller setup with all current gameplay mechanics and no inference server:

```sh
./scripts/install.sh
./scripts/run.sh --no-model
```

Setup downloads missing dependencies and the font, builds the game in Release mode and runs the tests. Completed downloads are reused. Saves and settings are preserved. Initial setup requires internet access; normal play is offline after setup.

Build parallelism defaults to four jobs. For a machine with less available memory:

```sh
BUILD_JOBS=2 ./scripts/install.sh
```

### macOS arm64 (Apple Silicon)

Use a native arm64 terminal with Xcode Command Line Tools (`xcode-select --install`), CMake 3.20+, curl and Python 3. CMake and Python can be installed with `brew install cmake python` if needed. The build uses Apple's C/C++ compiler and SDK; a separate raylib installation is unnecessary.

```sh
./scripts/build-macos-arm64.sh
./scripts/run.sh --no-model
```

The first command downloads dependencies, builds a Release executable at `build-macos-arm64/forest_frontier` with `CMAKE_OSX_ARCHITECTURES=arm64`, and runs automated tests. It never opens the game. The second command starts the game for manual testing. Regular `install.sh` and `bootstrap.sh` also select this build directory on Apple Silicon; Linux keeps `build/`. `BUILD_JOBS` controls parallelism. `GAME_BINARY` overrides the launcher's executable; `FRONTIER_BUILD_DIR` overrides the regular setup's build directory.

The native arm64 Release build, automated tests and hidden gameplay rendering have been exercised on Apple Silicon. The checkout-based executable uses the existing asset, content, save and settings paths. No model download or server build is needed for normal play.

### Optional local model

To install the llama.cpp server and **Qwen3-1.7B Q4_K_M**, then launch both processes:

```sh
./scripts/install.sh --with-model
./scripts/run.sh
```

The model download is approximately **1.11 GB**, plus server source and build files. An interrupted model download remains a `.part` file and can be resumed by rerunning setup. Allow additional RAM for inference; actual usage and performance depend on your machine and thread count. The model is required for generated chat replies and optional for all authoritative gameplay mechanics.

The joint launcher waits for a healthy `forest-npc` server, opens the game, and stops its own server when the game exits. A compatible server already running on the selected port is reused and left running. Default port: `8080`; model threads: `4`; startup timeout: `120` seconds.

```sh
LLM_PORT=8081 LLM_THREADS=2 ./scripts/run.sh --startup-timeout 180
LLM_ADAPTER=/path/to/compatible-lora.gguf ./scripts/run.sh
./scripts/run.sh --model /path/to/another.gguf
./scripts/run.sh --no-model -- --width 1280 --height 800
./scripts/run.sh -- --fullscreen
```

### Using your own model

The inference client calls llama.cpp's streaming `/v1/chat/completions` endpoint using the server alias `forest-npc`. You can supply another **instruction/chat GGUF supported by the pinned llama.cpp release**, with a working embedded chat template and support for system messages. Qwen3-1.7B remains the CPU default. To use [Gemma 3 4B IT Q4_K_M](https://huggingface.co/unsloth/gemma-3-4b-it-GGUF/blob/main/gemma-3-4b-it-Q4_K_M.gguf), place the file in `models/` and run:

```sh
./scripts/run.sh --model models/gemma-3-4b-it-Q4_K_M.gguf
```

For `gemma-3-4b-it-*.gguf` the launcher uses a full sliding-window cache to reuse shared prompt prefixes, a 64-token microbatch and no CPU polling. Apple Silicon builds enable Metal and request full GPU offload for this profile; Linux defaults to CPU. Set `LLM_GPU_LAYERS=0` to force CPU or specify a layer count for partial offload. These options apply when starting a new server, not when reusing one.

To use your own model without downloading Qwen:

```sh
./scripts/install.sh
./scripts/build-llama.sh
./scripts/run.sh --model /absolute/path/to/your-chat-model.gguf
```

The bundled server uses a 2048-token context and Jinja chat templates, and disables reasoning output. The client requests prompt caching, `enable_thinking=false`, sampling options and streaming usage. Base/completion models without a chat template are not drop-in replacements. To exercise generation rather than only load the model:

```sh
./scripts/run.sh --model /absolute/path/to/your-chat-model.gguf
```

You can also start a compatible llama-server yourself with the alias `forest-npc` and your required template/server options; the joint launcher will reuse it once healthy. Reuse checks the alias and health, not the underlying model identity. Generation requires a chat message or a council request. Council uses llama.cpp's `json_schema` output constraints. Pass `--no-llm` to disable the client entirely, including its asynchronous health check.

`LLAMA_SERVER`, `LLM_MODEL`, `GAME_BINARY` and `LLM_LOG_FILE` override the server binary, model, game binary and model log. Relative custom model/game paths are resolved from the calling directory. Pass game options after `--`; use `LLM_PORT` rather than forwarding `--llm-port` through the launcher.

Individual setup steps remain available:

```sh
./scripts/bootstrap.sh       # Game dependencies, build and tests
./scripts/build-llama.sh     # CPU, plus Metal on Apple Silicon
./scripts/download-model.sh # Model download
./scripts/run-model.sh      # Standalone local server
```

Use `./scripts/install.sh --help` or `./scripts/run.sh --help` for setup/launcher options. `./build/forest_frontier --help` lists game options. Model startup errors point to a separate file in `logs/`. For port conflicts, stop your existing service or choose another `LLM_PORT`. If compilation runs out of memory, reduce `BUILD_JOBS`.

Saves, settings, models, downloaded dependencies, builds and logs are local and excluded from Git. The executable currently uses the source directory for content and default writable paths: **keep the checkout available and rebuild if you move it**. This is a source build, not a standalone packaged release.

</details>

## Developer reference

C++20, raylib 5.5 and CMake. The game runs from the checkout. Keep it in place after building.

<details>
<summary>Architecture, testing and development tools</summary>

Camera interaction adapts Jeffery Myers' [raylib mouse-zoom example](https://github.com/raysan5/raylib/blob/master/examples/core/core_2d_camera_mouse_zoom.c). See the [license and changes](third_party/strategy-camera/LICENSE).

### Stack and structure

| Component | Purpose |
| --- | --- |
| C++20 | World, simulation, progression and UI |
| raylib 5.5 | Native window, input and rendering |
| CMake / CTest | Builds and regression tests |
| nlohmann/json 3.12.0 | Content, saves, settings and JSONL logs |
| cpp-httplib 0.20.0 | Local model HTTP client |
| llama.cpp b9982 (optional) | Local inference server (CPU or Apple Silicon Metal) |
| Qwen3-1.7B Q4_K_M (optional) | Explicit LLM performance experiments |
| Iosevka Nerd Font Medium | UI font from Nerd Fonts v3.4.0 ([license](assets/IOSEVKA-LICENSE.md)). Run `./scripts/bootstrap.sh` to fetch it on existing checkouts. |
| Python 3 | Test harnesses, icon generation and performance summaries |

`src/` holds the game; `content/` holds JSON definitions for NPCs, weapons, outfits, state traits (stable IDs in `content/characters/`), quests, recipes and settlements. Regenerate the pixel-art atlas in `assets/ui/` with `python3 scripts/generate-ui-icons.py` (standard library). The separate Knowledge seals and parchment use `python3 scripts/generate-knowledge.py` with Pillow. Playing requires neither generator.

World generation runs on the existing worker; GPU and authoritative state changes stay on the render thread. Each explicit turn resolves 300 fixed 0.1-second steps; a stable event queue advances resident work and road freight, with a 256-event budget per update and persisted deadlines. Service terrain requests share generation with camera streaming, prioritize camera chunks and retain at most 512 additional chunks. No thread pool or additional simulation worker is used. Chunk streaming, visibility culling and batched icons keep rendering work bounded. Text is baked at the sizes used by the UI and aligned to pixels. Model requests run outside the render loop and cannot change authoritative game state.

Pinned game dependencies are downloaded by setup. The optional server starts from the pinned llama.cpp release; an existing source checkout is preserved. Dependency projects and model distributions retain their own licenses: [raylib](https://github.com/raysan5/raylib), [nlohmann/json](https://github.com/nlohmann/json), [cpp-httplib](https://github.com/yhirose/cpp-httplib), [llama.cpp](https://github.com/ggml-org/llama.cpp), [Qwen GGUF distribution](https://huggingface.co/unsloth/Qwen3-1.7B-GGUF).

### Validation and performance

After changing code:

```sh
# On Apple Silicon use build-macos-arm64 instead of build.
cmake --build build -j 4
ctest --test-dir build --output-on-failure
```

For background checks in a graphical session, use a real hidden raylib window. The following commands create a temporary world in memory, skip audio, saves and model requests, and write game pixels directly to PNG. The smoke runs use raylib 5 automation events inside the process, without desktop input injection. `--strategy-smoke` checks roster selection, gathering, plan approval, turn completion and Fleet previews. `--panel-smoke navigation` opens Economy and selects Production with the keyboard. `--panel-smoke fleet` and `--panel-smoke fleet-map` render catalogue profiles and world models respectively. `--panel-smoke submarine` compares the catalogue profile with surface and submerged views. `--battle-smoke` checks ammunition, the kill and the completed turn.

```sh
out=$(mktemp -d)
build/forest_frontier --hidden --frames 120 --seed 42 --log-dir "$out" --screenshot "$out/map.png"
build/forest_frontier --strategy-smoke --width 900 --height 650 --log-dir "$out" --screenshot "$out/realm.png"
build/forest_frontier --battle-smoke --log-dir "$out" --screenshot "$out/battle.png"
# Choose forest, coast, town or underwater to preview the animated home screen.
FRONTIER_MENU_SCENE=coast build/forest_frontier --panel-smoke home --log-dir "$out" --screenshot "$out/coast.png"
build/forest_frontier --panel-smoke resources --log-dir "$out" --screenshot "$out/warehouse.png"
build/forest_frontier --panel-smoke production --log-dir "$out" --screenshot "$out/workshop.png"
build/forest_frontier --panel-smoke shortcuts --log-dir "$out" --screenshot "$out/shortcuts.png"
build/forest_frontier --panel-smoke settings-flow --log-dir "$out" --screenshot "$out/audio.png"
build/forest_frontier --panel-smoke chat --log-dir "$out" --screenshot "$out/conversation.png"
build/forest_frontier --panel-smoke council --log-dir "$out" --screenshot "$out/council.png"
build/forest_frontier --town-smoke preview --width 1280 --height 800 --log-dir "$out" --screenshot "$out/placement.png"
build/forest_frontier --town-smoke site --width 1280 --height 800 --log-dir "$out" --screenshot "$out/site.png"
```

`--panel-smoke` also accepts `residents`, `projects`, `orders`, `towns`, `construction`, `growth` and `history` to exercise the State sidebar. Use `opening` to check tutorial reopening, `directives` for municipal controls, `foreign` to inspect a neighbor's economy, `home` for a fresh menu, `continue` for an in-memory sample world or `pause` to open the pause screen with Esc. Set `FRONTIER_MENU_SCENE` to `forest`, `town`, `coast` or `underwater` to pick a landscape.

Tests cover local fishing/mining/planting supply orders, physical road freight/cargo/returns/route access, and fresh-format save validation, world generation, gameplay, campaigns, workshop queues, closed money accounting, resident selection/warehouses/growth, facilities/roads/bridges, resident losses/ransom, tribute, quests/equipment, obsolete-save rejection, controls, tree unlocks, resource memory, save-file workflows, summaries, dialogue transport and launcher lifecycle. Run checks once after related changes are complete. A short real-window journal/save check is available on Linux/X11 or XWayland; screenshot capture requires Wayland and grim. Longer workflow checks are optional when changing those workflows or preparing a release:

```sh
python3 scripts/world-smoke.py  # Quick journal/save check
python3 scripts/settings-smoke.py  # Quick Apply-button check
python3 scripts/nation-smoke.py  # Fresh resident/warehouse/production/board check
python3 scripts/production-smoke.py  # Catalogue, requirements, search and queue
python3 scripts/production-clock-smoke.py  # Historical real-time workflow; requires adaptation
python3 scripts/discovery-smoke.py  # Town summary, Escape priority and reload
python3 scripts/state-trait-smoke.py  # Trait selection, small window and large text
python3 scripts/keyboard-smoke.py  # Keyboard-only starter/tree/state/audio/map/save flow
# Optional extended workflows:
python3 scripts/world-smoke.py --extended
python3 scripts/menu-smoke.py
python3 scripts/menu-workflow-smoke.py
```

For core development without a graphics dependency, fetch the JSON header if it is not already present, then configure a separate build:

```sh
mkdir -p third_party
test -s third_party/json.hpp || curl -fL https://raw.githubusercontent.com/nlohmann/json/v3.12.0/single_include/nlohmann/json.hpp -o third_party/json.hpp
cmake -S . -B build-core -DFRONTIER_BUILD_GAME=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-core -j 4
ctest --test-dir build-core --output-on-failure
```

Performance targets are **60 FPS** and a worst-window frame p95 ceiling of **30 ms**. These are development targets, not a guarantee for every machine. Logs contain aggregate frame timings, memory and meaningful gameplay/model events rather than function-call traces.

A five-second CPU-only synthetic road-freight sample (64 carts, no game window or GPU work) is available with `./build-macos-arm64/freight_tests --benchmark` (use `build/` on Linux). Its tick timings are not whole-game frame timings or an FPS guarantee.

Profile only after an observed slowdown or changes with a credible performance impact, such as major renderer/geometry changes, near-3D graphics, large asset/actor counts or model integration. Small cosmetic changes do not require benchmarks. Start with a short windowed sample without a model:

```sh
./scripts/run.sh --no-model -- --benchmark 8
python3 scripts/summarize-perf.py
```

The render sample uses a temporary fresh strategy world; it does not issue turns or save progress. The previous manual-control autoroute, gameplay/community/expedition, LLM benchmark and in-game preview flags are retired and fail explicitly. Earlier graphical smoke/benchmark scripts require adaptation to the command HUD; they are not validation of this redesign.

A five-second CPU-only sample of eight-step turn-resolution batches is available with `./build-macos-arm64/strategy_tests --benchmark`. It excludes rendering, the graphical interface and GPU work, so it is not a frame-rate result.

Implementation choices, validation results and unfinished systems are recorded in [ai/DECISIONS.md](ai/DECISIONS.md), [ai/PROGRESS.md](ai/PROGRESS.md) and [ai/PLACEHOLDERS.md](ai/PLACEHOLDERS.md). The tracked work checklist is [TODO.md](TODO.md). Contribution rules are in [AGENTS.md](AGENTS.md). Keep current-format content/NPC IDs stable and reject obsolete worlds explicitly. English is the default language and fallback for missing translations.

First-party C++ sources and tests follow the [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html) and the repository [.clang-format](.clang-format): consistent naming, expanded declarations/control flow, header guards and direct includes. Dependency sources retain their upstream style. Install clang-format >=15 separately for development; the migration was validated with 23.1.3. It is not required to build or play.

```sh
./scripts/format.sh         # Format first-party C++ sources and tests
./scripts/format.sh --check # Verify formatting without edits
```

Set `CLANG_FORMAT=/path/to/clang-format` to use a specific formatter executable. Formatting checks cover layout; naming and design still require review.

</details>
