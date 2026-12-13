# Mining at scale

Run the industrial test from the repository root. The default suite uses 32 lines with 640 sites. The last command runs 1,000 lines with 20,000 sites.

```sh
make -s OUT=build/scale-check check
build/scale-check/check Industrial
TIMTECH_SCALE=1 build/scale-check/check Industrial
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

## Reading the timing

The test keeps the player outside the mine and trims the world to 16 resident chunks before the first tick. The normal game cache policy applies during the run. The first tick includes power grid setup and reading evicted chunks. After loading the save, at most 128 chunks are resident.

Timing covers 280 calls to `tick_game`. The report gives process CPU time per tick, including the 95th percentile and the slowest tick. The game runs at 30 ticks per second, so each tick has 33.33 ms of wall time. Rendering and display costs are outside this measurement. Setup, saving and loading have separate timings.
