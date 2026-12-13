# Keep a grid running overnight

![A solar grid with a projected night shortfall](starfall/power.png)

Open **N → Grids → Forecast**. Select **At risk** to find grids that are short now or could run low at night. Choose a grid, then use the arrows under the list to inspect its machines. Each grid has its own fuel and batteries.

- **Short now** shows the watts still missing after batteries discharge. Pause unused machines to reduce demand. To connect a separate generator, place grid poles within six tiles of each other and of the machines at both ends.
- **Night risk** estimates the average shortfall over a full three-minute night. Choose either the suggested steam turbines and steam **or** the suggested number of fully charged buffer banks. The counts assume standard machines. New banks need surplus generation to charge.
- **Load steam** moves the displayed amount from your pack into active turbines on the selected grid. It respects filters, free space and your reach. Move closer or research **Remote construction** to reach distant turbines. A partial load spends only the displayed quantity. To keep supplying steam, connect a boiler by pipe.

For example, a steady 320 W load with no other power needs two standard turbines and 1,350 steam for one night. Each turbine uses 675 steam at full output. A single turbine cannot supply 320 W even with both shares of the fuel.

## What the forecast assumes

The graph shows solar output from dawn to dawn. Hover over it to compare generation with the current load. It uses each panel’s latest roof reading, upgrades, heliostats and solar bonuses. Check the [roof and glass cover](automation.md#supply-electricity) if output is low.

The night estimate starts with the charge and fuel you have **now**, even at midday or halfway through a night. It holds the last measured load constant, including active drone and shipyard work. It counts fuel already burning and usable fuel in generator slots, limited by each generator’s output. It excludes future deliveries and vent heat.

Check again at dusk. Daytime use, battery charging, changes in demand and the order in which generators use fuel can all change the result. Enough total energy can still leave a shortfall when one generator runs dry.
