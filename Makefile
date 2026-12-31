# Makefile for popstar
#
# Bill Kendrick
# bill@newbreedsoftware.com
# http://www.newbreedsoftware.com/
#
# June 27, 2006 - June 28, 2006

PREFIX=./
CFLAGS=-Wall -O2 `sdl-config --cflags` -DDATA_PREFIX=\"$(PREFIX)data/\"
LIBS=`sdl-config --libs` -lSDL_image -lSDL_mixer -lm

all:	popstar


clean:
	-rm popstar
	-rm *.o

popstar:	popstar.o
	$(CC) $(CFLAGS) popstar.o -o popstar $(LIBS)

popstar.o:	popstar.c
	$(CC) $(CFLAGS) popstar.c -c -o popstar.o

