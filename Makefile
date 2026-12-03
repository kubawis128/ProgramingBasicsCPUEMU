make:
	mkdir -p out
	gcc main.c cpu.c framebuffer.c -I/usr/include/SDL2 -D_GNU_SOURCE=1 -D_REENTRANT -L/usr/lib -lSDL2 -o out/main
run:
	./main
clean:
	rm out/