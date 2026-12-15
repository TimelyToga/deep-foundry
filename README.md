# TimTech · Starfall

![The landing site on Nacre](docs/starfall/title.png)

A side-view factory game in a falling-sand world. You land beside a broken Hub with a drill, a jetpack and 32 pieces of wood. Repair the ship, follow the second pilot's signal into the planet, and build a factory that can supply an orbital shipyard.

The C11 version builds with Make. The [original project](classic/README.md) is preserved separately. Its saves use a different format.

## Play

[Play the first kiln by hand](docs/crafting.md) or [follow the 100-second walkthrough](tools/walkthrough/README.md). The film pairs five original themes with research, production, mining and orbit. To hear them in-game, run `make music` before `make app`. Select [**Settings → Soundtrack**](tools/score_options/README.md). The adaptive score remains the default.

On a Mac with the development libraries installed, run `make app` and open `build/TimTech.app`. The app contains its fonts, sprite sheet and libraries. The first build needs Clang, Make, pkg-config, SDL2, FreeType, libpng and zlib. On macOS with the command line tools, `brew install pkgconf sdl2 freetype libpng` provides the other dependencies.

- **New expedition** starts the campaign. Walk left to the red clay under the tree. Hold the left mouse button to dig at least 14 clay. Press **T**, select **Warm clay** and pay six clay. The remaining eight cover two batches of bricks and a kiln. For a vertical shaft, hold **S** while drilling below you.
- **Sandbox** offers the generated planet, a flat platform or empty space. Press **X** for 437 paintable materials. Build a vessel, pour molten metal, add a cooling loop or wire a gate.
- **Laboratory** has 45 editable scenes. In **Factory trials**, fix a belt, mix Sun jelly, grow a reef, build wet circuits or separate living memory. [Try all five](docs/experiments.md). Try **The Copper Twins** to compare [casting and cooling rates](docs/casting.md), **Solar mine** to inspect a 237-machine factory or **Daylight Mine** to wire a light-controlled bore. Press **Z** to configure [pixel circuits](docs/circuits.md).

- In **Mechanisms** try **Rain Harp** for moving shutters or **The Frozen Recipe** to [program your own reaction](docs/kinetics.md). Point near the center loom and press **Shift + F**. Choose the products and select **One pulse** to test it.
- In **Rain on Demand**, open **Scope**, choose **Set start**, drop water into the funnel and press **P**. Choose **Reset** to [compare two runs](docs/experiments.md). In creative worlds **L → Copy contents** can [save a working experiment](docs/creative-plans.md) with its starting stock.

![The two copper casting experiments](docs/starfall/lab2.png)

## Building at scale

The first age teaches firing, smelting and casting. Steam opens the first production lines. Industrial power, chemistry and electronics lead to field construction, fusion, fold gates and the shipyard. The campaign has eight Hub deliveries, a 64-node technology tree including the starting node, 580 recipes and 54 building types. After the signal, build four sets of sixteen orbital modules, finish eight sections of the Crown and launch four classes of interstellar ships.

- **G** opens 13 illustrated articles. **Machines** finds what produces or consumes an item, shows the local and linked counts and locates a building. **Hub log** shows the cargo for your next repair. Only **Deliver** spends it.
- **T** shows eight studies per age. Follow the arrows from left to right. Select a study to highlight its requirements and see what it unlocks. **/** also finds machines, products and byproducts. Search for **Ash** to see which recipes leave it behind. Starting research is a separate action.
- **C** groups 580 recipes into 329 products. Every product has a machine route. You can also make 24 products by hand. **/** or **Cmd/Ctrl+F** focuses search. **Compare** shows alternative recipes. **Shift-click** or **Shift+Enter** queues one hand batch. A machine recipe lets you locate or build the machine.
- **Click the machine** and choose a recipe. **Shift-click the recipe** to load one batch. **Take output** collects finished parts. Feed ingredients by belt or pipe to keep it running. To let a paid order use this particular machine, empty it and choose **Dispatch**. See [crafting and local production](docs/crafting.md).
- **G → Trips** estimates the material requirements for the current age after the first Hub repair. Pin a material to track it until you have enough.
- **G → Field kit** compares [equipment for the first descent](docs/descent.md). **Tunnel lights** adds a headlamp and improves storage, reach and drilling. **Courier thrusters** make deep shafts easier to climb. You can discard excess ordinary rock for one descent.
- **J → Stock orders → Steam bores** finds [a filtered bore, belt and crate site](docs/boreline.md) within reach. Check the forecast before paying for clearance. Choose **Wide** to add two plates and reach a larger deposit. **Live lines → Auto freight** [ships up to 64 ore for one steam](docs/freight.md). Set a steam reserve in **J** to keep the line running.
- **T → Program** lets a powered [research mainframe](docs/studies.md) work through a study, a Hub goal or an entire age. It pays for one study at a time. **Auto craft** orders missing parts from stations you linked. **Mine missing inputs** also hires crews after Quantum memory. Keep steam or cell packs for shipping.
- **N → Grids → Forecast** checks [night power](docs/power.md) at the present load. Move steam from your pack to turbines or build more capacity.
- **L** opens 17 layouts plus your saved designs. Upgrades cost plates. Expedition blueprints transfer settings and start with empty tanks. Ctrl-click to [send it to a powered depot](docs/fieldwork.md). Hold Shift too to pay for excavation.
- **B → Order parts** plans a batch of machines before you pick a location. Include upgrade plates and starter fuel, then select **Review parts** to check storage and order missing components.
- **U** opens [Supplies](docs/construction.md). Prepare one study, delivery or launch, or fill multiple building plans. With a research bench, **Handwork** groups eligible hand recipes in a single paid order. **Inputs** shows missing materials, station requirements and [mining orders](docs/sourcing.md). Choose **Keep 8 drones** on the fifth repair to build an extra crew before delivery.
- **J** sets stock targets and tracks eight optional factory projects. Restocking needs a steam assembler, linked stations, materials and shipping fuel. Choose **Keep stocked** or **Pause at target** before you confirm. Click the target to type a quantity, then select **Inputs** to estimate the raw materials. After Quantum memory, choose **Start mining** to let spare drones fetch ingredients from the planet.
- When drilling fills storage, **E** selects the blocking material. Move it into production, add a field crate or choose **Discard excess** for that material. If a solar array stops, inspect its four strips with **F**. A glass cover keeps shallow rain off the array.
- **J → Signals** tracks eight field stations. Solve a physical puzzle in each station, pay for the repair and open a return route. Every connection extends all bores.
- **J → Drones** assigns mining crews to named regions. A crew takes cell packs and power. Drones mine real deposits and deliver to a construction depot. The Crown supports [2,048 drones per region](docs/armada.md). Restoring Pyra doubles the total to [49,152 across twelve regions](docs/settlement.md). A [Helios ring](docs/helios.md) with a rank-eight Prospector takes you to 98,304. Set a fuel reserve in Dispatch to leave packs for personal travel. Choose **East** or **West** to [continue mining when a deposit runs out](docs/ground.md). Each move costs a spare pack.
- **J → Drones → Deep station** sends [a depot and an oil generator](docs/probe.md) up to 2,048 cells from a powered depot. Pay for both machines, the delivery drone, oil, excavation and the flight. Keep spare drones and packs to staff the site. Open [Drones → Fuel](docs/service.md) to check stranded cargo or fit a service drone. It can deliver 32 oil for one spare pack, even to an unpowered station. **Fleet service** can equip an entire region in one order.
- **J → Drones → Routes** puts all twelve [mining crews on one screen](docs/traffic.md). Inspect cargo in flight, find shared depots and power shortages, pause crews or change the fuel reserve.
- **M → Lifts** connects [powered orbital lifts](docs/lifts.md). Both stations spend their charge. The same lifts allow your Starport to use up to eight times its normal power.
- **N → Flow** shows a [minute of production and pack history](docs/flow.md). Find falling stock, inspect the queue and jump to stalled machines. **N** also shows blocked machines and power networks. Select a region on **M** to manage part of the fleet. Set drill filters and upgrade or pause groups.
- **O** launches orbital modules after the Hub receives a reply. They improve solar output at night, bore reach, storage, construction range and station speed.
- **O → Asteroid belt** opens the [Crown and Starport](docs/starport.md). Each ship needs two mines, manufactured parts and sustained grid power. Complete the Crown to open paid routes between sectors. **Starport → Mine fleet** splits the next ship’s ore order among crews according to demand and estimates the additional power and packs. Use [Keep refinery running](docs/fuel-guard.md) to leave a route, drones and fuel for input mining.

- **Starport → Queue** schedules [up to eight launches of each class](docs/convoys.md). **Auto supply** lets a powered mainframe order parts and send mining crews. After restoring the second sun, you can include Helios relays. Each automatic launch or relay installation needs a charged lift and a cell pack above your reserve. **Auto supply → Outposts** sets a separate limit for [paid route extensions](docs/settlement.md#eight-consecutive-forges).
- **Mine fleet → Outposts** sends up to twelve depots from one screen. Review the sites, parts and power first. A delivery spends a drone and two spare packs per site. You still pay for the machines and upgrades. See the [twelve-outpost run](docs/settlement.md) for a ship supplied by 24,576 drones.

### Visit the four worlds

Open **O → Worlds**. Each class of ship opens a different route. Grow a reef, freeze a clock, plant a canopy or cast a bronze contact. Restore a colony by shipping real ore and parts and keeping its local grid online. Light all four worlds to bring a second sun to Nacre. [Plan the first colony](docs/worlds.md) or [try the reactions](docs/nursery.md) in a generated Sandbox.

After the second sun rises, open **O → Helios**. [Build a ring around the new star](docs/helios.md) using four rank-two ships, eight asteroid deposits and four working colony grids. The ring expands mining, solar power and paid parallel production. With rank-eight ships, the equipped 67-site foundry grew from 24 to 98,304 drones in 7 minutes 52 seconds of simulation.

![The completed Helios ring above Nacre](docs/starfall/heliossky.png)

The [full campaign test](docs/stars.md) reached the second sun in 152 simulated minutes from 32 wood. The [industry route](docs/industry-pilot.md) with paid mining and freight took 139.5 simulated minutes, starting with the same 32 wood. Continuing from there, the [Helios pilot](docs/helios.md) completed the ring in 176.99 simulated minutes from landing. The scripts knew the terrain and operated game functions directly. Human play time will vary.

![The landing on Pelagos](docs/starfall/land0.png)

### Let the factory build its own fleet

After **Remote construction** and **Quantum memory**, press **L** to [place a factory](docs/mill-plans.md). Supply the machines, upgrades and power. Use **J → Stock orders → Factory orders** to review the recipes, choose a target and start paid mining.

![Reviewing the three orders for a drone foundry](docs/starfall/foundry.png)

- The [Cell refinery](docs/refinery.md) mines its own ingredients. Keep at least two spare packs above your personal reserve to start it.
- The [Drone foundry](docs/mill.md) grew from 24 to 24,576 drones in 12 minutes of simulation on seed 2177. The trial started with an equipped 67-site factory and 16 heliostats. It mined 59,508 cells and paid for each shipment. The drone order pauses at the target. Fuel and chips stay on order. The [expanded foundry run](docs/mill.md) uses a restored star system to reach 49,152 drones in 9 minutes 53 seconds.
- For a factory with raw materials already in storage, see [the 116-machine production run](docs/foundry.md).

![The twelve routes with 49,152 drones](docs/starfall/trafficbusy.png)

[First repair and production recipes](docs/economy.md) · [Machine layouts and logistics](docs/automation.md) · [Campaign balance tests](docs/balance.md) · [65,536-site test](docs/scale.md)

![Sixteen working bores feeding two wire lines](docs/starfall/mine.png)

![The Starport launching a stellar forge](docs/starfall/portship3launch.png)

![The orbital lift from the Hub to Pelagos](docs/starfall/lifts.png)

## Controls

| Input | Action |
| --- | --- |
| A / D, W or Space, S | Walk, fly, descend. Move the camera in Sandbox |
| Left / right mouse | Drill or use a tool, spray or erase. Select a machine to inspect it |
| Wheel or trackpad scroll / Shift + scroll | Zoom / change brush size. Zoom follows your robot or the cell under the pointer in a detached view |
| V + drag or middle drag | Pan. Move or press Esc to follow the robot again |
| E / C / B | Pack, fabrication, construction |
| G / T | Guide and research |
| / or Cmd/Ctrl+F | Focus search. From the world, open Craft and search |
| Shift-click or Shift+Enter in Craft | Queue one hand batch |
| Shift-click a recipe at a machine | Pay for one additional batch at that site |
| Shift-click a machine in the world | Collect finished outputs, leaving its inputs in place |
| U / O | Supplies and orbital program |
| X / Z | Matter and circuits |
| Shift + F | Edit the samples of the nearest sorter or custom loom |
| F / Q / R | Inspect, pick a tool, rotate |
| 1–0 / Backspace | Select a shortcut / dismantle |
| M / N / J | Survey and waypoints, fleet, dispatch |
| L / Ctrl+C / Ctrl+V | Blueprints, select an area, stamp |
| Ctrl+Z / Ctrl+Y | Undo / redo construction or sandbox edits |
| Alt / Tab / H | Show directions, cycle overlays, toggle the grid |
| Home | Recall to clear ground by the Hub. Research fold gates for travel to marks |
| P / period / − / + | Pause, step, slow down, speed up |
| F1 / F2 / F3 / F11 | Help, hide UI, performance counters, fullscreen |
| F5 / F9 / Esc | Save, load, close panel or pause |
| F6 / F7 / Shift+F7 / F8 | Set start, reset, undo reset, scope in creative worlds |

**Esc → Settings → Display & audio → Reduce motion** keeps the camera closer during changes of direction and stills the animated sky. The robot stays level while walking on flat ground with either setting. While walking, move the pointer to see which material is under it.

Command also works for the Ctrl shortcuts on macOS. Main controls can be rebound in Settings. Expedition, Sandbox and Laboratory have independent autosaves. Use **Esc → Save world** for one of four manual slots. [Autosaves](docs/saves.md) run in the background every 90 seconds of simulation time. Normal exit waits for the final save. On macOS, saves and blueprints live in `~/Library/Application Support/TimTech/Starfall/`.

![A view of the deep deposits and a buried station](docs/starfall/core.png)

## Simulation

The world generates from a seed as you travel in either direction and in depth. Coordinates use 64-bit integers with a practical boundary near ±2⁴⁸ cells. Changes persist in 64 × 64 cell pages. Active blocks around the camera, the robot and interacting machines simulate at 30 Hz. Distant loose particles sleep, while factory production, power and transport continue. The building limit is 65,536 sites per world. A save can contain up to 1,048,576 changed or active pages and 8 GiB of data.

The material library covers solids, powders, liquids, gases and energy. It includes ore, concentrate, dust, ingot, melt and vapor forms, living colonies, photons, electrical components and fields. Heat, contact, gravity, pressure, density and charge affect the same editable cells used in the experiments.

## Build and check

```sh
make
make run
make verify
make tutorial
make journey
TIMTECH_JOURNEY=stars make journey
TIMTECH_JOURNEY=program make journey
TIMTECH_JOURNEY=industry make journey
TIMTECH_JOURNEY=helios make journey
TIMTECH_JOURNEY=queue make journey
TIMTECH_HELIOS=queue build/check Settlement
build/timtech --motion-test
TIMTECH_WALK=1 build/check Opening
make balance
TIMTECH_SWEEP=1 make balance
TIMTECH_SCALE=1 build/check Industrial
TIMTECH_MAXIMUM=1 build/check Industrial
TIMTECH_SCALE=1 build/check Dawn
TIMTECH_MEGAMILL=1 build/check Mill
TIMTECH_MEGA=1 build/check Settlement
build/check Helios
TIMTECH_HELIOS=1 build/check Settlement
TIMTECH_HELIOS=boost build/check Mill
TIMTECH_ARCHIVE=1 build/check Autosave
make bench
make sanitize
make screenshots
```

The motion test follows the rendered helmet, checks stop and reverse at 30, 60, 90 and 120 frames per second, and covers lighting, flight, zoom and remote views. The extended opening test walks to the first clay deposit, across the pond and back on 64 seeds. It checks that bridges still support the robot and that walls still block it.

`make verify` runs the engine tests, synthetic input checks and hidden SDL loops. It pays for one batch of each recipe and checks timing, input use and both outputs. `make bench` measures simulation and CPU rendering without display presentation or audio. The 20,000 and 65,536 site render tests use real ore, steam, generation and transport with simplified machine footprints. The Industrial test checks every footprint and includes power loss and a save. See [the 65,536-site trial](docs/scale.md).

For a specific world use `build/timtech --play --seed 2177`. For the mine use `build/timtech --lab 9`. Capture a native frame with `build/timtech --capture guide guide.png`. Diagnostics use isolated temporary saves. See [the automated journey](docs/journey.md) for the route and costs from landing to Helios.

**Upgrading to Starfall 1.17** keeps your buildings, research, inventory and paid jobs. Old stations start local. Link any stations you want Dispatch to use. The first four Hub cargo lists have changed. The game [backs up the previous save](docs/saves.md) when it first writes the new format. Earlier versions cannot open the new file.
