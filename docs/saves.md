# Saving a large world

Expedition, Sandbox and Laboratory each have an autosave. Open **Esc → Save world** to keep a separate copy in one of four manual slots. The game stores them on macOS under `~/Library/Application Support/TimTech/Starfall/`.

The game takes an autosave every 90 seconds of simulation time. **Saving world** means the snapshot is still being written. When you see **World saved**, the new file is in place. Let the application quit normally to keep your most recent progress. Manual saves, loading another world and normal exit wait for any earlier write.

## Upgrading to Starfall 1.16

Starfall 1.16.0 reads saves from 1.0 through 1.15.1. Versions 1.15 and 1.16 use the same format. The first time it replaces a save in an older format, it keeps the original beside it. For example, an Expedition save from 1.14 becomes `world-0.timtech.v12.bak`. Later saves keep this backup. If you return to an older app and save there, the next upgrade keeps a numbered backup.

Versions before 1.15 cannot read the new format. To return to 1.14, quit both apps, keep the current `world-0.timtech` somewhere safe and copy the backup back to `world-0.timtech`. The slot description updates the next time you save. The game uses a hard link to preserve the old file. If it cannot create one, it leaves the old save in place.

## Limits

Travel generates new terrain from the seed. A visit alone does not reserve a permanent copy of every cell. The game saves pages that changed or still have activity to process. Each page covers 64 by 64 cells. Distant loose particles sleep. A boundary change can wake a sleeping neighbor when the area becomes active again.

Starfall 1.14 through 1.16 can store 1,048,576 changed or active pages in a file of up to 8 GiB. Both limits apply. Version 1.13 has the same format with limits of 100,000 pages and 512 MiB. Keep an earlier copy if you plan to switch back. The older classic game uses a separate format.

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
