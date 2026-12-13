# Planning a mining trip

## Gather for the rest of an age

From **Steam & bloom** onward, open **Guide → Plan trips** for your current age. Select a deposit to track a quantity that fits in your pack. **End trip** returns to the usual Guide steps. Starting a trip does not spend stock or send drones.

For example, iron research calls for four Hematite. At the start of Steam, with an empty pack and no new stations, the forecast suggests **52 Hematite**. That includes the four for research and enough ore to make iron and steel for later work. If you gather seven, 45 remain. Washing ore or using another recipe can change the amount.

The forecast combines unpaid studies, the Hub delivery, one of each missing workshop recommendation, and the standard processing stations introduced in this age. It includes a research bench if you still need one. It assumes access to earlier workshops and recipes through the end of this age, including those you have yet to unlock. It leaves active Dispatch targets and personal cell packs in reserve. Extra machines, upgrades, and operating fuel are outside the estimate.

## Gather for one order

Open **Supplies → Inputs** for the current construction bill or selected milestone. The list estimates how much more to gather for the entire bill. If a mine already has an order for some of that amount, the remaining shortage excludes those units. A zero shortage on a mine row means assigned crews or depot cargo cover it. Check the crew if deliveries stop.

For example, suppose you need two glass and four glass vials, starting with none of either. A kiln makes four glass per batch. Two go directly to the bill and the other two make the four vials. The glass batch needs three sand and one charcoal. If you have no charcoal, gather three wood and one water to make six. You will have five charcoal left over.

- **Mining locations** are the Guide’s original planet landmarks. Deposits can run out. The list does not scan the planet, create chunks or confirm that a depot is in reach. Drones also need research, power, cell packs and a suitable drill grade.
- **Research and stations** identify where the estimate stops. Unlock the recipe or bring the station online to see the ingredients below that step. **Manual crafting** includes orders for a byproduct that Dispatch cannot request directly.
- **Mining orders** count the undelivered balance of each one-time lot, including its loaded drones. Multiple crews maintaining stock share the largest target. Open-ended crews, paused crews and exhausted mines count only cargo already on board. Orders can stall. Cargo waiting in a powered depot counts once while it transfers to the pack.
- **Reserves** protect cell packs and active Dispatch targets from ingredient use. Construction also leaves personal packs alone for machines and site clearance. A milestone can use the packs named in its final payment. The estimate does not include the energy cost of future shipments or flights.

![A paid order with a crew collecting quartz](starfall/inputs.png)

## Get the ore

Select a material and **View site** to look at the deposit. **Send drones** opens a one-time order in Dispatch. The initial quantity is the estimated shortage. Review the quantity, range, power draw and packs before sending a crew. **Mine once** returns the drones when the order arrives. **Restock** keeps a crew working until your stored amount reaches a target, then resumes when stock drops.

After **Quantum memory**, select a project in Supplies and choose **Order once → Inputs → Start mining**. Construction plans use separate controls. Keep a steam assembler and a depot powered and leave spare drones in your pack. The order checks for missing ore once per second. Each run takes up to 32 drones. Drones that are part of a delivery can help gather its ingredients and return before payment.

- **Exact amount** orders the remaining estimate. Click to switch to **Min. 128** for large supply chains. This takes at least 128 units per ground run when storage permits. Asteroid quotas remain exact.
- **Stop mining** stops new mining runs. **Stop order** stops both new runs and new station jobs. Paid jobs and assigned crews finish. Open Dispatch to pause or recall a crew.
- Each crew needs a powered depot near the mine. Shortages can change as batches finish. If a deposit is empty, make a new region in Survey. Naming a Guide waypoint keeps the order from moving it.
- Confirm the final payment yourself when the cargo is ready. Stock can still go to another project before payment.

## How the estimate works

The live bill already accounts for unfinished jobs. Inputs held for those jobs have left the pack. Only the outputs and byproducts the jobs will release count as incoming stock. The estimate sets aside each requested product before using the rest of the pack for ingredients. It rounds up to whole batches and shares surplus between products.

The estimate prefers known resources within drill grade, then unlocked recipes with available stations. A recipe covered by existing ingredients takes priority over one requiring more work. The catalog breaks ties between comparable routes. The production planner can choose another route as stock changes. Storage space, room conditions, station queues and other orders can also affect what runs next. The list never spends stock, creates a job or assigns a crew.

A partial estimate means a source is unknown, a recipe cycle could not be resolved or the calculation reached a limit. The search stops at 32 levels or 8,192 recipe visits. Counts above the display range are capped. All quantities update when the bill is recalculated.
