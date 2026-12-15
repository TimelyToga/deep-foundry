# Gathering while the factory runs

While a kiln or furnace runs, leave the station panel and drill the next ingredient. **G → Machines → Placed** shows which machines are working. Shift-click a machine in the world to collect its outputs.

After the first Hub delivery, **G → Trips** shows material estimates for the current age. Choose a deposit and quantity. A trip stays pinned until you collect enough, or choose **End trip**. For large deposits, open [Dispatch](sourcing.md) to choose a crew and check the cost before deployment.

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

The current tests inspect the handbook and research screens, navigate the machine directory and complete the first delivery with real station loads.

## Historical Nacre pilot before 1.17

The older Guide suggested a specific action while a job ran. That version was used for these measurements.

Two runs started at tick 40,976 on seed 2177, from the local Industry pilot checkpoint 150. Both used native controls at 1100 × 700 and 4× speed. The second run selected **Track 16 Pyrolusite** while five heat radiators were in production. The pilot drilled until the target cleared, then followed the same Guide routine.

| Route | Hub 4 delivery tick | Hull | Heartwood left |
| --- | ---: | ---: | ---: |
| Wait for each order | 47,752 | 99 | 13 |
| Drill during production | 46,416 | 86 | 0 |

The second run avoided a round trip and finished 1,336 ticks earlier, about 44.5 seconds of simulation at 30 Hz. The time difference includes changes in travel and crafting. The pilot started with 14 Pyrolusite and collected 48 in the 4× run. The estimate sets a target, and the drill can collect extra ore in a stroke.
