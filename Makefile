CC      := gcc
CFLAGS  := -Wall -Wextra -pthread -Icommon -Isrc
LDFLAGS := -pthread
TARGET  := app

SRCS    := $(wildcard common/*.c) $(wildcard src/*.c)
HDRS    := $(wildcard common/*.h) $(wildcard src/*.h)
OBJS    := $(SRCS:.c=.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
