# Kommando

Open-source smart-home control hardware for Home Assistant, brand "Styr Lab". Two products share this history:

- **Kommando Nano** (this repo): ESP32-C6 Zigbee touch panel, six tiles, 1.9" ST7789 LCD plus CST816S touch, WS2812 LED, one button. Talks to Home Assistant through Zigbee2MQTT.
- **Kommando** (concept stage): handheld remote with the same 1.9" portrait screen, an iPod-style click wheel, a few physical buttons and a two-shell case.

## Where things are

- `firmware/` ESP-IDF 6.0 firmware, LVGL 9.5.0, esp-zigbee-lib 1.6.8. `main/ui/` is the UI module, `simulator/` the PC simulator, `host_test/` pure-C tests.
- `z2m-converter/kommando_nano.js`, `home-assistant-blueprint/kommando_panel.yaml`
- `docs/hardware/README.md` verified board wiring. Read it before any pin question. Do not re-derive it.
- `ki-kad/` board files. **Local only, never commit them or any other PCB design.** The current board is the 3rd revision (2026-03-29).
- `history/` imported Hermes and ChatGPT history. **Local only, never commit it: this repo is public.** Start with `history/PROJECT-CONTEXT.md` for state and decisions, and `history/INDEX.md` to find a conversation. Search it with grep before asking about past decisions.

## Pins (current board, match `firmware/main/config.h`)

LCD: MOSI 7, CLK 6, CS 3, DC 10, RST 11, BL 2 (active low). Touch: SDA 4, SCL 5, INT 20 (1 in the battery build), RST 19. LED 15. Button 0. USB D-/D+ 12/13.

`firmware/repo-context.md` (generated, not in git) and `ki-kad/easyeda.json` (local only) describe an older design and are wrong for this board. Older chats in `history/` repeat it. The net labels on U4 pads 4/5 and 13/14 are crossed; the copper is right.

## Rules the owner has set

- Never push to `main`. This firmware has not been tested on the ESP32-C6 board. Use branches, and ask before committing or pushing.
- Minimal changes; nothing that was not asked for. Check facts in files or datasheets before asking or asserting.
- Tests are pure C, no Python. Tile long press (opens the dimmer) must keep working.
- Save the results of heavy investigations (netlists, renders, decoded tables) in the repo so they are not repeated.
- No ESPHome, no declarative UI layer, no LVGL XML editor.

## Test

`make -C firmware/host_test check` in WSL/Linux: parser, dedupe and screen-timeout logic, plus the real UI module on headless LVGL. CI runs it on every branch push.

## Build

`cd firmware && idf.py build` in an ESP-IDF 6.0 shell (Windows install under `C:\Espressif`). When launching it from WSL, run it in the background: a timed-out call leaves `idf.py.exe` running and the next build collides with it. Every branch push builds in GitHub Actions and publishes a prerelease for that branch.
