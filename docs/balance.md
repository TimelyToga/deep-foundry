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

## Measured route

All 64 seeds reached victory with the 546-recipe catalog. On seed 2177,
the route mined 9,789 cells, completed 1,248 orders in 1,798 batches and
placed 43 buildings, including 24 solar panels. It recorded 150 discoveries.
Serial fabrication took 49.5 minutes and research took 19.0 minutes.

| Stage | Cells mined | Batches | New buildings | Fabrication (s) | Research (s) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Surface craft | 63 | 26 | 2 | 36.9 | 33 |
| Steam & bloom | 159 | 82 | 5 | 128.5 | 73 |
| The electric grid | 253 | 167 | 2 | 236.3 | 99 |
| Deep chemistry | 484 | 184 | 5 | 269.8 | 127 |
| Crystal foundries | 618 | 226 | 8 | 324.5 | 152 |
| Quantum frontier | 1,146 | 217 | 3 | 353.5 | 186 |
| Planet core | 3,479 | 359 | 18 | 649.9 | 213 |
| The open sky | 3,587 | 537 | 0 | 968.2 | 256 |

The largest increase comes at Planet core. The last two stages together
use 72% of the mined cells. The full route uses 1,296 Heliopause, 1,224
Axion lace and 1,152 Aether knot cells. These deposits are good places
to try automatic mining. Water is the tightest local supply on this route.
It uses 739 of the 1,656 water cells in the survey.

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

The test builds stations as needed, pays each recipe's inputs, and waits for
the production queue to finish. It keeps leftovers between orders. It checks
the inventory after every payment, verifies yields and byproducts, and checks
each research result and Hub delivery.

## How to read the report

- **Raw** counts cells mined for the entire stage. It excludes the
  starting wood and any rock a player would clear to reach a deposit.
- **Jobs** counts direct queue orders. One order can run several **batches**.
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
