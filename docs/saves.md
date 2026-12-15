# Saving a large world

Expedition, Sandbox and Laboratory each have an autosave. Open **Esc → Save world** to keep a separate copy in one of four manual slots. The game stores them on macOS under `~/Library/Application Support/TimTech/Starfall/`.

The game takes an autosave every 90 seconds of simulation time. **Saving world** means the snapshot is still being written. When you see **World saved**, the new file is in place. Let the application quit normally to keep your most recent progress. Manual saves, loading another world and normal exit wait for any earlier write.

## Upgrading to Starfall 1.17

The game reads Starfall saves through 1.16. The current file format is version 14. A 1.15 or 1.16 Expedition save is preserved beside the new file as `world-0.timtech.v13.bak`. The first write creates the backup as a hard link. If that fails, the game leaves the old save in place. Later saves retain the backup. A second upgrade of a separate older save creates a numbered backup.

- Placed machines retain their local settings. No existing machine is enrolled in Dispatch during the upgrade. After researching **A moving line**, open an empty processor, clear any filter and choose **Dispatch** to let it take orders. Repeat for each machine you want to use.
- Existing paid jobs retain their materials and progress. A step that needs a machine waits for a matching link. Open **C → Queue** to see the machine or cancel the order to recover unused ingredients and completed parts. Time and delivery charges stay spent.
- Completed Hub repairs stay complete. The first four repairs now call for 4 Phosphor, 6 Sun jelly, 12 Flux gel and 18 Glass coral respectively. **G → Hub log** shows the current bill.

Earlier versions cannot read version 14. To roll back, quit both apps, move the new save somewhere safe, then copy the backup to the original filename. For the Expedition autosave that name is `world-0.timtech`. The slot description updates the next time you save.

## Limits

Travel generates new terrain from the seed. A visit alone does not reserve a permanent copy of every cell. The game saves pages that changed or still have activity to process. Each page covers 64 by 64 cells. Distant loose particles sleep. A boundary change can wake a sleeping neighbor when the area becomes active again.

Starfall 1.14 through 1.17 can store 1,048,576 changed or active pages in a file of up to 8 GiB. Both limits apply. Version 1.13 has the same format with limits of 100,000 pages and 512 MiB. Keep an earlier copy if you plan to switch back. The older classic game uses a separate format.

## Safety and verification

The game copies the live machine state, jobs, inventories and the changed cells in memory. It copies an index for compressed pages already on disk. When a page changes while the worker reads its old data, the game writes the new data to a different slot. Those slots are reused.

The worker checks the compressed pages, writes a temporary file, flushes it and replaces the destination only on success. If it cannot create a snapshot, the game tries a normal save. If the write fails, the previous file stays in place.

```sh
make check
build/check Autosave
TIMTECH_ARCHIVE=1 build/check Autosave
TIMTECH_ARCHIVE=million build/check Autosave
TIMTECH_MAXIMUM=1 build/check Industrial
```

The first test compares background and manual saves byte for byte through eight edit and eviction cycles. It also checks a wake across an unloaded page boundary, a damaged cache, manual saving while a write is pending and shutdown. The archive tests use 100,257 and 1,048,576 widely separated copies of a small compressed pattern. They measure indexing, reading and writing. The [factory test](scale.md) uses real production lines and advances the simulation while saving.

## Starfall 1.14 on Apple silicon

With 65,536 factory sites, the game spent 15.05 ms taking a snapshot. The 18.6 MB save finished in 93.69 ms including another live tick. On the same machine, a manual save used 78.1 ms of CPU time.

The million-page test took 8.68 ms to take a snapshot and 1.16 seconds to finish the 280 MB file. Loading took 15.31 seconds during other tests and 11.68 seconds in a separate run. The test also changed one more page and confirmed that both kinds of save refused the oversized world and kept the earlier file. Complex terrain and many live particles will give different sizes and times.
