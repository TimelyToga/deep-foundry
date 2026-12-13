# One live planet from landing to the Crown

The robot starts with 32 wood on seed 2177. It pays for all 63 studies, completes eight Hub repairs and sends a Heliostat swarm into orbit. The longer route continues to all eight asteroid mines and completes the Crown. The clock runs at 30 ticks per simulated second.

## How to keep the workshop running

As soon as **Cloud window** opens, build six silicon arrays in one row with 32 clear cells overhead. Put the electric machines close enough to share their grid. Upgrade the arrays as each level opens. Add the following machines when their research finishes.

| Research completed | Build and load | Where the fuel comes from |
| --- | --- | --- |
| A wheel of steam | Steam turbine with 112 steam | A boiler makes eight steam from four water and one coal. |
| Coal and crude | Gas generator, upgraded once for two plates, with 500 crude oil | Gather at least 630 oil around (80, 999). Keep the surplus for chemistry. |
| A captive star | Stellar ring with 40 heavy water | A centrifuge makes ten heavy water from 16 water and one carbon filter. |

The game uses sunlight before it burns fuel. Leave the generators connected. At orbit, the turbine and gas generator had used their fuel. The stellar ring still had 18 whole units of heavy water in its input slots.

## Power comparison

Both runs used the same mining targets and solar upgrades. Buying and fueling the three backup stations **saved 122.39 simulated minutes** through arrival of the first orbital module, a 58.2% reduction. These times include the extra machines, parts and fuel.

| Milestone or cost | Solar with backup | Solar alone |
| --- | ---: | ---: |
| Final Hub broadcast | 153,154 ticks | 365,088 ticks |
| First heliostat online | 157,941 ticks | 378,235 ticks |
| Total simulated time | 87.75 min | 210.13 min |
| Time in darkness | 44.25 min | 105.00 min |
| Fabrication waiting for power | 0.00 min | 76.85 min |
| Drill strokes, including tunnel clearance | 1,049 | 1,043 |
| Fabrication orders | 1,411 | 1,379 |
| Recipe batches | 2,097 | 2,052 |
| Buildings | 29 | 26 |

Darkness overlaps work and waiting. The wait for power counts ticks when a fabrication order needs a station reporting zero power, including waits before it can be queued. Low power also slows working machines and drone flights. Different arrival times change the terrain and the supplies collected along the way.

After arrival, the test waits until midnight and freezes 12 water into 12 ice. With the heliostat alone, the cryogenic column took 515 ticks. With backup power it took 33 ticks. This extra check is outside the totals above.

## Route and limits

- The robot digs near the Hub and follows three shafts progressively farther east. It reaches about 2,000 cells below the surface. It uses nine normal Hub recalls and survives without an emergency rebuild. The script checks brush radius and reach, waits three ticks per drill stroke and enables **Discard excess** for known materials that could fill during a stroke.
- After the first repair, the robot flies above the weather and sprays mined slate under its feet. The second workshop sits at an altitude of 480 cells. Working there keeps the rain outside the active view. The first workshop still handles orders through the shared inventory.
- Stock 32 cell packs before handing in the electric grid repair, which costs 12 packs. Later, build a depot and fabricate 16 survey drones before restocking to 48 packs. Once **A paired fold** extends the depot range, assign them to survey regions with a 512-cell radius. The script reuses one crew and orders at least 128 cells at a time. With backup power the drones bring back 7,864 cells across 49 assignments. On solar alone, they deliver 7,736 cells across 48 assignments. Both runs spend 11 cell packs on mining flights and 24 on the handheld drill. They have 33 packs left at orbit.
- Both runs harvested 1,664 axion lace, 1,512 heliopause, 1,104 shadow ore and 1,536 aether knots. At launch the pack held 44 axion lace, 96 shadow ore and none of the other two ores. The test does not measure unmined deposits.
- The script knows the terrain and searches around planned coordinates. It calls gameplay functions directly, including the single-recipe **Craft** action. It issues serial orders and waits for each study, order or drone assignment to finish. It skips human aiming, menu navigation and planning time. Treat the results as measurements of these two routes on one seed. Players can overlap jobs, use craft chains or build production lines.

## From orbit to the Crown

The `crown` run continues on the same planet with backup power and no refill of the stellar ring. Ferrum comes online at 94.69 simulated minutes. The full Crown takes **232,219 ticks (129.01 simulated minutes)** from the first landing. This includes 9,493 ticks for the midnight check and 64,785 ticks (35.99 minutes) for the belt expedition. Five whole units of heavy water remain.

1. Prepare the next section’s parts in the workshop before each jump. Press three aluminium into 16 plates. Assemble three lithium, two magnesium, three cables and one steam into eight cell packs. Keep 32 reusable drones in addition to any drones needed for cargo or buildings. The workshop can take orders while the robot is in the belt.
2. Launch more modules as sections require them. After the first Heliostat, the test launches a Clock array, Orbital freight, Deep resonators, another Clock array and another Orbital freight.
3. Land in sector zero. Place the construction depot and gas generator on the shelf with their centers 24 cells left and right of the robot. Upgrade the generator twice for six plates. Load 32 crude oil. This gives every site a 960 W supply.
4. Use **Mark + drones** and assign 32 drones to the local ore. For **Restock**, set the target to the amount already in the pack plus the section quota. Recall the crew after delivery. With **Mine once**, enter only the new quantity and let the crew return automatically. Ship the cargo and keep the grid powered until the section comes online.

| Mine | Ore cut | Mining ticks | Construction load | Build ticks | Oil used¹ | Online at tick |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Ferrum | 512 | 415 | 84 W | 541 | 3 | 170,451 |
| Lacuna | 768 | 600 | 104 W | 661 | 4 | 172,871 |
| Borealis | 1,024 | 796 | 164 W | 782 | 6 | 179,818 |
| Vesper | 1,280 | 988 | 204 W | 904 | 8 | 183,663 |
| Pilgrim | 1,536 | 1,184 | 284 W | 1,082 | 6 | 190,611 |
| Solstice | 2,048 | 1,552 | 364 W | 1,202 | 8 | 201,874 |
| Penumbra | 2,560 | 1,940 | 484 W | 1,383 | 12 | 215,199 |
| Asterion | 4,096 | 3,128 | 644 W | 1,804 | 20 | 232,219 |

¹ Oil includes the unit still burning when the section comes online. Mining draws 72 W. Construction loads include the depot’s 4 W. Fuel changes briefly reduce power, adding one to four ticks per build. Vesper’s Heat exchanger doubles the energy in each new unit of fuel.

The expedition places 696 fabrication orders and 32 mining orders. Drones deliver 13,824 cells of belt ore and 3,088 cells from the planet. They use nine cell packs. The robot uses eight more for jumps. The five extra launches and eight sections ship 14,754 items in total. The test checks cargo payments, local ore counts, construction progress on every tick and the generator’s fuel consumption.

## Keep the order active while drones mine

After **Remote construction** and **Automatic control**, open a missing parts list and choose **Order once**. Leave the order on. If the queue goes idle while the order still needs parts, check the recipe for missing raw materials. Send a **Mine once** crew from the Guide. The stations can use each delivery as it arrives. Confirm the final research, repair, launch or shipment yourself.

On the same seed, the `auto` run completed all 42 requests without restarting any of them. It ordered parts for 24 studies, four Hub repairs, six orbital modules and all eight Crown sections. It still paid for buildings, upgrades, reserve drones and fuel separately. For the Crown it requested the section parts after mining the local ore.

| Measurement | Single recipes and Restock | Order once and Mine once |
| --- | ---: | ---: |
| First heliostat | 157,941 ticks | 145,338 ticks |
| Ferrum | 170,451 ticks | 149,389 ticks |
| Full Crown | 232,219 ticks | 201,718 ticks |
| Total simulated time | 129.01 min | 112.07 min |
| Midnight check including wait | 9,493 ticks | 496 ticks |
| Time excluding that check | 222,726 ticks | 201,222 ticks |
| Manual fabrication orders | 2,107 | 628 |
| Milestone requests | 0 | 42 |
| Drone deployments | 81 | 70 |
| Manual drone recalls | 81 | 0 |
| Order and crew confirmations | 2,269 | 740 |
| Heavy water left in the ring | 5 | 11 |

The two routes reached orbit at different times of day. Removing the wait and ice test from each leaves a **saving of 11.95 simulated minutes**. The order and crew count fell **67.4%**. This counts one confirmation per manual recipe order, milestone request, drone deployment or manual recall. It excludes the ice test, menu navigation, quantity changes, drilling, building and final payments. The script calls game functions directly, so it cannot measure total mouse clicks.

The automated route used 61 of its 70 mining orders to supply active requests. It estimated shortages from recipe inputs, counting each stored item only once and keeping the milestone cargo aside. The game chose the actual production chains. Two cell packs paid for 164 shipments covering 2,274 recipe batches. The test checks each new job and its shipping fee. It tracks ingredients, outputs and drone deliveries together, then checks the entire pack when the queue empties.

## Let stations request raw materials

Once **Quantum memory** opens, start a milestone with **Order once**, then choose **Start mining** for that order. Keep **Exact amount** to conserve cell packs. Select **Min. 128** to save time on repeated trips to the same deposit. Both options need charged crews and a powered construction depot. The minimum size applies to ground deposits.

All three trials below used the same backup power and paid for the same 42 milestones. The last two enabled automatic mining on all 35 requests after Quantum memory. Neither needed a manual mining order to rescue a stalled request. The pilot still supplied buildings and reserves separately and sent its own 32-drone crew for each local Crown quota before requesting the remaining parts.

| Measurement | Crew chosen by pilot (`auto`) | Exact amount (`exact`) | Min. 128 (`full`) |
| --- | ---: | ---: | ---: |
| First heliostat | 145,338 ticks | 122,532 ticks | 114,294 ticks |
| Full Crown | 201,718 ticks | 171,280 ticks | 170,860 ticks |
| Total simulated time | 112.07 min | 95.16 min | 94.92 min |
| Midnight check including wait | 496 ticks | 1,702 ticks | 9,940 ticks |
| Time excluding that check | 201,222 ticks | 169,578 ticks | 160,920 ticks |
| Automatic mining batches | 0 | 104 | 54 |
| Cells from those batches | 0 | 8,431 | 9,608 |
| Cell packs for those batches | 0 | 8 | 11 |
| Manual recipe orders | 628 | 603 | 602 |
| Crews sent by the pilot | 70 | 10 | 9 |
| Order and crew confirmations | 740 | 655 | 653 |
| Mining controls used | 0 | 35 | 70 |

After subtracting the midnight check, **Min. 128 saved 22.39 simulated minutes** over sending crews by hand and 4.81 minutes over Exact amount. It used three more cell packs than Exact amount for automatic mining. Counting the mining controls separately matters. Each order starts with mining off, so enabling it takes one action and switching the batch size takes another.

The trial keeps advancing time until every outstanding crew returns and its depot unloads. It checks the amount mined for each material against the requested quantities, reconciles remaining charge across all crews and verifies pack balances after the jobs finish. It also tests two cases where cargo overlaps with work supplies. A cell pack can pay the next shipment fee while the workshop prepares more packs for Lacuna. Drones for Penumbra can mine and return before the pilot ships them.

## Reproduce

Run from the repository root. Each Journey run starts a fresh planet in memory. The test opens no windows and uses no save slots.

```sh
make OUT=build/journey-automation check
TIMTECH_JOURNEY=1 build/journey-automation/check Journey
TIMTECH_JOURNEY=1 TIMTECH_SOLAR_ONLY=1 build/journey-automation/check Journey
TIMTECH_JOURNEY=crown build/journey-automation/check Journey
TIMTECH_JOURNEY=auto build/journey-automation/check Journey
TIMTECH_JOURNEY=exact build/journey-automation/check Journey
TIMTECH_JOURNEY=full build/journey-automation/check Journey
```

The optional suite advances every tick through `tick_game`. It keeps normal collision, hazards, gravity, weather, day length, local particle simulation, production and factory power. It checks the pack after payments and recipe outputs, reconciles drone cargo and charges with depot deliveries, and verifies the first orbital module finishes. The [campaign cost check](balance.md) separately measures recipes and research under constant full sun.
