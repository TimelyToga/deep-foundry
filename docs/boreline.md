# Steam bores

![A copper bore with an ore seam, belt and field crate](starfall/bore.png)

After researching **Shale auger**, press **J** for Dispatch and open **Steam bores**. Choose a material under **Plan a line**. Start with Malachite or Coal near the Hub. Check the steam bill before building. A clear site can save up to 96 steam.

## Build a line

**Build line** places a Steam bore, a Wooden belt and a Field crate. Each line costs 1 Drill guide, 1 Pressure pump, 2 Steam pistons and 14 Heartwood.

Choose **Basic** for a 2-cell-wide shaft, or **Wide** for a 4-cell-wide shaft. Wide costs 2 extra Metal plates and requires Steam & bloom. The basic shaft reaches 64 cells before bonuses. The wide shaft reaches 128 and makes twice as many cuts per second. The buttons show the actual width and depth with your bonuses. Neither option changes which materials you can cut.

If you lack parts, select **Craft set** to review a single prepaid research bench order. Check the payment and outputs before choosing **Queue set**. Products already queued count toward the kit. The bench can make a partial set when supplies or stations are missing. Return to the planner to approve the installation after the parts arrive.

### Excavation and fuel

- **Steam** clears 8 ground cells per unit, rounded up.
- **Cell packs** become available with Servo control. Each occupied machine site uses one construction credit. Existing credits go first. Initially, a pack buys two credits, so clearing three sites from zero costs two packs and leaves one credit. Empty sites cost nothing.
- **Mining** uses 1 steam per 8 cuts. Installation requires at least 1 steam after excavation. The bore takes enough for the current deposit, up to the available supply or 999 steam. After you research A wheel of steam, a wide bore can also run on grid power when its steam runs out.

The **Free** column excludes reserved steam and cell packs. Excavation puts the recovered ground into your pack. If it will overflow, free space first or enable discard for that material in the pack. Check the preview for the amount you would lose.

The search checks all four directions. Each machine must fit within building reach of your robot, up to 320 cells. A camera jump leaves the robot in place. Only air and ordinary ground can be cleared. A site cannot replace an ore vein, liquid, machine or plan. The search also protects the robot, Hub, relay rooms, furnace controllers and existing bore shafts.

The planner prefers a site with the most cuts you can fund now, then more material in reach, then lower excavation cost. It avoids targets already covered by another bore, including planned upgrades. It checks the site and price again when you build. The bore skips other soft material. A layer above your drill grade stops it. A coal filter accepts both loose coal and coal seams.

## Manage the lines from anywhere

Open **Live lines**. Select a row to inspect its shaft. The material filter controls which lines both buttons serve.

- **Collect** returns matching crate contents to your pack. Freight costs 1 steam per 64 units across the order, rounded up. Any stock that does not fit or that arrives after the quoted quantity stays in the crates.
- **Refuel** tops up tanks for the remaining surveyed cuts. It accounts for unused cuts from a steam unit already in the bore. The order leaves the shipping reserve untouched.
- **Auto freight** starts off. With A moving line and an active Steam assembler, turn it on to ship from **all** connected lines, regardless of the material filter. One steam pays for up to 64 units across crates. Smaller loads ship after the scan finishes and arrivals stop for a second, or after 18 seconds. Both manual and automatic shipping can spend reserved steam. Hover over the switch to see the automatic delivery totals.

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

### Wide bore examples

The same test also starts a fresh seed 2177 for each row below. At these robot positions, **Basic** finds no reachable targets. **Wide** delivers the listed amounts through the belt into the crate. Costs exclude shipping.

| Material | Robot position | Grade | Bore position | Direction | Dig steam | Fuel steam | Crate output |
| --- | --- | ---: | --- | --- | ---: | ---: | ---: |
| Galena | (16, 417) | 2 | (-16, 432) | East | 46 | 10 | 77 |
| Bauxite | (53, 810) | 3 | (96, 672) | South | 96 | 15 | 113 |
| Chromite | (53, 810) | 3 | (128, 816) | South | 76 | 5 | 38 |

Galena uses research through Shale auger. The two deeper examples include research through Automatic control, which expands building range. These are controlled factory tests with the robot already in position. They exclude the cost of reaching the deposit.
