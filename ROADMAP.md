# Roadmap

TesseraOS turns the M5Stack Cardputer (first model: StampS3 with ESP32-S3FN8, **8 MB flash, no
PSRAM**) into a small pocket computer: the system lives in the StampS3 flash and updates itself
over Wi-Fi; apps and files live on the microSD. Nothing below is promised; the order can change.

## Phase 0 · Foundation (done in this first version)

- [x] ESP-IDF 5.4.2 project, partition table for 8 MB (two OS slots + a guest slot + settings at the end)
- [x] Display ST7789V2 240x135 (values from M5GFX), backlight, own framebuffer graphics with
      anti-aliased fonts (Latin-1) and icons drawn by a script
- [x] Keyboard: 74HC138 matrix scan, debounce, shift / fn / ctrl / opt / alt, auto-repeat; the
      arrows printed on `; , . /` work in menus without fn; `G0` = home
- [x] Launcher: carousel of apps, status bar (time, Wi-Fi, battery), lists, text input, dialogs, toasts
- [x] Settings in NVS (brightness, screen off, language IT/EN, time zone, automatic update check)
- [x] Wi-Fi: scan, password typed on the keyboard, hidden networks, automatic reconnection, NTP time
- [x] **OTA updates** from the GitHub releases (explicit OS slot, image checked, rollback if the new
      version does not start) and **offline** from `/tessera/update.bin` on the microSD
- [x] Web installer (ESP Web Tools on GitHub Pages) and CI: tests, simulator, build, release
- [x] Simulator: every screen rendered on the PC (`sh tools/sim/run.sh`)

## Phase 1 · On the real hardware

The first flash checks what could not be checked without the board:

- [ ] Display orientation and offsets (MADCTL MV|MX, gap 40/53), colours, backlight curve
- [ ] Keyboard map on every key (Keyboard test app), G0 button
- [ ] Battery reading (G10, half the voltage) against a multimeter; charge curve
- [ ] microSD (SPI 20 MHz), Wi-Fi + TLS download with ~150 KB of free RAM, a full OTA cycle and
      a rollback (a firmware that crashes at start must come back by itself)

Then the system:

- [ ] Power: CPU frequency scaling and automatic light sleep, screen dimmed before going off
- [ ] Several saved Wi-Fi networks (home, phone hotspot, office), the strongest one wins
- [ ] File manager for the microSD (browse, rename, delete, see text files)
- [ ] RGB LED of the StampS3 for states (charging, update), speaker beeps (I2S, NS4168)
- [ ] Wi-Fi set-up and file upload from the phone (hotspot + page, as in AmuletOS)
- [ ] Crash record and log kept across a restart (Info › Last restart), as in AmuletOS

## Phase 2 · App engine and store

Apps are folders on the microSD (`/tessera/apps/<id>/`): `app.json` (name, version,
description, permissions), the code, an icon and their files. The OS stays in flash; an app never
needs a firmware update.

- [x] **Engine: Lua 5.4** inside the OS. Why: with no PSRAM there are ~150 KB of free RAM; Lua fits
      (about 200 KB of flash, tens of KB of RAM per app), starts in milliseconds and needs no
      restart. MicroPython needs much more RAM; native code loaded from the card (ELF) needs
      executable RAM that this chip barely has. Memory ceiling per app, endless loops stopped,
      errors shown with the line.
- [x] API for apps ([docs/apps.md](docs/apps.md)): screen (the same `gfx` of the OS: text, shapes),
      keyboard events, files (only inside the app folder), time, battery, Wi-Fi state, language.
      The simulator runs the Lua apps too.
- [ ] API, next: HTTP(S) (in a task, with a callback), sound (speaker), LED, I2C on the Grove
      port, images (a small format packed by `tools/pack_apps.py`), settings per app
- [x] Store: a catalogue (`apps.txt`) and one package per app (`<id>.tpk`) published by the CI with
      every release; the Cardputer lists it, installs an app into its folder, updates it when the
      version grows; `fn`+`del` removes it
- [ ] Apps from other repositories in the catalogue (a list of sources)
- [x] Apps of the microSD on the home with the built-in ones, alphabetical order, search
- [ ] App icons drawn by the apps (today: a coloured tile with the initial)
- [x] First apps: Snake, 2048, Calculator, Stopwatch with a countdown timer
- [x] Dice (as on AmuletOS, redrawn for the small screen); the API gained `gfx.poly`,
      `gfx.polyline` and `require`, the app loads its screens on demand to stay small in RAM

## Sensors on the Grove port (port A, I2C)

Done: the **Grove port** app scans the bus and names the known units. Next, one app per sensor,
as Lua apps once the API has I2C (or in C where the timing needs it):

- [ ] **Air in the room** with the CO2 unit (SCD40): CO2, temperature, humidity, a 24 h chart,
      a warning to open the window above 1000 ppm, log on the microSD
- [ ] **Laser tape** with ToF4M (VL53L1X, up to 4 m): distance, hold, min/max, area and volume
      from two or three measures
- [ ] **Thermal camera** with Thermal2 / Thermal (MLX90640, 32x24): false colours scaled up,
      hottest and coldest spot, snapshot to the microSD
- [ ] **Barometer** with ENV IV / ENV Pro: pressure trend, altitude, weather tendency
- [ ] **Badge reader** with RFID 2: UID of NFC cards and tags, list saved on the microSD

## Phase 3 · First apps

Ideas, roughly in order of usefulness:

- Notes / text editor on the microSD, clock with alarms (the calculator and the timer exist)
- Network tools (from the PiLauncher testers): Wi-Fi scanner with channels and signal, ping, DNS,
  HTTP/TLS check, scan of the own network
- USB keyboard: the Cardputer as a USB HID device typing saved texts (like the Quick Keys of the
  PiLauncher, BitLocker recovery keys included)
- Bluetooth keyboard / remote control (BLE HID)
- Infrared remote for own devices (IR LED on G44)
- Voice recorder (microphone) and WAV / MP3 player from the microSD
- Small games (more after Snake and 2048: maze, minesweeper, tetromino puzzle of our own)
- Serial terminal on the Grove port (G1/G2) for other boards

## Phase 4 · External firmwares (guest slot)

The partition table already reserves `guest` (ota_2, 3.75 MB) for a whole third-party firmware
(`.bin` on the microSD): TesseraOS writes it there and starts it once. Thanks to the bootloader
rollback, a restart brings TesseraOS back by itself when the guest never confirms itself.

- [ ] Install and start a `.bin` from `/tessera/firmware/`
- [ ] Check which firmwares confirm themselves (and therefore stay): for those, a way back is
      needed (a key held at power on read by a bootloader hook: needs a USB flash)
- [ ] Limits to document: at most 3.75 MB, no SPIFFS/LittleFS partition of their own, the NVS
      is shared

## Decisions to keep in mind

- **Partition table** (`partitions.csv`): it can be changed only by a USB flash, never by an OTA.
  Settings sit at the end of the flash so that neither the USB image nor an update erases them.
- **Name**: TesseraOS is a working name (the project name is part of the OTA check: renaming it
  later needs a transition release).
