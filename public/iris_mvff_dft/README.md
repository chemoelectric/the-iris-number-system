# Iris Direct-Sheath Multivector Field Functional (MV-FF) Benchmark

Standalone, zero-dependency C99 benchmark comparing the parameter-free
Iris Direct-Sheath Multivector Field Functional (MV-FF) against standard
Restricted Kohn-Sham LDA (Slater exchange + VWN5 correlation on a 3D
Becke-partitioned spherical quadrature grid) and Restricted Hartree-Fock
(RHF) across four canonical DFT failure benchmarks:

1. **H2+ dissociation**: pure self-interaction error.
2. **H2 dissociation**: equilibrium dynamic correlation and covalent bond breaking.
3. **He2 van der Waals curve**: non-covalent dispersion and Pauli contact repulsion.
4. **LiH polar bond breaking & permanent dipole**: 4-electron core + polar valence separation and ionic-to-neutral avoided crossing.

## Build and Run

```bash
gcc -std=c99 -O3 -Wall -Wextra -pedantic \
    iris_mvff_benchmark.c -lm -o iris_mvff_benchmark
./iris_mvff_benchmark
```

## Method Summary (Zero Empirical Parameters)

- **Pairwise distinct-sheath electrostatics**: eliminates electronic self-interaction by construction.
- **Unified coupled-sheath antiparallel pairs**: models each shared valence electron pair with longitudinal, transverse (`p_x`, `p_y`), and radial avoidance modes, eliminating both static bond-breaking failure and empirical dispersion double-counting.
- **First-principles Maxwell coupled-multipole dispersion**: computes isolated-sheath dynamic dipole (`L = 1`) and quadrupole (`L = 2`) linear response directly from the basis and couples distinct closed-shell pairs via exact finite-sheath Poisson-convolved kernels using only the sheath RMS width `sigma = sqrt(<r^2>/3)`.

## Current Scope and Scaling Roadmap

This standalone reference implementation validates the three MV-FF pillars
on 1- to 4-electron diatomic benchmarks (`H2+`, `H2`, `He2`, `LiH`).
Extending the formalism to 50- to 1,000-atom systems at Kohn-Sham-like
computational cost requires localized multi-pair geminal equations
(strongly orthogonal / coupled localized pairs) combined with fast
multipole inter-pair Maxwell dispersion and explicit 3D magnetic
current-bivector `(J, B)` coupling for open-shell magnetic molecules.
