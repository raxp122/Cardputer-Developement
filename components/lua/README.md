# Lua 5.4.7

The engine of the TesseraOS apps (`main/lapp.c`). Unchanged sources of Lua 5.4.7 from
https://github.com/lua/lua (tag `v5.4.7`), without the stand-alone interpreter, the tests and the
libraries an app must not have (`io`, `os`, `package`, `debug`: files, time and the rest come from
the TesseraOS API instead, see `docs/apps.md`).

Lua is free software by Lua.org, PUC-Rio, released under the MIT licence (`LICENSE`).
