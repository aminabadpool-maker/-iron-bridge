CC ?= gcc
CFLAGS := -O3 -Wall -Wextra -Werror -std=c11 -Iinclude
LDFLAGS := -lm
SAN := -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer

SRCS := $(wildcard src/*.c)
OBJS := $(SRCS:.c=.o)

.PHONY: all san test clean

all: CFLAGS += -DNDEBUG
all: $(OBJS)

san: CFLAGS := -Wall -Wextra -Werror -std=c11 -Iinclude $(SAN)
san: $(OBJS)
	$(CC) $(CFLAGS) tests/test_arena.c src/ib_arena.o -o tests/test_arena $(LDFLAGS)
	$(CC) $(CFLAGS) tests/test_vec.c src/ib_arena.o src/ib_vec.o -o tests/test_vec $(LDFLAGS)

test: san
	./tests/test_arena
	./tests/test_vec

clean:
	rm -f src/*.o tests/test_arena tests/test_vec
