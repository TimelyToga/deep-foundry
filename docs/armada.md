# Mining with 24,576 drones

Run each test in its own process for comparable memory readings.

```sh
make -s OUT=build/armada-check check
build/armada-check/check Armada
TIMTECH_SCALE=1 build/armada-check/check Armada
```

The quick test sets stock targets of 8,192 iron ore and 8,192 lithium ore. The full test mines all eight asteroids in sector 0 and the first four in sector 1 until each wing reports its region exhausted.

## What the test pays for

The fixture starts a campaign world with seed 2177. It supplies completed research, the final drill grade, the broadcast, all orbital upgrades, and all eight Crown sections with their required historical ore counts. It supplies the parts for each machine and upgrade. Placement and upgrades deduct the normal costs. Each site has a depot upgraded three times and a fusion reactor upgraded once, loaded with four units of deuterium.

Each mark covers a 1,024 × 1,024 square around the landing pad. The fixture supplies 2,048 drones and ten cell packs per site. The game assigns the drones from inventory. Each local grid initially draws 4,132 W, including 32 W for the depot. The player stays at the Hub. The test runs the normal game clock without rendering or audio.

## What the test checks

- Every tick, the number of cuts equals ore in flight plus ore in depots plus ore delivered to storage.
- A loaded wing cannot return its carriers by recall or by reducing its size below its cargo count.
- The test cuts power and reloads a temporary save with ore in flight. Every wing keeps its own depot. For 12 ticks without power, no wing moves or mines and no depot delivers ore.
- After the run, the test regenerates the original asteroid terrain and checks each wing's deliveries against the missing ore cells. It also reconciles reactor fuel, cell pack charge, the Crown counters and storage. Recall returns every drone.

## Full run on an Apple M1 Max

The 12 wings delivered **466,273 ore** in 468 trips. Of those trips, 83 carried the full 2,048 units. The wings used 81 cell packs and retained enough charge for 31,391 more cuts.

| Phase | Ticks | Median ms | p95 ms | Peak ms |
| --- | ---: | ---: | ---: | ---: |
| First survey | 12 | 0.345 | 0.768 | 0.768 |
| Mining before outage | 720 | 0.061 | 0.641 | 1.022 |
| Outage and restart through final delivery | 999 | 0.212 | 0.719 | 1.226 |
| Search after final delivery | 1,223 | 0.605 | 1.324 | 1.640 |

These are wall times for individual calls to `tick_game` in one optimized build. Saving and loading took another 20.9 ms with 2,832 ore in flight. Peak process RSS reached 21.6 MiB after the first survey, 47.6 MiB before the save and 94.3 MiB by the end of simulation. The world held 74, 512 and 512 resident chunks at those points. The final audit runs separately.

**The last search cost 40.8 seconds of game time.** The last ore reached storage at tick 1,731, but the last wing stopped at tick 2,954. Each wing checks up to 10,240 cells every 12 ticks. After its last cut it must search the whole square to confirm depletion. The grids used 33.6% of their total energy after the final delivery. A stock target lets a wing stop earlier when a fixed quantity is enough.
