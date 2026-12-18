# Writing apps for TesseraOS

Apps are small [Lua 5.4](https://www.lua.org/manual/5.4/) programs that live on the microSD. The
system stays in the flash of the Cardputer: an app never needs a firmware update, and a new app
is a folder copied to the card.

## An app is a folder

```
/tessera/apps/<id>/
    app.json      name, version, description
    main.lua      the code
    ...           any other file of the app, and the files it saves
```

`<id>` is 1-24 characters among `a-z 0-9 _ -`. File names are 1-40 characters among
`A-Z a-z 0-9 . _ -` and do not start with a dot; there are no subfolders.

```json
{
  "name": "Snake",
  "name_it": "Serpente",
  "version": "1.0",
  "description": "Eat, grow, do not bite your tail",
  "description_it": "Mangia, cresci, non morderti la coda"
}
```

`name` and `version` are needed; the `_it` fields are shown when the Cardputer is in Italian.
While an app runs the Wi-Fi is paused and its driver unloaded, so the app gets that RAM too; it
reconnects when the app closes. An app that needs the network adds `"wifi": true`.
An installed app shows up on the home with the built-in apps, in alphabetical order by its name,
as a coloured tile with its initial, and the search finds it; **Apps** lists them too.

### Publishing in the catalogue

Every app in the `apps/` folder of this repository goes into the catalogue: at each release the
CI runs `tools/pack_apps.py`, which writes `apps.txt` (the list) and one `<id>.tpk` per app, and
attaches them to the release. On the Cardputer, **Apps › Get apps** downloads the list and
installs or updates an app (only its files are replaced: what the app saved stays).

To try an app without a release, copy its folder to `/tessera/apps/` on the microSD, or add a
scene to the simulator (`tools/sim/sim_main.c`): `sh tools/sim/run.sh` packs `apps/`, installs
the packages on a fake microSD and runs them with the same Lua engine as the Cardputer.

## The life of an app

`main.lua` runs once from the top, then TesseraOS calls these functions when the app defines
them (all of them are optional):

| function | when |
|---|---|
| `init()` | once, after the script ran |
| `draw()` | the app area must be painted: after every `key()` and `update()` |
| `key(k, nav)` | a key was pressed (also repeated while held) |
| `update(dt)` | `app.fps(n)` times a second (10 by default); `dt` = milliseconds since the last call |
| `quit()` | the app is closing: save what must be kept |

`key(k, nav)` returns `true` when it used the key. An unused **back** key (`` ` `` or `del`)
closes the app; **G0** always goes back to the home (and `quit()` runs).

- `k`: the character for printable keys (`"a"`, `"A"`, `"7"`, `"/"`, `" "`), or `"enter"`,
  `"backspace"`, `"delete"` (fn+del), `"tab"`, `"esc"` (fn+`), `"up"` `"down"` `"left"`
  `"right"` (fn + `; . , /`), `"f1"` .. `"f12"` (fn + `1` .. `=`).
- `nav`: what the key means in a menu, or `nil`: `"up"` `"down"` `"left"` `"right"` (the arrows
  printed on `; . , /`, with or without fn), `"ok"` (enter, space), `"back"` (`` ` ``, del, fn+`).

A game reads `nav` (the arrows work without fn); a text app reads `k`.

The app draws in the area under the status bar: **240 x 116 pixels**, `(0, 0)` at the top left.
The status bar (title, time, Wi-Fi, battery) stays.

## API

### gfx: drawing

Colours are RGB565 numbers. `gfx.rgb(r, g, b)` makes one; the theme colours are `gfx.BG`,
`gfx.PANEL`, `gfx.LINE`, `gfx.TEXT`, `gfx.DIM`, `gfx.ACC` (orange), `gfx.ACC2` (teal), `gfx.OK`,
`gfx.WARN`, `gfx.ERR`. When a colour is left out, `gfx.TEXT` is used.

| call | |
|---|---|
| `gfx.W`, `gfx.H` | size of the app area (240, 116) |
| `gfx.clear([c])` | fills the area (`gfx.BG` by default) |
| `gfx.rect(x, y, w, h, c)` / `gfx.frame(...)` | filled rectangle / 1 px outline |
| `gfx.rrect(x, y, w, h, r, c)` / `gfx.rframe(...)` | rounded, smooth corners |
| `gfx.circle(x, y, r, c)` | filled circle |
| `gfx.line(x0, y0, x1, y1, c)` | |
| `gfx.poly(points, c)` | filled polygon with smooth edges; `points` is `{x1, y1, x2, y2, ...}` (3-32 corners, fractions allowed) |
| `gfx.polyline(points, c, closed)` | the same points joined by lines; `closed` joins the last one to the first |
| `gfx.pixel(x, y, c)` | |
| `gfx.text(x, y, s, c, font, align)` | `y` is the top of the line; `font` `"s"` `"m"` `"b"` `"l"` `"xl"` (10, 12, 12 bold, 17 bold, 30 px); `align` `"left"` `"center"` `"right"` (from `x`); returns the x after the text |
| `gfx.textw(s, font)` | width in pixels |
| `gfx.fonth(font)` | line height |
| `gfx.box(x, y, w, s, c, font, max_lines)` | text wrapped on spaces; returns the lines |
| `gfx.mix(a, b, alpha)` | colour between `a` (alpha 0) and `b` (255) |

The fonts cover Latin-1: accents yes, emoji and symbols such as `→` no.

### app

| call | |
|---|---|
| `app.id`, `app.name`, `app.version` | from `app.json` (the name in the language of the Cardputer) |
| `app.fps(n)` | how often `update()` runs: 1-30 times a second |
| `app.title(s)` | text of the status bar (the name of the app by default) |
| `app.toast(s)` | a short message at the bottom |
| `app.awake(on)` | `true` turns the screen on and keeps it on (a timer that rings); `false` gives it back to the sleep timer |
| `app.exit()` | closes the app after the current function |

### fs: files of the app

Only inside the folder of the app, at most 64 KB per file.

| call | |
|---|---|
| `fs.read(name)` | the content, or `nil, error` |
| `fs.write(name, s)` / `fs.append(name, s)` | `true`, or `nil, error` |
| `fs.exists(name)` | |
| `fs.remove(name)` | `main.lua` and `app.json` cannot be removed |
| `fs.list()` | the file names |

### sys

| call | |
|---|---|
| `sys.millis()` | milliseconds since the start |
| `sys.time()` | `{year, month, day, hour, min, sec, wday, valid}` (`wday` 1 = Sunday; `valid` once the clock was set over Wi-Fi) |
| `sys.battery()` | 0-100, or `nil` |
| `sys.wifi()` | connected? (always false unless `app.json` has `"wifi": true`) |
| `sys.lang()` | `"it"` or `"en"` |
| `sys.version()` | version of TesseraOS |
| `sys.mem()` | bytes used by the app, and its ceiling |

`print()` writes to the serial log (USB). The Lua libraries are `string`, `table`, `math`,
`utf8`, `coroutine` and the base functions; `io`, `os`, `package`, `debug`, `dofile` and
`loadfile` are not there (use `fs` and `sys`), and `load` takes text only.

`require("name")` runs `name.lua` of the app folder once and returns what it returns (the
same value at every later call), as in standard Lua: use it for code that is always needed.

## Limits

- **Memory**: no PSRAM on this Cardputer. An app gets what the system does not need (about
  90 KB with the Wi-Fi kept on, more with it paused as it is by default, up to 192 KB); past
  that, Lua reports "out of memory" and the app stops.
  Code costs more than its text: loaded, a Lua file takes about 2.5 times its size (a 16 KB
  `main.lua` takes about 37 KB on the PC, a bit less on the Cardputer). A big app keeps in
  `main.lua` only what it always needs and loads the other screens when they open, so they are
  freed when they close (the Dice app does this):

  ```lua
  local screen = load(fs.read("stats.lua"), "@stats.lua")(shared)   -- stats.lua ends with `return {...}`
  ...
  screen = nil; collectgarbage()                                      -- closed
  ```

  `sys.mem()` says how much the app uses. The simulator runs on a 64-bit PC, where Lua
  takes about 30% more than on the Cardputer.
- **Time**: a call that takes more than 3 seconds is stopped (an endless loop).
- An error stops the app with a message that says the line (`main.lua:12: ...`).

## Example

```lua
-- counts the presses of ok, keeps the record
local n, best = 0, tonumber(fs.read("best.txt") or "") or 0

function key(k, nav)
  if nav == "ok" then
    n = n + 1
    if n > best then best = n end
    return true
  end
  return false            -- back closes the app
end

function quit()
  fs.write("best.txt", tostring(best))
end

function draw()
  gfx.clear()
  gfx.text(gfx.W // 2, 30, tostring(n), gfx.ACC, "xl", "center")
  gfx.text(gfx.W // 2, 80, "best " .. best, gfx.DIM, "s", "center")
end
```

The apps in [`apps/`](../apps) (Snake, 2048, Calculator, Stopwatch) are complete examples.
