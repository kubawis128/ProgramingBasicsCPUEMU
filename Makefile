make:
	mkdir out
	gcc *.c -o out/main
run:
	./main
clean:
	rm out/