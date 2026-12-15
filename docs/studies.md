# Research mainframe

![The mainframe studying Buried lines at double speed](starfall/programrun.png)

After you learn **A wheel of steam**, press **T**, select a technology and open **Program**. Select **Mainframe** and **Research bench** to build or inspect each machine. Connect the mainframe to power and keep a bench enabled.

## Choose a goal

- Select a technology to learn it and its missing prerequisites. Keys **1** through **8** select a row.
- Select **Hub studies** to learn the technologies needed for the Hub delivery. You still deliver the cargo yourself.
- Select **Entire age** to learn all remaining technologies in the age.

The left and right arrow keys change the age. You can preview future ages. Reach the age before starting its program.

Select **Start program** and close the panel. The fastest powered mainframe studies one technology at a time. The program pays the normal price when each study starts. If power fails, progress waits until power returns. At full power, upgrades increase both speed and demand.

| Grade | Power | Study speed |
| --- | ---: | ---: |
| 0 | 32 W | 2× |
| 1 | 64 W | 4× |
| 2 | 128 W | 8× |
| 3 | 256 W | 16× |

At half power, a grade 1 mainframe runs at 2×. Extra mainframes do not add their speeds together.

## Check supplies

Select a row in **Study order**. **Free / needed** compares stock left after earlier studies with the price of this study. For example, if you have five Foundry data and **Buried lines** needs two, the next study can use three. The program leaves your cell pack reserve untouched.

**Program cost** lists all unpaid parts, with shortages first. **Prepare parts** opens Supplies for the selected study alone. It uses current stock, so check earlier studies before you place an order.

**Auto craft** starts off. Turn it on before you start to order missing parts for the next study. Keep a Steam assembler active. Click each processor you want to use and select **Dispatch**. This includes machines for intermediate recipes. Dispatch can make intermediate parts from stock. It uses one steam per shipment until you learn **Automatic control**. After that, one spare cell pack pays for a batch of shipments. The panel shows the current rate. Auto craft alone leaves mining to you.

## Mine missing inputs

![The current study waits for a Bauxite crew](starfall/programmine.png)

After **Quantum memory** and **Remote construction**, open **T → Program** on the planet. Choose a goal, select **Mine missing inputs**, then select **Start program**. This also enables Auto craft. Keep a powered construction depot within range of the deposit, spare survey drones and cell packs above your reserve.

The program checks the next unpaid study. It counts queued parts, incoming ore and ore waiting in powered depots. It sends spare drones for up to 32 units per order. A larger shortage takes several orders. The drones use grid power and pay for cuts with cell packs. Dispatch charges separately for crafting shipments.

The program reuses an idle Guide waypoint or creates one in a free slot. It leaves your named waypoints, stock orders and selected Supplies delivery in place.

The mainframe shows the material and delivery progress. Select **View crew** to inspect the mine. If work stops, the button beside **Stop program** links to the missing station, supplies or crew.

Reopen **Program** to see the active goal. **Esc** returns to the research tree. Select **Stop program** to change the goal or automation settings. A paid study continues at normal speed. Existing craft jobs and mining orders finish normally. Mining switches off when you stop or complete the program.
