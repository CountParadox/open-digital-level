# Open Digital Level

Turns an M5Stack Core2 into a digital level, using [ESPHome](https://esphome.io).

**Classic theme**

![Classic theme: level, nearly level, lying flat, and the settings](docs/classic.png)

**Evangelion theme**

![Evangelion theme: level, nearly level, lying flat, and the settings](docs/evangelion.png)

- **Lying flat**, face up or face down: a round bubble level for both directions.
- **Standing on any of its four edges**: a 180-degree level. The screen turns to match once you hold it on another edge for a second, not while you tilt it. Or lock the rotation in the settings, to measure from one edge only.
- **Sound and vibration** start 3 degrees from level, speed up as you get closer, and turn solid once you are there.
- **Side lights** show the state in four steps: red, orange, blue within 3 degrees, green when level. They also show which way to move: a light runs down the side that is too high and up the other, or the high side pulses when lying flat.
- **Steady numbers** in whole degrees, without flicker.
- **Set zero** to correct the sensor, separately for each edge and for lying flat.
- **Two themes**, Classic and Evangelion. Switch with **Theme** in the settings.
- Time, date, battery and Wi-Fi along the top.
- Works on its own. With [Home Assistant](https://www.home-assistant.io) you also get the angle, a "level" sensor, and the same settings.

## Hardware

An original M5Stack Core2 or Core2 for AWS: AXP192 power chip and MPU6886 motion sensor.

Later Core2 versions (v1.1 and up) use a different power chip and **will not work**. The firmware checks the chip and leaves an unknown one alone, so the screen stays dark.

## Install

You need ESPHome 2026.12 or later.

1. Copy `secrets.example.yaml` to `secrets.yaml` and fill it in.
2. Set `timezone` at the top of `open-digital-level.yaml`.
3. Plug in the Core2 and run:

   ```
   esphome run open-digital-level.yaml
   ```

This replaces whatever is on the Core2. To keep it, back it up first with `esptool read-flash 0 0x1000000 backup.bin`.

To use the ESPHome add-on for Home Assistant, copy `open-digital-level.yaml` and the `core2-lib` folder into its `esphome` folder, and add the secrets to the ones you have there.

## Use

Press the power button for the settings: Sound (Off, Low, Med, High), Vibration, Lights, Theme, Rotation, Set zero and Clear zero. Tap **Exit** or press it again to go back. Touching the screen does nothing until the settings are open, so you cannot open them by accident. Holding the power button for several seconds switches the Core2 off.

Motion sensors like this one can be a degree or two out. To correct it, hold the Core2 against something you know is level, tap **Set zero**, tap again when it asks "Sure?", and keep still for two seconds. Do this once for each way you use it.

To check a surface without knowing it is level, read the angle, turn the Core2 around on the same spot, and read it again. If the two differ, the error is half the difference.

The microphone is not used: it shares a pin with the speaker.

## Torpedo carrier

![A slim printed rail holding the Core2](docs/carrier.png)

`carrier/` has a 160 mm rail that the Core2 pushes into, like a small torpedo level. It has a flat base with a V-groove along the middle for pipes. It is one printed part with no screws.

- Print it base down, without supports: PETG, 0.2 mm layers, 4 walls, 40% infill. PLA is more likely to crack at the clip.
- The screen, USB-C, power button, side lights and speaker stay clear. The reset button and SD slot are underneath, so pull the Core2 out to reach them.
- **Set zero** once it is fitted, which also corrects for the print.

The first print fitted well but did not lock in, so the clip now has a hook that snaps into the square recess in the back of the Core2 for AWS. The current version has been printed in PLA and fits well. To take the Core2 out, pull the top of the clip back and lift. The STEP file is there if you need to adjust the fit.

## Test

`test/level-shots.yaml` is a separate build that checks the level maths on the device and sends screenshots over USB, or over Wi-Fi if you give its address instead of a port:

```
esphome run test/level-shots.yaml --no-logs
pip install pyserial
python test/capture_all.py PORT test/shots
```

## Credits

The Evangelion theme is inspired by [Evangelion UI](https://ff.bio/ui/evangelion) (MIT), redrawn for a 320x240 screen. This is a fan-made look, not connected to the makers of Evangelion.

MIT licensed.
