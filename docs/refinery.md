# Make the packs that power your mines

**Start with four cell packs, reserve two and let the refinery fill before sending the big crews.** On fresh terrain in seed 2177, this took just over ten seconds. The crews then brought home 98,304 ore while the refinery mined its own ingredients.

Press **L → Cell refinery** to [place the layout](mill-plans.md). Use **J → Stock orders → Factory orders → Cell refinery**. Select 32 and confirm to start mining. The normal cost of each job and flight applies.

![Refinery ingredients and stock controls](starfall/refinery.png)

## Build near the Hub

Ingredient mining needs **Quantum memory** and **Remote construction**. This layout also uses **The short road** for 256 drones per crew, 1,536 cuts per pack and the range to reach distant deposits.

Build one horizontal row with no gaps. The test starts at X 64, Y −144 and places each machine 16 cells to the right of the previous one.

| Left to right | Machine | Setup |
| --- | --- | --- |
| 1 | Construction depot | Upgrade three times |
| 2 | Stellar ring | Load eight heavy water. Leave at base speed |
| 3–5 | Steam assembler, clay kiln, ceramic furnace | Upgrade each three times |
| 6–8 | Wire drawbench, swing press, low pressure boiler | Upgrade each three times |

The upgrades cost 84 plates in total. The ring powers the depot and drawbench. Dispatch sends ingredients directly from inventory to each station. Leave the crafting stations’ input slots empty. Have 800 survey drones available after building the depot.

1. In **J → Stock orders**, set **Reserve** to **2**. Choose the **20 cell packs** recipe with lithium, electrum, insulated cable and steam. Set a target of **32**.
2. Open **Inputs for 32**. Allow up to **32 drones** per ingredient crew, choose **East 16** and start mining. Leave the stock order running.
3. Wait for **42 packs**. The first crew spends one pack on drilling. Later crews reuse the charge at the same Guide waypoint. One more pack pays for shipping. The two reserved packs stay in inventory. The assembler makes two batches of 20.
4. On **M**, set three named waypoints at the deposits below. Give each a **512-cell width**. In **J → Drones**, assign **256 drones** per waypoint. Select **Mine once**, enter **32,768** and allow **64 moves east**. The 32 spare drones keep the refinery supplied.

| Waypoint | Ore | X | Y |
| --- | --- | ---: | ---: |
| 12 | Hematite | 90 | 238 |
| 11 | Cassiterite | −28 | 22 |
| 10 | Bauxite | −136 | 830 |

Leave 32,768 spaces free for each ore. The depot and research give this setup 49,152 spaces per raw material. The test uses fresh deposits and launches all three crews together. Existing mines, occupied waypoints and launch timing can change the results.

## When fuel runs short

With three packs and two reserved, the refinery holds the last pack for shipping and waits. Lowering the reserve to one lets it start. With four packs, sending the three ore crews immediately spends both available packs on drilling. All three crews then stop before a single shipment leaves.

The stock target includes the reserve. With four packs already stored, five is the smallest target that starts the refinery before the other crews leave. In this trial **eight** kept one spare pack available throughout mining. **32** provided more room for other work.

| Target | Lowest stock after launch | Ticks with an ore crew waiting for packs | Final stock |
| ---: | ---: | ---: | ---: |
| 5 | 2 | 94 | 12 |
| 6 | 2 | 24 | 12 |
| 7 | 2 | 0 | 12 |
| 8 | 3 | 0 | 12 |
| 32 | 26 | 0 | 51 |

## Where the materials went

At target 32, the first batch finished on tick 299 and the three crews left on tick 307. The last ore reached inventory on tick 8,736, or 4 minutes 51.2 seconds from startup at 30 Hz.

- The refinery collected 84 Spodumene, 18 Native gold, 18 Argentite, 2 Malachite, 14 Heartwood, 19 Water, 3 Amberwood and 3 Coal. Those 161 cuts supplied all ingredients for 180 packs.
- The fleet spent 71 packs drilling and 61 moving to fresh ground. One shipping pack paid for eight jobs and retained 504 shipments. The four initial packs plus production left **51 packs** after costs.
- Peak demand reached 1,808 W on a 2,200 W ring. It supplied 10,548,956 watt-ticks, opening four units of heavy water with some charge left in the fourth. **Heavy water still needs replenishment.**

## Run the test

```sh
make -s OUT=build/refinery-study/release check
build/refinery-study/release/check Refinery
TIMTECH_SCALE=1 build/refinery-study/release/check Refinery
```

The quick test checks the failed starts, reserve recovery and a 12,288-ore run. The scale test repeats the 98,304-ore run for each target. The fixture supplies research through The short road, machine parts, upgrade plates, heavy water, drones and starting packs. It removes the starter wood. Placement and upgrades charge their normal costs. There are no orbital, Crown or ship bonuses and no refills.

Each tick the test checks the depot transfer limit of 128 units. It reconciles drone counts, cargo, deliveries, pack spending, unused drill charge and reactor fuel. It records every paid recipe and checks the final inventories against mining, production, byproducts and consumption. All 800 drones must return.
