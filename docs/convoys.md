# Automatic launches

Complete the Crown, open **Orbit → Starport → Queue** and add ships with **+**. **+1 each** adds one launch to every class that has room. Each class can hold eight launches, up to 32 in total.

To start, build an orbital lift on a powered construction depot grid. Pause any manual loading, then select **Start queue**. The yard loads cargo from inventory, builds one ship at a time and launches ready ships automatically. You can close the panel while it works.

## Read the cargo list

Select a ship or press **1** through **4**. The up and down keys also switch classes. **Esc** returns to that ship in the Starport.

- **To load** covers all queued launches of this class. It includes price increases as the class gains ranks. It excludes loaded cargo and ships already in flight. If the class has no orders, the list previews one launch.
- **In pack** shows current inventory. **Short** shows the amount still missing from storage.
- The asteroid name shows how many more mining cuts you need. Each cut counts once. Deliveries from that mine can cover both the stock shortage and the cut requirement.

For example, the first two freight carriers need 8,192 and 16,384 hematite. If the first has loaded 2,000, **To load** shows 22,576. If you have 5,000 in storage, **Short** shows 17,576. Check the cuts at Ferrum before assigning crews.

For direct control, use **Mine fleet** and select component rows in the Starport. Use **J → Dispatch** for recurring stock orders.

## Let the yard fill its queue

Add at least one launch, then select **Auto supply**. You need a powered research mainframe, drones, a logistics network and an orbital lift. All three switches start off. **Enable all** turns them on together.

- **Make parts** uses stock, pending deliveries and available stations. It pays the recipe and shipping costs. Your current Supplies order stays selected.
- **Mine inputs for parts** sends up to 32 drones per ground crew for missing ingredients. A crew can move up to eight times for a spare pack per move. This switch also enables parts orders.
- **Mine asteroid ore** sends one group at a time. Set the crew limit, drones per crew and a direction for depleted deposits. The default sends up to two crews of 128 drones east. Each group spends a dispatch pack in addition to mining and relocation costs.

Select **Start queue**. Leave enough power at the depots for incoming crews. Use **J → Drones → Routes** to find stalled crews. Ore that has already reached a depot counts while that depot waits for power. Restore service to release it. Set a repeating cell pack order with input mining to protect a refinery crew and two additional packs above your travel reserve.

After restoring the second sun, pause the queue and select **Include eligible Helios relays**. A class qualifies if you own a second ship or have ordered it. Check the selection again if you add another class. When all ships arrive, each relay consumes 32,768 ore and matching cuts from each assigned asteroid, 16 anchors, 32 matrices, a full lift charge and one extra pack. You still need to [power all four colonies](helios.md).

Pausing stops new orders. Assigned crews finish their deliveries and paid jobs stay in the factory. The yard switches Auto supply off when the queue empties.

## Extend a route

Pause the queue and enable **Mine asteroid ore**. Open **Outposts** and set a maximum of 1 to 32 new sites. The default is zero even after **Enable all**. The table shows the amount needed per site, the most the yard can order at that limit and what you hold now.

![Set a limit on the number of new outposts and review the cost of each one](starfall/convoysupplyroute.png)

When a crew reaches the end of its route, the yard checks the next free sector in the selected direction. If no depot is in range, it can send one level-three depot and seven level-three solar arrays. You pay 28 glass, 28 copper wire, 96 plates, 14 silicon wafers, 2 circuit boards and 2 alloy frames. One drone makes the delivery and another runs the depot. Two spare packs pay for delivery and the crew needs one more to move. Each site occupies the fold drive for two seconds. Construction and upgrades take additional time.

**Make parts** can order missing components for the next site. The yard checks stock, existing plans and reserves before dispatch. A nearby depot without power must be repaired. A blocked landing needs to be cleared. The yard leaves other waypoints alone. Unused allowances expire at the end of the queue or when you switch off asteroid mining.

See the [eight-ship test](settlement.md#eight-consecutive-forges) for costs at full scale.

## Keep ships moving

Powered depots supply loading and assembly. The yard rotates through classes and skips ships that cannot make progress. A finished ship can wait for fuel while another class loads.

Each automatic launch spends **one cell pack above reserve** and drains **one fully charged orbital lift** on a powered depot grid. Select the lift in the queue to inspect your stations. A ship leaves the count at launch and adds its rank on arrival. Manual launches use neither a pack nor a lift charge.

Select **Pause queue** to edit counts. **Clear** removes all remaining orders. Each hull keeps its cargo and assembly progress in both cases. A ship already in flight continues to its destination.
