# Makefile for shutdown_timer
CC = gcc
CFLAGS = -Os -s -ffunction-sections -fdata-sections -fno-ident -fno-unwind-tables -fno-asynchronous-unwind-tables
LDFLAGS = -mwindows -municode -static-libgcc -static-libstdc++ -Wl,--gc-sections -Wl,--strip-all -Wl,--build-id=none -Wl,--exclude-all-symbols
TARGET = shutdown_timer.exe
SOURCE = shutdown_timer.c
RC = shutdown_timer.rc
OBJ = shutdown_timer.o

all: $(TARGET)

$(TARGET): $(SOURCE) $(OBJ)
	$(CC) $(CFLAGS) $(SOURCE) $(OBJ) -o $(TARGET) $(LDFLAGS)
	del $(OBJ) 2>nul || true

$(OBJ): $(RC)
	windres $(RC) -o $(OBJ)

clean:
	del $(TARGET) $(OBJ) 2>nul || true

.PHONY: all clean

