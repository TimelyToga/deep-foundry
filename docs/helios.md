# Helios

After the first four colonies restore the second sun, open **O → Helios**. A ring around the star gives the four ship classes a second job. You can work on the relays in any order.

![Four relays drawing power from separate colony grids](starfall/heliosgrid.png)

## How to start the ring

For automatic mining, assembly and relay installation, use [Queue → Auto supply](convoys.md). You can also control each stage directly.

1. Commission a second ship of the class shown on a relay. **Open Starport** takes you there.
2. Use **Mine fleet** for the two designated asteroids. Each relay needs 32,768 units of each ore. You need both the ore in storage and that many unspent cuts on the matching asteroid. Ships and relays draw from the same record.
3. Select **Prepare parts** for 16 anchors and 32 matrices. **Install relay** spends all four stacks. The four relays together consume 262,144 ore, 64 anchors and 128 matrices.
4. In **Colony grids**, check each original landing pad. Connect a depot within 320 cells. Allow an extra 4,096 W at each one. A fully upgraded solar outpost has enough headroom if the panels are clear and the grid has no large competing loads.
5. Select **Start synchronized power**. At full supply it takes one minute. Progress follows the weakest grid. All four keep drawing power, so pause the project to repair a shortage. A missing depot pauses the project automatically. You keep the completed work.

You can visit the original pads with **View colony** even if you have charted another system. Select a colony and use **Power forecast** to check the grid. A struggling colony can switch to a stronger local depot. The selection and progress survive a save.

![Ring output after the last ship upgrades](starfall/heliosonline.png)

## What each ship does

Select a ship in **Ring output** to plan its next rank. At rank eight you get these limits.

- **Freight carrier** pays for 12,288 cuts per pack.
- **Deep prospector** lets each of the twelve crews field 8,192 drones. It also searches farther for the next deposit.
- **Survey sailship** doubles solar collection. With the first restored system you get three times the original output. With nine restored systems the total reaches four times the original output.
- **Stellar forge** can run eight batches per tick on a fully powered machine that takes one tick per recipe.

**Start overdrive** opts into parallel production. One spare pack buys 256 additional batches across the factory. The first batch on each machine runs normally. You pay for every ingredient and need space for every output. A blocked machine spends no extra credit. Unused credit is kept when you switch off overdrive or save.

Keep a repeating cell pack order running with input mining enabled. Overdrive and depot service then leave two extra packs for the refinery above your personal reserve. This prevents them from using the last fuel needed to obtain the next load of raw materials.

![The ring in the sky over the home Hub](starfall/heliossky.png)

## From a fresh landing

Both Starfall 1.17 runs start on seed 2177 with 32 wood. They continue the [industry route](journey.md) after the second sun. They advance every simulation tick and pay the full costs. The pilot knows where to drill. These times exclude planning and using the menus.

To repeat the route with manual delivery of the power kits, run `TIMTECH_JOURNEY=helios make journey`.

1. Return to the original workshop. Load 32 heavy water in its stellar ring, upgrade it twice and install a level-two orbital lift on the depot grid.
2. Prepare 265 drones, about 120 packs and at least 384 oil. **J → Drones → Fuel → Fleet service** spends eight drones to equip the belt. The eight mining orders in this run needed eleven refueling flights. They used 352 oil and eleven spare packs.
3. Build in the order Forge, Carrier, Prospector, Sailship. For each class, prepare the parts and use two crews of 128 for the second ship. Complete its relay with the same crews. Allow ground crews to move when a deposit runs out. The pilot allowed 16 moves per order. Each actual move costs one extra pack.
4. To gather wood again, start at the last mining pin for Heartwood. The original forest may be gone. Build a stellar ring two tiles west of each original colony depot. Upgrade it once and load two heavy water. Together the four grids sustained all four relays at full power for 60 seconds.

The ring came online at tick 297,280, **165.16 simulated minutes from landing**. The pilot still had 100 HP, 257 drones and 31 packs. There were 657 manual fabrication orders, including local machine loads. The count excludes travel, structure placement and automatic orders.

## Run the queue from a fresh landing

Run `TIMTECH_JOURNEY=queue make journey`. The pilot fits service drones at eight depots, orders one more ship of each class, enables all supply switches and adds the four relays. Two crews of up to 128 drones supply the yard.

The queue finished in 45,695 ticks, or 25.39 simulated minutes. The factory completed 63 jobs. Crews mined 360,969 cells in 48 assignments. The yard spent 8 packs on group dispatches, 67 on mining and 8 on launches and relay installations. Service drones delivered 13 loads of 32 oil. The workshop used existing freight credit.

The pilot ordered four level-one stellar ring kits with fuel, delivered them to the colonies and paid for the upgrades. The ring came online at tick 286,336, **159.08 simulated minutes from landing**. The pilot had 257 drones, 18 packs and 100 HP left. The route used 638 manual fabrication orders. All four power kits together took eight additional factory jobs and no additional manual fabrication.

## Reproduce the large tests

```sh
make check
build/check Helios
TIMTECH_HELIOS=1 build/check Mill
TIMTECH_HELIOS=boost build/check Mill
TIMTECH_HELIOS=1 build/check Settlement
```

These are equipped late-game tests on seed 2177. The first test starts with the first system restored, rank-two ships, drones and supplies. Eight crews mine all four relay bills. It checks duplicate payment, a full outage, partial power, losing a depot, switching to another grid, saving, loading and charting a new system. A separate production check counts paid batches and remaining credit. The [foundry](mill.md) and [mining](settlement.md) runs start with a working ring.
