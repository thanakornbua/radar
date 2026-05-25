CC     = gcc
CFLAGS = -O2 -Wall -Wextra
LIBS   = -lSDL2 -lm

# macOS (Homebrew): uncomment below
# CFLAGS += -I/opt/homebrew/include
# LIBS   += -L/opt/homebrew/lib

# Windows (MSYS2/MinGW): adjust SDL2 paths as needed

radar: radar.c
	$(CC) $(CFLAGS) -o radar radar.c $(LIBS)

clean:
	rm -f radar radar.exe
