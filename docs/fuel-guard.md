# Keep the cell refinery running

![Eleven crews with one route left for refinery inputs](starfall/portship0guardfleet.png)

Open **Dispatch** and start a repeating **Cell refinery** order with input mining. Set the pack target at least three above your personal reserve. The refinery still needs powered stations, accessible deposits and storage.

In **Orbit → Starport → Mine fleet**, turn on **Keep refinery running** before dispatch. Use this option when the ship needs more packs than you have in stock.

- The plan leaves at least one empty or reusable Guide waypoint and at least one idle drone for input mining. Private pins do not count.
- Each crew in this order can use its remaining charge. It waits before buying a new charge or moving to another mine if only two packs remain above your personal reserve. Those packs can pay for an input crew and a shipment.
- The rule survives a save. It ends for a crew when it finishes, returns or receives a replacement order. Pausing the pack order stops replenishment. Other orders can still use idle drones, pins and spare packs.

Leave the option off to use all 12 crews if you can supply the fuel independently.

## Reading the plan

The two ore totals show how much the fleet will mine against outstanding demand. The planner accounts for valid deliveries already under way. When possible it assigns a crew to each required ore and uses existing landing pads before splitting the remaining routes by demand. A fresh 2:1 order gets eight and four crews with all 12 routes available, or seven and four if the refinery needs one.

The time shown is a minimum at 30 ticks per second. It assumes full loads, full power and one service turn each to mine and unload. Search, distance, refills, movement and depot queues can extend the run. Dispatch costs one pack. The cutting budget accounts for charge already on each pin. Each sector move costs one additional pack.

## Seed 2177 regression

Run `make check && build/check FuelGuard`. The rank-eight Forge test builds twelve paid solar outposts and starts with 49,152 drones, 38 packs and a personal reserve of two. Six landing pads serve each ore. The plan uses six and five, leaving one pin available.

The test delivered 1,572,864 ship ore and cut 222 units for refinery inputs in 3,909 ticks (130.3 seconds). At least one crew waited for packs on 191 ticks. The lowest inventory was four packs. All drones returned.

The refinery made 300 packs. Dispatch used one, mining and moves used 303, and 34 remained. Existing shipment credit covered freight. A separate restart test uses one spare drone and two spare packs with no prepaid shipping.
