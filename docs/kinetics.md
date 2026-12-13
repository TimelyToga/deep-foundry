# Moving and transforming pixels

Press **P** to pause, then **Z** to open Circuits. Select **Lift pixel** for a piston or sorter. Select **Matter loom** to copy a pixel or change two pixels together.

- **R** turns the device clockwise. **Shift + R** changes mode. The grid rotates with the device. Hover over a square to read its offset from the device.
- **Use example** attaches a complete working model to the cursor. Place it in empty space. **R** rotates it and right-click cancels. Pockets of Aerogel hold loose ingredients until the pulse arrives. On an expedition, hover over the button to review the full cost. The model consumes actual materials when placed.
- **Before** shows what to place. **After** shows one successful operation. **Loop** repeats the example and shows both possible routes on a sorter.
- Click an example part to equip a one-pixel brush or find its source. **Enter** selects the device if you have one. Press **1** through **0** to pin a setting. **Q** copies a placed device's settings.
- Point at a placed sorter or Custom pair loom and press **F** to edit its samples. **Shift + F** finds the nearest one. A pulse enters at the gold square in the map.

## Make a new reaction

Open **Laboratory → Mechanisms → The Frozen Recipe**. Aim near the pink arrows above the middle bulb and press **Shift + F**. Time stops while the editor is open.

1. Keep **A** as Sun sand and **B** as Dusk dust. The two side nozzles keep supplying these ingredients.
2. Click **C** and search for **Liquid light**. Set **D** to **Sun jelly**. **1** through **4** or **Tab** changes the selected slot. The temperature buttons change the selected sample.
3. Choose **One pulse**. The loom fills empty inputs, installs the recipe and pauses after one tick. Point at the two pixels beside the loom to inspect the result. Use **Command + Z** or **Ctrl + Z** to undo the edit.
4. Press **P** to run continuously. Try changing one product to a gas. Set a start with **F6** before running to compare longer tests with **F7**.

**Apply samples** installs the recipe without firing it. The pattern stays in the world as four frozen cells. Include the time ice and the samples when copying or saving a design. On expeditions only sorters can use the editor. They draw the sample and any missing time ice from your pack. Clear the previous sample before installing another.

![The four real sample cells, their ingredients and their products](starfall/samples.png)

## Try the other machines

**Masks of Janus** uses a moving mirror to send light to alternating receivers. In **Rain Harp** a row of membrane shutters releases the water. In **The Sandwyrm** a sensor opens a moving jaw. Cut a wire to hold the jaw where it is. In **Solar Furnace** each alternate grain passes a heater. Change the reference temperature to see the streams split differently.

![The ten moving machines](starfall/mechanisms.png)

## Try a moving wall

Select **Lift pixel → Shuttle** and turn it east. Place a Voltaic cell immediately west of the device. Place three pieces in a row to the east. Leave the next pixel empty. Resume with **P**.

```text
clock   shuttle   plasteel   glass      sponge   empty
clock   shuttle   empty      plasteel   glass    sponge
```

The first pulse pushes the row one pixel east. The second pulls it back. A blocked stroke leaves the row in place. The next pulse retries the same stroke.

**Push** only moves a row touching the device. **Pull** needs a one-pixel gap between the row and the device. A row can contain 1 to 12 pieces of Plasteel, Shield glass, Glass, Mirror, Aerogel, Liquid membrane, Powder mesh, Gas vent, Sponge or Soaked sponge. A row longer than 12 pieces cannot move.

## Split a stream

All directions below assume the device faces **east**. Each distance starts at the device. **R** turns the entire layout, including the samples.

1. Place Time ice 8 pixels north of the sorter. Place one sample 7 pixels north and 1 east. The sample must stay frozen.
2. Put the clock or wire directly north. Feed powder, liquid, gas or energy from the west. The material must be beside the sorter when it acts.
3. Leave the east and south outlets clear. Matches exit east. Everything else exits south. If the selected outlet is blocked, the sorter leaves the input alone.

| Mode | What goes east |
| --- | --- |
| Sort | The exact sample material |
| Metal family | Any form of the sampled metal, including crushed ore, dust, melt and vapor. Other materials require an exact match. |
| Heat sort | Anything at or above the temperature of the frozen sample |

For example, a copper sample in **Metal family** sends copper dust east and water south. A solid copper block can serve as a sample, but it cannot travel through the sorter.

## Use a matter loom

For an east-facing loom, place the clock or wire directly **south** of the device. In expeditions, place **one Stardust pixel north of the loom** for each successful print or reaction. A failed attempt leaves the Stardust in place. Sandbox needs no Stardust.

| Mode | What to place | Result |
| --- | --- | --- |
| Copy | Sample west, empty space east | Prints east every three ticks. No clock needed. |
| Pulse print | Sample west, empty space east | Prints once per accepted pulse. A printed device keeps its settings and starts with a fresh counter. |
| Catalyst | One reactant west and one east | Tests the normal contact reaction, including temperature and odds. Water west and Quicklime east give Steam west and Slaked lime east. |
| Custom pair | A west and B east | Replaces A with C and B with D in Sandbox. |

### Set a Custom pair

Place Time ice 8 pixels north of the loom. The four samples sit one row below the ice. Leave the middle position open as shown. Each character in the diagram is one pixel. A dot marks an empty pixel.

```text
 -8    ..I..    I is Time ice
 -7    AB.CD    Four frozen samples
                Six rows omitted
  0    .ALB.    L is the loom
 +1    ..V..    V is the Voltaic cell
```

From left to right, use Amethyst, Glass, Ember ruby and Ice sapphire. Place another Amethyst and Glass beside the loom. The pulse turns them into the two gems. The four frozen pixels stay in place. Products use the temperatures of C and D. Samples cannot be empty, building frames, matter looms or Time ice.

## If a device shows Jam

Check the pulse side, input, clearances and frozen samples. The new pulse modes act one tick after an electrical pulse and need 12 ticks to recover. A 16-tick Voltaic cell gives enough time. These modes do not pass electricity onward. A failed attempt still uses the pulse. The number beside the device name counts successes and wraps after 255. Shuttle shows its next stroke instead.

See [Pixel circuits](circuits.md) for clocks, wires and the original Lift mode.
