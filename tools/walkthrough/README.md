# From 32 wood to a second sun

A 4 minute 43 second walkthrough of TimTech Starfall 1.15.1. The opening uses the original October trailer. The rest runs scripted inputs and camera moves through the Starfall renderer. **Fresh start** follows one expedition. **Laboratory** and **Sandbox** use creative tools. **Demo setup** and **Scale test** load prepared scenarios with equipment.

## Play along

- **0:09 · First landing** — Start an expedition on seed **2177**. Walk left with **A**, then hold the left mouse button on the red clay under the tree. Get at least 14 clay. Press **G** and spend six on Warm clay. Fire eight bricks and place a kiln beside the Hub.
- **0:34 · Light, flight and storage** — Head right with **D**. Dig four sand beside the pond. Open **G → Field kit** and buy Tunnel lights with the sand and three wood. Hold **S** while drilling under your feet. Hold **Space** to fly out. Land to recharge. A field crate costs 12 wood and increases storage for every item.
- **1:06 · Exploration** — Open Sandbox on a generated planet. Drag with the middle mouse button to look around. Search above the clouds for floating islands.
- **1:17 · Particle lab** — Press **X** for materials in Sandbox. In Laboratory, start The Copper Twins and compare the hot and water-cooled molds. In Rain Harp, pour water down the three center pipes.
- **1:46 · Custom reactions** — In The Frozen Recipe, point at the middle nozzle and press **Shift + F**. Select slot C and search for Liquid light. Leave Sun jelly in D. Select **One pulse**, then press **P** to run.
- **2:06 · Steam power** — In **J → Stock orders → Steam bores**, choose Malachite. Build the line, then use **Live lines** to collect. One steam pays for eight cuts. A separate steam ships up to 64 units. Open Solar mine in Laboratory to see the larger factory.
- **2:34 · Automation** — **L** opens blueprints. Place a plan before opening **U** to see missing parts. **T → Program** runs research through a powered mainframe. Check **N → Power** for overnight shortages.
- **3:01 · Remote mining** — Use **J → Drones** to assign mining regions and check **Routes**. A service drone can refuel a stranded depot. Keep a reserve for your own trips. The 98,304-drone test uses twelve crews with late-game upgrades.
- **3:30 · Starport** — Open **O**, finish the eight Crown sections, then launch ships. In the queue, set **Auto supply → Outposts** to limit how many new mining sites the crews can buy.
- **3:55 · Four worlds** — On Pelagos, add moss and water, wait for plankton and add salt. On Nix, mix liquid light and cryogel. Water the seeds on Viridia. On Pyra, mix tin and copper before cooling the bronze.
- **4:20 · Second sun** — Restore all four colonies. Install the relays and keep the four grids powered for one minute. Open **O → Helios** to enable overdrive. A separate automated campaign on seed 2177 reached Helios in 308,602 ticks, about 171 minutes of simulated time.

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

The film run writes two MP4s with ten chapters to `build/walkthrough/cuts`. The video has captions below the game. The `work` directory holds timing notes, an SRT for editing, and separate WAV files for narration, music, effects and the mix. The narrator uses local Kokoro voices af_heart and af_bella. The score and effects come from the game synthesizer.

Edit `tour.txt` to change the script. Timing follows the recorded takes. Edit `shots.h` for actions and camera positions and `strip.h` for caption layout and highlights. The walkthrough uses 60 frames per second, with the game simulation at its own tick rate. A few shots use the in-game speed controls.
