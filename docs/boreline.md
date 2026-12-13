# Steam bores

![A copper bore with an ore seam, belt and field crate](starfall/bore.png)

After researching **Shale auger**, press **J** for Dispatch and open **Steam bores**. Choose a material under **Plan a line**. Start with Malachite or Coal near the Hub. Check the steam bill before building. A clear site can save up to 96 steam.

## Build a line

**Build line** places a Steam bore, a Wooden belt and a Field crate. Each line costs 1 Drill guide, 1 Pressure pump, 2 Steam pistons and 14 Heartwood. It also needs steam for two separate jobs.

- **Excavation** costs 1 steam per 8 ground cells, rounded up. The pack receives the excavated material. If it will overflow, free space first or enable discard for that material in the pack. The preview shows how much you would lose.
- **Mining** uses 1 steam per 8 cuts. The bore takes enough steam for the current deposit, up to what you can afford. It needs at least 1 steam after excavation. Keep extra steam for freight.

The search checks all four directions. Each machine must fit within building reach of your robot, up to 320 cells. A camera jump leaves the robot in place. Only air and ordinary ground can be cleared. A site cannot replace an ore vein, liquid, machine or plan. The search also protects the robot, Hub, relay rooms, furnace controllers and existing bore shafts.

The planner prefers a site with the most cuts you can fund now, then more material in reach, then lower excavation cost. It avoids targets already covered by another bore and checks the site and price again when you build. A basic bore cuts two cells across and reaches 64 cells before bonuses. It can skip other soft material. A layer above your drill grade stops it. A coal filter accepts both loose coal and coal seams.

## Manage the lines from anywhere

Open **Live lines**. Select a row to inspect its shaft. The material filter controls which lines both buttons serve.

- **Collect** returns matching crate contents to your pack. Freight costs 1 steam per 64 units across the order, rounded up. Any stock that does not fit or that arrives after the quoted quantity stays in the crates.
- **Refuel** tops up tanks for the remaining surveyed cuts. It accounts for unused cuts from a steam unit already in the bore. If you have less steam than required, the order spends only the amount shown.

For a hand-built line, put a belt immediately behind the bore. Point it away from the bore into a field crate. Set the bore and belt to the same material. Keep all three machines enabled and leave the crate unfiltered or set it to that material.

On very large installations, **Partial survey** means the scan reached its limit of 10,485,760 cells or 1,024 cold terrain pages. The count and refuel order cover verified cuts only. Every three seconds of play the scan continues at the first unfinished shaft. Select a line to start there immediately. Select a material to narrow the scan. Collection always checks every connected crate in the filter.

## Reproducible example

The headless Boreline test uses fresh planet seed 2177, a robot at (38, 0), grade 1, research through Shale auger and enough parts and steam. It builds these lines in order.

| Material | Bore position | Direction | Clearance steam | Fuel steam | Crate output |
| --- | --- | --- | ---: | ---: | ---: |
| Malachite | (-80, -48) | Down | 0 | 5 | 38 |
| Coal | (48, -32) | Down | 0 | 6 | 47 |
| Cassiterite | (-32, 48) | Up | 96 | 5 | 37 |

The test saves and reloads while the machines run. All 122 items reach the crates through belts. A single remote collection costs 2 more steam, for 114 steam total. Prior digging or construction can change the site, price and output in an ongoing campaign.

For a cheaper start, place two Malachite lines in succession on the same fresh seed. They mine distinct pairs of lanes and deliver 38 and 36 units. The pair costs 10 steam to run and 2 to collect.
