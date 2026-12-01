make:
	mkdir -p out
	gcc main.c cpu.c -o out/main
run:
	./main
clean:
	rm out/