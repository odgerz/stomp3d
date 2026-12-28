CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L
LDFLAGS = -lSDL2 -lGL -lm

SRCS = src/missions.c src/city.c src/main.c src/sim.c src/render.c src/hud.c src/input.c src/net.c src/audio.c
OBJS = $(SRCS:.c=.o)
TARGET = stomp3d

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

src/%.o: src/%.c src/stomp3d.h
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TARGET)
	./$(TARGET) --self-test

clean:
	rm -f $(OBJS) $(TARGET)
