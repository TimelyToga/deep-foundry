# Restoring the first star

One crew of 2,048 drones restored all four worlds in **3,944 ticks** (2 minutes 11.5 seconds at 30 Hz). The pilot paid 28,672 units of ore and 500 finished parts. Five of the 12 cell packs remained when the second sun lit.

```sh
make -s OUT=build/dawn-pilot check
build/dawn-pilot/check Dawn
TIMTECH_SCALE=1 build/dawn-pilot/check Dawn
```

The first run stops after Pelagos. The second follows the same route through Pyra. Both run the campaign simulation without graphics or sound.

| World | Setup and chamber | Mining and delivery | Powered work | Stopped | Total ticks |
| --- | ---: | ---: | ---: | ---: | ---: |
| Pelagos | 181 | 180 | 360 | 60 | 781 |
| Nix | 121 | 113 | 540 | 60 | 834 |
| Viridia | 170 | 107 | 720 | 60 | 1,057 |
| Pyra | 181 | 131 | 900 | 60 | 1,272 |
| Total | 653 | 531 | 2,520 | 240 | 3,944 |

## Starting conditions

The test starts on seed 2177 with the final drill grade, all research, the broadcast, 16 of each orbital module, the complete Crown and one ship of each class. Historical belt cuts cover exactly those Crown sections and ships. Each new world starts with zero mining credit and no buildings.

The test supplies the drones, packs, building materials, finished parts and one set of [chamber ingredients](nursery.md) for each destination. The times exclude earlier progression, manufacturing those supplies and player input time. Each chamber receives its feeds in order, 60 ticks apart. The robot stays near the pad until the game records a live sample.

## Cost per world

| World | Ore | Finished parts | Project power |
| --- | --- | --- | ---: |
| Pelagos | 4,096 Sperrylite | 96 carbon filters, 32 pressure pumps, 12 radiation shields | 600 W |
| Nix | 6,144 Osmiridium | 64 cryo condensates, 16 phase cubes, 64 superconductors | 900 W |
| Viridia | 8,192 Monazite | 96 crystal lattices, 32 memory matrices, 16 aether spools | 1,200 W |
| Pyra | 10,240 Tantalite | 48 fusion cells, 16 world anchors, 8 contained singularities | 1,600 W |

Each landing gets one construction depot and five silicon arrays. The pilot upgrades all six machines three times. Each site costs one additional drone, two circuit boards, two alloy frames, 20 glass, 10 silicon wafers, 20 copper wire and 72 metal plates. Each independent grid generates 4,800 W. Mining draws 4,100 W plus 32 W for the depot.

The crew spends five packs on 28,673 cuts, leaving charge for 2,047 more. Two packs pay for four landings. The pilot returns to the Hub for free during each restoration.

## What the run verifies

- **Ore credit.** On Pelagos the pilot mines one cell by hand, places it above the pad and sends the drones to collect it. With 4,096 ore in the pack and only 4,095 verified cuts, the project cannot start. The pilot puts one cell back on the pad. The last natural cut earns credit, and the project waits for delivery. The test also compares the holes in each mined area with freshly generated terrain.
- **Power and payment.** Each project pauses for 30 ticks and loses local power for another 30. The test checks demand and progress on every powered tick. It saves and reloads halfway through each project while the robot is at the Hub. Resuming and reloading preserve the original payment.
- **Rewards.** Shipments per pack rise from 512 to 1,024. The crew limit rises from 2,048 to 4,096. On the next tick after Pyra, each grid generates 7,200 W. A separate visit to Pelagos spends one more pack and leaves three jumps with a 30-tick cooldown.
- **Next system.** The pilot explicitly charts the next system and reloads. The first star stays lit. Each new landing needs another ship of the matching class. The test stops at this point.
