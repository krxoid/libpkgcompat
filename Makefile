
CC = gcc
AR = ar

CFLAGS = -O2 -fPIC -Wall -Wextra
CPPFLAGS = -Iinclude -Isrc

SRC = src/pkgcompat.c src/backends.c
OBJ = $(SRC:.c=.o)

SHARED = libpkgcompat.so
STATIC = libpkgcompat.a

all: $(SHARED) $(STATIC)

$(SHARED): $(OBJ)
	$(CC) -shared -o $@ $(OBJ)

$(STATIC): $(OBJ)
	$(AR) rcs $@ $(OBJ)

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(SHARED) $(STATIC)

.PHONY: all clean
