# Twelve solar outposts and a rank-eight Stellar Forge

With **three cell packs, two reserved**, Dispatch kept 24,576 drones supplied until they returned with 1,572,864 ore. The Forge arrived after **14,161 ticks** (7 minutes 52 seconds at 30 Hz). The pilot stayed at the Hub.

```sh
make -s OUT=build/settlement-study/release check
build/settlement-study/release/check Settlement
TIMTECH_SCALE=1 build/settlement-study/release/check Settlement
```

The first run sends two crews for the first Forge. The second uses all twelve marks. Setting `TIMTECH_VOYAGE=settlement` also selects the full run. Both run without graphics or sound.

| Game ticks | Two sites | Twelve sites |
| --- | ---: | ---: |
| Make packs and build outposts | 48 | 144 |
| Mine and deliver | 272 | 8,904 |
| Load cargo | 193 | 3,073 |
| Assemble | 600 | 1,860 |
| Launch | 180 | 180 |
| Total | 1,293 | 14,161 |

## What the full run supplies

The test starts at midnight on campaign planet 2177 with all research, the final drill grade, the broadcast, 16 of each orbital module, all eight Crown sections and seven ships of each class. Prior cuts cover exactly those sections and ships. The new Forge starts with empty holds, zero work and no ore credit.

The test supplies kits for a Hub depot, an upgraded solar array and a steam assembler. It also supplies drones, outpost parts, pack ingredients and the Forge's 64 world anchors and 192 fusion cells. Time to unlock or manufacture those supplies is excluded.

## What the game spends

- **Construction.** One order pins both Penumbra and Asterion in sectors 0, 16, 32, 48, 64 and 80. Delivery costs 24 packs and 12 drones. The 12 depots and 84 arrays consume another 12 drones, 336 glass, 336 copper wire, 168 silicon wafers, 24 circuit boards, 24 alloy frames and 1,152 upgrade plates.
- **Packs.** Dispatch targets 32 packs. It spends one pack to open shipping and makes 360 in 17 orders using 108 lithium, 36 electrum, 72 insulated cables and 54 steam. After delivery, one pack for the mining plan, 264 for cuts and 36 for sector moves, **37 packs remain**. The crews retain charge for 49,152 cuts.
- **Mining.** Twelve crews of 2,048 make 908 trips for 1,048,576 Shadow ore and 524,288 Aether knots. A single crew and depot draw 4,132 W. The flight planner kept peak demand on each grid at 4,132 W, below the 6,720 W available. The grids met all mining demand throughout the run.
- **Launch.** The Starport loads all 1,573,120 units and draws 16,384 W for 62 seconds of assembly. The rank changes on arrival.

The test reloads a save with ore in flight. It reconciles every cut against cargo, depot stock and deliveries each mining tick, checks loading and assembly against grid power, and regenerates the original terrain after launch to count missing ore cells for each crew.
