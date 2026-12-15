# Campaign cost check

Run `make balance` to measure a complete route on seed 2177. The test starts
on a generated planet with 32 wood, the initial salvage technology and no
stations. It researches the other 63 technologies and makes all eight Hub
deliveries. Victory must come from the last delivery.

Run `TIMTECH_SWEEP=1 make balance` for the same report plus a check of
63 more seeds, generated with `scramble(1)` through `scramble(63)`.
The shorter regression test uses seeds 2177 and 1035980785. The second
planet has a small natural Aether deposit. Once the deposit runs out,
the test must find another way to supply Aether.

Run `build/check Logistics` to check all 580 recipes separately. This test
sets up a powered station and walls where required, grants exactly one
batch of ingredients, then pays, runs and collects it in campaign mode.
It checks hand recipes in the queue. `build/check Dispatch` checks that
each of the 329 products has a machine recipe for a stock target.

## Measured route

All 64 seeds reached victory with the 580-recipe catalog in Starfall 1.17.
On seed 2177, the route mined 9,743 cells, completed 1,230 orders in
1,769 batches and placed 43 buildings, including 24 solar panels.
It recorded 156 discoveries. Serial fabrication took 48.8 minutes
and research took 19.0 minutes.

| Stage | Cells mined | Batches | New buildings | Fabrication (s) | Research (s) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Surface craft | 68 | 25 | 2 | 35.2 | 33 |
| Steam & bloom | 153 | 79 | 5 | 120.4 | 73 |
| The electric grid | 255 | 151 | 2 | 216.8 | 99 |
| Deep chemistry | 455 | 177 | 6 | 261.5 | 127 |
| Crystal foundries | 622 | 229 | 7 | 329.5 | 152 |
| Quantum frontier | 1,128 | 218 | 3 | 354.0 | 186 |
| Planet core | 3,498 | 362 | 18 | 654.3 | 213 |
| The open sky | 3,564 | 528 | 0 | 956.8 | 256 |

The largest increase comes at Planet core. The last two stages together
use 72% of the mined cells. The full route uses 1,296 Heliopause, 1,224
Axion lace and 1,152 Aether knot cells. These deposits are good places
to try automatic mining. Water is the tightest local supply on this route.
It uses 688 of the 1,656 water cells in the survey.

## How the route works

The test surveys x = −768 through 767, from y = −128 to 383 cells below
the start of the last stratum. It only uses resources within the current
stratum or above it, and checks tool hardness. It verifies the presence
of every ore at its catalog tier and calls `dig` on individual cells as
needed. Once removed, each cell is gone.

At each technology unlock, the test traces possible recipes from available
resources. It accepts a machine once it can produce its construction
materials. It uses the first reachable production route for each item, then
checks byproducts for any remaining ingredients. This finds one working route.
Another recipe or a high-temperature room may cost less.

The test builds each station, selects its recipe, loads the inputs, waits for
the machine to finish and collects its output. Hand recipes use the queue.
It keeps leftovers between orders. It checks
the inventory after every payment, verifies yields and byproducts, and checks
each research result and Hub delivery.

## How to read the report

- **Raw** counts cells mined for the entire stage. It excludes the
  starting wood and any rock a player would clear to reach a deposit.
- **Jobs** counts local loads and hand orders. One order can run several **batches**.
- **Stations** counts new buildings in that stage, including solar panels.
- **Fabrication and research** use actual production ticks at 30 Hz. The
  test runs one order or study at a time, without upgrades or parallel lines.
- **Resource totals** compare cells mined with the total in the surveyed
  area. The test checks availability again at each stage.

The test holds the clock at noon and places solar panels in open sky. It
checks available power when adding buildings. It skips walking, hazards,
excavation routes, day and night cycles, and moving particles. Use the
times to compare production costs between versions. A player can run
machines in parallel and will also spend time exploring and building.
