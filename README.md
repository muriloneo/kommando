# Kommando Nano

An open-source Zigbee touch panel for Home Assistant, by Styr Lab. Six tiles on a 1.9" screen,
running on an ESP32-C6 and connected through Zigbee2MQTT. No Wi-Fi and no cloud.

![Four panel screens: Daylight layout, Slide layout, dimmer and settings](assets/images/kommando-screens.png)

> [!NOTE]
> The screens above come from the simulator. The new design and the current pin map compile and
> pass the tests, but have not been confirmed on the real board yet.

[Buy the parts](#hardware) · [Install](#install) · [Use it](#using-the-panel) · [Develop](#development) · [Support the project ☕](#support-the-project-)

## What it does

- **Six tiles**, each with its own name, icon and Home Assistant entity: light, switch, fan or cover.
- **Stays in sync both ways.** Tap a tile and the entity changes; change the entity and the tile follows.
- **Dims lights.** Hold a dimmable tile to open a large slider.
- **Three layouts**, chosen on the panel: *Daylight* shows cards, *Slide* shows bars filled to each light's brightness,
  and *Glass* has cream switches with sliding buttons and a round dimmer dial.
- **Night mode** with dark colours and its own brightness.
- **Configured from Home Assistant** with a blueprint, so there is nothing to edit in the firmware.

<img src="assets/images/kommando-night.png" alt="Both layouts in night mode" width="390">

## Hardware

| Part | What to get | Link |
|---|---|---|
| MCU board | ESP32-C6 | [AliExpress (affiliate)](https://s.click.aliexpress.com/e/_c3c6hznv) |
| Screen and touch | 1.9" ST7789 LCD, 172x320, with CST816S touch | [AliExpress (affiliate)](https://s.click.aliexpress.com/e/_c4EcqUaF) |
| Status LED | WS2812 | |
| Button | Any push button, to GND | |

The AliExpress links are affiliate links: buying through them supports the project.

You also need a USB cable, a Zigbee coordinator with [Zigbee2MQTT](https://www.zigbee2mqtt.io/) and
[Home Assistant](https://www.home-assistant.io/).

<details>
<summary><b>Wiring</b></summary>

Contact numbers are those of the screen's 20-contact ribbon.

| Signal | Ribbon contact | ESP32-C6 |
|---|---|---|
| 3V3 | 1 | 3V3 |
| LCD backlight (active low) | 2 | GPIO2 |
| GND | 3 | GND |
| LCD SCLK | 4 | GPIO6 |
| LCD MOSI | 5 | GPIO7 |
| LCD DC | 7 | GPIO10 |
| LCD RST | 8 | GPIO11 |
| LCD CS | 9 | GPIO3 |
| Touch SCL | 13 | GPIO5 |
| Touch SDA | 14 | GPIO4 |
| Touch INT | 15 | GPIO20 |
| Touch RST | 16 | GPIO19 |
| WS2812 data | - | GPIO15 |
| Button (active low) | - | GPIO0 |

The pins are set in [`firmware/main/config.h`](firmware/main/config.h). How they were verified is in
[`docs/hardware/README.md`](docs/hardware/README.md).

</details>

## Install

### 1. Flash the firmware

With [ESP-IDF 6.0](https://docs.espressif.com/projects/esp-idf/en/v6.0/esp32c6/get-started/index.html) installed:

```bash
git clone https://github.com/muriloneo/kommando.git
cd kommando/firmware
idf.py build
idf.py flash monitor
```

**Updating without building:** download `kommando.bin` from the
[releases page](https://github.com/muriloneo/kommando/releases). It is only the application, so the
board needs this project's bootloader and partition table already, from one `idf.py flash`.

```bash
esptool --chip esp32c6 write-flash 0x20000 kommando.bin
```

### 2. Add the Zigbee2MQTT converter

Copy [`z2m-converter/kommando_nano.js`](z2m-converter/kommando_nano.js) to
`<zigbee2mqtt data>/external_converters/` and restart Zigbee2MQTT.

Zigbee2MQTT 1.x also needs this in `configuration.yaml`; version 2 loads the folder by itself:

```yaml
external_converters:
  - kommando_nano.js
```

### 3. Pair the panel

1. Allow joining in Zigbee2MQTT.
2. Hold the panel's button for 5 seconds, then release it.
3. The panel appears as `Kommando_Nano`.

### 4. Import the blueprint

[![Import the blueprint into Home Assistant](https://my.home-assistant.io/badges/blueprint_import.svg)](https://my.home-assistant.io/redirect/blueprint_import/?blueprint_url=https%3A%2F%2Fraw.githubusercontent.com%2Fmuriloneo%2Fkommando%2Fmain%2Fhome-assistant-blueprint%2Fkommando_panel.yaml)

Create an automation from it and set:

- **Panel MQTT Topic:** `zigbee2mqtt/` followed by the panel's name in Zigbee2MQTT.
- **Each tile:** its icon, name and entity.

Tap a tile to check that the entity changes, then change the entity in Home Assistant and watch the tile.

## Using the panel

| To | Do this |
|---|---|
| Turn something on or off | Tap its tile |
| Dim a light | Hold its tile, then drag |
| Change the screen brightness | Tap the top bar |
| Open settings and pick a layout | Hold the top bar, or swipe up from the bottom edge |
| Pair again | Hold the button for 5 seconds, then release |
| Factory reset the Zigbee connection | Hold the button for 10 seconds, then release |

By default the screen dims after 30 seconds and turns off after 5 minutes. When it is only dimmed, the
first tap wakes it without switching anything.

These settings are available in Zigbee2MQTT and through the blueprint:

| Setting | Meaning |
|---|---|
| `backlight` | Screen brightness, 0-255 |
| `screen_timeout` | Seconds until the screen dims, 0 = never |
| `dim_level` | Brightness while dimmed, 0-255 |
| `night_mode`, `night_brightness` | Dark colours and their brightness, 0-255 |
| `sleep_timeout` | Seconds until the screen turns off, 0 = never |
| `deep_sleep` | No effect on the current board: its touch pin cannot wake the chip, so only the screen turns off |

## Development

| Folder | Contents |
|---|---|
| [`firmware/`](firmware) | ESP-IDF firmware. The interface is in `main/ui/` and uses LVGL |
| [`firmware/simulator/`](firmware/simulator) | The real interface in a window on your PC |
| [`firmware/host_test/`](firmware/host_test) | Tests in plain C, no hardware needed |
| [`z2m-converter/`](z2m-converter) | Zigbee2MQTT converter |
| [`home-assistant-blueprint/`](home-assistant-blueprint) | Home Assistant blueprint |
| [`docs/hardware/`](docs/hardware) | Verified wiring |

**Simulator.** Needs CMake and a C compiler: Visual Studio Build Tools on Windows, or SDL2 on Linux and macOS.

```bash
cmake -S firmware/simulator -B firmware/simulator/build
cmake --build firmware/simulator/build
```

Start `kommando_sim` from the build folder (`Debug\kommando_sim.exe` on Windows). Click to touch, and press
`S` for settings, `N` for night mode or `C` for the connection screen.

**Tests.** On Linux or WSL with `gcc` and `make`:

```bash
make -C firmware/host_test -j4 check
```

GitHub Actions runs the tests and builds the firmware on every push.

**Updates over Zigbee (OTA)** are in progress: the firmware and packaging tools support them, but they are
not ready for everyday use. See [`firmware/releases/README_OTA.md`](firmware/releases/README_OTA.md).

## Troubleshooting

- **The panel shows as unsupported in Zigbee2MQTT:** check that the converter is in `external_converters/`, then restart.
- **Taps do nothing in Home Assistant:** check the MQTT topic in the automation. It must match the panel's name exactly.
- **Tiles do not match after a restart:** look at the messages on the panel's `/debug` MQTT topic.

Still stuck? [Open an issue](https://github.com/muriloneo/kommando/issues).

## Support the project ☕

If Kommando is useful to you, you can support its development:

**[buymeacoffee.com/kommando](https://buymeacoffee.com/kommando)**

<a href="https://buymeacoffee.com/kommando"><img src="assets/images/buymeacoffee_kommando_qr.png" alt="Buy Me a Coffee QR code" width="165"></a>

## License

[GNU General Public License v3.0](LICENSE). The interface uses the
[Inter](firmware/main/ui/fonts/OFL.txt) font (SIL Open Font License) and
[Tabler Icons](firmware/main/ui/fonts/TABLER-LICENSE.txt) (MIT).
