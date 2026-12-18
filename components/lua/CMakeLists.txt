# Lua 5.4.7 (https://www.lua.org, MIT licence: LICENSE) for the apps on the microSD.
# Only the core and the safe libraries: no io, os, package, debug (main/lapp.c opens the rest).
file(GLOB LUA_SRCS "src/*.c")
idf_component_register(SRCS ${LUA_SRCS} INCLUDE_DIRS "src")
target_compile_definitions(${COMPONENT_LIB} PUBLIC LUAI_MAXCCALLS=64)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error -O2)
