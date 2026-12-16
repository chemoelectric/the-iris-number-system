CC = gcc
CFLAGS = -std=c99 -O3 -Wall -Wextra -Werror -pedantic
LDFLAGS = -lm

all: iris_mvff_benchmark iris_mvff_poly

iris_mvff_benchmark: iris_mvff_benchmark.c
	$(CC) $(CFLAGS) -o iris_mvff_benchmark iris_mvff_benchmark.c $(LDFLAGS)

iris_mvff_poly: iris_mvff_poly.c mvff_integrals.c mvff_scf.c mvff_cluster.c mvff_types.h
	$(CC) $(CFLAGS) -o iris_mvff_poly iris_mvff_poly.c mvff_integrals.c mvff_scf.c mvff_cluster.c $(LDFLAGS)

clean:
	rm -f iris_mvff_benchmark iris_mvff_poly
