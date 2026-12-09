CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2

TARGET = mp3_tag_reader
OBJ = main.o mp3.o

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

main.o: main.c mp3.h
	$(CC) $(CFLAGS) -c main.c

mp3.o: mp3.c mp3.h
	$(CC) $(CFLAGS) -c mp3.c

clean:
	rm -f $(OBJ) $(TARGET)
