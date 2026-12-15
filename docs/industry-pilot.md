# From the first bore to the second sun

These measurements predate the station controls in 1.17. See the [current journey](journey.md) for the new route and [link processors](crafting.md#link-a-station-when-you-need-it) before running a program.

![Keeping eight drones after the fifth Hub delivery](starfall/keepcrew.png)

On seed 2177, the industry pilot needed **41 fewer order and setup actions** than the [program pilot](program-run.md). It finished **4.90 simulated minutes later**. The pilot ran the last 16 studies in five programs. It needed no separate study orders in those two ages.

Both runs started with 32 wood. Each paid for 63 studies, eight Hub repairs, six orbital modules, eight Crown sections, four ships and four world restorations. Both finished with 100 HP and shipped 93,424 items. Nighttime solar output rose from 180 W to 270 W on the tick after Pyra finished.

## Repeating the route

1. **Gold line.** After Shale auger and the second Hub repair, drill down to about (13, 568). Set **Freight reserve** to 8 steam in Power. Stock at least 32 steam. In Steam bores, select **Native gold** and **Wide**. Use **Craft set** for the missing parts. Check the updated quote, choose **Build line**, then enable **Auto freight** in Live lines. Leave the steam assembler running while you return to the workshop.
2. **Hub 5.** After the deep probe and the first five crew orders, open Supplies for **Read the crystal sea**. Select **Keep 8 drones**. The target rose to 24. The workshop finished with 25 in stock because it crafts in batches. The Hub took 16, leaving nine. Eight went straight to work on columbite.
3. **Planet core.** With Quantum memory, Remote construction, a powered depot and spare packs, select **Mine missing inputs** under **T → Program**. It includes Auto craft. Run **Mantle tapping**, **Matter synthesis**, then **Matter collisions**, building the newly available extractor, synthesizer and particle ring after each program. Pick **Entire age** to finish the last two studies. Deliver the Hub repair yourself.
4. **The open sky.** Choose **Entire age** and **Mine missing inputs** again. All eight studies finished in one program. The pilot kept the next Hub bill selected throughout each age.

The gold line went in at (−112, 496). The bore, belt and crate cost one drill guide, one pressure pump, two steam pistons and 14 wood. The wider bore cost two more metal plates. Clearing the site took two steam and the bore used 18 steam. Three freight loads cost another three steam. All **144 ore arrived in 609 ticks** while the pilot continued working. This replaced four manual gold strokes and added two fabrication orders. The survey depends on terrain and available fuel. Check the site and cost again after making parts.

## What the pilot did

| Action | Program | Industry |
| --- | ---: | ---: |
| Manual fabrication orders | 131 | 126 |
| Order once requests | 29 | 17 |
| Manual crew assignments | 31 | 31 |
| Individual study starts | 16 | 16 |
| Program starts | 29 | 18 |
| Probe dispatch | 1 | 1 |
| **Confirmations** | **237** | **209** |
| Mining controls on Order once | 58 | 34 |
| Auto craft or Mine missing inputs on Program | 13 | 18 |
| Bore, steam reserve, freight and Hub crew settings | 0 | 6 |
| **Combined** | **308** | **267** |

The six extra actions set the reserve, select gold, choose Wide, build the line, enable freight and retain the Hub crew. On each Order once request with mining, the pilot enabled mining and selected a minimum of 128. On each automated program, it selected one option. The counts exclude menu navigation, bill previews, quantity changes, ordinary construction, travel, drilling, final deliveries and the midnight ice test. The scripts call gameplay functions directly. They do not measure mouse clicks or human planning time.

| Milestone or cost | Program | Industry |
| --- | ---: | ---: |
| Hand drill strokes through orbit | 773 | 768 |
| First heliostat, ticks | 102,312 | 112,500 |
| Crown complete, ticks | 158,425 | 165,158 |
| Second sun, ticks | 242,283 | 251,100 |
| Flight packs spent by drones | 43 | 45 |
| Dispatch shipments | 194 | 194 |

Of the last 16 studies, 15 needed crews. The mainframe sent 62 mining orders for 1,348 cells and spent five packs on these flights. Those five are included in the 45 above. Both runs paid nine steam and three packs for Dispatch. Across the whole industry run, the workshop made 1,416 steam and 184 packs. The pilot finished with 22 steam and 16 packs in inventory.

The clock runs at 30 ticks per second. Times include the midnight ice test and the wait for Pyra to finish at night. Those checks took 322 ticks in the program run and 1,578 in the industry run.

**Check remote power if cargo stops arriving.** In a separate trial using just the gold line and steam reserve with the original study route, the probe depot at (80, 1264) lost power with three shadow ore in storage. The Clock array parts were ready, but the pilot still waited for all mined ore to reach the pack. The combined industry run delivered every lot.

## Reproduce

Run from the repository root. Each command starts a fresh planet in memory.

```sh
make -s OUT=build/pilot13 check
TIMTECH_JOURNEY=program build/pilot13/check Journey
TIMTECH_JOURNEY=industry build/pilot13/check Journey
```
