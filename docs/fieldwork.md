# Build at a distant mine

Research **Remote construction** and **Automatic control**. Build and power a construction depot at the mine. One enabled depot must cover the whole blueprint. Each machine can be up to 24 tiles from it horizontally and vertically. One tile is 16 cells.

1. Open **Plans** with **L**. Choose a blueprint with machines only, up to 49 × 49 tiles including empty space. Select **Place blueprint**.
2. Move the camera to the mine. Rotate the design with **R**. At least one machine must be beyond the robot's reach. Leave the existing depot's tile clear.
3. Hold **Ctrl** or **Cmd** to preview the order. Add **Shift** to request excavation at striped sites. Red sites block the whole order.
4. Click while holding the keys. The depot spends cell packs immediately and queues all machines. A rejected order spends nothing.
5. Press **U** and open **Plans** to check [construction supplies](construction.md). Crews install machines as parts arrive. They fit upgrades when you have the required plates and technology.

One cell pack sends up to **8 machines**. **Quantum memory** raises that to **32**, and **The short road** raises it to **128**. The **Assembly yard** multiplies that capacity by four. Each order rounds up to full packs. For example, sending nine machines at the initial rate costs two packs.

The **Sixteen-bore mine** spans 48 tiles. Place the depot just above the middle of the layout to reach both ends. After **The short road**, sending all 237 machines costs two cell packs.

The depot needs power when you send the order. Accepted plans stay in the normal construction queue. [Excavation](automation.md#clear-a-blueprint-site) and machine parts cost extra. Crews wait for enough cell packs above your reserve and enough storage for recovered material. If you enabled discard for a material, excess is lost.

To undo or redo a placement, move the robot within reach of every site. Dismantling also requires local reach. Spent dispatch and excavation packs stay spent.
