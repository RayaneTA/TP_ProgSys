CC      = gcc
CFLAGS  = -Wall -Wextra -std=gnu11
TARGET  = enseash
SRC     = $(wildcard src/*.c)

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $^

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) *.o

.PHONY: all run clean
