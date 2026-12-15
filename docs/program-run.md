# A paid mainframe and one deep mining station

These measurements predate the station controls in 1.17. See the [current journey](journey.md) for the new route and [link processors](crafting.md#link-a-station-when-you-need-it) before running a program.

On seed 2177, the `program` pilot reached the first heliostat **19.29 simulated minutes sooner** than the [bench pilot](journey.md). It placed 20 fewer manual fabrication orders and made 294 fewer drill strokes. The deep station let the robot skip the last shaft. Its maximum depth fell from 2,002 cells to 1,421.

Both pilots started with 32 wood and received no grants. Each paid for 63 studies, eight Hub repairs, six orbital modules, eight Crown sections, four ships and four world restorations. The [stars run](stars.md) continues the bench route after the Crown. Times include all mining, crafting, travel and waits at 30 ticks per second.

| Milestone | Bench / stars, ticks | Program, ticks | Manual fabrication orders, bench / program |
| --- | ---: | ---: | ---: |
| Remote construction and depot ready | 45,003 | 34,779 | 71 / 52 |
| Hub broadcast | 134,244 | 99,558 | — |
| First heliostat online | 137,040 | 102,312 | 99 / 79 |
| Crown complete | 193,560 | 158,425 | 132 / 112 |
| Second sun | 273,988 | 242,283 | 151 / 131 |

The faster run reached the second sun in **134.60 minutes** with 100 HP. Nighttime solar output rose from 180 W to 270 W on the next tick. The midnight ice test after orbit took 322 ticks here and 8,794 on the bench route. Subtracting just those waits and tests leaves a 12.91-minute advantage at the second sun. Pyra needed no extra wait to finish at night.

## Run the mainframe

1. Study **A wheel of steam** by hand. Keep the research bench and steam assembler enabled. Build a turbine and load 384 steam. The research mainframe takes three copper coils, six glass and four metal plates. Upgrade it with two plates now, four after the electric Hub repair and six in Quantum frontier. Each upgrade doubles the power draw and study speed. At full power the base machine uses 32 W for double speed. The final upgrade uses 256 W for 16 times normal speed.
2. Keep 32 steam in the pack. Start **Cloud window** with Auto craft on, build six solar arrays, then run **Coils and motion**. Make 32 cell packs before requesting the remaining Hub studies. Pay for the repair separately. Upgrade the solar arrays as each grade opens. When available, add a gas generator, upgrade it once, and load 500 oil. Later, add a stellar ring with 40 heavy water.
3. Use shorter programs when the next recipe needs a new machine. For example, finish **Wet concentration**, then build the electrolyzer and centrifuge before continuing. Through Quantum frontier, 13 programs completed 31 studies with Auto craft. In the final two ages, use Craft set or Order once with mining to supply each of the remaining 16 studies. Start those individually on the mainframe with Auto craft off.

The 47 programmed studies used **3,051 research ticks** against 30,630 at normal speed. This comparison excludes preparing ingredients. Across the whole run, 194 Dispatch shipments cost nine steam and three cell packs. Program crafting uses available stock and never sends its own mining crew.

## Reach two layers from one depot

Both photonic chip recipes need platinum, so the robot still drilled to the seam near (63, 1433). It returned with at least 100 ore, studied **Photonic logic** and **Remote construction**, and built a depot at (−16, −496). This position kept the route clear of the other workshop buildings.

The pilot stocked 48 cell packs, marked ilmenite at (118, 1236) and dispatched a probe. The new depot landed at (80, 1264), 1,763 cells from the sender. The station recovered 276 rock cells. Its full bill included two drones, two circuit boards, two alloy frames, two motors, four plates, two cables, five cell packs and 32 crude oil. Keep eight more drones available for **Mine once**. The first crew returned with 128 ilmenite at tick 38,018.

That station supplied 938 cells in 11 crew orders before **A paired fold**. The 768-cell range applies to the survey pin. The tantalum seam at (−86, 2017) lies too far away. A pin at (−86, 1930) reaches it because the crew searches another 128 cells around the pin.

## What still takes work

- The **Read the crystal sea** Hub repair consumes 16 drones. After delivery, the pilot had to rebuild its eight-drone crew before it could request more ore.
- Fewer drill strokes came with higher flight costs. By orbit the pilot had used 21 packs for flights, another five for the probe and 21 for drilling. The bench route used nine for flights and 24 for drilling. Hub recalls fell from nine to seven.
- By the second sun, fabrication orders, Order once requests and manual crew assignments totaled 191 versus 195. Adding the 16 hand-started studies, 29 program starts and one probe dispatch gives 237 confirmations versus 258 including the original 63 study starts. These totals exclude navigation, quantity changes, mining settings, reviews, building and final deliveries.

## Reproduce

Run from the repository root. Both tests start fresh planets in memory without opening windows or using save slots. Each pilot knows the seam locations and calls game functions directly. These results measure simulated time on one seed.

```sh
make -s OUT=build/program-run check
TIMTECH_JOURNEY=program build/program-run/check Journey
TIMTECH_JOURNEY=stars build/program-run/check Journey
```
