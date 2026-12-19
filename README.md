# Forest Frontier

## What is it

Forest Frontier is a local, single-player **turn-based strategy** in C++20 and raylib for macOS and Linux. Start with one town, manage its residents and warehouses, and build a state through expansion or alliances. Residents walk, gather, plant and haul goods themselves.

The continuous isometric world uses physical routes and separate town economies. All UI and content are in English. Launch is windowed.

## Features/Gameplay

### Plan, command, resolve

Choose a shared state trait and start with one owned town. **K / Knowledge** opens the dependency tree: learn Gathering for free, gather resources, learn Craftsmanship and Tools. In **Production → Change**, select the workbench, stop the resident's previous order and choose **Report**. End turns until a carpenter is there, then queue an Axe. State knowledge is shared; qualifications, health, cargo and gear belong to each resident.

Select a resident from **People** or the map. **Learn** offers the free Gathering lesson, then **Work** opens a list of repeating jobs. Left-click a target to inspect it and choose a contextual order. Hover or focus disabled orders to see requirements. Right-click for a direct move, sail, landing, harvest or attack order. Selecting another resident preserves both residents' orders. The selected resident also works automatically.

The town header shows the current turn and occupied housing. In **People**, each resident's ring shows remaining health. Grey marks idle, untrained residents, teal marks activity or training, gold marks a waiting order and red marks low health or an inactive resident. Hover or keyboard-focus a portrait for exact HP and order status. **−** collapses the roster into portraits with status dots; **+** restores names and rings. The selected resident's health is shown at bottom left; the sun at bottom right ends the turn and shows progress during resolution.

- **Move / explore:** walk a bounded active-area land/bridge route, including scouting outside the home town. Looking around with the camera never explores. Longer journeys require successive local orders; combat and ordinary movement pause outside the active area.
- **Harvest and deliver:** approach the exact selected resource, gather it once into personal cargo, carry that good to the home warehouse, then stop. Another worker cannot reserve the same target. Gathering is limited to explored home-town territory and the resident's own tools/knowledge.
- **Plant here:** fetch actual warehouse supplies, walk to the chosen explored clear home-town site, spend two wood and two berries and plant once. Trees grow in 20 turns; berries/reeds in six. Repeating planting/gathering orders remain available.
- **Return and unload:** walk to the home warehouse and deposit resource cargo, retaining anything that cannot fit. Equipment is managed separately through Resources and atomic local kits.
- **Attack:** a trained equipped guard with the complete Militia branch engages the selected visible wolf/hostile guard. Inspect the target to see HP, weapon damage, range, ammunition and whether a wall or building blocks the attack. The dashed ring marks reach, not a guaranteed hit. Bow/crossbow attacks use personal ammunition and physical projectiles. Uncommanded guards prioritize enemies winding up an attack within weapon reach; a hit interrupts the windup. Defeating town guards permits claiming a hostile hall after reaching its entrance.
- At another owned warehouse, **Set resident's home here** changes the resident's home if housing and five destination berries are available. Belongings stay with that resident. **Eat / Heal** spends carried food/potions; **Stop** cancels an order and keeps cargo.

**End turn / Space** resolves thirty seconds of work, movement, combat, freight, growth and production in bounded main-thread steps. Skirmishes play more slowly during guard strikes, projectile flight and impacts. The session-local turn report counts hits, kills and damage taken by residents. Planning, menus, inactive windows and closed worlds grant no production or simulation progress. Orders can span multiple turns. Unfinished turn steps, clocks, orders, cargo and economy persist. Surviving enemies/projectiles still have transient state; see Current limits.

**Realm → Fleet** shows side profiles of all nine vessels. Issue a vessel from the warehouse, complete its skill and technology branches and select it while on land. Pick open water and choose **Sail here**. Each straight course stays in the active area, spans at most 900 units and cannot cross a bridge or island. Launch or **Land here** within 96 units of shore. Speed and sight depend on the vessel. A submarine on the surface with sonar, Crystallurgy, sufficient hull and air can **Order sonar survey** in Fleet to map unobstructed underwater contacts next turn.

**Hold and strike** assigns a visible target to an idle guard and up to three eligible idle guards from the same town within 240 units. Each needs a clear shot or melee reach. They hold position instead of chasing. **Siege volley** targets a hostile town guard and requires Engineering and at least two archers. Each prepares for three simulation seconds, then spends two personal rounds for a projectile dealing triple damage. The town still requires both defenders defeated and a resident at the hall.

Settlements have timber-framed cottages, two-storey houses, striped awnings, chimney smoke, paved squares and a clock-tower hall. Workshop signs identify the activity inside. Snow covers roofs in tundra. Garden fences and other façade details are decorative.

### Economy, development and campaign objectives

**State → Trade** opens the selected owned town's market directly. Click a headline or use Tab and Enter to expand its terms and actions. Select it again or use **Collapse** from any page. Use Page Up / Page Down for more rows. **Supply orders** has its own status, sort and town filters. **Regional goods** has a separate product search. Signing a loan, importing or booking a ship moves cash or goods immediately. Scheduled work, deadlines and repayments advance only on explicit turns. Worlds saved before industry accounts were introduced cannot be loaded by this build.

- **Tender** expands into a delivery schedule, a sealed bid, payment risks and access conditions. The bid button shows the next base ask; the price including the buyer's bonus is shown separately. After award, all towns can see the supplier, price per lot, deliveries and misses until the next tender.
- Each **Supply orders** or **Regional goods** offer has its own **+ Expand / − Collapse** toggle. Open one offer at a time to see terms and actions. Opening a card does not place an order.
- **Town ledger** separates regional sales, operating costs, mill investment, paid upkeep, external trade, financing and other cash movements. Statements close every 36 turns. From turn 72, figures in parentheses show changes from the previous full period. The open period is separate.
- **Industry** shows extra sawmill output after weather and stock limits, an optimistic cash payback scenario, workshop production turns, completed jobs and building charges. Mothball an added craft workshop with no queued jobs or lessons to suspend work and save one coin per idle billing period. A period already worked is still billed. Restarting transfers one town coin to the region. Founding facilities and schools cannot be closed.
- **Port news** covers kits, supplier rights and charters. **Credit and exploration** covers borrowing and field crews.

- **Accounts** show the last turn's cash change and cumulative regional sales, operations, mill construction, upkeep, trade, financing and other net flows. Three outside organizations start with 1,200 coins each, separate from domestic cash. Their payments, held funds and receipts reconcile with the global ledger.
- **Overseas workshops** can turn one raw lot into a joinery, roofing or wiring kit every 12 turns. Each workshop holds six finished kits at most. It pays two coins in wages from uncommitted cash. Port customers spend only those wages, can switch suppliers and may decline to buy. No budget refills occur.
- **Maintenance imports:** buy one kit for 5–7 town coins outside embargoes and war. Any kit reduces the next building bill by eight coins, then is consumed. Kits do not stack. Independent towns check supply once per maintenance period, subject to spending limits, loan payments and cash reserves. You choose purchases for your own towns.
- **Tenders** rotate between shipwrights (four wood per lot), weavers (four reeds) and the academy (one copper). Bidding lasts 12 turns in each 120-turn window. Cycle the base ask from 4 to 6 coins or withdraw. Lower asks, available stock and trust with this buyer determine the winner, with seeded tie breaking. Trust changes by +1 per collection and −2 per miss, within −4 to +4. Only one positive point counts in bidding. Credit history is separate. Urgent markets add two coins per lot, tight credit caps base asks at four, and an embargo suspends new tenders and imports.
- **Tables:** Micro starts at 0, Small at 100, Medium at 250, Large at 500 and Grand at 1,000 coins. A town's tier is frozen at opening from the previous 90 turns of mean cash, including state funds for the home town. The first tender uses founding cash and opens at Small. Days 1–4 are exclusive. With no valid bids the firm reviews terms for days 5–8, still exclusive. From day 9, fewer than two valid bids opens one lower tier per turn at the same price. Higher tiers never enter. One bidder can win; an empty auction lapses.
- **Need:** Low skips procurement with three lots of raw or finished stock in hand; Normal has partial cover. Empty firms rate High, Critical after a short tender, or Emergency after zero deliveries and three missed sales. High can add one coin per lot, Critical and Emergency up to two. The firm checks cash and caps incentives by up to three missed sale prices less wages, counting an existing market premium toward the cap. A better price can persuade autonomous suppliers to release discretionary reserves, never their configured stock floor.
- **Delivery** is due every 30 turns after award. Post three coins (two for improved Critical or Emergency terms) and receive a two-coin advance against the first collection. Keep stock available: the buyer collects directly from the warehouse. Floods, war or shortages cost trust and up to one bond coin plus any outstanding advance. Remaining security returns on closure. Outside inventory can be purchased back in lots for eight coins.
- **Supplier priority:** complete all three lots of an improved Emergency contract to earn a 60-turn right. The first available kit from that firm is reserved for you at two coins off, or choose **Take 1** for a funded one-coin rebate. Either choice spends the right. Unused rights expire. Independent towns can claim the rebate on their last turn.
- **Credit** from the shipwrights pays 22 town coins against six wood. Choose 10% total interest (9, 9, 7 due after 60, 90, 120 turns) or 20% (9, 9, 9 after 120, 180, 240). Interest rounds up. Early payoff costs the outstanding balance. A missed installment gives 15 turns to cure; one extension adds 60 turns and two coins. Default forfeits collateral and blocks new loans for 360 turns.
- **Survey** assigns a local artisan for three shifts. A town has one hidden, finite deposit of copper, iron or crystal. **Extract** takes five shifts for up to three units. Each assignment spends two wood. Floods, breakdowns and absence pause work; cancellation does not refund tools.
- **Express sale** is available during urgent orders on a clear northern coastal lane. A charter loads two lots, takes one turn to reach the dock and ten sailing steps to deliver for ten coins held in escrow. Pay one coin for freight and optionally one for insurance. A first gale damages the hull; a second destroys the cargo. Insurance pays six coins on loss. War and blocked lanes suspend progress.

**State → Towns → Local conditions** shows the local biome, season, yield modifiers, next upkeep bill and previous day's outcome. Each season lasts 90 turns. Woodland favors timber, marshes and the coast favor reeds, and meadows favor foraging. Winter reduces food capacity. The steppe dries out in summer; ports and diving towns benefit from summer fishing.

Forecasts assume clear conditions. Once a turn commits, each town has a 25% chance of exposure. A fair coin drawn from OS randomness decides whether it passes harmlessly (heads) or disrupts that day (tails). Each of the four disruptions has a 3.125% daily chance per town. Reloading a partially resolved turn preserves the outcome.

- **Crop failure:** no municipal berry harvest. Berry gathering and the growth of unripe berry plots pause.
- **Flood:** timber and reed output halves. Planting and wagons with a flooded origin or destination wait.
- **Gale:** fishing and sailing orders tied to that home town wait. The resident keeps the course and cargo.
- **Equipment failure:** municipal gathering, individual gathering, construction and workshop queues pause. Reserved materials remain in place.

Every 36 turns each town pays the regional fund three coins for its founding workshop and school district, regardless of the initial mix of facilities, plus one coin per house, warehouse, hall, sawmill, completed extension and newly built facility. Towns of the same size start with the same bill. The bill uses the opening inventory of buildings and applies even under **Keep orders**. A town that cannot pay in full transfers its remaining cash and loses five morale. History records payments and disruptions.

On billing turns a municipal plan can use two surplus workers, two wood and one reed to cut upkeep by one coin, down to a minimum of one. Exporting towns do this only to cover a projected shortfall, reserving another market lot above stock floors. Repairs cannot reduce the day's harvest or exceed the approved quote.

Planning has no time limit. **Space** checks decisions for every populated town you own. A fresh resident order, construction start, workplace assignment, study or production order counts as a manual decision. Otherwise **State → Towns** opens on the first undecided town. No time passes until all decisions are in and you end the turn.

- **Approve** accepts the governor's priority for this turn. **Change plan** cycles through Balanced, Food, Timber, Reeds and Industry. **Keep orders** leaves existing work in place without additional municipal production. **Reopen** lets you reconsider.
- **Next town** visits the next outstanding proposal. **Approve all** and **Keep all** affect only undecided towns. Review the projected stocks, costs and sales, then choose **End turn**. Esc returns to the map without resolving the turn.
- **Priority**, **Budget**, **Food floor**, sawmill permission and export limits persist. **Protect** cycles between timber, reeds and neither. You can also block all regional sales. Changed instructions or a changed forecast before commitment reopen the plan. The repair mandate is separate. **Discuss** opens Council, where the governor can use the forecast if a model is available.
- Review the **named crew**, projected changes compared with waiting and the next project. **Rest one** excludes a resident from municipal work without cancelling individual orders. **Material** selects a stock target; **Recipe** cycles available workshop orders. Each town proposes at most one new project: a chosen site, an affordable road purchase for a shortage, or one workshop job. The budget covers both state charges for projects and town expenses.
- **Building → Find site** checks an explored location in the active town. **Plan homes** asks for an extension or a house when at most one place remains. Approval requires the construction branch, a valid footprint and sufficient funds. If projects compete for the same resources, the batch returns for review before any charge.
- **Delegate → Action** selects Labor, Sales, Workshop, Supply or Building. Grant or revoke each for 20 turns. Automatic approval requires Labor plus permission for every proposed action. Uncovered shortages and missing authority require a decision. A governor change revokes these grants.
- **Last review** compares the approved crew, expenses, sales and net stock movements with the outcome. Reviews enter History. Appoint the selected local resident as governor, treasurer or marshal in **Towns**. Advisers weigh reserves and investment differently. Dismissal leaves a vacancy; death or departure allows succession. Governor reputation follows the resident.

Independent towns and approved municipal plans use the same local economy. Meals come before harvests. Idle workers replenish food and produce wood or reeds; ports and diving towns fish. Eligible towns can buy a sawmill every eighth turn until built. Every fourth turn, peaceful towns pay municipal expenses and can sell two surplus wood or reeds to the regional market for 2–6 coins. Its budget is finite and the first seller rotates. Merchant quotes also reflect stock, incoming cargo and changing local demand. Accepted contracts retain their agreed price.

Select a discovered neighbor in **State → Towns** to see its objective, review horizon, last workshop supplier, reserves and morale. Independent rulers pursue food security, timber investment, workshop supplies or a trade surplus for up to 16 turns before review. A crisis or a completed investment can change the goal early. Suppliers compete on price, distance, trust and available stock. **Orders** opens the local board. A town withdraws unaccepted offers when the need disappears; accepted contracts keep their reserved payments and deadlines.

Each completed turn consumes one berry or fish per active resident from their home city. Full supplies restore three morale; hunger costs ten and municipal material shortages cost two. Morale below 30 makes gathering take 50% longer. Watch the selected town's food, per-turn demand and morale in the top bar.

Hover over the resource strip to see carried materials, the berry/fish split, local and state funds, and the previous turn's net wood, stone and food changes for the reported town. Wide layouts also show small changes inline. The six segments beside **End turn** show up to six turns of food at current demand; the number shows the full reserve.

**Resources (Y)** separates **In stock** (town warehouse), **Forecast** (accessible queued steel and management plots) and **Carried** (selected resident). Forecast excludes freight and resident work and cannot be spent. **Deposit all** at the bottom of any warehouse page transfers all carried materials while in town. In **Production (C)**, green requirements are met; coral ones are missing. Material counts read available / required.

**N / State** and the town context action open Residents, Resources, Production, Projects, Trade, Towns, Growth and History. **U** opens Residents, **Y** Resources, **C** Production and **L** Projects. Each workshop reserves inputs in its own town, processes one job at a time and deposits output there. Losing the qualified worker pauses production. Send inputs and products separately by road. Specialist purchases use a chartered wagon; the seller receives payment on unloading.

**Production → Study** teaches a profession at the selected site. Starting residents already know carpentry. Senior tutors shorten lessons; advanced study needs a tutor or local school. Four successful jobs improve proficiency by one level, up to three. Train a scholar at a connected school to fund research in Knowledge. Each project takes six work units, one to three per staffed turn.

**Regional goods.** Each new town inherits one piece of its local craft. **Production** lists the local recipe first. Only the matching settlement type can produce it, with local materials, the appropriate knowledge and a qualified artisan at the workshop. Rarity sets the time and qualification needed.

| Rarity | Regional pieces | Minimum level | Turns |
|---|---|---:|---:|
| Common | Village: Barkwood music box | 1 | 2 |
| Rare | Forge: Damascene seal; port: Tide clock; raiders: Stormhide banner | 1 | 10 |
| Epic | Academy: Prismatic atlas; divers: Moonpearl mosaic; engineers: Clockwork heron | 2 | 60 |
| Legendary | Keepers: Orrery of the First Dawn | 3 | 120 |

Independent towns employ their founding teacher at a local workshop. After a sale leaves the shelves empty, the town can reserve inputs at turn completion. Every fourth turn it also considers a second copy, counting inbound wagons. War, morale below 30 or fewer than twelve food prevent new orders. Missing materials other than wood can be purchased from discovered friendly independent neighbors on direct roads. The buyer reserves payment and waits for unloading.

Inspect a discovered town in **Towns** or **Production** to see its specialty, artisan, inventory and remaining work or blocker. The artisan cannot harvest while crafting. Joining your state preserves the worker's practice, location, reserved materials and unfinished work. Each recipe has its own pixel-art icon in the [UI atlas](assets/ui/icons.png).

In an owned town, expand **Trade → Regional goods**. **Next market** cycles through discovered, friendly foreign towns. Prices reflect rarity, local demand, warehouse copies and inbound wagons. Demand updates every twelve turns. Trading and an explored, peaceful road are required. Purchases reserve state coins; sales reserve the buyer's town funds. One piece travels per charter and the selling town receives payment on unloading. Use **Towns** for transfers between owned warehouses. **Resources → Exhibit** reserves a copy for public display and records the event in History. **Take down** returns it to trade stock.

**Residents → Appoint** changes the governor. **Towns** holds incoming messages, repair mandates and food floors. Governors estimate food security; check their estimates against the actual stores. A repair mandate lasts twelve turns or until its budget runs out. A friendly neighbor can offer eight food by wagon for sixteen coins, or eight coins for an ally. Rulers can offer contracts, alliances or truces, and repeated defaults can provoke war. Trade letters allow two price counters. A decline creates no debt.

**Residents → Form unit** assigns up to eight equipped Militia guards including their commander. From the commander's local land target choose **March company**. Every guard must start in town and have a valid route. Each departure costs one food per guard in addition to normal upkeep.

**History** shows discovered events by town, state, former crown or person. Search `#123` for the event and its direct consequences. **Life story** follows a person across moves. **Legends** includes seeded house traditions and residents with five renown from recorded deeds. Dedicate a town hall for five local stone.

Develop towns with activity buildings, housing, territory expansion, walls and gates. Accept wanderers when food/housing permit; allocate real weapons, clothing, tools and supplies, including saved editable multi-item kits. Commission projects consume warehouse spares for trust. Foreign orders pay from actual treasury escrow; construction/research fees move to regional accounts. Coins are never created by passive jobs or own-town projects.

Hover over an owned building to identify it and see the action, remaining construction turns or workshop queue size. Click a town hall for municipal actions, the crate-marked warehouse for stock, or a workshop for its recipes and queue. A forge opens metalworking and a shipyard opens vessel production. Freight carts and residents still load and unload at the depot beside the hall.

In **State → Growth**, choose **Build** after learning Construction. Pick explored land in the active town. Click to pin the preview, or pan with the arrows and press Enter. Confirm with **Build** (Tab, Enter) or cancel with Esc. Town materials and state gold are charged on confirmation. Scaffolding reserves the footprint immediately; housing and workshops become available after two or three completed turns. A house adds four places. Click a completed house to add a single two-place extension.

Builders appear on scaffolding, workers animate during workshop jobs and fishers cast at their actual gathering spot. To patrol, select an armed, trained Militia guard, pick a clear spot in their home town and choose **Patrol and return**. The guard walks between that post and their starting point during turns until reassigned or stopped.

Explicit player roads carry counted freight carts between owned towns. Cargo stays allocated in a cart until physical unloading; product types include goods, equipment, tools and supplies. Routes may be rebuilt for full new cost, preserving road indices and blocking unsafe freight/bridge removal. The atlas supports road planning, notes and discovered political/resource layers.

**Realm** cycles through owned and discovered towns. Inspect food reserves, open a warehouse, offer a gift or negotiate a treaty. **Plan road** previews a direct capital route in the atlas. Use Backspace to remove the destination and plot intermediate points, then confirm the quoted cost. Local footpaths are decorative, not freight links. The bottom bar shows how many full turns the selected town can feed without deliveries. The turn report shows net warehouse changes for the town selected at the start of the turn.

Open **Goals** to track two routes to victory. The first victory is recorded once at turn completion; play can continue.

- **Frontier Charter:** own three towns, have twelve active residents, build two roads, complete five accepted commissions/requests and learn Ironworking.
- **Frontier League:** keep three discovered foreign allies independent at 70+ trust, linked by peaceful roads to your owned capital. Learn Gathering, Trading and Diplomacy. Each connected alliance gains one trust per completed turn up to 70. Hostile transit breaks the connection. A town joining your state no longer counts as an independent partner.

### Presentation and controls

Six seeded land climates—woodland, meadow, steppe, marsh, highlands and tundra—share their colors with the atlas. Ground textures blend across tile boundaries. Wildflowers, dry grass, marsh reeds, rocky slopes and snow-covered pines distinguish the regions. Animated surf marks the water's edge. Decorative plants and pebbles are scenery; climate affects gathering speed (20% less time for woodland wood, meadow berries, marsh reeds and highland stone or ore), but not resource placement. Fog hides unexplored terrain and unseen foreign actors; owned borders, selected paths and exact work sites have map overlays.

The strategy HUD provides roster, context orders, city supplies, turn state and goals. **WASD / arrows** pan the camera; **middle drag** pans; **wheel** zooms around the cursor. **Click** inspects an object; unfocused **Enter** inspects the screen centre. **Tab / Shift+Tab**, arrows and Enter navigate the shared focused controls. **M / Atlas**, **K / Knowledge**, and **Esc / menu** remain available. Local camera panning is bounded around the selected resident; the atlas provides the wide strategic overview.

The main menu opens on one of four animated landscapes. **Continue** shows the selected world's turn, towns, skills and a map of explored terrain. Without a valid selection, **New game** is highlighted.

**Esc** closes the current menu or panel, including Realm/Fleet, Goals, work orders and target cards. In Council it returns to Towns. With no panel open, **Esc** opens the pause menu with the capital, turn, town count, residents and state treasury. Press **Esc** again to resume. Temporary sessions disable saving.

**State** has eight sections in the illustrated sidebar. Switch towns under the skyline, or use **Left / Right** to change sections when no widget has focus. The header shows both treasuries, housing and the resident carrying cargo. **Batch** cycles transfer quantities. Search and filter projects and orders by status, sort order and town; use **PgUp / PgDn** or the wheel to turn pages.

Hold **Option (macOS) / Alt (Linux)** while planning on the world map. Key hints pop out of visible HUD controls; destinations without a visible control appear as labeled shortcuts above the bottom bar. For example, **V** moves from the bottom to the Fleet button when Realm opens. Press a key, click a hint or use Tab, arrows and Enter. Release the modifier to dismiss the hints. Each hold opens at most one destination. Hints stay out of text fields, menus, placement and turn resolution. If you have assigned one Alt key to an action, use the other.

| Default keys | Destination |
|---|---|
| N, U, Y, C | Towns, residents, resources, production |
| L or 1, P | Projects, town hall |
| K, M | Knowledge, atlas |
| Alt + G, J, T | Growth, history, trade orders |
| Alt + R, V, B | Realm, fleet, goals |
| Alt + F, E | Gathering lesson or work orders, chat with the selected resident |

The first three rows also work without Alt. Hints use the configured management, map, knowledge, gather and talk keys. Hover or focus a hint for the full binding. If a custom binding takes a shortcut-only key, use focus navigation or click the hint. Contextual orders still require a target.

Camera interaction is adapted from Jeffery Myers' [raylib mouse-zoom example](https://github.com/raysan5/raylib/blob/master/examples/core/core_2d_camera_mouse_zoom.c); the altered implementation and preserved zlib notice are documented in [its license](third_party/strategy-camera/LICENSE). Ground/canopy art is generated by this repository, without importing Civilization assets.

Optional local-model chat is available through **Talk**. Generated replies are bounded text only and cannot issue authoritative actions. Without a model the strategy/economy remains available. Existing music/effects have independent volume controls.

### Council and negotiations

Open **Realm → Council** or **N → Towns → Council**. Start the local model first (see Installation). Use the arrows beneath the town name to switch towns or **Town ledger** to return to management. The chamber keeps the terms, benefit, risk and decision buttons on one screen. Use Tab / Shift+Tab or arrows to focus controls and Enter to select.

- In an owned town, ask the **Governor** about local needs or the **Treasurer** about state income. They can propose a 10-coin budget transfer, a local project or no change.
- In a foreign town, ask the **Marshal** to weigh trade and treaties against war. **Negotiate → Hear offer** lets the ruler take the initiative. Alternatively, propose a specific trade order, gift, truce, alliance or union. The ruler can accept, counter or decline.
- Read the motive, benefit and risk, then check **Actual terms**. Advice can be biased or wrong. **Approve** (or **Declare war**) applies the listed action after a fresh rules check. **Reject** dismisses it. Trade reserves the buyer's payment; a resident still has to deliver the goods. Projects also require completion separately.

### Fresh worlds and saves

This redesign uses **schema 20 only**. Older worlds are rejected with an explicit new-world message; there are no migrations or automatic conversion/reset. The old workspace world was deleted once at the user's request. Normal setup/launch never deletes saves. Saves are atomic, and CPU test fixtures remain under temporary directories.

### Current limits

The following inventory is synchronized with TODO.md and ai/PLACEHOLDERS.md. Implemented foundations and their remaining scope are described directly below; graphical testing remains manual at the user's request.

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
- Resident orders remain local to explored home-town land, with terrain loaded independently of the camera. Low/Normal/High work priority breaks equal-deadline work ties only; automatic task selection, other rare-material mining, underwater work, cross-border hiring and specialized scholar/engineer output remain absent.
- Governors can order inputs from eligible direct neighbors. Other supply routes and finished-product distribution remain manual. Independent craft targets two copies of the local specialty; rulers choose among four objectives without multi-stage production or market monopolies.

#### Trade, rare resources and town economy

- Prices omit route costs and individual merchant budgets. Exhibits are ledger entries, without physical gallery interiors or individual maker marks.
- Road carts lack drivers, animal care, wear, traffic queues, interception, losses and automatic rerouting. Chartered wagons wait through blockages and cannot be recalled.
- Foreign towns allocate labor and can invest in a sawmill every eighth turn until built. This is a town modifier, not a staffed physical workshop.
- The ledger keeps two complete statements. Timber sales mix hand-cut and mill output. Mill payback assumes extra buyers at recent prices and excludes construction materials. Workshop activity and charges do not establish profit per building.
- Independent buyers use direct roads for food and missing craft inputs. Regional exports remain abstract; there is no general foreign market matching.
- Rare specialist orders still omit production inputs.
- Building upkeep transfers money to the regional fund. Shortfalls affect morale without persistent debt or structural decay. No wages, taxes or redistribution guarantee town liquidity.
- Outside demand uses three finite firms, one rotating tender and pooled port wages. Tables measure cash only; lot sizes are fixed. Missed sales estimate foregone revenue less wages, not net profit. Supplier priority covers kits or a rebate only. Independent imports cover kits only. No concurrent competing buyers, individual overseas households, firm replacement after insolvency, negotiated bids beyond price, intercity banking or customizable loan schedules. Town accounts group miscellaneous transfers as a net amount. Long-run wealth concentration and declining external liquidity remain unresolved.
- Surveys assign an existing artisan to a town-level deposit. There are no map-scale seams, geological sampling errors, mine buildings, specialist geologist careers or refining chains for new metals.
- General trading lacks a complete market for crafted weapons and clothing. Owned-city road carts carry resource goods or one warehouse-product type per trip, including weapons, clothes, tools, supplies and vessel ownership copies; mixed cargo, physical independent vessels and autonomous equipment procurement remain absent.

#### Diplomacy and relations between settlements

- Trade, alliance and truce offers use fixed decision rules. Other states do not negotiate alliances with each other.
- Price counters and twelve-turn truces work. Quantities, deadlines, surrender and alliance terms are fixed; sanctions and guarantees are absent.
- Tribute covers local player-controlled towns; there is no autonomous foreign subjugation or state-level political integration.
- Alliances do not establish shared defense, coordinated trade or joint policy. Unions transfer ownership without political integration.
- Visitors are generated residents with an origin town, not travelers arriving along routes. Hostility changes local positioning rather than simulating refusal or diplomatic incidents.

#### City construction, walls and interiors

- Houses lack households and walkable interiors. Building animations are decorative; crafting separately checks real staff, construction does not.
- Walls and the optional eastern gate follow a predefined ring; free placement, layout editing and gate relocation remain absent. Gates open/close with shared collision/sight rules; residents and carts block unsafe closing. Owned wall/gate segments can be repaired proportionally, dismantled without refund and rebuilt.
- New houses and facilities support manual placement within circular town limits. Town founding, relocation, cancellation after payment and upgrades beyond one house extension are unavailable.
- Wall damage supports local encounters, without a complete siege/destruction and rebuilding simulation.

#### NPC behavior and services

- Independent artisans stay at their workshops. Other foreign locals wander near home. There are no daily schedules, commuting or work animations tied to production.
- Movement updates are proximity-limited; distant foreign NPCs do not receive a full behavior simulation.
- Individual relationship memory, changing personal stories and reactions to ongoing world events are absent.
- Residents generally expose town services rather than fully separate personal shops, teachers and service economies.

#### Quests and quest tracking

- The template set is small: supplies, knowledge, a town-discovery survey and five spare-item commissions (wood swords, traveler outfits, axes, potions, repair kits). Commissions consume two warehouse copies per town/type for trust; other crafted-item objectives, branching chains, multi-stage story projects and a complete balanced campaign remain absent.
- Need calculations use local stock, pending orders/shipments, accessible queued steel and abstract management-plot harvests. They do not forecast physical planting/gathering output, citizen consumption or the full production economy. Different towns can legitimately request the same goods.
- Task markers identify explored delivery towns, without route guidance or undiscovered survey targets. Distance sorting uses straight-line distance; rewards sort coins first and group nonmonetary rewards rather than estimating their value. Old completed/abandoned expiring tasks are pruned above 1536 records toward 1024; active escrow and permanent reward records are protected and can still fill the 2048-record cap.

#### Skills, research and technology exchange

- Skills are unlocked flags, without levels, experience or specialization progression. Several milestones are generic activity counters.
- The research tree needs a scholar and six work units. State skill lessons, hospital upgrades and acquired technologies still resolve immediately. No competing discoveries or knowledge exchange.
- Town technologies are defined by type, without evolving discoveries, research competition or dynamic knowledge exchange.
- The dependency tree covers skills, research, milestones and town technologies, and the Charter panel shows a five-objective victory condition. A guided tutorial, complete recipe dependency graph, multiple victory types and AI competitors remain absent.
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

- Surface sailing and submarine sonar use local orders. Long-distance routing, diving, underwater work and campfire placement lack strategic orders.

- Vessels are travel modes activated on water, not independent persistent craft with boarding, docking or storage at a world location.
- There are no crews, passengers, cargo holds, fuel costs or a physical shipyard assembly process.
- Movement uses speed multipliers, without inertia, buoyancy, wind, currents or steering physics.
- Hull is tracked per resident, shared across their vessel modes, rather than per independent vessel instance.

#### Underwater exploration and camera

- Diving switches between two flat layers; there is no continuous depth, elevation, ballast, pressure or three-dimensional navigation/camera.
- The camera remains an isometric world view, rather than a separate depth-aware exploration system.
- Sonar reveals water cells within 1728 units along unobstructed water rays and identifies unharvested loaded rare-resource contacts. It does not propagate around land, request distant resource terrain or simulate acoustic depth, energy or noise.
- There are no walkable wreck interiors or a complete underwater ecosystem/encounter system.

#### World generation, biomes and resources

- Six deterministic land climates (woodland, meadow, steppe, marsh, highlands, tundra), coast and ocean have matching atlas/world palettes; woodland wood, meadow berries, marsh reeds and highland stone/ore gather 20% faster. Lakes and coastline still use predefined large-scale shapes; continent generation and biome-specific resource distribution are absent.
- Settlements occupy a finite seeded region around fixed landmarks. Distant exploration generates terrain, not an endlessly expanding settlement network.
- Player roads/bridges are explicitly plotted complete routes, without maintenance, traffic capacity or territorial right-of-way negotiations. Local town paths remain generated scenery; inter-town roads are not generated automatically.
- Wild harvested sites stay depleted. Exact planting orders fetch two wood and two berries physically, then plant once at an explored clear home-town site; repeat work chooses sites automatically. Owned plots can be removed without refund. Soil fertility and renewable mineral extraction remain absent; warehouse-funded management plots are still abstract timers.
- Animals wander/flee locally, without breeding, food chains or persistent population simulation.
- Local daily disruptions and seasonal yields do not simulate moving weather fronts, visual weather or a day/night cycle. Shipwrecks affect only express charters on straight northern export lanes. Dock access is abstract; no custom sea routes, port-to-port freight or reusable merchant fleets. Terrain is flat, without caves, elevation or physical geology.

#### Collision geometry

- Body contacts use local disc separation rather than a general rigid-body simulation. Vessels use radius footprints rather than a separate collision hull for each persistent craft.

#### Map and exploration

- Cartography uses scale-dependent cached raster detail and exploration cells, not an unlimited-resolution geographic model.
- Political/economic layers show discovered towns and remembered deposits. The main view shows owned circular borders and selected orders; complete regional borders, production forecasts and army-scale strategic overlays are absent.
- Road planning supports mouse or keyboard plotting and editing existing intermediate points (move/insert/remove), with at most 64 points and 128 roads. Rebuilding requires an owned source, full exploration and the full new construction cost without refund; active freight and occupied supporting bridges block replacement. Endpoints stay fixed; controller plotting remains absent.

#### Graphics, animation and audio

- Buildings have twelve facade/detail variants and fade when they occlude the player; interiors, more architectural styles and complete profession/interaction animation sets remain incomplete.
- Water has animated ripples, foam and vessel wakes; physical waves, tides and changing shores are not simulated.
- Audio provides three synthesized music loops with 1.5-second crossfades and event/ambient effects with independent volume controls and distance/pan for nearby hits, wolves and fires; a larger soundtrack and a full ambient mixing system are not implemented.

#### Menus, controls and save management

- Towns stores one pending letter per sender. Trust follows town contracts, without a separate personal grudge model or comprehensive bilateral diplomatic history.

- Hidden raylib checks cover the first work order, turn completion, Realm, Fleet, Option/Alt shortcuts, opening all eight State sections and a sample council proposal. Free-camera and exact-target mouse workflows, large text, longer campaigns and balance still need playtesting. Older manual-control smoke scripts require adaptation.

- The strategy HUD supports mouse and keyboard focus. A complete controller command workflow, controller remapping/text entry, screen-reader support and color customization are absent.
- History keeps all recorded events, with 512 recent entries and 32-result windows. Search scans the archive. Discovery gates town news; there is no intelligence network, complete participant graph or model-generated historical narrative.

#### Persistence and content identity

- Living enemy health, position and attack state are transient; chunk regeneration/reload can reset a surviving enemy. Foreign NPC/animal movement and active projectiles are also transient.
- Each turn is one chronicle day (360 per year) and thirty seconds of simulation. Partial turns persist; transient enemies and projectiles can differ after reload. No offline progression.
- Fresh strategy worlds use schema 20 only. Older formats are rejected without conversion; generated resident identities still rely on stable NPC indices within the current format.

#### Local model integration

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

## Installation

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

## Tech Stuff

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

`src/` holds the game; `content/` holds JSON definitions for NPCs, weapons, outfits, state traits (stable IDs in `content/characters/`), quests, recipes and settlements. `assets/ui/` contains reproducible pixel-art PNG icons and their shared atlas. Regenerate them with `python3 scripts/generate-ui-icons.py`; no image library is required.

World generation runs on the existing worker; GPU and authoritative state changes stay on the render thread. Each explicit turn resolves 300 fixed 0.1-second steps; a stable event queue advances resident work and road freight, with a 256-event budget per update and persisted deadlines. Service terrain requests share generation with camera streaming, prioritize camera chunks and retain at most 512 additional chunks. No thread pool or additional simulation worker is used. Chunk streaming, visibility culling and batched icons keep rendering work bounded. Text is baked at the sizes used by the UI and aligned to pixels. Model requests run outside the render loop and cannot change authoritative game state.

Pinned game dependencies are downloaded by setup. The optional server starts from the pinned llama.cpp release; an existing source checkout is preserved. Dependency projects and model distributions retain their own licenses: [raylib](https://github.com/raysan5/raylib), [nlohmann/json](https://github.com/nlohmann/json), [cpp-httplib](https://github.com/yhirose/cpp-httplib), [llama.cpp](https://github.com/ggml-org/llama.cpp), [Qwen GGUF distribution](https://huggingface.co/unsloth/Qwen3-1.7B-GGUF).

### Validation and performance

After changing code:

```sh
# On Apple Silicon use build-macos-arm64 instead of build.
cmake --build build -j 4
ctest --test-dir build --output-on-failure
```

For background checks in a graphical session, use a real hidden raylib window. The following commands create a temporary world in memory, skip audio, saves and model requests, and write game pixels directly to PNG. The smoke runs use raylib 5 automation events inside the process, without desktop input injection. `--strategy-smoke` checks roster selection, gathering, turn completion, Realm navigation and all nine Fleet previews. `--battle-smoke` sets up an equipped archer and a visible test wolf, captures the targeting panel, then activates Attack and checks ammunition, the kill and the completed turn.

```sh
out=$(mktemp -d)
build/forest_frontier --hidden --frames 120 --seed 42 --log-dir "$out" --screenshot "$out/map.png"
build/forest_frontier --strategy-smoke --width 900 --height 650 --log-dir "$out" --screenshot "$out/realm.png"
build/forest_frontier --battle-smoke --log-dir "$out" --screenshot "$out/battle.png"
build/forest_frontier --panel-smoke resources --log-dir "$out" --screenshot "$out/warehouse.png"
build/forest_frontier --panel-smoke production --log-dir "$out" --screenshot "$out/workshop.png"
build/forest_frontier --panel-smoke shortcuts --log-dir "$out" --screenshot "$out/shortcuts.png"
build/forest_frontier --panel-smoke council --log-dir "$out" --screenshot "$out/council.png"
build/forest_frontier --town-smoke preview --width 1280 --height 800 --log-dir "$out" --screenshot "$out/placement.png"
build/forest_frontier --town-smoke site --width 1280 --height 800 --log-dir "$out" --screenshot "$out/site.png"
```

`--panel-smoke` also accepts `residents`, `projects`, `orders`, `towns`, `growth` and `history` to exercise the State sidebar. Use `directives` for municipal controls, `foreign` to inspect a neighbor's economy, `home` for a fresh menu, `continue` for an in-memory sample world or `pause` to open the pause screen with Esc. Set `FRONTIER_MENU_SCENE` to `forest`, `town`, `coast` or `underwater` to pick a landscape.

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

Implementation choices, validation results and unfinished systems are recorded in [ai/DECISIONS.md](ai/DECISIONS.md), [ai/PROGRESS.md](ai/PROGRESS.md) and [ai/PLACEHOLDERS.md](ai/PLACEHOLDERS.md). The tracked work checklist is [TODO.md](TODO.md). Contribution rules are in [AGENTS.md](AGENTS.md). Keep current-format content/NPC IDs stable, reject obsolete worlds explicitly, and keep public UI/content in English.

First-party C++ sources and tests follow the [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html) and the repository [.clang-format](.clang-format): consistent naming, expanded declarations/control flow, header guards and direct includes. Dependency sources retain their upstream style. Install clang-format >=15 separately for development; the migration was validated with 23.1.3. It is not required to build or play.

```sh
./scripts/format.sh         # Format first-party C++ sources and tests
./scripts/format.sh --check # Verify formatting without edits
```

Set `CLANG_FORMAT=/path/to/clang-format` to use a specific formatter executable. Formatting checks cover layout; naming and design still require review.
