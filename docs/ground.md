# Mining past an empty deposit

Open **J → Drones** and select the exhausted crew. Change **Stay here** to **East** or **West**, choose a limit of 1, 4, 16 or 64 moves, then select **Apply changes**. The crew keeps its remaining order and drill charge. The route moves that waypoint, even if you named it. Choose **Stay here** to cancel future moves.

After a full search, the crew shifts one region width at the same depth. It skips sites occupied by other pins. Each move costs **one cell pack above your reserve**. An empty destination still costs a pack. Unused moves cost nothing. If the next site is out of reach, select **View next** and bring a powered depot online nearby.

![An eastbound crew with sixteen moves remaining](starfall/ground.png)

For a large order after the eighth Hub delivery, try a **512-cell width** and a Dispatch target of **32 cell packs**. Researching **The short road** gives 1,536 cuts per pack before Crown upgrades. Leave at least one pack above the reserve to start shipping and stock the assembler with ingredients.

## Eight crews on the original planet

On seed 2177, eight crews of 256 drones delivered **262,144 ore in 9,216 ticks** (5 minutes 7 seconds at 30 Hz). Each crew started at the Guide coordinates with a 512-cell width and up to 64 eastward moves. Each brought back 32,768 units of one ore. The eight orders covered copper, tin, iron, lithium, silicon, aluminium, magnesium and cobalt.

Two stellar rings supplied a depot upgraded three times and one steam assembler. Peak demand was 4,160 W. Dispatch started with three packs, protected two, and made 360 more from 108 lithium, 36 electrum, 72 insulated cables and 54 steam. Shipping used one pack, drilling used 176 and 149 moves took another 149. **37 packs remained** and each crew retained charge for 1,024 cuts.

The test starts on fresh terrain with all research and the final Hub delivery complete. It supplies parts, drones, heavy water and pack ingredients. No orbital, Crown or ship upgrades are active. Mining time starts after the first pack order and ends when the last ore reaches inventory. An existing mine or a different seed can change the result.

## Reproduce the trial

```sh
make -s OUT=build/ground check
build/ground/check Ground
TIMTECH_SCALE=1 build/ground/check Ground
```

The short test checks a westward route, an occupied site, a named waypoint and a Guide waypoint. It tests pause, full storage, restock targets, protected packs, weak or absent power, depot range and the move limit.

The full run also saves and reloads with ore in flight. Each tick it checks cut counts against cargo, depot stock and inventory, and pack spending against moves and remaining drill charge. At the end it regenerates the edited terrain from the seed to count the missing cells of each ore.
