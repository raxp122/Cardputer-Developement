# TesseraOS – regole del progetto

Firmware ESP-IDF 5.4.2 per l'M5Stack Cardputer, primo modello: StampS3 con ESP32-S3FN8 (**8 MB di
flash, niente PSRAM**: ~150 KB di RAM libera a Wi-Fi acceso), display ST7789V2 1,14" 240×135 in SPI,
tastiera a matrice 4×14 (74HC138), microSD in SPI, altoparlante I2S (NS4168), microfono PDM, LED IR,
porta Grove, batteria letta su G10. Il sistema sta nella flash, app e file sulla microSD.

## Dove sta cosa

- `main/board.*`: pin, retroilluminazione (LEDC), batteria (ADC su G10, metà tensione), tasto G0,
  informazioni di sistema.
- `main/display.*`: pannello ST7789 con `esp_lcd` (valori da M5GFX: MV|MX, gap 40/53, colori
  invertiti, 40 MHz). Il framebuffer intero (64,8 KB in RAM interna) viene spedito a ogni frame.
- `main/gfx.*`: disegno nel framebuffer (rettangoli arrotondati, cerchi, testo e icone con
  anti-aliasing). Codice C puro, lo usa anche il simulatore. I pixel stanno con i byte scambiati.
- `main/fonts/assets.c`: font (DejaVu Sans, Latin-1) e icone, generati da `tools/gen_assets.py`
  (il file generato sta in git; le icone sono disegnate dallo script, originali).
- `main/kbd.*`: scansione della matrice; `main/core.*`: mappa dei tasti, debounce, ripetizione,
  versioni, batteria, UTF-8 (logica pura, coperta dai test in `tests/`). La logica pura delle app
  Lua sta in un modulo a parte dell'app (es. `apps/dice/dice.lua`) e si prova con `tests/lua_test`
  (`make -C tests` lo esegue: `test_<app>.lua`).
- `main/ui.*`: pila di schermate (`screen_t`), barra di stato, liste, campo di testo, conferme,
  messaggi, toast.
- `main/apps/`: una schermata per file (home, search, sdapps, store_app, wifi, update,
  settings_app, info, keytest, grove_app).
- `main/launcher.*`: l'elenco della home e della ricerca, app integrate (`BUILTIN`) e app della
  microSD insieme, in ordine alfabetico (`name_cmp`, `search_score` in `core.c`); si rilegge quando
  cambiano le app (`app_generation()`), la microSD o la lingua. Le app integrate nuove vanno in
  `BUILTIN` (l'ordine lo fa il nome).
- `main/wifi_mgr.*` (da AmuletOS, senza hotspot), `main/ota.*`: aggiornamenti dalle release di
  GitHub e da `/tessera/update.bin` sulla microSD. `wifi_mgr_pause()` ferma la radio e scarica il
  driver mentre gira un'app Lua (`lapp_start`, tranne con `"wifi": true` in `app.json`), così
  l'app ha anche quella RAM; alla chiusura si ricollega.
- `main/sd.*`: microSD montata in `/sd`, cartella del sistema `/sd/tessera`.
- App sulla microSD, in Lua 5.4 (`components/lua`, sorgenti originali senza io/os/package/debug):
  `main/lapp.*` motore e API (`gfx`, `app`, `fs`, `sys`; documentate in `docs/apps.md`: tenere le
  due cose allineate), `main/appfs.*` cartelle delle app, installazione dei pacchetti, catalogo
  salvato (codice portabile, lo usa il simulatore), `main/store.*` download del catalogo in un task,
  `main/net.*` HTTPS con redirect (anche per l'OTA). Le app stanno in `apps/<id>/` (`app.json` +
  `main.lua`): la CI le impacchetta con `tools/pack_apps.py` (`apps.txt` + `<id>.tpk`, formato in
  `core.h`) e le allega alla release. Le app nuove vanno anche nelle scene del simulatore.
- `main/grove.*`: porta Grove A come bus I2C (G2 = SDA, G1 = SCL, 100 kHz), aperto solo mentre
  un'app lo usa. Gli indirizzi delle unità note stanno in `core.c` (`grove_unit_name`). A batteria
  l'interruttore laterale va su 5VOUT per alimentare l'unità.
- `main/settings.*`, `main/i18n.*`: impostazioni nell'NVS e testi IT/EN.
- `tools/sim/`: simulatore (il vero codice dell'interfaccia con hardware finto, `stubs.c`).
  `sh tools/sim/run.sh` scrive in `tools/sim/out/` una PNG per scena e `contact.png`. Le nuove
  schermate vanno aggiunte alle scene di `sim_main.c`.
- `web/`: installer web (ESP Web Tools) pubblicato su GitHub Pages.
- `.github/workflows/build.yml`: test + simulatore + build a ogni push; su `main` release
  (`tessera.bin`, `tessera-app.bin`, `version.json`, `apps.txt`, `*.tpk`) e installer web.

## Versioni

- Release automatiche `0.1.<numero build>`: la CI scrive `version.txt` (mai in git).
- Build locale senza `version.txt`: `0.1.0-dev`.

## Regole

- Partizioni (`partitions.csv`): `ota_0`/`ota_1` per il sistema, `guest` (ota_2) per un firmware
  esterno, `nvs` in fondo alla flash. Si cambiano solo via USB: mai senza un piano per le
  impostazioni. L'OTA sceglie lo slot da sé (`os_target()` in `ota.c`), mai `guest`: non usare
  `esp_https_ota`, che prenderebbe `guest` come slot successivo a `ota_1`.
- Impostazioni: i campi nuovi di `settings_t` vanno in fondo, `SETTINGS_LEN` sull'ultimo campo,
  meglio con 0 come valore predefinito.
- Niente PSRAM: niente buffer grandi allocati per sempre; i download usano buffer piccoli e
  vengono liberati. Controllare la RAM in Info dopo ogni funzione nuova. Le app Lua hanno circa
  90 KB col Wi-Fi acceso (di più con il Wi-Fi in pausa, il caso normale): il codice caricato
  pesa ~2,5 volte il sorgente, quindi le app grandi caricano le schermate rare con
  `load(fs.read(...))` e le liberano alla chiusura (vedi `apps/dice`). Il simulatore gira a 64 bit
  e misura circa il 30% in più del Cardputer.
- Nuova logica pura: prima in `core.c` con i test, poi interfaccia e hardware.
- Ogni stringa nuova va in `i18n.h`/`i18n.c` in tutte e due le lingue. Il font copre Latin-1:
  accenti sì, emoji e simboli come `›` `…` no (`…` viene disegnato come tre punti). Icone nuove in
  `tools/gen_assets.py`, poi rigenerare `assets.c`.
- L'interfaccia gira in un solo task: gli altri task usano `ui_toast_async()` o uno stato letto
  dal `tick()` della schermata. Le app Lua girano nello stesso task (stack del main task 12 KB):
  le API non devono bloccare (rete e attese lunghe in un task, con lo stato letto dopo).
- Grafica e interfaccia originali (niente asset o UI di altri firmware o marchi).
- Ogni PR aggiunge le sue modifiche in `CHANGELOG.md` (sezione "Next", in inglese). README in inglese.
- Push sul branch di lavoro: automatico, a fine lavoro. Merge su `main` (e quindi release OTA)
  solo quando l'utente lo chiede.

## Build e test

```bash
idf.py set-target esp32s3 && idf.py build
make -C tests && sh tools/sim/run.sh
```

L'hardware (tastiera, orientamento del display, batteria, SD, Wi-Fi, OTA) resta la prova finale.
