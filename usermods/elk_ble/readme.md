# ELK/MELK Bluetooth light

Runs WLED on an ESP32-C3 and shows the result on an ELK or MELK Bluetooth light. These are the
cheap USB light strings that are normally controlled with the Magic Lantern or LotusLamp X app.
No LEDs are wired to the board.

**Status:** tested in a simulated ESP32-C3 with a simulated light. WiFi and Bluetooth running
together on a real board are not tested yet. The color, effect and LED count commands are the ones
that work on a real `MELK-OA10` in [elk-lights](https://github.com/malpacos/elk-lights).

## Install

You need an ESP32-C3 board with 4 MB of flash and a USB data cable. This erases the board. Use the
`..._full.bin` file from the [latest release](https://github.com/malpacos/WLED/releases/latest):

```bash
esptool --chip esp32c3 write_flash --erase-all 0x0 WLED_16.1.0-elk.1_ESP32-C3-ELK_full.bin
```

1. Join the WiFi network `WLED-AP`, password `wled1234`, and open <http://4.3.2.1>.
2. Enter your WiFi under **WiFi Settings** and save.
3. Close every other app or page that is connected to the light. It takes one connection at a time.
4. Open the address that your router gave to the board. **Info** shows whether the light is connected.

Bluetooth starts once WiFi is connected, or two minutes after power-on without WiFi. The board
takes the MELK/ELK light with the strongest signal and stays with it from then on.

### Update over WiFi

Open **Config > Security & Updates > Update WLED**. Settings and presets are kept. Either

- press **Auto update** to install the latest release of this fork, or
- choose a file under **Manual upload**. Use the one without `_full`.

The board never updates by itself. The Bluetooth light is released during an update.

## What the light shows

The light takes one color for the whole string or one of its own 213 effects. It can't set single LEDs.

| WLED effect | On the light |
|---|---|
| Whole string alike, such as Solid, Breathe or Candle | The same colors, about ten a second |
| Moving dots and stripes, such as Rainbow, Scan or Chase (45 effects) | The light's own effect with the nearest colors |
| Moving palettes, such as Aurora or Pacifica (18 effects) | The color of the middle LED |
| Everything else, such as Twinkle or Fire 2012 | A mix of all LEDs |

- The effect **Bluetooth Light** plays any of the light's own effects. Choose it with **Effect number**.
- 15 presets and a playlist are created on a new board. They are ordinary presets, so change or delete them.
- With several segments, or live data from another program, the light always gets a mix of all LEDs.
- Colors sent by the board flash at most about twice a second, for people with photosensitive epilepsy. The
  light's own strobe effects (193-198) can be faster.
- The preview in the browser shows what WLED draws, not what the light plays.

## Settings

Under **Config > Usermods > ELK light**:

| Setting | Meaning |
|---|---|
| connect | Off releases the light for another app. Also a button under **Info** |
| address | Bluetooth address of the light. Empty: take the nearest one |
| leds | Number of LEDs on the string, 10-1000. Sent once when you change it, and stored by the light. 0: leave as it is |
| own-effects | Off: never use the light's own effects |
| setup-message | Some MELK lights ignore commands without it. It can switch the light off for a moment |

The JSON API has `{"elk":{"connect":false}}`.

WiFi sleep always stays on, because the chip needs it to share its antenna.

## Build

```bash
npm ci
pio run -e esp32c3_elk_ble
```

Tests of the light's protocol and of the choice of colors and effects, on a computer:

```bash
g++ -std=c++11 -Wall -Wextra -o /tmp/test_elk_light usermods/elk_ble/test/test_elk_light.cpp && /tmp/test_elk_light
```

To release a version, raise `version` in `package.json` and build. Then create a GitHub release with
the tag `v<version>` and attach the file from `build_output/release` under its own name. The update
page finds it by that name.
