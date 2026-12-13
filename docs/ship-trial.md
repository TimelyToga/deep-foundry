# Starport trial

The trial launched one of each ship, then repeated all four launches with the larger second bills. It used the campaign simulation at 30 ticks per second, without rendering or audio.

```sh
make OUT=build/starport-trial -s check
build/starport-trial/check Starport
TIMTECH_SCALE=1 build/starport-trial/check Starport
```

| At arrival | Ships | Ore mined | Finished parts shipped | Total cargo | Game ticks |
| --- | ---: | ---: | ---: | ---: | ---: |
| First stellar forge | 4 | 49,152 | 288 | 49,440 | 4,186 |
| Second stellar forge | 8 | 147,456 | 864 | 148,320 | 9,372 |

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

## Rank limits

A separate calculation uses synthetic stellar forge histories at 7, 8, 9 and 1,000,000 arrivals. The eighth hull and later repeats each require 1,048,576 Umbrium ore, 524,288 Aetherium ore, 64 world anchors, 192 fusion cells and 16,384 W for 62 seconds of assembly. The test rejects a history short by one cut on either asteroid and prevents another launch at the trip limit. It does not mine or launch these larger hulls.
