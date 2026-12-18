CC = gcc
CFLAGS = -std=c99 -O3 -Wall -Wextra -Werror -pedantic
LDFLAGS = -lm
CORE = mvff_integrals.c mvff_scf.c mvff_uft.c mvff_cube.c

all: iris_mvff_benchmark iris_mvff_poly

iris_mvff_benchmark: iris_mvff_benchmark.c $(CORE) mvff_types.h
	$(CC) $(CFLAGS) -o iris_mvff_benchmark iris_mvff_benchmark.c $(CORE) $(LDFLAGS)

iris_mvff_poly: iris_mvff_poly.c $(CORE) mvff_types.h
	$(CC) $(CFLAGS) -o iris_mvff_poly iris_mvff_poly.c $(CORE) $(LDFLAGS)

clean:
	rm -f iris_mvff_benchmark iris_mvff_poly
