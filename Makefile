build:
	gcc `pkg-config --cflags gtk+-3.0` -o scrview scrview.c `pkg-config --libs gtk+-3.0`

run:
	./scrview

rerun: build run
