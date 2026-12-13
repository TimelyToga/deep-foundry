# Run an experiment twice

Open **Laboratory → Workshop → Rain on Demand**. Press **F8** or choose **Scope**. Four probes watch the water sensor, a light pixel, the switch and the outlet. Choose **Set start** to pause. Click **Auto pause off** once to arm channel A. Paint a drop of water into the funnel. Press **P**.

![A water sensor operating a liquid light outlet](starfall/scope.png)

The scope pauses on the first tick the sensor turns on, even at 4× speed. Press **P** to watch the pulse travel. A probe on a wire records when it sends the pulse onward, one tick after it receives it. When the switch opens, the stock in D falls as liquid light flows into the pool.

Choose **Reset**, change one thing and run again. For example, remove one light pixel from the horizontal cable. The dim curves show the first run at the same time. You can see which signals stopped. Reset restores the cable, all of the particles, the clock, gravity, machine contents and the camera. Your chosen tools, probes and blueprint clipboard stay available.

## Measure a new design

- Click **Add probe** or the name of an existing probe. Click a pixel or a machine. Right-click to cancel. Click **x** to remove a probe.
- Click the measurement to change it. A pixel can show an emitted pulse, temperature, speed or whether it contains matter. A machine can show activity, contents, production or grid supply. A sensor or switch also reports its signal.
- All temperature graphs share the same scale in degrees Celsius. Speed is in cells per tick. Contents includes items in transit in the machine. A gap means the probe could not read its target. Looking at the graph never loads a distant chunk.
- Point at a graph to read all four channels at the same time. Click to pause. Use **period** to advance one tick. Select a window of 2, 8, 30 or 120 simulated seconds. Each second contains 30 ticks.
- **Auto pause** cycles through digital channels. It pauses on the next change from low to high, then disarms. Closing the scope disarms it too. The probes keep sampling while the scope is closed.
- **The Copper Twins**, **Clockwork Falls** and **Daylight Mine** also have probes ready. In Daylight Mine, block the light beam between the arrows to measure the delay before the bore stops. The ore source in this lab uses a creative matter loom.

## Keep a design

**F6** sets a start. Press it twice to replace an existing start. **F7** returns to the start. **Shift + F7** undoes the most recent reset once. Holding Shift over the Reset button does the same. Changing worlds, restarting a lab or quitting clears the temporary start and measurements.

Use **F5** or **Esc → Save world** to keep your design for later. You can also [copy a machine with its starting contents](creative-plans.md). The scope and temporary start are available in Sandbox and Laboratory.
