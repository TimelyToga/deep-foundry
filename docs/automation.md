# Automation in Starfall

## Build a first line

Press **B** to build, **R** to rotate a placement and **F** over a machine to open it. **N** shows the fleet. **L** opens blueprints, including the ore line and sixteen-bore mine. Blueprints copy settings. Fill the supply crates after placing one. Sandbox and Laboratory can also [copy the contents](creative-plans.md). Press **P** to pause and **.** to advance one tick.

Start with a **Field crate → Wooden belt → Stamp crusher → Wooden belt → Field crate**. Place the five buildings side by side. Point both belts to the right. Hold **Alt** to see the arrows. Open a building and use **Rotate** to change its direction.

1. Open the first crate. In **Load**, choose Malachite. Click to load the selected amount or Shift-click to load a stack.
2. Leave the crusher on **From inputs**. It takes two ore cells per batch and makes two crushed grains in 24 ticks. There are 30 ticks in one second.
3. Open the last crate. Click a slot to take one item, Shift-click for the stack, or use **Take all**.

The **Recipe** tab can pin one recipe when several products share ingredients. Shift-click a recipe to add one local batch. A running batch must finish or pause before you change the recipe. **Take output** leaves the inputs in place.

A new processor accepts local inputs only. To allow [paid stock orders](crafting.md#link-a-station-when-you-need-it), click an empty processor, clear its filter and choose **Dispatch**. Switch back to **From inputs** to feed it by belt. Saved blueprints copy that choice. **Cell refinery** and **Drone foundry** include processors already set to Dispatch.

## Build from a blueprint

Press **L** and select a design. **Machines** shows required research and **Parts** shows the total cost, including upgrades. Select **Place blueprint**, press **R** to rotate and click to build. Right-click to finish. The designs start empty.

| Design | Supply | Output |
| --- | --- | --- |
| First crusher | Load ore on the left. | Take crushed ore on the right. |
| Steam bore | Put four water in the left crate and one coal in the top crate. Aim the bore down at a vein. | Up to 64 cells reach the right crate. Ash collects below the boiler. |
| Four ore lines | Load one ore per row on the left. Add water above each sluice. | Take concentrate on the right and tailwater below each sluice. |
| Deep outpost | Load radon or tantalum dust into the top crate. | Four electric bores send materials to your pack. The full load is 772 W. |
| Sixteen-bore mine | Align the cutters over Malachite. Add water and coal to the power plants, water to the sluices and charcoal to the furnaces. | Two lines send wire to your pack. Keep the arrays clear for daylight power. |

In campaign, red sites are blocked. Gold sites lack parts or upgrades. Placement keeps enough plates for the base machines first. Each upgrade then costs 2, 4 or 6 more plates, up to 12 per machine. A planned machine finishes at base level when parts arrive. Open it with **F** to buy missing upgrades.

The sixteen-bore mine needs 52 plates for construction and 32 more to run all the bores on electricity. Bring 250 plates for every upgrade. The boilers feed turbines, so any level-zero bores will need an upgrade or a separate steam pipe.

Use **Ctrl+Z** to undo placement and **Ctrl+Y** to redo it. If removing a group would leave too little pack space for refunds and cargo, the group stays in place. Free space and retry.

## More copper from the same ore

The small sandbox example extends that line. The table shows the standard recipes before upgrades.

| Station | Feed | Collect |
| --- | --- | --- |
| Stamp crusher | 2 Malachite | 2 crushed Malachite |
| Sluice table | 2 crushed Malachite and 1 water | 2 copper concentrate and 1 tailwater |
| Ceramic furnace | 2 copper concentrate and 1 charcoal | 8 copper |
| Wire drawbench | 2 copper | 12 wire |

Use separate inputs for the sluice table. Send the crushed ore from the left and feed water through a pipe from above. Put a belt filtered to **Copper concentrate** on the right. Put a pipe filtered to **Tailwater** below, facing down toward a waste crate. Feed charcoal into the furnace with an arm from a second crate.

A processor has eight input slots and four output slots. A belt or arm takes only finished goods from it. If a byproduct fills the outputs, the entire batch waits. Take the excess or add a separate filtered line. Each storage slot holds up to 999 units.

## Route materials

- **Belts and bucket lifts** draw from storage or a producer behind them. They send cargo one tile ahead and can receive a packet from the side. Turn a corner by rotating the receiving belt. Lifts carry up to 16 units per tick at base speed. A wooden belt carries up to four units every four ticks. An open end holds cargo.
- **Transfer arms** pull from the tile behind and pass cargo to the tile ahead. Set **Filter** to move only one material. Use different arms on different sides of a machine. A mixed crate cycles through its stacks, so one unfiltered arm can supply four ingredients.
- **Fork splitters** alternate packets between straight ahead and clockwise. Either branch can take over when the other fills. **Material sorters** send filter matches clockwise and everything else straight. For a right-facing sorter, clockwise means down. A blocked sort waits.
- **Hoppers** collect powder or liquid above their casing. **Intake pumps** collect liquid or gas from the back. Both feed forward. Pipes accept liquids and gases. An **outlet** releases physical material into empty cells directly ahead. It waits if those cells are blocked.
- A **supply terminal** needs a filter. It draws that item from your pack only when the next building can accept it. A **construction depot** puts incoming goods into your pack. A full pack leaves the excess in the depot.
- **Fold gates** move cargo across the map. Feed one gate and put a receiver, such as a crate, directly in front of its partner. Power both ends. Match the two filters or clear both for mixed cargo. A third matching gate makes a ring in station order.

## Run a mine

Point the **Steam bore** at a deposit. Feed steam from the side and place an outward-facing lift on the opposite side of the cutting face. A bore uses one steam unit per eight extracted cells. An empty shaft uses no steam. Set the filter to seek one material. A casing or a layer above the current drill grade stops the cut. A full bore waits for space.

| Upgrade | Cut width × depth in cells | Ticks per cut | Electric fallback |
| --- | --- | --- | --- |
| Base | 2 × 64 | 8 | Steam only |
| 1 | 4 × 128 | 4 | 48 W |
| 2 | 8 × 256 | 2 | 96 W |
| 3 | 16 × 512 | 1 | 192 W |

Upgraded bores can use electricity once you research it. They use steam first. Your level of technology still limits rock hardness. Widen a mine with parallel bores, then combine the lifts onto a shared line. Keep an eye on the last receiver. An overloaded trunk eventually stops the cutters.

In the Laboratory, **Daylight Mine** uses a creative matter loom to refill its ore while you experiment with the light switch. The large sandbox mine has sixteen bores, four steam plants and two wire lines. Its deposits and feeder crates are finite. To extend the example, move the bores to fresh ore and refill the coal, water and charcoal crates.

## Supply electricity

Generators, buffer banks and poles connect to electrical equipment within six tiles on each axis. Check **Details** for the network number, load and available power. Enabled loads draw their rated power even while waiting. Pause unused equipment. A shortfall slows the whole grid. Buffer banks store surplus power and discharge automatically.

| Source | Base rating | Supply |
| --- | ---: | --- |
| Silicon array | 60 W peak | Daylight and 32 clear cells overhead, at or above the flat surface |
| Steam turbine | 160 W | Steam from a boiler or pipe |
| Gas generator | 240 W | Oil, light oil, methane, coal gas or hydrogen |
| Vent turbine | 320 W | Water and a source of heat at 120 °C or hotter within four cells |
| Isotope pile | 950 W | Radon or tantalum dust |
| Stellar ring | 2,200 W | Heavy water |

Press **F** over an array to inspect the strips. Each clear strip produces a quarter of its output. **View roof** selects the drill. From nearby, **Fit cover** spends one glass for each uncovered cell across the panel, up to 16. It places real glass, lifts any shallow rain onto the cover and leaves the liquid in the world. Water, tailwater, brine and acid up to three cells deep can sit on the sealed panel. Clear deep pools, sand and opaque roofs. Broken glass can be replaced one cell at a time.

Isotope piles and stellar rings accept two spare units of fuel through automatic feeding. This keeps one reactor from taking the entire supply. You can still load a larger buffer by hand. A terminal needs its own working power source to start a cold generator.

A simple steam plant needs **water → boiler → pipe → turbine**. Load coal or charcoal into the boiler from another side. Four water and one coal produce eight steam plus one ash in a second. Send the ash to a separate crate. A turbine draws fuel only to supply demand or charge a bank. The vent turbine uses one water per ten seconds at its base rating and cools the surrounding material.

## Fire a room

Place a controller facing right. Use its right face as the left wall. Draw the other three walls as a continuous U touching the controller at both ends. Leave the centre cell just outside the controller open to the interior. Check **Room sealed** before starting.

| Controller | Required wall | Interior heating limit |
| --- | --- | ---: |
| Ceramic kiln room | Fired brick | 1,000 °C |
| Iron bloomery | Dense firebrick | 1,950 °C |
| Plasma crucible | Ceramic | 4,800 °C |

Keep the cavity between 4 and 1,024 cells. Place every wall within 32 cells of the middle of the front face. Feed the recipe into the controller from the back or side. Each paid batch heats the contents once, when it finishes. Canceling a batch releases the unused fuel and adds no heat. Try placing clay inside a kiln before starting a batch. A gap or an incorrect lining interrupts production.

## Control the line

A **thermal sensor** reads the building or material at its front face. With a filter it detects only that item. Without a filter it detects any stored cargo, liquid, gas or material at 85 °C or hotter. Place a **signal switch** next to the sensor and point the switch at the machine to control. Any adjacent sensor can turn the switch on. A manual pause takes priority.

To control a machine across a gap, put **Trace wire** or a **Light pixel** against the centre of each rear face. Use the ninth pixel from the top on a vertical face or the ninth from the left on a horizontal face. Join the two contacts with wire. Point the sensor at a supply crate and the switch at the machine. Leave at least one tile between the sensor and switch so the direct signal cannot bypass the wire.

While the crate matches, the sensor sends a pulse every 16 ticks. The switch enables the machine for 20 ticks starting one tick after each pulse reaches its contact. A 16-tick clock keeps the machine running. Insert a [Divide by 2 diode](circuits.md) facing the switch for 20 ticks on and 12 ticks off. A pause preserves work in progress. The machine still needs its normal power and materials.

Each connected rear contact keeps its own 64 × 64 area active when you leave. Longer circuits can pause where they cross other areas. For unattended operation, keep the circuit inside the areas containing the contacts.

Use a pulse heater or cryo plate on the three rows of cells ahead of it. A duct fan pushes loose matter forward. A field magnet collects magnetic grains for an arm or belt to remove. A photon emitter fires forward into the particle world. Try a mirror or prism in front of it.

## Clear a blueprint site

After **Servo control**, hold Shift while placing a blueprint to ask the construction crew to clear diggable ground. The preview shows the additional pack cost for the selected footprint and the total for all queued work. A normal placement skips obstructed sites. A solid layer above your drill grade still blocks the job.

The crew checks the entire tile before it spends a cell pack. It needs the machine's parts, room for the material it will collect and enough power to clear the site. One pack buys two clearances initially, four with Remote construction, twelve with Quantum memory, twenty-four with Shaped gravity and forty-eight with The short road. Storage modules add one site each. Unused clearances carry over.

If a mine fills the pack, open **E** and select the common rock. **Discard excess** lets the hand drill and construction crew destroy only the surplus of that material. The drill leaves surplus in the ground by default. Select **Stop discarding** to restore this protection. A depot or a bore with a full output waits.

Planned sites keep their requested upgrade level. The crew pays for the machine first and spends spare plates on upgrades once you reach the right age. Undo returns the machinery and paid upgrade plates if there is room. Fuel already used and the original terrain do not return.

## Coordinate distant mines

1. On **M**, click a deposit and choose an empty waypoint. Click the name and type a label. Increase the width to turn that waypoint into a square region.
2. Open **N → Regions** to inspect just those sites. The drill view can filter an entire selection, show a maximum shaft outline, pause machines and buy upgrades. A drill is classified as exhausted only after a complete observed pass without a cut.
3. After **Remote construction**, build a construction depot on a powered grid. Fabricate survey drones and cell packs. In the selected region click **Drones**, or open **J → Drones**.
4. Select a material and assign a crew. Set a reserve to stop at a specific number of units in your pack. Choose **Fill** to use all available capacity. Drones use a powered depot in range. Belt crews can use a slightly longer route when another grid has more available power. If every depot loses power, cargo waits in flight.
5. Use **Pause** to let loaded drones finish. Use **Recall** to recover the fleet. To revisit an exhausted site after moving liquid or placing fresh material, use **Rescan**.

| Technology | Drones per region | Max region width | Depot reach | Cuts per cell pack |
| --- | ---: | ---: | ---: | ---: |
| Remote construction | 8 | 256 | 768 | 96 |
| A paired fold | 32 | 1,024 | 4,096 | 384 |
| A patient horizon | 96 | 2,048 | 8,192 | 768 |
| The short road | 256 | 4,096 | 32,768 | 1,536 |

Each orbital drilling module adds sixteen drone slots per region after The short road. Twelve regions can operate at once. A working crew adds 4 W plus 2 W per drone to the depot's grid. All cuts remove actual cells. Close depots mean faster trips. Large crews can outrun the depot's unloaded capacity, so upgrade the depot or split the load.

## Open a return route

**J → Signals** tracks eight optional field stations. Click **Track signal** to pin a compass below the hull display. A station outline marks the test tank. Select the material button in Signals to equip a brush or look up its source. Fill the tank, connect an electrical circuit or produce the requested reaction on site. The reading stays latched, even if a short pulse supplied it.

Bring the listed parts and connect the station. Every connection adds eight cells of range to each bore. From the Hub or another connected pad, use **Pay fare and travel**. Keep the landing area clear. An obstructed or dangerous pad costs no fuel. The drive recharges in three seconds, or 1.5 seconds with all eight stations online. Home recalls the robot with a longer recharge. Travel to arbitrary waypoints requires A paired fold.
