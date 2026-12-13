# Pixel circuits

A wire carries a pulse one pixel per simulation tick. A charged wire stays lit
for 12 ticks. Only the leading edge sends power to the next pixel. Use at least
16 ticks between pulses on the same wire so it has time to accept the next one.
Wires, light pixels and many metals conduct on all four sides. Diagonal contact
does not conduct. Leave an empty pixel or an insulating wall between tracks.

![Logic gate inputs and output in the Circuits panel](starfall/circuit.png)

Press **F8** in a creative world to [measure pulses](experiments.md). A wire reports the tick when it sends the pulse. Place a probe on each clock and on the lamp to check the timing below.

## Try a two-clock experiment

Place a diode in AND mode facing east. Put a 16 tick voltaic cell directly
west, a 24 tick cell directly north, and a light pixel directly east.

```text
        24
         |
 16 --- AND ---> lamp
```

The clocks use the world tick. Their pulses coincide every 48 ticks. The lamp
receives one pulse on the next tick. Change AND to XOR and the lamp skips
coincidences. For an exact record of closely spaced XOR pulses, feed a divider
directly from XOR. A wire or lamp can still be recovering from the last pulse.

## Pin directions

A is behind the diode. B is on its left as you look along the output arrow.
The crossing also has a second output on its right. One quarter turn rotates
all four pins clockwise.

| Facing | Input A | Input B | Output | Crossing output for B |
| --- | --- | --- | --- | --- |
| East | West | North | East | South |
| South | North | East | South | West |
| West | East | South | West | North |
| North | South | West | North | East |

Pulses arriving by wire or photon on the same simulation tick count together.
Except for Delay 8, a gate acts on those inputs one tick later. An output can
feed the next gate directly. The one-way diode has the same recovery time as a
wire. Other gate modes accept a new input each tick, even while glowing.

| Diode mode | Output rule |
| --- | --- |
| One way | Pass A and block all other directions. |
| AND | Both A and B pulse together. |
| XOR | Exactly one input pulses. |
| OR | Either or both inputs pulse. |
| Inhibit | A pulses while B is silent. |
| Crossing | Pass A forward and B across, independently. |
| Divide by 2 or 4 | Count pulses at A. Fire on every second or fourth pulse. |
| Delay 8 | Pass each A pulse eight ticks after arrival. |
| Toggle | Each A pulse switches between on and off. |
| Set / reset | A sets on. B sets off. B wins if both pulse together. |

Toggle and Set / reset fire when they switch on, then every 16 ticks until
off. Repeating a set command while on leaves that timing unchanged. A switch
to off stops future pulses. It cannot recall pulses already in a wire.

## Inputs from the world

- A voltaic cell fires in all four directions every 16, 24, 32, 48 or 64 ticks.
- A thermoswitch checks its own temperature every 16 ticks. Hot modes include
  the selected threshold and higher temperatures. Cold modes include the
  threshold and lower temperatures. All four sides carry the signal.
- A photo cell in its original mode accepts photons or electricity from any
  side and conducts in all directions. Light only accepts a photon at the rear
  and sends power forward on the next tick.
- In Liquid, Powder, Gas or Occupied mode the photo cell checks the pixel
  behind it every 16 ticks. A match sends power forward. Empty air never
  counts as gas. Occupied detects any nonempty pixel.
- A Sunstone in Beacon mode emits forward every six ticks. Triggered mode emits
  once on the tick after a rear electrical pulse. Keep the outlet empty. A
  blocked outlet drops that pulse. A mirror turns light at a right angle.
- A lift pixel receives power from any side. On the following tick it moves
  one liquid pixel from behind to the empty outlet in front and launches it
  at five pixels per tick. The default outlet points up. Feed power from a
  side so the liquid path stays open. Nearby conductive liquid may also carry
  the pulse.

## Build a tank alarm with memory

Place a Liquid sensor against the inside of a tank wall, facing outward.
Connect it to A of a Set / reset gate. Connect a Powder sensor at the bottom
of a separate sand cup to B. Add lamps along the output. When water reaches
the sensor the alarm starts. Drain the tank and the alarm keeps flashing.
Pour sand into the cup to reset it. Empty the cup to arm the alarm again.

The device settings, counts, pulses in transit and switch states are saved
in the same eight-byte cells as other matter. Time ice pauses those states.
The world clock keeps running while a device is frozen.
