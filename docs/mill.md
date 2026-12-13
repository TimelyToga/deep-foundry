# Growing a fleet from planetary deposits

**24 survey drones grew to 24,576 in 21,613 ticks** on planet 2177. That is 12 minutes at 30 Hz. Three stock orders ran unattended. The crews removed and delivered 59,508 cells, and the factory made 24,552 new drones. All crews returned.

## Starting equipment and supplies

This trial starts after the final Hub delivery with all research and 16 heliostats. It grants no other orbital modules, Crown sections, ship arrivals or project rewards. It measures the cost of growing the fleet after the factory is built.

The test supplies the construction materials for 67 sites, including the drone used in the depot, plus 804 metal plates for three upgrades per site. All sites share one grid.

| Count | Equipment |
|---|---|
| 22 | Silicon arrays with clear sky above them |
| 4 each | Steam assembler, clay kiln, ceramic furnace, swing press, photon foundry, wire drawbench, low pressure boiler, stamp crusher, sluice table, density centrifuge |
| 1 each | Electrolyzer, pressure reactor, fraction tower, plasma arc furnace, construction depot |

After installation, the only loose supplies are **24 drones, five cell packs and the expedition's 32 Heartwood**. One pack pays for travel to a sky island above the weather. This keeps rain out of the water count. The player has four packs left at the start of production. Nothing is added during the run.

## Set the orders

Use **L → Drone foundry** to [place the layout](mill-plans.md). Pause and open **J → Stock orders**. Set **Reserve** to **2** and leave the survey waypoints free. Select **Factory orders → Drone foundry → 24576**. Check any targets marked for replacement and confirm **Start 3 orders and mining**. The fleet order pauses when all drones are in storage.

![Drone foundry targets and mining settings](starfall/foundry.png)

To enter the same orders by hand, set these targets in sequence. Check each batch size because several recipes have the same output.

| Product | Station | Units per batch | Target |
|---|---|---:|---:|
| Cell pack | Steam assembler | 20 | 64 |
| Wood chips | Stamp crusher | 10 | 320 |
| Survey drone | Photon foundry | 12 | 24,576 |

For each saved order, open **Inputs**, select **256 / crew** and **East 64**, then choose **Start mining**. Resume play. The crew size is a limit. Dispatch divides the available drones among missing materials. A crew can move east up to 64 times if it exhausts a region. Each move costs one pack.

The first batch of drones finished at tick 2,791. The fleet passed 1,000 drones at tick 4,354 and had at most 1,136 working away from the depot at once. Dispatch counts drones on one-time runs toward the fleet target. For a manual order, click **Keep stocked** to change it to **Pause at target**. This prevents the workshop from replacing drones that you deploy permanently.

## If production stops

Check **Mining inputs → Dispatch** or select a material and choose **View crew**. If only reserve packs remain and no crew has charge, lower the reserve by one or supply another pack. In a separate four-pack check, travel and the first shipment left two protected packs. The crusher made 100 wood chips, but the crews cut zero cells. Lowering the reserve to one let mining start. Restoring it to two once stock exceeded 32 still let the short run finish.

For an exhausted or out-of-range crew, check the [route and depot range](ground.md). Check for shade if the grid is short of power. On seed 11, moving the solar row from Y −272 to −256 restored full output. The same five-pack plan finished on seeds 1, 11, 2178, 2179, 2180 and 3333 in separate trials with local sky landing sites. Times ranged from 21,365 to 24,537 ticks.

## Cost and verification

The grid produced 10,560 W even at midnight. Peak load was 8,928 W. Production and mining used 150,471,910 watt-ticks.

| Cell packs | Units |
|---|---:|
| Starting stock | 5 |
| Made by the factory | 1,816 |
| Used in power cores | 1,638 |
| Used for drilling | 45 |
| Used to move mining regions | 57 |
| Used to ship 837 jobs | 2 |
| Used for travel | 1 |
| Left in storage | 78 |

The headless test starts at midnight. The arrays start at (−160, −272) and extend east. Each of four groups occupies two columns below the arrays. Fill each group left to right, then down, in the equipment order above. Place the five remaining machines in one column immediately east of the groups. The paid landing is at (168, −380). Timing starts after one setup tick.

```sh
make -s OUT=build/mill-study/release check
build/mill-study/release/check Mill
TIMTECH_SCALE=1 build/mill-study/release/check Mill
```

The short test grows to 384 drones. The full run targets 24,576. Both check power, protected packs, crew charge and cargo in transit every tick. The test records every recipe in each paid job, including intermediate products and byproducts. At the end it regenerates edited terrain from the seed, compares cell losses with the harvest counters and balances every item against final storage.

## After restoring the four Dawn worlds

Select **49,152** in **Factory orders → Drone foundry** after restoring Pyra. This is enough for twelve crews of 4,096 with all upgrades. The test starts with 16 of each orbital module, all eight Crown sections, one ship of each type and all four worlds restored in the first system. It includes the historical ore credit for the Crown and ships. The same 67 sites, 24 drones, five packs and 32 Heartwood start the run.

**All 49,152 drones were in storage after 17,777 ticks** (9 minutes 53 seconds at 30 Hz). The fleet passed 1,000 at tick 3,549 and reached 24,576 at tick 10,588, counting deployed drones. The factory made 49,128 new drones from 114,689 cells delivered by its crews.

The factory made 3,476 packs and finished with 73. The lowest stock was two, exactly the reserve. Power cores used 3,276 packs, drilling used 23, moving crews used 106, travel used one and shipping 1,611 jobs used two.

The main delay was getting ingredients. Of 5,925 checks of the drone order, Dispatch reported missing inputs 4,283 times and busy stations or a full queue 256 times. Peak demand was 9,702 W against 31,680 W available. The preset used up to 256 drones per crew and deployed at most 1,523 at once. The 256 limit applies to each crew. Dispatch may start several at once.

```sh
make -s OUT=build/megamill-study check
TIMTECH_MEGAMILL=1 build/megamill-study/check Mill
```

## 98,304 drones after Helios

This test grants [the ring](helios.md) and rank eight for all four ships. It uses the same 67 equipped sites, 24 drones, five packs and 32 wood. Set a two-pack reserve and choose **O → Helios → Ring output → Start overdrive**. Select **Drone foundry → 98304**. The foundry uses larger raw material orders once the fleet can support them.

The baseline finished in 32,721 ticks, or 18 minutes 11 seconds. With overdrive it finished in **14,158 ticks, or 7 minutes 52 seconds**. Crews delivered 232,493 cells. The factory made 7,132 packs and had 73 left when the last crew returned. The lowest stock was two. Overdrive used 268 packs for 68,599 extra batches and left nine batches prepaid. Peak demand rose from 9,210 W to 12,102 W.

Run `TIMTECH_HELIOS=1 build/check Mill` for the baseline and `TIMTECH_HELIOS=boost build/check Mill` for overdrive.
