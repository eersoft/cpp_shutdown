# Makefile for shutdown_timer
CC = gcc
CFLAGS = -Os -s -ffunction-sections -fdata-sections -fno-ident -fno-unwind-tables -fno-asynchronous-unwind-tables
LDFLAGS = -mwindows -municode -static-libgcc -static-libstdc++ -Wl,--gc-sections -Wl,--strip-all -Wl,--build-id=none -Wl,--exclude-all-symbols
TARGET = shutdown_timer.exe
SOURCE = shutdown_timer.c

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CC) $(CFLAGS) $(SOURCE) -o $(TARGET) $(LDFLAGS)

clean:
	del $(TARGET) 2>nul || true

.PHONY: all clean

