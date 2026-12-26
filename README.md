# Kommando Nano

An open-source Zigbee touch panel for Home Assistant, by Styr Lab. Six tiles on a 1.9" screen,
running on an ESP32-C6 and connected through Zigbee2MQTT. No Wi-Fi and no cloud.

![The three layouts: Daylight, Slide and Glass](assets/images/kommando-screens.png)

> [!NOTE]
> The screens above come from the simulator. The battery version has been tried on an ESP32-C6 dev board:
> touch, tiles, dimming, sleep and wake work. The normal and Super Mini versions compile and pass the tests,
> but have not been confirmed on a real board yet.

[Buy the parts](#hardware) · [Install](#install) · [Use it](#using-the-panel) · [Develop](#development) · [Support the project ☕](#support-the-project-)

## What it does

- **Six tiles**, each with its own name, icon and Home Assistant entity: light, switch, fan or cover.
- **Stays in sync both ways.** Tap a tile and the entity changes; change the entity and the tile follows.
- **Dims lights.** Hold a dimmable tile to open a large slider or dial.
- **Three layouts**, chosen on the panel: *Daylight*, *Slide* and *Glass*.
- **Night mode** with dark colours and its own brightness.
- **Configured from Home Assistant** with a blueprint, so there is nothing to edit in the firmware.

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
| Touch INT | 15 | GPIO20, or **GPIO1** for [battery mode](#battery-mode) |
| Touch RST | 16 | GPIO19 |
| WS2812 data | - | GPIO15 |
| Button (active low) | - | GPIO0 |

**ESP32-C6 Super Mini:** it has no GPIO10 or GPIO11, so connect LCD DC to **GPIO18** and LCD RST to **GPIO14**.
It uses its own LED (GPIO8) and BOOT button (GPIO9). It needs [its own build](#1-flash-the-firmware) and has not
been tested on hardware yet.

The pins are set in [`firmware/main/config.h`](firmware/main/config.h). How they were verified is in
[`docs/hardware/README.md`](docs/hardware/README.md).

</details>

## Install

### 1. Flash the firmware

With [ESP-IDF 6.0](https://docs.espressif.com/projects/esp-idf/en/v6.0/esp32c6/get-started/index.html) installed:

```bash
git clone https://github.com/muriloneo/kommando.git
cd kommando/firmware
rm -rf managed_components
idf.py build
idf.py flash monitor
```

Delete `managed_components` once, before the first build of any version: the copy in git lacks the Zigbee libraries,
and the build downloads the complete components again.

**Updating without building:** download `kommando.bin` from the
[latest release](https://github.com/muriloneo/kommando/releases/latest), which is built from `main`. Releases
marked *Pre-release* are builds of other branches. The file is only the application, so the board needs this
project's bootloader and partition table already, from one `idf.py flash`. It is the normal version: there is no
download for the battery and Super Mini versions.

```bash
esptool --chip esp32c6 write-flash 0x20000 kommando.bin
```

**Running on a battery?** Build the [battery version](#battery-mode) instead.

**Using a Super Mini?** Build and flash it with:

```bash
idf.py -B build-supermini -DKOMMANDO_BOARD_SUPER_MINI=1 build
idf.py -B build-supermini flash
```

### 2. Add the Zigbee2MQTT converter

Copy [`z2m-converter/kommando_nano.js`](z2m-converter/kommando_nano.js) to
`<zigbee2mqtt data>/external_converters/` and restart Zigbee2MQTT.

Zigbee2MQTT 1.x also needs this in `configuration.yaml`; version 2 loads the folder by itself:

```yaml
external_converters:
  - external_converters/kommando_nano.js
```

### 3. Pair the panel

1. Allow joining in Zigbee2MQTT.
2. Hold the panel's button for 5 seconds, then release it.
3. The panel appears with the model `Kommando_Nano`.

### 4. Import the blueprint

[![Import the blueprint into Home Assistant](https://my.home-assistant.io/badges/blueprint_import.svg)](https://my.home-assistant.io/redirect/blueprint_import/?blueprint_url=https%3A%2F%2Fraw.githubusercontent.com%2Fmuriloneo%2Fkommando%2Fmain%2Fhome-assistant-blueprint%2Fkommando_panel.yaml)

Create an automation from it and set:

- **Panel MQTT Topic:** `zigbee2mqtt/` followed by the panel's name in Zigbee2MQTT.
- **Each tile:** its icon, name and entity.

The other options are listed under [Blueprint options](#blueprint-options).

Tap a tile to check that the entity changes, then change the entity in Home Assistant and watch the tile.

## Using the panel

| To | Do this |
|---|---|
| Turn something on or off | Tap its tile |
| Dim a light | Hold its tile, then drag |
| Change the screen brightness | Tap the top bar |
| Open settings and pick a layout | Hold the top bar, or swipe up from the bottom edge |
| Close settings | Tap Done, or swipe down |

The dimmer closes by itself after 3.5 seconds without a touch, and settings after 20 seconds.

![Dimmer slider, Glass dial and the settings screen](assets/images/kommando-controls.png)

### Layouts

| Layout | Home screen | Dimmer |
|---|---|---|
| **Daylight** | Six cards, blue when on | Slider |
| **Slide** | Six bars, filled to each light's brightness | Slider |
| **Glass** | Six cream switches with a sliding button | Round dial |

The panel remembers your choice after a restart. Each layout has its own night colours:

![The three layouts in night mode](assets/images/kommando-night.png)

### Panel settings

Change these in Zigbee2MQTT. The panel remembers them.

| Setting | Meaning | Default |
|---|---|---|
| `backlight` | Screen brightness, 0-255 | 255 |
| `screen_timeout` | Seconds until the screen dims, 0 = never dim or turn off | 30 |
| `dim_level` | Brightness while dimmed, 0-255 | 10 |
| `sleep_timeout` | Seconds until the screen turns off, 0 = never | 300 |
| `night_mode` | Dark colours and night brightness | Off |
| `night_brightness` | Brightness in night mode, 0-255 | 5 |
| `deep_sleep` | Sleep fully when the screen turns off, and wake on touch or with the button. Only in [battery mode](#battery-mode); otherwise only the screen turns off | Off |

When the screen is only dimmed, tapping a tile wakes it and switches the tile.

### Battery mode

A separate firmware build that sleeps deeply between uses and wakes when you touch the screen or press the button.

**Wiring.** Connect Touch INT to **GPIO1** instead of GPIO20. Only GPIO0-7 can wake the ESP32-C6 from deep
sleep. The other pins stay the same. The current Kommando board has this line on GPIO20, so it needs that wire moved.

**Build and flash**, from `firmware/`:

```bash
idf.py -B build-battery -DSDKCONFIG=build-battery/sdkconfig "-DSDKCONFIG_DEFAULTS=sdkconfig;sdkconfig.battery" build
idf.py -B build-battery flash
```

When you switch a panel between the normal and battery versions, clear its Zigbee data, then
[pair it again](#3-pair-the-panel):

```bash
esptool --chip esp32c6 erase-region 0x320000 0x4000
```

**Turn it on.** Set `deep_sleep` to on in Zigbee2MQTT. The panel sleeps after `sleep_timeout` seconds without a touch.

While it sleeps:

- The first touch only wakes it. "Waking up..." shows for about 5 seconds, until the tiles are up to date.
- The button wakes it too, but not on the Super Mini, where the button's pin cannot wake the chip.
- It does not receive changes from Home Assistant or Zigbee2MQTT. Wake it before you change a setting.
- It does not pass on messages for other Zigbee devices. The normal version does.

Sleep, and waking by touch and with the button, were tested on an ESP32-C6 dev board. Battery life has not been
measured, and this project has no charging circuit.

### Blueprint options

| Option | Meaning |
|---|---|
| ESP32 Panel Device | Links the automation to the panel's device page |
| Panel MQTT Topic | `zigbee2mqtt/` followed by the panel's name |
| State debounce | Wait before a change is sent to the panel, 0-2000 ms, 300 by default |
| Helper entities | Optional: a helper for each of the seven [panel settings](#panel-settings), kept in sync with the panel. Leave them empty if you have none. The panel's own Zigbee2MQTT entities, such as `number.<panel>_backlight`, work without being picked here |
| Tile 0-5: Icon | One of the icons below |
| Tile 0-5: Name | Up to 31 characters; long names end in dots |
| Tile 0-5: Entity | A light, switch, fan or cover. Lights can be dimmed. Leave it empty to skip the tile |

**Icons:** Bulb, Lamp, LED strip, Kitchen, Sofa, Bed, Door, TV, Fan, Plug, Wi-Fi, Home, Power, Bell, Up, Down, OK,
Close and Audio.

### Button and LED

| Press | Result |
|---|---|
| Short press | Changes the LED's breathing speed, or switches a steady LED on and off |
| Hold for about 1 second | Switches the LED between breathing and steady |
| Hold for 5 seconds | Pairs again |
| Hold for 10 seconds | Factory resets the Zigbee connection |

The action happens when you release the button. The LED blinks white while the panel is pairing.
In the battery version it turns off once the panel is connected.

## Development

| Folder | Contents |
|---|---|
| [`firmware/`](firmware) | ESP-IDF firmware. The interface is in `main/ui/` and uses LVGL |
| [`firmware/simulator/`](firmware/simulator) | The real interface in a window on your PC |
| [`firmware/host_test/`](firmware/host_test) | Tests in plain C, no hardware needed |
| [`z2m-converter/`](z2m-converter) | Zigbee2MQTT converter |
| [`home-assistant-blueprint/`](home-assistant-blueprint) | Home Assistant blueprint |
| [`docs/hardware/`](docs/hardware) | Verified wiring |
| [`docs/battery/`](docs/battery) | Study of the battery version's power use |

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

GitHub Actions runs the tests and builds the normal, battery and Super Mini versions on every push to a branch.
Only the normal version is published.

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
