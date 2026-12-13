# Automatic bore freight

![A bore collects Malachite for the next shipment](starfall/borelivefreight.png)

Research **A moving line** and **Shale auger** in campaign. Build a Steam assembler and keep it enabled. Open **J → Steam bores → Live lines** and turn on **Auto freight**. The switch starts off and applies to every connected line, even when you filter the list.

Each trip costs **1 steam from your pack** and carries up to **64 units**. A single trip can combine materials from several [bore lines](boreline.md). For example, 40 Malachite and 24 Coal can travel for one steam. A final 3 Coal cost another steam.

- A full load takes at least one second. A smaller load waits for one second without a change in quantity and a check of the other lines. Very large factories can take just over two seconds to check. A steady trickle ships after 18 seconds at most.
- Only matching material in a connected Field crate can ship. Keep the bore and belt filters alike, point the belt away from the bore, and place the crate directly behind the belt. An unfiltered crate can serve several lines.
- Until delivery, all material stays in the crates. Turning freight off cancels collection without a charge. A full pack, an inactive assembler or a lack of steam stops delivery. When you reload a save, the switch and totals persist and the next trip starts again from the crates.

## Keep steam for shipping

In **N → Grids → Forecast**, choose **0**, **8**, **32** or **128** under **Freight reserve**. The forecast shows how much steam is held and how much is free. If your pack contains 112 steam and you reserve 32, [Load steam](power.md) can transfer at most 80 to turbines.

Bore construction, bore refills and automatic production also respect this reserve. Bore freight, manual collection and steam shipping fees in Dispatch can spend it. The reserve does not refill the pack or prevent personal use of steam.
