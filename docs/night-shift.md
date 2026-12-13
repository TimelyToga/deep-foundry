# Gathering while the factory runs

After the first Hub delivery, open **Guide** while a paid order or study runs. The gold button still opens the queue or research. The second button can suggest one material for this age.

- **Track 16 Pyrolusite** equips the drill and centres the view on a deposit in reach. The number is how much more to collect. The trip ends at the pack target or when you choose **End trip**.
- **Drones for 48 Ilmenite** opens a one-time order in Dispatch. The preview can reuse an idle Guide waypoint. Review the crew, packs and quantity before you choose **Deploy**.

The Guide uses the same estimate as **Plan trips**. It chooses the largest shortage it can cover from here, allowing for pack space, queued output and deliveries. A drone preview needs a free drone, an available waypoint, a powered depot in range and enough charge or unreserved packs. A deposit can run out before the order finishes.

The offer disappears when the main task changes. A trip you chose stays pinned. If a station needs attention, the Guide keeps the repair controls. It never starts a trip or spends supplies on its own.

## Native checks

Run the following from the project root. Both tests use temporary game data.

```sh
make -s OUT=build/night-shift
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
for size in 1100x700 1440x810 1920x1080; do
    build/night-shift/timtech --size "$size" --selftest
    build/night-shift/timtech --size "$size" --tutorial-test
done
```

The input test tracks and cancels a trip during research, drills while the kiln bricks are in production, then checks that a drone preview costs nothing. It confirms the order and checks that cargo arrives and a pack is used while research continues.

## Nacre pilot

Two runs started at tick 40,976 on seed 2177, from the local Industry pilot checkpoint 150. Both used native controls at 1100 × 700 and 4× speed. The second run selected **Track 16 Pyrolusite** while five heat radiators were in production. The pilot drilled until the target cleared, then followed the same Guide routine.

| Route | Hub 4 delivery tick | Hull | Heartwood left |
| --- | ---: | ---: | ---: |
| Wait for each order | 47,752 | 99 | 13 |
| Drill during production | 46,416 | 86 | 0 |

The second run avoided a round trip and finished 1,336 ticks earlier, about 44.5 seconds of simulation at 30 Hz. The time difference includes changes in travel and crafting. The pilot started with 14 Pyrolusite and collected 48 in the 4× run. The estimate sets a target, and the drill can collect extra ore in a stroke.
