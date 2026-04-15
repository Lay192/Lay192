CC=gcc
CFLAGS=-std=c11 -Wall -Wextra -Werror -pedantic
TARGET=prg4abcNXXXXX

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) -o $(TARGET) main.c

clean:
	rm -f $(TARGET)
