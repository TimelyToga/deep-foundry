# Build a deep mining station

![A paid station preview, landing site and supply list](starfall/probe.png)

A first mining crew can work within 768 cells of a depot. A delivery drone can install a powered depot up to 2,048 cells away. You stay where you are.

1. Research **Remote construction** and **Coal and crude**. Power a construction depot on the planet.
2. Mark an underground deposit in **Survey**. Use a region at least 64 cells wide. For example, at drill grade 4, try ilmenite at **X 118, Y 1236**.
3. Open **J → Drones**, select the region and material, and open **Deep station**. Review the site, the rock you will recover and the full cost. Select **Send station** to pay once.
4. Choose **Manage crew** to assign your miners. Leave at least one more cell pack above your reserve for mining. Check the gas generator when the depot loses power.

## What you pay

| Purpose | Cost |
| --- | --- |
| Construction depot | 1 survey drone, 2 circuit boards and 2 alloy frames |
| Gas generator | 2 electric motors, 4 metal plates and 2 insulated cables |
| Starting fuel | 32 crude oil loaded into the generator |
| Delivery | 1 additional survey drone and 1 cell pack per 512 cells or part thereof |
| Excavation | 1 cell pack for both machine sites |

Only packs above your reserve are available. Installation is immediate. The drive takes three seconds to recharge per pack spent. The generator supplies up to 240 W while it has fuel. The depot uses 4 W before mining starts. [Mining crews](ground.md) use additional power, drones and packs.

## If delivery is blocked

The nearest powered planetary depot must be within 2,048 cells of both the pin and the new depot. The drone checks a straight path for machine casings and rock beyond your drill grade. It leaves the route intact.

The selected material must still exist in the region's central 256 by 256 cells, or anywhere in a smaller region. Move the pin closer to a surviving deposit if needed. The station needs two adjacent 16 by 16 sites near the pin. It avoids ore, liquids, the selected material, existing machines, building plans and relay rooms. Make room in the pack for all the recovered rock.

The order checks the route, site, inventory and power again when you send it. A changed site or bill needs another review. A rejected order costs nothing.

## Test

Run `make OUT=build/probe-test check` and `build/probe-test/check Probe`. The test supplies the parts and research on seed 2177. A depot at (48, −64) sends a four-pack order to the ilmenite region. After a save and reload, two mining drones remove four ore cells and return four units to inventory.
