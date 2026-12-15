# One live planet from landing to Helios

## Starfall 1.17

Run `make tutorial` for the actual opening controls at three window sizes. Each run starts a new expedition on seed 2177. The pilot drills eight times, studies five technologies, queues four hand orders and loads and collects seven times at the kiln and furnace. It delivers the first repair and places the research bench. This checks the [player controls](crafting.md) separately from the longer simulation below.

The longer runs use game calls and advance every simulation tick. They pay for inputs, select local recipes and collect both products. They explicitly connect machines to Dispatch when automated orders need them. Neither test models the time a person spends navigating menus. Times below are simulation time at 30 ticks per second.

| Milestone on seed 2177 | `make journey` | `TIMTECH_JOURNEY=queue make journey` |
|---|---:|---:|
| Hub signal | 118,062 ticks | 95,478 ticks |
| First orbital module | 120,942 ticks | 97,512 ticks |
| Eighth Crown section | 164,154 ticks | 148,336 ticks |
| Helios ring | Run ends at Crown | 286,336 ticks |

The queue run used the industrial route, including 18 research programs. It installed four powered colonies and four stellar ring kits. At Helios the pilot had 257 drones, 18 cell packs and full health. Mining crews delivered 465,755 units of ore and other materials. The [manual and queued routes to Helios](helios.md#from-a-fresh-landing) both reached full power. See the [separate 64-seed cost check](balance.md) for the material requirements of the eight ages.

## Historical runs through 1.16

The following comparisons used the previous cargo lists and a queue that could use local stations. Use the controls above in 1.17. The older runs remain here for comparison.

All seven runs started with 32 wood on seed 2177. The robot paid for all 63 studies, completed eight Hub repairs and launched a Heliostat swarm. Two runs stopped after testing the heliostat at midnight. The other five continued to all eight asteroid mines and completed the Crown.

**The scripted pilot knows where to dig.** It searches the terrain around planned coordinates and calls gameplay functions directly. The times exclude human aiming, menu navigation and planning. The clock runs at 30 ticks per simulated second, or 1,800 ticks per minute.

## Time from landing to the Crown

All five routes used solar arrays with backup power. After the first heliostat arrived, the pilot waited for midnight and made 12 ice. The last column subtracts only that wait and ice test. The clock kept running during the check. Skipping it in play could change the weather and daylight during the expedition.

| Route | First heliostat | Crown complete | Total time | Midnight check | Time excluding check |
| --- | ---: | ---: | ---: | ---: | ---: |
| Single recipes and Restock (`crown`) | 158,566 ticks | 232,576 ticks | 129.21 min | 8,868 ticks | 223,708 ticks (124.28 min) |
| Order once and Mine once (`auto`) | 145,662 ticks | 201,894 ticks | 112.16 min | 172 ticks | 201,722 ticks (112.07 min) |
| Automatic mining, Exact amount (`exact`) | 122,712 ticks | 171,192 ticks | 95.11 min | 1,522 ticks | 169,670 ticks (94.26 min) |
| Automatic mining, Min. 128 (`full`) | 119,190 ticks | 172,632 ticks | 95.91 min | 5,044 ticks | 167,588 ticks (93.10 min) |
| Craft set, Craft chain and Min. 128 (`bench`) | 137,040 ticks | 193,560 ticks | 107.53 min | 8,794 ticks | 184,766 ticks (102.65 min) |

**Exact amount** finished first including the midnight check. **Min. 128** took the least time outside that check. The **bench** route needed the fewest order and crew confirmations. These comparisons apply to the scripts on this seed.

## How to keep the workshop running

As soon as **Cloud window** opens, build six silicon arrays in one row with 32 clear cells overhead. Put the electric machines close enough to share their grid. Upgrade the arrays as each level opens. Add the following machines when their research finishes.

| Research completed | Build and load | Where the fuel comes from |
| --- | --- | --- |
| A wheel of steam | Steam turbine with 112 steam | A boiler makes eight steam from four water and one coal. |
| Coal and crude | Gas generator, upgraded once for two plates, with 500 crude oil | Gather at least 630 oil around (80, 999). Keep the surplus for chemistry. |
| A captive star | Stellar ring with 40 heavy water | A centrifuge makes ten heavy water from 16 water and one carbon filter. |

The grid uses sunlight first. Leave the generators connected. In the `1` run with backup power, the turbine and gas generator had no fuel left in their input slots at orbit. The stellar ring still had 18 whole units of heavy water.

## Power comparison

The two runs to orbit used the same mining targets and solar upgrades. Backup power **saved 122.21 simulated minutes (58.1%)** on the trip to orbit. This includes the time to make the extra machines, parts and fuel.

| Milestone or cost | Solar with backup (`1`) | Solar alone (`1` with `TIMTECH_SOLAR_ONLY=1`) |
| --- | ---: | ---: |
| Final Hub broadcast | 153,745 ticks | 365,630 ticks |
| First heliostat online | 158,566 ticks | 378,538 ticks |
| Total simulated time | 88.09 min | 210.30 min |
| Time in darkness | 44.59 min | 105.00 min |
| Fabrication waiting for power | 0 ticks (0.00 min) | 138,334 ticks (76.85 min) |
| Drill strokes, including tunnel clearance | 1,046 | 1,043 |
| Fabrication orders | 1,411 | 1,379 |
| Recipe batches | 2,097 | 2,052 |
| Buildings | 29 | 26 |

Darkness overlaps work and waiting. The wait for power counts ticks when a required station reported zero power, including waits before the pilot could queue a recipe. When supply falls short, each load gets the same percentage of its demand. This slows machines and drone flights. Different arrival times also change the terrain and supplies collected along the way.

The table stops at orbit. At midnight, the cryogenic column froze 12 water into 12 ice in 514 ticks on heliostat power alone and 33 ticks with backup power.

## Route and limits

- The robot digs near the Hub and follows three shafts progressively farther east. It reaches about 2,000 cells below the surface. It uses nine normal Hub recalls and survives without an emergency rebuild. The script checks brush radius and reach, waits three ticks per drill stroke and enables **Discard excess** for known materials that could fill during a stroke.
- After the first repair, the robot flies above the weather and sprays mined slate under its feet. The second workshop sits at an altitude of 480 cells. Working there keeps the rain outside the active view. The first workshop still handles orders through the shared inventory.
- Stock 32 cell packs before handing in the electric grid repair, which costs 12 packs. Later, build a depot and fabricate 16 survey drones before restocking to 48 packs. Once **A paired fold** extends the depot range, assign them to survey regions with a 512-cell radius. The script reuses one crew and orders at least 128 cells at a time. With backup power the drones bring back 7,864 cells across 49 assignments. On solar alone, they deliver 7,736 cells across 48 assignments. Both runs spend 11 cell packs on mining flights and 24 on the handheld drill. They have 33 packs left at orbit.
- Both runs harvested 1,664 axion lace, 1,512 heliopause, 1,104 shadow ore and 1,536 aether knots. At orbit the pack held 44 axion lace, 96 shadow ore and none of the other two ores. The test does not measure unmined deposits.
- In these two runs the pilot used **Craft** for single recipes. It waited for each study, order or drone assignment to finish before starting the next. Players can overlap jobs, use craft chains or build production lines.

## From orbit to the Crown

The `crown` run followed the backup route through orbit and continued without refilling the stellar ring. Ferrum came online 94.70 simulated minutes after landing. The expedition from the end of the midnight check to the completed Crown took **65,142 ticks (36.19 minutes)**. Five whole units of heavy water remained.

1. Prepare the next section’s parts in the workshop before each jump. Press three aluminium into 16 plates. Assemble three lithium, two magnesium, three cables and one steam into eight cell packs. Keep 32 reusable drones in addition to any drones needed for cargo or buildings. The workshop can take orders while the robot is in the belt.
2. Launch more modules as sections require them. After the first Heliostat, the test launches a Clock array, Orbital freight, Deep resonators, another Clock array and another Orbital freight.
3. Land in sector zero. Place the construction depot and gas generator on the shelf with their centers 24 cells left and right of the robot. Upgrade the generator twice for six plates. Load 32 crude oil. This gives every site a 960 W supply.
4. Use **Mark + drones** and assign 32 drones to the local ore. For **Restock**, set the target to the amount already in the pack plus the section quota. Recall the crew after delivery. With **Mine once**, enter only the new quantity and let the crew return automatically. Ship the cargo and keep the grid powered until the section comes online.

| Mine | Ore cut | Mining ticks | Construction load | Build ticks | Oil units opened | Online at tick |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Ferrum | 512 | 427 | 84 W | 540 | 3 | 170,462 |
| Lacuna | 768 | 611 | 104 W | 660 | 4 | 172,892 |
| Borealis | 1,024 | 807 | 164 W | 780 | 6 | 179,853 |
| Vesper | 1,280 | 999 | 204 W | 900 | 8 | 183,707 |
| Pilgrim | 1,536 | 1,195 | 284 W | 1,080 | 6 | 190,681 |
| Solstice | 2,048 | 1,563 | 364 W | 1,200 | 8 | 202,003 |
| Penumbra | 2,560 | 1,951 | 484 W | 1,380 | 12 | 215,414 |
| Asterion | 4,096 | 3,151 | 644 W | 1,800 | 20 | 232,576 |

Mining draws 72 W including the depot’s 4 W. Construction loads also include the depot. Each generator met the full load on every construction tick, including ticks when it opened another unit of oil. The oil count includes any unit still burning when the section came online. Vesper’s Heat exchanger doubles the energy in each new unit of fuel.

During the expedition the pilot placed 696 fabrication orders and 32 mining orders. Drones delivered 13,824 cells of belt ore and 3,088 cells from the planet. They used nine cell packs. The robot used eight more for jumps. The five extra launches and eight sections shipped 14,754 items in total. The test checks cargo payments, local ore counts, construction progress on every tick and the generator’s fuel consumption.

## Keep the order active while drones mine

After **Remote construction** and **Automatic control**, open a missing parts list and choose **Order once**. Leave the order on. If the queue goes idle while the order still needs parts, check the recipe for missing raw materials. Send a **Mine once** crew from the Guide. The stations can use each delivery as it arrives. Confirm the final research, repair, launch or shipment yourself.

The `auto` pilot completed all 42 requests without restarting any of them. It ordered parts for 24 studies, four Hub repairs, six orbital modules and eight Crown sections. It paid for buildings, upgrades, reserve drones and fuel separately. At each asteroid it mined the local ore before requesting the remaining parts.

The pilot used 61 of its 70 crew assignments to supply active requests. It estimated shortages from recipe inputs, counted each stored item only once and kept the milestone cargo aside. The game chose the production chains. Two cell packs paid for 165 shipments covering 2,274 recipe batches. The test checks each new job and its shipping fee. It tracks ingredients, outputs and drone deliveries together, then checks the entire pack when the queue empties.

Ferrum came online at tick 149,400 in `auto` and tick 170,462 in `crown`. At Crown completion, the stellar ring held 11 whole units of heavy water in `auto` and five in `crown`. Excluding the midnight check, `auto` saved **12.21 simulated minutes** and reduced order and crew confirmations by **67.3%**.

### What the pilot confirmed

| Action | `crown` | `auto` | `exact` | `full` | `bench` |
| --- | ---: | ---: | ---: | ---: | ---: |
| Manual fabrication orders | 2,107 | 629 | 610 | 611 | 132 |
| Order once requests | 0 | 42 | 42 | 42 | 22 |
| Crews sent by the pilot | 81 | 70 | 9 | 10 | 8 |
| Manual crew recalls | 81 | 0 | 0 | 0 | 0 |
| **Order and crew confirmations** | **2,269** | **741** | **661** | **663** | **162** |
| Craft set reviews | 0 | 0 | 0 | 0 | 100 |
| Mining controls used | 0 | 0 | 35 | 70 | 44 |

Count one confirmation each time the pilot orders a recipe, submits a request, sends a crew or recalls it manually. A paid set or chain counts as one manual fabrication order. Reviews, returning to the list and mining controls are separate actions. Each request starts with mining off. Enabling mining takes one action and changing the batch size takes another.

The count excludes the midnight check, menu navigation, quantity changes, drilling, building and final payments. The pilot calls game functions directly, so these counts cannot measure total mouse clicks.

## Let stations request raw materials

After **Quantum memory**, choose **Order once → Inputs → Start mining**. Keep a steam assembler active and a construction depot powered. Supply spare drones and keep cell packs above the reserve. **Exact amount** orders the estimated shortage. **Min. 128** requests at least 128 cells per ground trip when storage permits. Asteroid quotas stay exact.

The `exact` and `full` pilots used automatic mining for all 35 requests after Quantum memory. Both paid for the same 42 milestones as `auto`. Neither needed to send a crew to rescue a stalled request. Both supplied buildings and reserves separately and sent their own 32-drone crew for each local Crown quota before requesting the remaining parts.

| Automatic mining | `exact` | `full` | `bench` |
| --- | ---: | ---: | ---: |
| Requests with mining enabled | 35 | 35 | 22 |
| Mining batches | 110 | 55 | 53 |
| Cells delivered | 8,474 | 9,866 | 9,334 |
| Cell packs spent | 10 | 11 | 11 |

Excluding the midnight check, **Min. 128 saved 18.96 simulated minutes** over sending crews by hand and **1.16 minutes** over Exact amount. It halved the number of automatic mining batches and used one extra cell pack for those batches.

The trial keeps advancing time until every outstanding crew returns and its depot unloads. It checks the amount mined for each material against the requested quantities, reconciles remaining charge across all crews and verifies pack balances after the jobs finish. A cell pack above the reserve can pay the next shipment fee while the workshop prepares more packs for Lacuna. Drones for Penumbra can mine and return before the pilot ships them.

## Prepare a set at the research bench

Use **Review chain → Queue chain** for a single item, even before you build the research bench. Once the bench is ready, open **Plans** or **Milestone** in Supplies. With automatic ordering off, select **Craft set**. Check which missing parts it covers and what it will spend. Select **Queue set** to pay for one job. The bench keeps finished items for that delivery. If the review leaves parts out, use **Back to list**. Later in the campaign, **Order once** with mining enabled can collect missing raw materials.

The `bench` pilot queued **78 of 100 sets reviewed**. It accepted a set only if it covered every missing stack. Those 78 jobs supplied 174 stacks for 23 building plans, 43 studies, six Hub repairs, three orbital modules and three Crown sections. Of the 54 remaining manual jobs, 38 were multi-step chains. The pilot also used **Order once** with **Min. 128** for 22 requests. It harvested the eastern tree during **Courier thrusters** research to reach the same target of 380 wood before the terrain changed.

| Cumulative manual orders | `full` | `bench` |
| --- | ---: | ---: |
| Through Deep chemistry | 320 | 61 |
| Through Remote construction | 405 | 71 |
| Through Quantum memory | 449 | 87 |
| At first heliostat | 519 | 99 |
| At full Crown | 611 | 132 |

Compared with `full`, the bench route needed **501 fewer order and crew confirmations (75.6%)** and took **9.54 more simulated minutes** excluding the midnight check. Multi-step jobs add about a third of each recipe’s base time. The pilot waited for each bench job to finish, while **Order once** could run several jobs together.

## Reproduce

Run from the repository root. Each Journey run starts a fresh planet in memory. The test opens no windows and uses no save slots.

```sh
make OUT=build/bench-journey check
TIMTECH_JOURNEY=1 build/bench-journey/check Journey
TIMTECH_JOURNEY=1 TIMTECH_SOLAR_ONLY=1 build/bench-journey/check Journey
TIMTECH_JOURNEY=crown build/bench-journey/check Journey
TIMTECH_JOURNEY=auto build/bench-journey/check Journey
TIMTECH_JOURNEY=exact build/bench-journey/check Journey
TIMTECH_JOURNEY=full build/bench-journey/check Journey
TIMTECH_JOURNEY=bench build/bench-journey/check Journey
```

The optional suite advances every tick through `tick_game`. It keeps normal collision, hazards, gravity, weather, day length, local particle simulation, production and factory power. It checks the pack after payments and recipe outputs, reconciles drone cargo and charges with depot deliveries, and verifies the first orbital module finishes. The [campaign cost check](balance.md) separately measures recipes and research under constant full sun.
