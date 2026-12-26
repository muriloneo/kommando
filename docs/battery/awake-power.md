# Awake power: where the battery goes and what to do about it

**Recommendation.** Shorten the awake window first, and stop the LED animation in the battery build. A window of
60 s instead of 300 s removes about 80 % of the charge used per touch, needs only new defaults, and cannot break
Zigbee. Then measure (section 5). If the battery still does not last, the next step is to switch the radio receiver
off between polls **without** light sleep (option C). Leave light sleep (option D) for last: on its own it saves about
as much as the 60 s window, and it touches the touch wake-up, the button, the backlight, LVGL and the USB console.
Do not bother with the CPU frequency (option E, about 4 %). For the next battery board, make the status LED's supply
switchable: once the window is short, the LED's idle current is one of the largest costs left.

Status: desk study, 2026-12-26, firmware at commit `271473c`. **Nothing here has been measured on a Kommando board.**
Line numbers are for that commit.

## 1. Power budget

Typical values at 3.3 V. `[n]` is the source in [section 6](#6-sources). "Calculated" means arithmetic on sourced
values, and "unknown" means no source was found.

| Consumer | Active | Dimmed | Screen off, `deep_sleep` off | Deep sleep |
|---|---|---|---|---|
| ESP32-C6, receiver on, CPU idle | 74 mA [1] | 74 mA | 74 mA | 7 µA [1] |
| Backlight | **unknown**, see below | 4.3 % of the active value (calculated) | 0 | 0 |
| LCD controller, ST7789 | 6.0 mA (max 7.5) [2] | 6.0 mA | 20 µA (max 40) [2] | 20 µA |
| Touch controller, CST816S | 1.6 mA while touched, 6 µA from 2 s after [3] | 6 µA | 6 µA | 6 µA |
| Status LED, chip only | 0.29 mA [4] | 0.29 mA | 0.29 mA | **0.29 mA** |
| Status LED, breathing light | 1.6 mA (calculated from [4]) | 1.6 mA | 1.6 mA | 0 |
| Regulator, ME6211C33 | 30 µA (max 60) [5] | 30 µA | 30 µA | 30 µA |
| Charger, BQ24074, on battery | 4.3 µA (max 6.5) [6] | 4.3 µA | 4.3 µA | 4.3 µA |
| Screen module: level shifter, TXS0108E | up to 8 µA [7] | up to 8 µA | up to 8 µA | up to 8 µA |
| Screen module: second regulator, ME6217C33 | unknown | unknown | unknown | unknown |
| **Total without the unknowns** | **82 mA** | **82 mA** | **76 mA** | **0.37 mA** |

What the table says:

- **The receiver is about 90 % of the awake total** (before the backlight). Dimming the screen barely helps.
- **"Screen off" without deep sleep is not a saving state.** It still draws about 76 mA, or 1.8 Ah a day. `deep_sleep`
  is off by default, so a battery panel stays there until someone turns it on.
- **The LED is about 80 % of the deep-sleep total.** Software cannot remove it: the chip inside the LED draws this
  with its light off.

Notes on the numbers:

- **ESP32-C6 receiving.** The datasheet lists 74 mA in a "Peak" column, with the CPU idle and peripherals off. The CPU
  running instead of idle adds about 10 mA at 160 MHz (27 mA against 17 mA) [1].
- **ESP32-C6 transmitting.** 305 mA at 20 dBm, 187 mA at 12 dBm, 119 mA at 0 dBm [1]. The firmware uses 20 dBm. The
  largest frame takes about 4 ms at 250 kbit/s (calculated), so this matters for the supply's peak, not for the total.
- **Backlight.** No datasheet was found for the panel. The module's schematic feeds the LEDs from 3.3 V through one
  6.8 Ω resistor and a transistor [8], so the current is (3.3 V − LED voltage) / 6.8 Ω. If the LED voltage were 3.0 V,
  that would be 44 mA. That is an example, not a value. **Measure this first.** `dim_level` 10 lights the LEDs 11/256
  of the time (`backlight.c:59-66`).
- **Status LED.** The current board carries an SK6812MINIRGBW-WS-P6-A, which uses the WS2812 protocol. Its datasheet
  gives 0.29 mA static at 5 V and 8 mA for each of red, green and blue. The average of the breathing animation
  (`led.c:167-179`) is 20 % of one colour. A Worldsemi WS2812B V5 would be worse: 0.6 mA static, 12 mA per colour [9].
- **Touch controller.** These are V1.4 datasheet values. V1.3 gives 2.5 mA and 10 µA [3].
- **ME6217C33.** Distributor pages disagree (1 µA and 100 µA) and the datasheet could not be opened. At 100 µA it
  would add a quarter to the deep-sleep total.
- Both regulators are linear, so the battery current is the 3.3 V current plus their own.

### Cost of one use

One use = one touch, then nothing until deep sleep. Backlight excluded.

| | Charge per use | Per day at 10 uses, with deep sleep in between |
|---|---|---|
| Today: 30 s active + 270 s dimmed | 6.8 mAh | 77 mAh |
| 60 s window: 30 s + 30 s | 1.4 mAh | 22 mAh |

Deep sleep alone is 8.8 mAh a day, of which the LED is 7.0 mAh. Ten uses a day is only an example.

To add the backlight once it is measured: multiply its full current by 42 s per use today, or by 31 s with the 60 s
window, and divide by 3600.

## 2. The options, ranked

Savings are calculated from the budget, without the backlight. "Per day" uses the same 10 uses.

| | Option | Per use | Per day | Saving per use | Risk |
|---|---|---|---|---|---|
| | Today | 6.8 mAh | 77 mAh | | |
| **A** | Window of 60 s | 1.4 mAh | 22 mAh | 80 % | Very low |
| **B** | A + LED animation off | 1.3 mAh | 22 mAh | 80 % | Very low |
| | A + LED without power (new board) | 1.3 mAh | 15 mAh | 80 % | Hardware change |
| **C** | A + receiver off between polls, no light sleep | 0.4-0.6 mAh | 13-15 mAh | 91-94 % | Medium |
| **D** | Light sleep while dimmed, 300 s window | 1.3 mAh | 22 mAh | 81 % | High |
| | A + light sleep while dimmed | 0.75 mAh | 16 mAh | 89 % | High |
| **E** | CPU at 80 MHz, 300 s window | 6.6 mAh | 75 mAh | 4 % | Low |

C, the new LED supply and A together would come to 5.6-7.5 mAh a day.

### A. Shorter awake window

- **Saving:** 70 % at 90 s, 80 % at 60 s, 85 % at 45 s (15 s active + 30 s dimmed).
- **Touches:** `SCREEN_TIMEOUT_DEFAULT_SEC` and `SLEEP_TIMEOUT_DEFAULT_SEC` (`config.h:157-158`). Another brief
  proposes the values.
- **What could break:** nothing technical. The panel sleeps more often, so more touches meet "Waking up..." for up to
  5 s (`ZB_WAKE_SYNC_MS`). Panels that already saved their settings keep the old values until they are changed in
  Zigbee2MQTT.
- It can be tried today from Zigbee2MQTT, with no new firmware.

### B. LED off

- **Saving:** 1.6 mA while awake, about 2 %. Small, but almost free, and option D needs it.
- **Touches:** the two places that start the breathing after joining (`zigbee.c:1122` and `1150`), for the battery
  build only.
- **What could break:** the user loses the "connected" light. The button's LED modes would need a decision.
- **The larger part is hardware.** Cutting the LED's supply in deep sleep saves 7.0 mAh a day. That needs a transistor
  or leaving the LED off the battery board.

### C. Receiver off between polls, without light sleep

The panel becomes a sleepy end device to the network, but the chip itself stays awake. The parent keeps messages, and
the panel asks for them at an interval.

- **Saving:** the chip drops from 74 mA to 17-28 mA (radio off, CPU idle at 160 MHz [1]) for the whole window. One
  user saw about 9 mA on another ESP32-C6 board with light sleep disabled [13].
- **Why it is safer than D:** nothing sleeps. The LVGL tick, touch, button, backlight, LED and USB console work as now.

What would have to change:

- `esp_zb_set_rx_on_when_idle(false)` instead of `true` (`zigbee.c:1208`).
- `CONFIG_PM_ENABLE` and `CONFIG_FREERTOS_USE_TICKLESS_IDLE`. ESP-IDF 6.0 only powers the radio down when tickless idle
  is compiled in. Otherwise the call does nothing [10]. Light sleep stays off unless `esp_pm_configure()` asks for it.
- The poll interval. In 1.6.8 it equals `keep_alive`, now 3000 ms (`zigbee.c:1204`) [14].

What could break:

- **"Tiles follow Home Assistant" gets slower.** A change arrives at the next poll: up to 3 s late with today's
  `keep_alive`, up to 0.5 s with a 500 ms poll. Polling costs little: Espressif's ESP32-H2 plot works out to about 0.5
  mC per poll (calculated from [11]), so 500 ms would add about 1 mA. The ESP32-C6 will need more.
- **Pairing and the sync after waking get slower,** because each message waits for a poll. A user's pairing went from
  4 s to over 60 s. Espressif pointed to the poll interval and suggested the Poll Control cluster [14]. The six
  tile states after a wake may not arrive within the 5 s of `ZB_WAKE_SYNC_MS`.
- **Lost messages above 7.68 s.** A parent only holds a message that long by default [15], so never poll slower.
- **Switching the receiver on and off while joined is unproven.** The parent learns the receiver mode from the device,
  and the 1.6.8 headers do not say whether a later change is announced. If it is not, the parent sends to a radio that
  is off. The safe design keeps the receiver "off when idle" from pairing on and polls faster while the screen is lit.

### D. Light sleep while dimmed or off

This is Espressif's sleepy end device pattern: `esp_zb_sleep_enable(true)`, then `esp_zb_sleep_now()` on every
`ESP_ZB_COMMON_SIGNAL_CAN_SLEEP`, with power management and tickless idle [11].

- **Saving:** the chip drops to about 0.5 mA on average. That is a user's report for a similar device (53 µA asleep)
  [12], not a datasheet value. The datasheet gives 35 µA or 180 µA for light sleep, with or without the peripherals
  powered down [1]. The rest of the board (LCD, LED) then dominates at about 8 mA while dimmed.
- **It does not combine with a receiver that is always on.** In a user's log, with the radio stuck on, a lock named
  `ieee802154` kept the CPU at maximum 99 % of the time [16]. Any such lock blocks light sleep [17]. All of option C's
  Zigbee changes and risks come along.

What would have to change, on top of C:

| Part | Today | Needed |
|---|---|---|
| Build options | none | `CONFIG_PM_ENABLE`, `CONFIG_FREERTOS_USE_TICKLESS_IDLE`, `CONFIG_IEEE802154_SLEEP_ENABLE` and `CONFIG_ESP_PHY_MAC_BB_PD`. **Without the last one the ESP32-C6 stops receiving after its first light sleep, with no error** [16] |
| Zigbee loop | `esp_zb_main_loop_iteration()`, deprecated | `esp_zb_stack_main_loop()`, as in the example, and a handler for the signal |
| LVGL tick | A timer every 5 ms | Stop it with `lvgl_port_stop()` and restart it on wake. At the current 100 Hz tick, ESP-IDF only sleeps when the next 30 ms are free [18], so with this timer running **the chip would never sleep** |
| Button | Polled every 50 ms | GPIO0 as a wake source plus an interrupt. The press lengths (0.6, 5 and 10 s) must still be timed |
| Touch | Falling-edge interrupt on GPIO1 | Low-level wake on GPIO1, as deep sleep does now. Interrupts do not fire during light sleep [17], so the wake-up code must tell LVGL to read the touch. `gpio_wakeup_enable()` also changes the pin's interrupt from edge to level |
| Backlight while dimmed | PWM from an automatic clock | PWM stops in light sleep by default. It needs the RC_FAST clock and `LEDC_SLEEP_MODE_KEEP_ALIVE`, at an unknown extra current [19]. The pin is active low, so a mistake shows as flashes. Turning the screen fully off instead avoids this |
| LED | Redrawn about every 60 ms | Off (option B) |
| USB console | Works | Lost during light sleep. ESP-IDF can block light sleep while USB is connected, which also hides bugs on the bench [16] |

- **What could break:** all of the above, plus "tap a dimmed tile to wake it and switch it", which depends on reading
  the touch before the finger lifts.
- **Light sleep instead of deep sleep** would keep the tiles current and remove "Waking up...". With the screen off it
  would cost about 21 mAh a day against 8.8 for deep sleep. That buys comfort, not battery life.

### E. Lower CPU frequency

- **Saving:** 3 mA with the CPU idle (17 to 14 mA) and 8 mA with it running (27 to 19 mA) [1]. About 4 % of the total.
- **Touches:** `CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ=80`.
- **What could break:** drawing takes longer, so the dimmer and animations may stutter. Some of the saving is lost
  because the CPU runs for longer.
- **Automatic frequency scaling** would probably save nothing now, because the receiver seems to hold the CPU at
  maximum (see D).

## 3. What esp-zigbee-lib 1.6.8 supports

**No option needs 2.x.** C and D still have to be proven on this panel.

| Option | In 1.6.8? |
|---|---|
| A, B, E | Do not involve the library |
| C | Yes: `esp_zb_set_rx_on_when_idle()` and `keep_alive`. Not shown in an Espressif example without light sleep |
| D | Yes: Espressif's `light_sleep` example targets the ESP32-C6 and asks for library `~1.6.0` [11] |
| Changing the poll interval while running | Partly. `esp_zb_set_default_long_poll_interval()` is marked internal. The Poll Control cluster is there since 1.6.6 [20]. `zb_zdo_pim_set_long_poll_interval()` exists one level down, in the ZBOSS header |

- A user built the example with 1.6.8 and zboss-lib 1.6.4 (the versions in `dependencies.lock`) on what they call IDF
  6.1, and measured 54 µA in light sleep [12]. The report covers the ESP32-C6 and H2 and does not say which gave 54
  µA. Another reports the 1.6.8 example staying near 55 mA on a XIAO ESP32-C6. That issue is still open, and Espressif
  could not reproduce it [13].
- Espressif released 1.6.8 against ESP-IDF 5.5.1 [20]. This project uses 6.0, so test before relying on it.
- The crash reported for sleepy devices with a Level Control cluster needs an On/Off cluster on the same endpoint [21].
  All six panel endpoints already have one.
- 2.x keeps the same model under new names, so work on C or D is not wasted by a later move.

## 4. Decision guide

| If you want | Do |
|---|---|
| Most of the gain this week | A and B |
| More, after measuring | C, starting with a 500 ms poll for the whole window |
| The best standby time | The LED supply on the next battery board |
| Tiles that are always current on battery | D instead of deep sleep, accepting about 12 mAh a day more |

## 5. Measurement plan

**Setup.** Use a power profiler that handles peaks above 305 mA and still resolves microamps, in series with the
battery or feeding 3.3 V. A multimeter is enough for M1 to M6. **Unplug USB.** Measure the real board: a dev board has
its own regulator and LEDs. To see the chip alone, use the dev board's current-measurement jumper, if it has one [14].

All of M1 to M8 use the current battery build and existing Zigbee2MQTT settings. Change settings while the panel is awake.
M6 to M8 need touch INT on GPIO1 (see the README, "Battery mode").

| # | State | How to get there | Duration | Expected |
|---|---|---|---|---|
| M1 | Active | `screen_timeout` 0, `backlight` 255, LED breathing | 1 min | 82 mA + backlight |
| M2 | Active, backlight off | As M1, `backlight` 0 | 1 min | 82 mA. **M1 − M2 is the backlight** |
| M3 | As M2, LED off | Hold the button 1 s, then press it briefly | 1 min | M2 − 1.6 mA |
| M4 | Dimmed | `screen_timeout` 30, `sleep_timeout` 0, `dim_level` 10 | 1 min | 82 mA + 4 % of the backlight |
| M5 | Screen off | `deep_sleep` off, `sleep_timeout` 60 | 1 min | 76 mA |
| M6 | Deep sleep | `deep_sleep` on | 10 min | 0.37 mA. Without the LED: 0.08 mA |
| M7 | One whole use | One touch until deep sleep, at 300 s and at 60 s | One cycle each | 6.8 and 1.4 mAh + backlight |
| M8 | Wake-up only | Touch until "Waking up..." disappears | 5 cycles | Unknown |
| M9 | Light sleep, chip only | Espressif's 1.6.x `light_sleep` example, joined, changed only to `ED_KEEP_ALIVE` 3000 | 15 min | About 0.05 mA between polls, 0.5 mA average |
| M10 | Receiver off, chip only | M9 with `esp_zb_set_rx_on_when_idle(false)` and `light_sleep_enable = false` | 15 min | 17-28 mA |

M9 and M10 need 15 minutes because the open report [13] shows the current jumping after 60 s.

What the results decide:

| Option | Confirmed if | Sunk if |
|---|---|---|
| A | M7 at 60 s is under 30 % of M7 at 300 s | M8 costs more than about 0.5 mAh: frequent waking then eats the gain, so choose a longer window |
| B | M2 − M3 is 1 mA or more | It is below 0.5 mA |
| LED supply | M6 is 0.3 mA or more and falls by about 0.29 mA with the LED removed | M6 is already under 0.1 mA |
| C | M10 is 30 mA or less, and tile changes still arrive within 1 s | M10 stays above 45 mA, or messages get lost in an hour of use |
| D | M9 averages 1 mA or less for 15 minutes | M9 jumps to tens of mA, or M10 is already low enough |
| E | A build at 80 MHz draws at least 5 mA less in M2 | Less than that |

If M1 − M2 is more than about 40 mA, a lower default `backlight` saves more than B and E together. Try that before C.

## 6. Sources

Read on 2026-12-26. GitHub issues are user reports, not specifications.

1. [ESP32-C6 datasheet v1.6](https://documentation.espressif.com/esp32-c6_datasheet_en.pdf), tables 5-9, 5-10 and 5-11
2. Sitronix [ST7789V](https://dl.espressif.com/dl/schematics/LCD_ST7789.pdf) and
   [ST7789T3](https://files.waveshare.com/wiki/common/ST7789T3_SPEC_V1.0.pdf), section 7.3, same values in both. At 2.75 V
3. CST816S datasheet [V1.4](https://files.waveshare.com/upload/5/51/CST816S_Datasheet_EN.pdf), section 6, and
   [V1.3](https://www.buydisplay.com/download/ic/DS-CST816S_DS_V1.3.pdf)
4. [SK6812MINIRGBW-XX-P6-A datasheet](https://atta.szlcsc.com/upload/public/pdf/source/20260416/4E6379868680C6DADC4D611D4377006C.pdf), rev. A/1
5. [ME6211 datasheet V20](https://static.chipdip.ru/lib/787/DOC012787341.pdf), page 9
6. [BQ24074 datasheet](https://www.ti.com/lit/ds/symlink/bq24074.pdf), section 8.5, `IBAT(PDWN)`, at 85 °C
7. [TXS0108E datasheet](https://www.ti.com/lit/ds/symlink/txs0108e.pdf), combined supply current, maximum
8. [Schematic of the 1.9" touch LCD module](https://files.waveshare.com/wiki/1.9inch_Touch_LCD/1.9inch_Touch_LCD_Schematic.pdf)
9. [WS2812B V5 datasheet](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/8880/WS2812B.pdf), page 3
10. ESP-IDF 6.0, [`esp_ieee802154_util.h`](https://github.com/espressif/esp-idf/blob/release/v6.0/components/ieee802154/private_include/esp_ieee802154_util.h), `IEEE802154_RF_DISABLE`
11. [Espressif light sleep example, 1.x branch](https://github.com/espressif/esp-zigbee-sdk/tree/release/v1.0/examples/esp_zigbee_sleep/light_sleep). Its plot is for an ESP32-H2: 28 µA between polls, 0.126 mA average over 37.7 s with 7-8 polls
12. [esp-zigbee-sdk issue 769](https://github.com/espressif/esp-zigbee-sdk/issues/769)
13. [esp-zigbee-sdk issue 782](https://github.com/espressif/esp-zigbee-sdk/issues/782)
14. [esp-zigbee-sdk issue 787](https://github.com/espressif/esp-zigbee-sdk/issues/787) and the
    [1.x FAQ, "Zigbee Light-sleep Mode"](https://docs.espressif.com/projects/esp-zigbee-sdk/en/release-v1.0/esp32c6/faq.html)
15. [Silicon Labs, End Devices and Polling](https://docs.silabs.com/zigbee/9.0.2/zigbee-concepts-network/end-devices). Zigbee default. The parent in use may differ
16. [esp-zigbee-sdk issue 956](https://github.com/espressif/esp-zigbee-sdk/issues/956), seen with 1.6.9. Espressif's
    [ESP32-C6 defaults](https://github.com/espressif/esp-zigbee-sdk/blob/release/v1.0/examples/esp_zigbee_sleep/light_sleep/sdkconfig.defaults.esp32c6) set the option
17. [ESP-IDF 6.0, Power Management](https://docs.espressif.com/projects/esp-idf/en/release-v6.0/esp32c6/api-reference/system/power_management.html) and
    [Sleep Modes](https://docs.espressif.com/projects/esp-idf/en/release-v6.0/esp32c6/api-reference/system/sleep_modes.html)
18. ESP-IDF 6.0, [`pm_impl.c`](https://github.com/espressif/esp-idf/blob/release/v6.0/components/esp_pm/pm_impl.c), `vApplicationSleep`: 3 ticks by default, 10 ms each here
19. [ESP-IDF 6.0, LED Control](https://docs.espressif.com/projects/esp-idf/en/release-v6.0/esp32c6/api-reference/peripherals/ledc.html)
20. [ESP Zigbee SDK 1.x release notes](https://github.com/espressif/esp-zigbee-sdk/blob/release/v1.0/RELEASE_NOTES.md)
21. [esp-zigbee-sdk issue 661](https://github.com/espressif/esp-zigbee-sdk/issues/661)
