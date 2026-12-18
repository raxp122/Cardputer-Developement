# Changelog

## Next

First version of TesseraOS for the M5Stack Cardputer (StampS3, 8 MB flash, no PSRAM).

- Partition table for 8 MB: two OS slots (2 MB each), a guest slot for third-party firmwares
  (3.75 MB), settings at the end of the flash
- Display ST7789V2 240x135, backlight, framebuffer graphics with anti-aliased fonts and icons
- Keyboard matrix with debounce, modifiers and auto-repeat; arrows on `; , . /` in menus; G0 = home
- Launcher (carousel), status bar, lists, text input, dialogs, toasts; Italian and English
- Apps: Apps (folders on the microSD), Wi-Fi, Updates, Settings, Info, Keyboard test
- Wi-Fi with scan, typed password, hidden networks, reconnection, NTP time and time zones
- OTA updates from GitHub releases into the other OS slot, with image check and rollback;
  offline update from `/tessera/update.bin`
- Web installer (ESP Web Tools), CI with tests, simulator, build and release
- Grove port app: I2C scan of port A (G2/G1) naming the known M5Stack units
- App engine: Lua 5.4 apps on the microSD (`/tessera/apps/<id>/main.lua`) with an API for the
  screen, keys, files of the app, time, battery and Wi-Fi state (`docs/apps.md`); memory ceiling,
  endless loops stopped, errors shown with the line; `app.awake()` turns the screen on
- App catalogue: Apps › Get apps downloads `apps.txt` from the latest release, installs and updates
  the `.tpk` packages (written by `tools/pack_apps.py` from `apps/` in CI); `fn`+`del` removes an app
- First apps: Snake, 2048, Calculator, Stopwatch with laps and a countdown timer
- Simulator: runs the Lua apps through the real catalogue and engine
- Dice app: D&D (d4 to d100, advantage and disadvantage, natural 20 and 1, `4d6kh3`) and
  Daggerheart (Hope and Fear d12, +d6 / -d6), typed rolls, saved rolls, history, ability
  scores, statistics with a fairness check; the dice drawn as polygons for the small screen;
  its screens are loaded only while open
- App API: `gfx.poly` (anti-aliased filled polygon), `gfx.polyline`, `require` for the files
  of the app
- Home: the apps of the microSD sit in the carousel with the built-in ones (a coloured tile with
  their initial), everything in alphabetical order; the search comes first and opens when a letter
  is typed on the home, matching names without regard to case or accents (the digit shortcuts of
  the home are gone: digits search too)
- Lua apps get the RAM of the Wi-Fi: the radio stops and its driver is unloaded while an app
  runs, and it reconnects when the app closes (`"wifi": true` in `app.json` keeps it on); the
  automatic update check waits for the connection again if an app paused it
- Tests: the Lua modules of the apps run on the PC too (`tests/lua_test.c`, `tests/test_dice.lua`)
