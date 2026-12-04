CC = gcc
CFLAGS = -lncurses -I./include/
SOURCES = ./src/*.c

all: a run

a:
	$(CC) $(SOURCES) $(CFLAGS) -o rogue

run:
	./rogue

clean:
	rm rogue
