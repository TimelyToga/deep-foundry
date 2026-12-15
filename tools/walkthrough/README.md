# Five themes in 100 seconds

The Starfall 1.17 film shows the current controls with one [original track](../score_options/README.md) per chapter. The video has captions and no voiceover so you can compare the music.

| Start | Chapter | What to try |
|---|---|---|
| 0:00 | A Roof on Nacre | Gather clay, start Warm clay, search Craft and build a kiln. |
| 0:20 | Copper Twins | Pay for Charcoal at a kiln, connect a belt and set a one-time Dispatch target. |
| 0:40 | Below the Blue Seam | Explore the caves, mix Sun jelly and follow ore from 16 bores. |
| 1:00 | Rain Harp | Feed the coral nursery and choose the wet Logic board recipe. |
| 1:20 | Helios, First Light | Power a memory line and look up from camp at the completed ring. |

The first 26 seconds follow one fresh expedition. The film then switches between factory trials, exploration and prepared demonstrations. The game draws the actual scenes. The capture drives input and advances the simulation. The video does not represent a timed campaign.

From the repository root, with the native build dependencies, uv and FFmpeg installed, run the following commands.

```sh
make music
bash tools/walkthrough/five.sh
```

The film is `build/five/TimTech-Five-Themes.mp4`, 1440 × 810 at 60 frames per second. Use `bash tools/walkthrough/five.sh proof 33 40` to render a short sequence for inspection. Both commands use a separate save directory. See [the controls and first recipe](../../docs/crafting.md) and [the factory trials](../../docs/experiments.md).

## From 32 wood to a second sun · 1.16 archive

The narrated version below uses the earlier Guide and Craft controls. To reproduce that version, use the source at commit `a08ee8e`. The current game requires you to load the machine or link it to Dispatch.

This walkthrough covers TimTech Starfall 1.16.0 in 5 minutes and 39 seconds. The opening uses the original October trailer. The rest runs scripted inputs and camera moves through the Starfall renderer. **Fresh start** follows one expedition. **Laboratory** and **Sandbox** use creative tools. **Demo setup** and **Scale test** load prepared scenarios with equipment.

## Play along

- **0:09 · First landing** — Start an expedition on seed **2177**. Walk left with **A** and dig at least 14 red clay under the tree. Press **G**, then **T**. Start Warm clay for six clay.
- **0:29 · Craft and build** — Press **C**, then **/**. Search for **fired brick**, open **Compare** and choose **Handwork**. Shift-click the product twice for eight bricks. Press **B** and place a kiln. Gather at least ten sand near the pond.
- **0:55 · Crafting orders** — Use **G → Open Craft** for the glass vials. **Review chain** shows the cost and steps. **Queue chain** pays for them. Watch the kiln in **Queue**, then press **E** to see the vials.
- **1:14 · Local production** — Press **F** on the kiln. Choose the glass recipe. In **Load**, select **Batch** and click each ingredient. Collect the glass with **Take output**. See [crafting and local production](../../docs/crafting.md).
- **1:34 · Field kit** — Choose Tunnel lights in **G → Field kit**. Start the study in Research for four sand and three wood. Hold **S** while drilling below you. Hold **Space** to fly out. Land to recharge. A field crate costs 12 wood and expands storage for every item.
- **2:02 · Exploration** — Open Sandbox on a generated planet. Drag with the middle mouse button to look around. Search above the clouds for floating islands.
- **2:13 · Particle lab** — Press **X** for materials in Sandbox. In Laboratory, start The Copper Twins and compare the hot and water-cooled molds. In Rain Harp, pour water down the three center pipes.
- **2:42 · Custom reactions** — In The Frozen Recipe, point at the middle nozzle and press **Shift + F**. Select slot C and search for Liquid light. Leave Sun jelly in D. Select **One pulse**, then press **P** to run.
- **3:02 · Steam power** — In **J → Stock orders → Steam bores**, choose Malachite. Build the line, then use **Live lines** to collect. One steam pays for eight cuts. A separate steam ships up to 64 units. Open Solar mine in Laboratory to see the larger factory.
- **3:30 · Automation** — **L** opens blueprints. Place a plan before opening **U** to see missing parts. **T → Program** runs research through a powered mainframe. Check **N → Power** for overnight shortages.
- **3:57 · Remote mining** — Use **J → Drones** to assign mining regions and check **Routes**. A service drone can refuel a stranded depot. Keep a reserve for your own trips. The 98,304-drone test uses twelve crews with late-game upgrades.
- **4:26 · Starport** — Open **O**, finish the eight Crown sections, then launch ships. In the queue, set **Auto supply → Outposts** to limit how many new mining sites the crews can buy.
- **4:51 · Four worlds** — On Pelagos, add moss and water, wait for plankton and add salt. On Nix, mix liquid light and cryogel. Water the seeds on Viridia. On Pyra, mix tin and copper before cooling the bronze.
- **5:16 · Second sun** — Restore all four colonies. Install the relays and keep the four grids powered for one minute. Open **O → Helios** to enable overdrive. A separate automated campaign on seed 2177 reached Helios in 308,602 ticks, about 171 minutes of simulated time.

## Rebuild the video

The recorder uses a temporary save folder and runs without a display or audio device. It links the same simulation, rendering and input objects as the game. The movie tools are optional and do not change the app build.

Install the game's build dependencies, FFmpeg with libx264, and uv. Run these commands from the repository root. The two Kokoro files are only needed to synthesize voice takes.

```sh
mkdir -p build/walkthrough
uv venv --python 3.12 build/walkthrough/.venv
. build/walkthrough/.venv/bin/activate
uv pip install kokoro-onnx==0.6.1 onnxruntime==1.32.0 numpy==2.5.5 \
    scipy==1.18.1 soundfile==0.14.0 pyloudnorm==0.2.0
(
    cd build/walkthrough
    url=https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0
    for name in kokoro-v1.0.onnx voices-v1.0.bin; do
        curl --location --fail --show-error --silent "$url/$name" -o "$name"
    done
    shasum -a 256 -c ../../tools/walkthrough/models.sha256
)
bash tools/walkthrough/render.sh proof
bash tools/walkthrough/render.sh film
```

The proof run saves the start, middle and end of each shot in `build/walkthrough/qa`. Set `DETAIL=1` to sample every half second as well. Both modes check progression during the recording and stop if a scripted action fails a check. Review the images if a menu or a key binding changes.

The film run writes two MP4s with fourteen chapters to `build/walkthrough/cuts`. The video has captions below the game. The `work` directory holds timing notes, an SRT for editing, and separate WAV files for narration, music, effects and the mix. The narrator uses local Kokoro voices af_heart and af_bella. The score and effects come from the game synthesizer.

For a short lesson covering the Guide, search, Shift-click and both ways to use the kiln, run `(cd build/walkthrough && bash ../../tools/walkthrough/crafting-clip.sh)` after the film export. It uses the existing picture and mix to write `cuts/TimTech-Crafting.mp4`.

Edit `tour.txt` to change the script. Timing follows the recorded takes. Edit `shots.h` for actions and camera positions and `strip.h` for caption layout and highlights. The walkthrough uses 60 frames per second, with the game simulation at its own tick rate. A few shots use the in-game speed controls.
