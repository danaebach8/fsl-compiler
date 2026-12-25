# Makefile for fslc, the FSL compiler
#   make        builds fslc
#   make test   builds fslc, then runs every test in tests/
#   make clean  removes fslc

fslc: fslc.c
	gcc -Wall -o fslc fslc.c

test: fslc
	./run_tests.sh

clean:
	rm -f fslc
