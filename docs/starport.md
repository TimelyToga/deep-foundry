# From the Hub to the Starport

After the last Hub delivery, press **O**. Choose a module, select **Prepare payload** and check the [Inputs](sourcing.md). Each copy costs more parts. The first module opens the asteroid belt. Start with a Heliostat if your workshop loses power at sunset.

## Establish an asteroid mine

![Pilgrim and its buried observatory](starfall/belt4.png)

1. Choose **Asteroid belt** and select a site. **View mine** moves the camera. **Jump** moves the robot and uses a fold charge. An empty fold drive refills from one cell pack. Bring a depot, generation equipment, fuel, drones and spare packs.
2. Set a depot on the landing shelf. Connect generation close enough to share its grid. Leave enough power for mining and the section under construction. A crew of 32 adds 68 W while working.
3. Choose **Mark + drones**. **Mine once** orders new cuts even when you already own ore. **Restock** can stop as soon as you have enough in storage.
4. Choose **Prepare cargo** to make the components. The ring needs both a record of automatic cuts from that mine and actual ore from storage. Hand drilling does not increase the counter. Confirm the shipment, then keep the local depot powered until the section finishes.

![Preparing the Fold corridor](starfall/crown.png)

Sections can be built in any order once you have enough modules. Cuts from other sectors of the same asteroid count.

| Mine | Modules | Cuts | Grid load | New capability |
| --- | ---: | ---: | ---: | --- |
| Ferrum | 1 | 512 | 80 W | Four times more freight per packet |
| Lacuna | 1 | 768 | 100 W | Four times more drone cuts per cell pack |
| Borealis | 2 | 1,024 | 160 W | Four times more storage from crates and depots |
| Vesper | 2 | 1,280 | 200 W | Twice the energy per fuel load |
| Pilgrim | 3 | 1,536 | 280 W | Four times more drone range and speed |
| Solstice | 4 | 2,048 | 360 W | Twice the solar output |
| Penumbra | 5 | 2,560 | 480 W | Faster large construction orders |
| Asterion | 6 | 4,096 | 640 W | Four times more drones per region |

## Run a shipping route

After all eight sections, choose **Starport**. Pick one of four ships. Select either ore row to set up a mining crew. Select a component row to prepare both manufactured parts. You can order the components while the shipyard loads the current delivery.

Choose **Start loading**. Each powered depot contributes up to 256 W, 512 W, 1,024 W or 2,048 W depending on its upgrade level. Other machines on the same grid still need energy. The shipyard stores cargo as it arrives and remembers partial construction when you pause or switch ships. Launch the ship when construction finishes. Its effect begins on arrival.

| Ship | Mines | Gain at each rank |
| --- | --- | --- |
| Freight carrier | Ferrum and Borealis | Additional storage and depot unloading capacity |
| Deep prospector | Lacuna and Vesper | 50% of base search speed and 128 cells of bore depth |
| Survey sailship | Pilgrim and Solstice | 131,072 cells of drone range and an extra fold jump per pack |
| Stellar forge | Penumbra and Asterion | One extra base production rate for stations |

The first hull needs 8,192 units from one mine and 4,096 from the other. Each rank doubles both amounts up to rank eight. Ore paid to the Crown or a previous ship cannot count again. A rank-eight launch needs 1,048,576 and 524,288 units, eight times the initial components, and 62 seconds of assembly at 16,384 W. You can keep launching at this price once the bonuses reach their limit.

For a mine with a large order, change **Stay here** to **Sector +** or **Sector −** in Dispatch. Apply the change to the crew. When the mine runs out it moves to the next unmarked sector for one spare pack. The new mine needs a powered depot in range. If the route stalls, add a depot, extend the network with a sailship or recall the crew and start another mine.

## Coordinate several mines

Select **Mine fleet** on the ship page. The planner checks ore on hand, cargo in transit, remaining one-time orders and cuts already credited to the ship. Set a crew limit, drones per crew and travel direction. It uses powered sites first. It can create more sites on empty waypoints or reuse idle Guide pins. Renamed waypoints remain yours.

![Reviewing the crews for a stellar forge](starfall/portship3fleet.png)

Check the extra load on each grid. The warning uses current sunlight and assumes generators have fuel. It shows the largest deficit. Reduce crew size or bring another generator online if necessary. **Dispatch crews** costs one pack. Cuts and moves consume additional packs as work proceeds. Routes stop if the next mine is out of reach. The drones return to storage when their quota is delivered.

For measured runs see the [campaign journey](journey.md), [fleet trial](armada.md) and [ship trials](ship-trial.md).
