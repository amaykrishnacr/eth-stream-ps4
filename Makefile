CC = gcc
CFLAGS = -std=c17 -Wall -Wextra -Iinclude -O2
SDL_FLAGS = $(shell sdl2-config --cflags --libs)

.PHONY: all clean

all: mock_sender pipe_sender receiver

mock_sender: src/mock_sender/mock_sender.c src/core/sender_core.c include/protocol.h include/frame_source.h include/sender_core.h
	$(CC) $(CFLAGS) src/mock_sender/mock_sender.c src/core/sender_core.c -o mock_sender

pipe_sender: src/pipe_sender/pipe_sender.c src/core/sender_core.c include/protocol.h include/frame_source.h include/sender_core.h
	$(CC) $(CFLAGS) src/pipe_sender/pipe_sender.c src/core/sender_core.c -o pipe_sender

receiver: src/receiver/receiver.c include/protocol.h
	$(CC) $(CFLAGS) src/receiver/receiver.c -o receiver $(SDL_FLAGS)

clean:
	rm -f mock_sender pipe_sender receiver