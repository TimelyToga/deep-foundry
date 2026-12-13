# Making the fleet and the rank-eight forge parts

A 116-site factory made **24,576 survey drones, 64 world anchors and 195 fusion cells in 3,161 ticks** (1 minute 45 seconds at 30 Hz). The ship needs 192 cells. The plasma arc furnace makes five at a time, leaving three spare.

This measures manufacturing from stocked materials. The [twelve-outpost trial](settlement.md) covers the separate work of mining the two ship ores, loading, assembly and launch. Budget extra drones for outpost delivery and depot construction before assigning all 24,576 drones to crews.

## Set up the orders

1. Pause the game. In **Dispatch → Stock orders**, set **Reserve** to 2 and keep at least three cell packs in storage. The spare pack pays for the first shipment.
2. Add **Wood chips** from the **Stamp crusher** (10 per batch). Set the target to **320**. This lets crushers supply resin fiber while the other stations work. Otherwise recursive orders can queue wood chips as handwork.
3. Add **Survey drone** from the **Photon foundry** (12 per batch). Set the target to **24,576**. Check the station name because the steam assembler also makes drones, four per batch. The foundry uses five servo arms, three sensor arrays, two power cores and two photonic chips per batch.
4. Open **Starport → Stellar forge**. Select either missing component, then **Order once** in Supplies. This orders both parts. Leave the shipyard idle and resume the game to collect the products in storage.
5. When the fleet is ready, pause its stock order before assigning crews. Deployed drones leave storage and can trigger replacement orders.

## Factory and starting supplies

The test uses campaign planet 2177 at midnight with the broadcast complete, all research, 16 of each orbital module, all eight Crown sections and seven arrivals of every ship type. Prior ore credit covers those sections and ships exactly. The test supplies construction kits and 1,392 upgrade plates separately. It places all sites and buys three upgrades per site at campaign prices. After one setup tick only the starting 32 Heartwood remain in storage.

| Quantity | Equipment |
|---|---|
| 26 | Silicon arrays in a clear row above the stations |
| 8 each | Clay kiln, stamp crusher, swing press, sluice table, ceramic furnace, wire drawbench, steam assembler, low pressure boiler, density centrifuge, photon foundry |
| 1 each | Research bench, electrolyzer, pressure reactor, fraction tower, plasma arc furnace, cryogenic column, matter synthesizer, particle ring, mantle extractor, construction depot |

With 16 heliostats and Solstice, the single grid supplied 24,960 W at midnight. Demand stayed at 19,504 W throughout production. The grid generated 78,898,560 watt-ticks and the equipment used 61,652,144.

The factory starts production with three cell packs and **67,952 raw units**, including the starting wood. No additional supplies arrive. The following quantities worked for this order and station layout. Other recipes and concurrent orders can change the amounts.

| Material | Units | Material | Units | Material | Units |
|---|---:|---|---:|---|---:|
| Water | 16,692 | Pentlandite | 11,890 | Galena | 6,582 |
| Crude oil | 4,192 | Hematite | 4,104 | Malachite | 4,048 |
| Sperrylite | 3,346 | Coal | 2,881 | Heartwood | 2,847 |
| Quartz | 2,604 | Sun sand | 2,144 | Bauxite | 1,380 |
| Lumen crystal | 1,274 | Cassiterite | 738 | Sphalerite | 592 |
| Rock salt | 510 | Zircon | 400 | Columbite | 400 |
| Red clay | 344 | Tantalite | 340 | Amberwood | 258 |
| Ilmenite | 112 | Osmiridium | 80 | Monazite | 70 |
| Sulfur | 50 | Iridosmine | 40 | Echo glass | 34 |

## Reproduce the measurement

```sh
make -s OUT=build/forge-study/release check
build/forge-study/release/check Foundry
```

The headless test records each new paid job before it runs. It totals the recipe inputs, products and byproducts and compares them with the production counters and final inventory. It checks power and the two-pack reserve every tick. All 27 raw stocks ran out in this run. The factory made 1,688 cell packs, used 1,658 for power cores and spent one on 107 shipments. With the three starting packs, 32 remained.
