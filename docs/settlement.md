# Twelve solar outposts and a rank-eight Stellar Forge

**49,152 drones delivered 1,572,864 ore in 3,621 ticks** after all four Dawn worlds were restored. Every mining drone returned. The Forge arrived in 4 minutes 56 seconds at 30 Hz, down from 7 minutes 52 seconds before restoration. Loading and assembly took 4,933 ticks in both runs.

```sh
make -s OUT=build/mega-mining check
build/mega-mining/check Settlement
TIMTECH_SCALE=1 build/mega-mining/check Settlement
TIMTECH_MEGA=1 build/mega-mining/check Settlement
```

The default run builds the first Forge at two sites. Both larger runs use twelve sites. `TIMTECH_VOYAGE=settlement` also selects the 24,576-drone run. All runs are headless.

| Game ticks | 4,096 drones | 24,576 drones | 49,152 drones |
| --- | ---: | ---: | ---: |
| Make packs and build outposts | 48 | 144 | 144 |
| Mine and deliver | 272 | 8,904 | 3,621 |
| Load cargo | 193 | 3,073 | 3,073 |
| Assemble | 600 | 1,860 | 1,860 |
| Launch | 180 | 180 | 180 |
| Total | 1,293 | 14,161 | 8,878 |

## Starting conditions for twelve outposts

The test grants all research, the final drill grade, the broadcast, 16 of each orbital module, all eight Crown sections and seven ships of each class. Prior cuts cover exactly those sections and ships. The largest run also grants one completed Dawn system with all four worlds restored. Crew capacity, flight speed and shipments per pack double. Scans cover up to 65,536 cells per pass. Solar output rises by 50%.

The test supplies kits for a Hub depot, an upgraded solar array and a steam assembler. It also supplies three cell packs, drones, outpost parts, pack ingredients and the Forge's 64 world anchors and 192 fusion cells. The clock starts at midnight on campaign planet 2177. The pilot stays at the Hub.

## Costs and checks

- **Construction.** One order pins Penumbra and Asterion in sectors 0, 16, 32, 48, 64 and 80. Delivery costs 24 packs and 12 drones. The 12 depots and 84 arrays consume another 12 drones, 336 glass, 336 copper wire, 168 silicon wafers, 24 circuit boards, 24 alloy frames and 1,152 upgrade plates.
- **Packs.** Dispatch targets 32 packs with two reserved. It makes 360 in 17 orders from 108 lithium, 36 electrum, 72 insulated cables and 54 steam. Dispatch and the mining order each cost one pack. Cuts cost 264 packs and sector moves cost 36. Stock stays at or above 28 during mining. **37 packs remain**, plus charge for 49,152 cuts.
- **Mining.** Each fleet delivers 1,048,576 Shadow ore and 524,288 Aether knots. Doubling crews from 2,048 to 4,096 drones reduces trips from 908 to 522. Peak demand per outpost rises from 4,132 of 6,720 W to 8,228 of 10,080 W. Both fleets receive full power. Drone energy use falls from 9.72 to 8.18 MJ.
- **Launch.** The Starport loads all 1,573,120 units and draws 16,384 W for 62 seconds of assembly. The rank changes on arrival.

The test checks that reserving one pack too many blocks dispatch without spending anything. It reloads a save with ore in flight, checks drones, cargo, depot stock, inventory and power every mining tick, then regenerates the original terrain after launch to count missing ore cells for each crew.

## Twelve crews after Helios

![All routes active with 8,192 drones per region](starfall/trafficbusyhelios.png)

`TIMTECH_HELIOS=1 build/check Settlement` begins with a working [ring](helios.md), three rank-eight ships, a rank-seven Forge and the expanded fleet. Outposts, dispatch, ore, assembly and launch are still paid during the run.

- Twelve crews of 8,192 drones delivered the same 1,572,864 ore in 301 trips. Mining took 2,228 ticks, or 74.3 seconds. All 98,304 drones returned.
- Each solar outpost produced 20,160 W. The largest load was 16,420 W per grid. The fleet used 9.72 MJ.
- Dispatch made 240 packs in eleven orders. Cuts used 138, sector moves used 36, outpost flights used 24 and the two order fees used one each. Together with three starting packs that left 43.
- The Forge arrived after 7,485 ticks, about four minutes and ten seconds. Loading time now exceeds mining time.

## Eight consecutive Forges

Run `TIMTECH_HELIOS=queue build/check Settlement` after `make check`.

The test starts from the same late-game setup with twelve paid outposts. It adds a lift, a mainframe, a press and production lines. The fixture supplies ingredients for packs, finished components and outposts. The game must mine all ore for eight maximum-size Forges. The queue can extend routes east. It must make its own upgrade plates. The test saves and reloads with active drone cargo after the third ship.

On seed 2177 the queue completed eight launches in 188,715 ticks, or 104.84 simulated minutes. The peak was 98,304 working drones. They mined and delivered 12,582,912 ore. The yard shipped 12,584,960 units including the finished parts. The factory completed 29 jobs and added five solar outposts. The last five launches each needed a new depot.

The test began with 3 packs and the factory made 2,060. Mining and relocation consumed 1,970, freight and launches used 9, deliveries to the original and new outposts used 34, and eight group orders used 8. There were 42 left at the end. The test checks the cargo, inventory, delivery fees and ore credits after the final flight.
