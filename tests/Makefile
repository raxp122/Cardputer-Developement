CC ?= cc
CFLAGS += -std=c11 -Wall -Wextra -Werror -O1 -g -I../main -fsanitize=address,undefined
LUA_SRC = $(wildcard ../components/lua/src/*.c)

test: test_core lua_test
	./test_core
	./lua_test test_dice.lua ../apps/dice

test_core: test_core.c ../main/core.c ../main/core.h
	$(CC) $(CFLAGS) test_core.c ../main/core.c -lm -o $@

# the Lua of the firmware (its own warnings are not ours: -w)
lua_test: lua_test.c $(LUA_SRC)
	$(CC) -std=gnu11 -O1 -g -w -I../components/lua/src lua_test.c $(LUA_SRC) -lm -o $@

clean:
	rm -f test_core lua_test

.PHONY: test clean
