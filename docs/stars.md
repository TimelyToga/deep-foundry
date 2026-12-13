# From 32 wood to a second sun

The `stars` pilot reached the second sun in **273,988 ticks (152.22 simulated minutes)** on seed 2177. It started with the normal 32 wood, paid for 63 studies and eight Hub repairs, launched six satellites and built all eight Crown sections. The same robot then commissioned four ships and restored four worlds. It received no extra materials, research, fuel or progress.

Run from the repository root. The test starts a fresh planet in memory and opens no windows.

```sh
make -s OUT=build/stars-pilot check
TIMTECH_JOURNEY=stars build/stars-pilot/check Journey
```

The [bench route](journey.md) reached the Hub broadcast at tick 134,244, the first heliostat at 137,040 and the Crown at 193,560. Its midnight power test, including the wait, took 8,794 ticks. All times here include that check. The game advances at 30 ticks per second.

## Build the fleet

Make the parts first. Use the two ore orders on each ship's cargo list to send 32 drones to the original asteroid mines. The port checks both the ore in storage and the number of fresh cuts since the previous delivery. Loading draws power from the existing depot grids. The forge arrives first so the workshop can use its production bonus.

| Ship | 8,192 ore | 4,096 ore | Other cargo | Arrival tick |
| --- | --- | --- | --- | ---: |
| Stellar forge | Penumbra | Asterion | 8 world anchors, 24 fusion cells | 205,806 |
| Freight carrier | Ferrum | Borealis | 48 alloy frames, 64 electric motors | 218,401 |
| Deep prospector | Lacuna | Vesper | 16 sensor arrays, 64 coolant canisters | 229,363 |
| Survey sailship | Pilgrim | Solstice | 48 solar sails, 16 memory matrices | 240,630 |

The ships took 49,440 items. Each hull needs 600 ticks of assembly at 2,048 W and another 180 ticks in flight. The first two got full power. The last two took 622 and 678 assembly ticks as the asteroid generators ran low on oil.

## Restore the four worlds

Prepare the colony parts and habitat feeds before each jump. At the landing pad, add the feeds in order. Let the simulation run for 60 ticks after each feed, then wait for the game to record a sample.

| World | Feeds in order | Live sample |
| --- | --- | --- |
| Pelagos | 24 glow moss, 24 water, 16 rock salt | 31 glass coral |
| Nix | 8 liquid light, 8 cryogel | 8 time ice, 8 echo glass |
| Viridia | 4 canopy seeds, 4 water | 54 heartwood, 339 fan leaves |
| Pyra | 16 molten tin, 16 molten copper, 24 water | 32 bronze |

Place a construction depot and gas generator to the left of the pad. The depot costs one drone, two circuit boards and two alloy frames. The generator costs two motors, four plates and two cables. Upgrade the generator three times for another 12 plates. Load 32 crude oil. The generator can now supply 1,920 W.

Send the 32 drones to the local deposit. The depot and crew draw 72 W together while mining. The test checks the holes, cargo in flight, unloading, fuel consumed and the full payment for each restoration.

| World | Local ore | Other cargo | Restoration load | Oil opened | Completion tick |
| --- | --- | --- | ---: | ---: | ---: |
| Pelagos | 4,096 sperrylite | 96 carbon filters, 32 pressure pumps, 12 radiation shields | 604 W | 7 | 245,906 |
| Nix | 6,144 osmiridium | 64 cryo condensate, 16 phase cubes, 64 superconductors | 904 W | 12 | 253,084 |
| Viridia | 8,192 monazite | 96 crystal lattices, 32 memory matrices, 16 aether spools | 1,204 W | 19 | 262,009 |
| Pyra | 10,240 tantalite | 48 fusion cells, 16 world anchors, 8 contained singularities | 1,604 W | 29 | 273,988 |

Each load includes the depot's 4 W. Oil counts include the unit still burning when restoration finished. All four grids held full power for the required 12, 18, 24 and 30 seconds.

## What the pilot measured

The second sun raised the workshop's nighttime solar output from **180 W to 270 W** on the next tick. The test subtracts the stellar ring's measured fuel use from the grid's total generation on both ticks. The robot finished with 100 HP, 21 cell packs and seven whole units of heavy water in the ring. It made nine Hub recalls, eight asteroid jumps and four world jumps without an emergency rebuild.

Drones delivered 102,046 cells and spent 30 cell packs from landing to the second sun. The last four jumps used two more packs thanks to the survey sailship. The six satellites, eight Crown sections, ships and colonies took 93,424 cargo items. Mining the eight ship orders and four colony quotas accounted for 60,803 of the 80,428 ticks after the Crown.

| Order and crew confirmations | Through Crown | After Crown | Total |
| --- | ---: | ---: | ---: |
| Manual fabrication orders | 132 | 19 | 151 |
| Order once requests | 22 | 2 | 24 |
| Crews sent by the pilot | 8 | 12 | 20 |
| **Total** | **162** | **33** | **195** |

Each paid set or chain counts as one manual order. The 24 requests triggered 104 shipments and 61 automatic mining orders. The pilot also reviewed 111 sets and used 48 mining controls. After the Crown it started four loading operations, launched four ships, placed eight buildings, bought 12 upgrades, loaded four generators, supplied ten habitat feeds and confirmed four restorations.

These counts exclude movement, menu navigation, quantity changes, 1,067 drill strokes, the midnight ice order and final payments. The script knows the starting seams and the order of the feeds. It calls game functions directly, waits for each order to finish and keeps the same 32-drone crew for the large quotas. Larger crews and overlapping orders could change the timing. This run tests one seed through the first restored system. It does not time human play or test the interface.
