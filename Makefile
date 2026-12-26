CC      := gcc
CFLAGS  := -Wall -Wextra -pthread -Icommon -Isrc
LDFLAGS := -pthread
TARGET      := app
TEST_DL_BIN := tests/test_deadlock

SRCS    := $(wildcard common/*.c) $(wildcard src/*.c)
HDRS    := $(wildcard common/*.h) $(wildcard src/*.h)
OBJS    := $(SRCS:.c=.o)

.PHONY: all clean test-deadlock

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

test-deadlock: tests/test_deadlock.c common/utils.c src/deadlock.c src/metrics.c common/utils.h src/deadlock.h src/metrics.h
	$(CC) $(CFLAGS) tests/test_deadlock.c common/utils.c src/deadlock.c src/metrics.c -o $(TEST_DL_BIN)
	./$(TEST_DL_BIN)

clean:
	rm -f $(OBJS) $(TARGET) $(TEST_DL_BIN)
