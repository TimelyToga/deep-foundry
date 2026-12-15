# Mining at scale

Run the industrial test from the repository root. The default suite uses 32 lines with 640 sites. Use `TIMTECH_SCALE=1` for 1,000 lines and 20,000 sites. Use `TIMTECH_MAXIMUM=1` to fill all 65,536 sites. Maximum takes priority if both flags are set.

```sh
make -s OUT=build/scale-check check
build/scale-check/check Industrial
TIMTECH_SCALE=1 build/scale-check/check Industrial
TIMTECH_MAXIMUM=1 build/scale-check/check Industrial
```

## What runs

The test starts on an empty map with all research unlocked. It supplies the parts, then pays campaign prices for each building and upgrade. It checks every cell of every 16 × 16 footprint. The pack is empty when production starts.

Each line has a filtered bore, a crusher, a washer, a furnace, a wire mill and a depot. The bore faces 64 copper cells between two strips of tin. Each line gets 32 water and 32 charcoal. Three solar arrays supply a 132 W load. The test adds no supplies during production.

| Clock setting | Ticks | Expected result |
| --- | ---: | --- |
| Noon | 128 | Each bore cuts 32 copper cells. Each depot delivers wire. |
| Midnight | 24 | Drilling and delivery stop. The game saves and reloads after 12 ticks. |
| Next noon | 128 | Every bore finishes its seam. The tin stays in place. The depots deliver more wire. |

The test jumps the clock between these periods. At the last cut, material is still moving through the machines. The wire count includes only deliveries to the pack. The test accounts separately for goods on belts and in machines, including tailwater.

At maximum size, 3,276 complete lines use 65,520 sites. The test builds 16 extra field crates, checks that the game rejects one more site, and checks each crate by location before and after loading. The bores extract 209,664 copper cells in total. The test also checks that all 209,664 adjacent tin cells remain intact.

## Reading the timing

The test keeps the player outside the mine and trims the world to 16 resident chunks before the first tick. The normal game cache policy applies during the run. The first tick includes power grid setup and reading evicted chunks. After loading the save, at most 128 chunks are resident.

Timing covers 280 calls to `tick_game`. The report gives process CPU time per tick, including the 95th percentile and the slowest tick. The game runs at 30 ticks per second, so each tick has 33.33 ms of wall time. Rendering and display costs are outside this measurement. Setup, saving and loading have separate timings.

Maximum mode also measures elapsed wall time. It reports the first tick, the first cut, the first tick after loading at night, the return of daylight and the first cut after loading. All bores cut on the same tick, so reading their terrain can cause a separate delay after the power grid starts.

The warm daylight sample skips the first 30 ticks of each noon period to allow two solar scan cycles. It covers 196 ticks. Compare its median, 95th percentile and peak with the 33.33 ms budget. The overall count of ticks over budget includes startup, night and recovery.

## Starfall 1.17.0 on an Apple M1 Max

A clean build of the C game with eight parallel jobs took 3.46 seconds. Recompiling `src/game.c` and linking took 0.48 seconds. These times include Make. They exclude the optional soundtrack render, tests and app packaging.

In the 65,536-site Industrial test, 3,276 lines delivered 1,375,920 wire. All 280 ticks finished within 33.33 ms. The 196 warm daylight ticks took 2.95 ms at the median, 3.97 ms at the 95th percentile and 4.18 ms at the peak. The first tick took 14.85 ms. The background save paused the simulation for 13.66 ms and finished in 95.65 ms.

The installed app also ran `--size 2304x1440 --bench`. These samples include CPU rendering and one simulation tick per frame. They exclude audio and display presentation. Each scene runs separately for 180 measured frames.

| Scene | Mean | 95th percentile |
| --- | ---: | ---: |
| Landing site | 2.56 ms | 2.77 ms |
| 65,536 sites with simplified conveyor lines | 3.01 ms | 4.19 ms |
| Craft open over the same factory | 4.70 ms | 5.87 ms |
| Routes screen with 49,152 drones | 4.60 ms | 6.04 ms |
| Routes screen with 98,304 drones | 5.24 ms | 6.49 ms |

## Starfall 1.15.1 on an Apple M1 Max

A clean build with eight parallel jobs took 3.82 seconds. Recompiling `src/game.c` and linking the executable took 0.52 seconds. Both measurements include Make and exclude packaging and tests.

A maximum run delivered 1,375,920 wire and used 584 MB peak memory including setup. Across 280 ticks the slowest tick took 15.15 ms of wall time. The 196 warm daylight ticks had a 3.52 ms median and a 4.79 ms 95th percentile. The checkpoint was 18,589,428 bytes. It took 76.7 ms CPU time to save manually and 203.4 ms to load. The [background save](saves.md) paused the simulation for 13.55 ms and finished in 92.26 ms.

An evicted chunk keeps 16 bytes that describe how sunlight travels through it. A solar panel can check its four strips without unpacking the roof. Active terrain still uses the current material at every depth. The power grid indexes generators, poles and banks by location. Drills use their wind-up time to read the next cutting face. They consume power and cut at the same rate as before.

For a separate rendering check, run `build/timtech --size 2304x1440 --bench`. Each frame includes one simulation tick and CPU drawing. The test samples 180 frames after warm-up. It skips audio and display presentation.

| Scene | Mean | 95th percentile | Ore during sample |
| --- | ---: | ---: | ---: |
| Landing site | 2.66 ms | 2.88 ms | 0 |
| 65,536 sites with simplified conveyor lines | 3.39 ms | 4.92 ms | 147,420 |
| Routes screen with 49,152 drones in 12 crews | 4.96 ms | 6.64 ms | 159,200 |
| Routes screen with 98,304 drones in 12 crews | 5.74 ms | 7.33 ms | 157,456 |

These scenes run separately. The 12 crews work at 98 sites. The Industrial test includes additional washing, smelting, fuel, water and waste handling on every line. Timings vary with the machine, the world and other work in progress.
