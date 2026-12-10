CC      = gcc
CFLAGS  = -Wall -Wextra -std=gnu11
TARGET  = enseash

# Question to build (change it, or run: make Q=1)
Q       = 2
SRC     = src/enseash_q$(Q).c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $^

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) *.o

.PHONY: all run clean
