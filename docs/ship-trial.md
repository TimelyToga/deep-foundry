# Starport trial

The trial launched one of each ship, then repeated all four launches with the larger second bills. It used the campaign simulation at 30 ticks per second, without rendering or audio.

```sh
make OUT=build/voyage-test -s check
build/voyage-test/check Starport
TIMTECH_SCALE=1 build/voyage-test/check Starport
TIMTECH_VOYAGE=1 build/voyage-test/check Starport
TIMTECH_VOYAGE=plan build/voyage-test/check Starport
```

| At arrival | Ships | Ore mined | Finished parts shipped | Total cargo | Game ticks |
| --- | ---: | ---: | ---: | ---: | ---: |
| First stellar forge | 4 | 49,152 | 288 | 49,440 | 4,198 |
| Second stellar forge | 8 | 147,456 | 864 | 148,320 | 9,384 |

The first row is the quick test. The second row includes the first four ships. The totals include the planned power outage and exclude the later checks that dismantle the factory.

## Starting conditions

The fixture uses planet seed 2177 and supplies the final drill grade, all research, the broadcast, 16 of each orbital module and all eight Crown sections. It sets the ore history to the exact cost of those sections. Each ship starts with zero credit for ore, zero cargo and zero work.

The fixture supplies machine kits, upgrade plates, 16,384 survey drones and 40 cell packs. Each asteroid in sector 0 gets a construction depot upgraded three times and a fusion reactor upgraded twice with four units of deuterium. Placement and upgrades spend the normal material costs. The player stays at the Hub during construction.

The fixture supplies the finished parts below. Wings mine both ore stacks from the generated world and deliver them through the depots. Each second ship costs twice the quantity in every column.

| Ship | 8,192 ore from | 4,096 ore from | Finished parts |
| --- | --- | --- | --- |
| Freight carrier | Ferrum | Borealis | 48 alloy frames and 64 electric motors |
| Deep prospector | Lacuna | Vesper | 16 sensor arrays and 64 coolant canisters |
| Survey sailship | Pilgrim | Solstice | 48 solar sails and 16 memory matrices |
| Stellar forge | Penumbra | Asterion | 8 world anchors and 24 fusion cells |

## What the test checks

- **Payment.** Mining orders return every drone. The trial reconciles cuts, pack charge, deliveries, inventory, cargo and reactor fuel. It also offers imported carrier ore before mining and after arrival. The port must leave that ore untouched because the previous cuts already paid for the Crown or a ship. The trial removes the imports before the next order.
- **Power.** The first carrier draws 2,048 W across eight grids. With four reactors off it gets 1,024 W. With all reactors off, work stops. After restoring power the trial switches to the prospector, loads 64 units, then resumes the carrier. Each ship keeps its own progress.
- **Checkpoints.** The trial saves and reloads during loading, while both ships are paused, and halfway through the 180-tick launch. The rank changes only on arrival. The game rejects a second launch of the same hull.
- **Bonuses.** The trial checks storage, drone range, bore depth and recipe duration. It measures the drone search budget and spends a pack on a fold jump. The second mining round also measures the carrier's higher unloading rate.
- **Dismantling.** After recording the totals, the trial supplies 128 extra motors, starts another carrier and removes every building. Cargo must stop moving immediately.

## Rank-eight voyage

Both `TIMTECH_VOYAGE=1` and `TIMTECH_VOYAGE=plan` launched a rank-eight stellar forge in **25,146 game ticks**. That is 13 minutes and 58 seconds of game time. Each optimized run took about 1.1 seconds of wall time without rendering.

This run starts a separate world with the same seed and campaign unlocks. It supplies seven prior ships of each class and exactly the ore history those ships and the Crown consumed. The new forge starts with empty holds and zero work. The fixture supplies 64 world anchors, 192 fusion cells, 16,384 drones, 400 cell packs, machine kits, upgrade plates and 128 units of deuterium per reactor.

| Phase | Ticks | Measured result |
| --- | ---: | --- |
| Setup | 480 | Eight landings and eight independent grids, with one depot and reactor per grid |
| Mining and delivery | 19,553 | 1,048,576 units of Shadow ore and 524,288 Aether knots in 920 trips |
| Loading | 3,073 | 1,573,120 units deducted from storage |
| Assembly | 1,860 | 16,384 W requested for 62 seconds at full power |
| Launch | 180 | Forge rank increased from seven to eight on arrival |

Four wings started at Penumbra in sectors 0, 16, 32 and 48. Four more started at Asterion in sectors 64, 80, 96 and 112. Each wing moved east when its asteroid ran out. The trial checks each tick that every cut is in flight, in a depot or delivered. All 16,384 drones returned.

The manual run assigns each wing separately. The `TIMTECH_VOYAGE=plan` run asks the mining planner for eight crews of 2,048 drones, moving east. The planner splits each ore quota four ways and forecasts 32,800 W for the crews and 260 packs for cutting. The test checks that the preview preserves existing marks and progress. It verifies each route against its original depot, then sends the plan and checks that a second attempt cannot charge the player again.

The rank-seven sailship let the player make eight landings on one pack. The wings spent 36 packs to move between sectors and 260 packs to mine. They retained charge for 24,576 more cuts. Manual dispatch left 103 packs. Sending the mining plan cost one additional pack and left 102.

The grids generated **504,233,296 watt-ticks** across all five phases. Each reactor drew the next unit of fuel as needed. The eight grids supplied the full request on every loading and assembly tick. The test checks progress against the actual power share on each grid and reconciles generation with fuel consumed.

## Rank limits

The quick and scale tests also check synthetic stellar forge histories at 7, 8, 9 and 1,000,000 arrivals. They verify that later hulls retain the rank-eight price, reject a history short by one cut on either asteroid and prevent another launch at the trip limit.
