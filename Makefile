CFLAGS  ?= -O2 -Wall -Wextra -std=gnu11
CFLAGS  += $(shell pkg-config --cflags glfw3 glew)
LDLIBS  := $(shell pkg-config --libs   glfw3 glew) -lGL -lm

crt_viewer: main.c stb_image.h crt.vert crt.frag
	$(CC) $(CFLAGS) main.c -o $@ $(LDLIBS)

.PHONY: clean
clean:
	rm -f crt_viewer
