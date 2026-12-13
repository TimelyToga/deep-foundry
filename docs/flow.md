# Fleet product history

Press **N → Flow**. Select a product to pin it. You can also select its row in **Materials**. The pin stays in Flow when you switch panels or change filters. A new game or a loaded save starts fresh.

Choose **Falling** to find products whose available pack stock fell over the last ten simulation seconds. **Producing** includes items mined or made during that interval. Search by name to include items you have never collected.

![A falling supply of cell packs and measured spending](starfall/flow.png)

## Where did the output go?

- **Live pack** shows available stock and total capacity now. The blue chart records available stock once per simulation second. The last sample can lag behind live stock by one second.
- The green bars count units mined or made each second, including byproducts. Mining counts at extraction, even while drones carry the ore. Moving a unit between belts, depots and the pack adds no output. Hover over a chart to read a sample.
- **On site** counts machine storage and cargo. Choose **Locate** to see which machines have the product.
- **Held by jobs** counts ingredients and intermediate parts set aside for queued work. Select the largest reservation to inspect its queue. **Queued output** counts expected deliveries to the pack after those jobs use their own intermediate parts.
- **Sources** and **Uses** open the item catalogue. **Recipe** opens the target recipe when one is set. **Order** and **Target** open Dispatch for review.

## Will stock run out?

**Pack net** converts the change over the last ten simulation seconds to units per minute. A new session uses the available interval. Once ten seconds have elapsed, Flow estimates time to empty, to the cell pack reserve, or to a rising stock target with an order in progress. These estimates assume the recent rate continues. A single large construction payment can temporarily change the estimate.

For cell packs, **Drones** counts packs spent on extraction and automatic route changes. **Shipping** counts packs spent on Dispatch fees. These totals cover the displayed history, up to one minute. Flight, construction, ingredients and other uses also change stock. **Spare** shows how many packs remain above the configured reserve.
