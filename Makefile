all: build run

build:
	mkdir -p out
	gcc main.c cpu.c framebuffer.c -I/usr/include/SDL2 -D_GNU_SOURCE=1 -D_REENTRANT -L/usr/lib -lSDL2 -pthread -o out/main
run:
	SDL_VIDEODRIVER=x11 ./out/main
clean:
	rm -r out