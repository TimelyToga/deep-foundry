# Planning a mining trip

## Gather for the rest of an age

From **Steam & bloom** onward, open **Guide → Trips** for your current age. Select a deposit to track a quantity that fits in your pack. **End trip** returns to the usual Guide steps. Starting a trip does not spend stock or send drones. The main Guide also offers **Trip for** when a larger haul will help. The number on the first button covers the immediate task. In Dispatch, **Age** sets a new one-time mining order to the forecast, up to the space available.

For example, iron research calls for four Hematite. At the start of Steam, with an empty pack and no new stations, the forecast suggests **52 Hematite**. That includes the four for research and enough ore to make iron and steel for later work. If you gather seven, 45 remain. Washing ore or using another recipe can change the amount.

The forecast combines unpaid studies, the Hub delivery, one of each missing workshop recommendation, and the standard processing stations introduced in this age. It includes a research bench if you still need one. It assumes access to earlier workshops and recipes through the end of this age, including those you have yet to unlock. It leaves active Dispatch targets and personal cell packs in reserve. Extra machines, upgrades, and operating fuel are outside the estimate.

## Estimate a stock order

In **J → Stock orders**, select a recipe. Click the quantity, type a target and press Enter. Select **Inputs** to see what is missing for that target. The list includes stored and queued goods. It uses your chosen recipe for the final product. The photon foundry, for example, makes twelve survey drones per batch and the steam assembler makes four. The two factories require different materials.

![The materials for a 24,576-drone stock target](starfall/stockinputs.png)

The list estimates a whole production run. Actual jobs can use smaller batches or different intermediate recipes as supplies change. Check the [measured factory run](foundry.md) for the materials consumed by one complete order. Allow extra fuel for shipping and drilling.

## Mine inputs for a stock target

Once you have **Remote construction** and **Quantum memory**, select a saved target and open **Inputs**. Choose the maximum drones per crew, whether crews can move past empty deposits, then **Start mining**. The factory uses spare drones, charged depots and cell packs above your reserve. An order stays active until you pause it, remove it, change its target or turn mining off.

![A stock order borrowing drones for mining](starfall/minestock.png)

- Dispatch plans up to 16 batches ahead for a fleet below 128, then up to 128 batches. The estimate on screen is for the whole target. Returning drones count toward a drone order with automatic mining enabled.
- A new crew can use only the available drones. Dispatch splits a small fleet between materials. Each run orders at most 24 loads or 32 units, whichever is greater. A crew cannot exceed the remaining shortage or free storage.
- An active crew keeps its assignment when you change or stop a rule. In **J → Drones**, you can pause a crew or recall it after its cargo arrives.
- **Keep stocked** replaces items as you use them. Change it to **Pause at target** to stop new jobs when the product reaches storage. The materials for existing jobs have already been paid.
- The [factory orders](mill-plans.md) panel can set up several targets in one step. A changed target appears in gold. Starting replaces those settings and resumes those orders. Other stock targets and your reserve stay unchanged.

## Gather for one order

Open **Supplies → Inputs** for the current construction bill or selected milestone. The list estimates how much more to gather for the entire bill. If a mine already has an order for some of that amount, the remaining shortage excludes those units. A zero shortage on a mine row means assigned crews or depot cargo cover it. Check the crew if deliveries stop.

For example, suppose you need two glass and four glass vials, starting with none of either. A kiln makes four glass per batch. Two go directly to the bill and the other two make the four vials. The glass batch needs three sand and one charcoal. If you have no charcoal, gather three wood and one water to make six. You will have five charcoal left over.

- **Mining locations** start with known landmarks. An automatic Guide crew remembers its last paid move for that material. For hand drilling the Guide can point to a nearby remaining deposit in loaded terrain or suggest scouting. Drones also need research, power, cell packs, a depot in range and a suitable drill grade.
- **Research and stations** show where the estimate stops. If the bill asks for a Dispatch link, choose **Locate**, click an empty processor, clear its filter and select **Dispatch**. Check the bill again for links needed by intermediate recipes.
- **Mining orders** count the undelivered balance of each one-time lot, including its loaded drones. Multiple crews maintaining stock share the largest target. Open-ended crews, paused crews and exhausted mines count only cargo already on board. Orders can stall. Cargo waiting in a powered depot counts once while it transfers to the pack.
- **Reserves** protect cell packs and active Dispatch targets from ingredient use. Construction also leaves personal packs alone for machines and site clearance. A milestone can use the packs named in its final payment. The estimate does not include the energy cost of future shipments or flights.

![A paid order with a crew collecting quartz](starfall/inputs.png)

## Get the ore

Select a material and **View site** to look at the deposit. **Send drones** opens a one-time order in Dispatch. The initial quantity is the estimated shortage. Review the quantity, range, power draw and packs before sending a crew. **Mine once** returns the drones when the order arrives. **Restock** keeps a crew working until your stored amount reaches a target, then resumes when stock drops.

After **Quantum memory**, select a project in Supplies and choose **Order once → Inputs → Start mining**. Construction plans use separate controls. Keep a steam assembler and a depot powered and leave spare drones in your pack. The order checks for missing ore once per second. Each run takes up to 32 drones. Drones that are part of a delivery can help gather its ingredients and return before payment.

- **Exact amount** orders the remaining estimate. Click to switch to **Min. 128** for large supply chains. This takes at least 128 units per ground run when storage permits. Asteroid quotas remain exact.
- **Stop mining** stops new mining runs. **Stop order** stops both new runs and new station jobs. Paid jobs and assigned crews finish. Open Dispatch to pause or recall a crew.
- Each crew needs a powered depot near the mine. Shortages can change as batches finish. Choose **East** or **West** on the Inputs screen to let each new Guide crew [move past exhausted deposits](ground.md). The limit applies to each crew. Each move spends one spare cell pack. Named waypoints stay in place unless you order them to move in Dispatch.
- Confirm the final payment yourself when the cargo is ready. Stock can still go to another project before payment.

## How the estimate works

The live bill already accounts for unfinished jobs. Inputs held for those jobs have left the pack. Only the outputs and byproducts the jobs will release count as incoming stock. The estimate sets aside each requested product before using the rest of the pack for ingredients. It rounds up to whole batches and shares surplus between products.

The estimate prefers known resources within drill grade, then unlocked recipes with available stations. A recipe covered by existing ingredients takes priority over one requiring more work. The catalog breaks ties between comparable routes. The production planner can choose another route as stock changes. Storage space, room conditions, station queues and other orders can also affect what runs next. The list never spends stock, creates a job or assigns a crew.

A partial estimate means a source is unknown, a recipe cycle could not be resolved or the calculation reached a limit. The search stops at 32 levels or 8,192 recipe visits. Counts above the display range are capped. All quantities update when the bill is recalculated.
