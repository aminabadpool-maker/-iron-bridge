CC ?= gcc
BASE_CFLAGS := -Wall -Wextra -Werror -std=c11 -Iinclude
REL_CFLAGS  := $(BASE_CFLAGS) -O3 -DNDEBUG
O2_CFLAGS   := $(BASE_CFLAGS) -O2 -DNDEBUG
SAN_FLAGS   := -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
SAN_CFLAGS  := $(BASE_CFLAGS) $(SAN_FLAGS)
LDFLAGS     := -lm

BUILD_REL   := build/rel
BUILD_O2    := build/o2
BUILD_SAN   := build/san

SRCS        := $(wildcard src/*.c)
REL_OBJS    := $(patsubst src/%.c,$(BUILD_REL)/%.o,$(SRCS))
O2_OBJS     := $(patsubst src/%.c,$(BUILD_O2)/%.o,$(SRCS))
SAN_OBJS    := $(patsubst src/%.c,$(BUILD_SAN)/%.o,$(SRCS))

.PHONY: all release o2 san test bench clean smoke check stress

all: release

$(BUILD_REL)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(REL_CFLAGS) -c $< -o $@

$(BUILD_O2)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(O2_CFLAGS) -c $< -o $@

$(BUILD_SAN)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(SAN_CFLAGS) -c $< -o $@

release: $(REL_OBJS)

o2: $(O2_OBJS)

san: $(SAN_OBJS)
	$(CC) $(SAN_CFLAGS) tests/test_arena.c $(BUILD_SAN)/ib_arena.o -o $(BUILD_SAN)/test_arena $(LDFLAGS) $(SAN_FLAGS)
	$(CC) $(SAN_CFLAGS) tests/test_vec.c $(BUILD_SAN)/ib_arena.o $(BUILD_SAN)/ib_vec.o -o $(BUILD_SAN)/test_vec $(LDFLAGS) $(SAN_FLAGS)

test: san test-arena-errors check-ndebug
	$(BUILD_SAN)/test_arena
	$(BUILD_SAN)/test_vec

bench: $(REL_OBJS)
	$(CC) $(REL_CFLAGS) bench/bench_vec.c $(BUILD_REL)/ib_arena.o $(BUILD_REL)/ib_vec.o -o $(BUILD_REL)/bench_vec $(LDFLAGS)
	$(BUILD_REL)/bench_vec

clean:
	rm -rf build src/*.o tests/test_arena tests/test_vec bench/bench_vec

.PHONY: test-arena-errors check-ndebug smoke stress

test-arena-errors: $(BUILD_SAN)/ib_arena.o
	@mkdir -p $(BUILD_SAN)
	$(CC) $(SAN_CFLAGS) tests/test_arena_errors.c $(BUILD_SAN)/ib_arena.o -o $(BUILD_SAN)/test_arena_errors $(LDFLAGS) $(SAN_FLAGS)
	$(BUILD_SAN)/test_arena_errors

check-ndebug: $(BUILD_REL)/ib_arena.o
	$(CC) $(REL_CFLAGS) tests/test_arena_errors.c $(BUILD_REL)/ib_arena.o -o $(BUILD_REL)/test_arena_errors $(LDFLAGS)
	$(BUILD_REL)/test_arena_errors

smoke: release
	@bash scripts/smoke_ext.sh

check: test smoke

stress: $(BUILD_SAN)/ib_arena.o $(BUILD_SAN)/ib_vec.o
	$(CC) $(SAN_CFLAGS) tests/test_vec_stress.c $(BUILD_SAN)/ib_arena.o $(BUILD_SAN)/ib_vec.o -o $(BUILD_SAN)/test_vec_stress $(LDFLAGS) -pthread
	$(BUILD_SAN)/test_vec_stress
