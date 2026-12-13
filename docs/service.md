# Refueling deep stations

A Deep station starts with a depot and a gas generator to its right. Open **J → Drones → Fuel** to see paired depots on the planet, in the asteroid belt and at the colonies. The closest gas generator within three tiles of a depot on the same row gets its fuel. Ties go to the right. A second depot breaks the link in that direction. The list includes depots whose crews have already returned.

![A fuel drone carrying oil to a stalled depot](starfall/probefuelauto.png)

- **Load generator** opens its inventory for manual refills. You can use several fuels, including oil.
- **Inspect depot** shows cargo waiting to unload. If storage is full, make room for the item in Pack. If a switch stops either machine, enable it first.
- **Fit for 1 drone** installs a permanent service drone. It can restart an unpowered site. Service checks the generator every second. A working crew or a pending delivery starts a trip when at most four oil units of energy remain. Other compatible fuel and fuel already burning count.
- A trip takes three seconds and costs **32 oil and one spare cell pack** from inventory on arrival. Your pack reserve is protected. If a repeating cell pack order has input mining enabled, the service also keeps two spare packs for the refinery. A paused service keeps the drone. Removing the depot removes the upgrade.

## Serving several mines

Select **Fleet service** to manage one region at a time. Check the installation cost in drones before you accept. Each new site uses one drone. Existing service stays on or paused as you left it. **Pause** recalls pending flights before they charge you. **Resume** reuses the installed drones.

![Eight asteroid depots and two stranded loads](starfall/probefuelregions.png)

When a crew changes depot, ore already delivered to the old dock stays there until it gets power. An empty generator can leave an otherwise complete ship short on materials. Look for the unpowered item count and leave oil, room for the ore and a spare pack. The depot still has to unload the cargo at its usual rate. **View depots** shows the individual tanks.

Idle sites do not order more oil. The depot still uses grid power while enabled. The fuel estimate assumes the generator supplies the whole grid at its current demand. Disable an unused depot to save the fuel.

The engine test uses an empty station with three ore left after recall. It checks a full pack, incompatible fuel filter, switch-off, insufficient reserves, pause and reload during delivery. Two paid trips clear the ore and restart a new crew.

```sh
make check
build/check Service
```
