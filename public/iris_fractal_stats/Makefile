CC = gcc
CFLAGS = -std=c99 -O3 -Wall -Wextra -Werror -pedantic
LDFLAGS = -lm

TARGET = iris_fractal_stats
SRCS = jb_linalg.c jb_fractal.c iris_fractal_stats.c
OBJS = $(SRCS:.c=.o)

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) $(LDFLAGS)

jb_linalg.o: jb_linalg.c jb_linalg.h
	$(CC) $(CFLAGS) -c jb_linalg.c -o jb_linalg.o

jb_fractal.o: jb_fractal.c jb_fractal.h jb_linalg.h
	$(CC) $(CFLAGS) -c jb_fractal.c -o jb_fractal.o

iris_fractal_stats.o: iris_fractal_stats.c jb_fractal.h jb_linalg.h
	$(CC) $(CFLAGS) -c iris_fractal_stats.c -o iris_fractal_stats.o

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET)
