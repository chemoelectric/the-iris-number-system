# Iris Direct-Sheath Multivector Field Functional (MV-FF) Suite

Standalone, zero-dependency C99 implementation of the parameter-free
Iris Direct-Sheath Multivector Field Functional (MV-FF), benchmarked
head-to-head against standard Restricted Kohn-Sham LDA (Slater exchange
+ VWN5 correlation on a 3D Becke-partitioned spherical quadrature grid)
and Restricted Hartree-Fock (RHF).

## Included Programs

1. `iris_mvff_benchmark` (`iris_mvff_benchmark.c`):
   Canonical 1- to 4-electron diatomic failure benchmarks:
   - `H2+` dissociation (self-interaction error)
   - `H2` dissociation (equilibrium correlation and covalent breaking)
   - `He2` van der Waals curve (first-principles Maxwell dispersion)
   - `LiH` polar bond breaking and permanent dipole turnaround

2. `iris_mvff_poly` (`iris_mvff_poly.c`, `mvff_integrals.c`,
   `mvff_scf.c`, `mvff_cluster.c`, `mvff_types.h`):
   General 3D polyatomic and open-shell Direct-Sheath MV-FF engine for
   elements H-Ne with contracted `6-31G(d,p)` and `6-31+G(d,p)` basis
   sets, Schwarz-screened Obara-Saika integrals, Pulay-DIIS RHF and
   Becke-grid RKS-LDA, Foster-Boys localization with minimal-valence
   virtual projection, exact active-cluster CI/MCSCF, exact
   orbital-rotation-invariant 2-RDM external dynamic fluctuation
   correlation, analytical 3D magnetic current-bivector `(J, B)`
   spin-spin zero-field splitting, Cartesian nuclear forces, and
   geometry optimization.

## Build and Run

```bash
make
./iris_mvff_benchmark
./iris_mvff_poly --benchmark
```

### Standard `.xyz` CLI Mode

```bash
./iris_mvff_poly examples/n2.xyz --active 6,6
./iris_mvff_poly examples/o2.xyz --mult 3 --active 8,6
./iris_mvff_poly examples/ch4.xyz
./iris_mvff_poly examples/h2o_distorted.xyz --active 4,4 --forces
./iris_mvff_poly examples/h2o_distorted.xyz --active 4,4 --opt
```

Options:
- `--diffuse`: use `6-31+G(d,p)` diffuse shells
- `--charge Q`: net molecular charge (default `0`)
- `--mult M`: spin multiplicity `2S+1` (default `1`)
- `--active E,O`: active cluster electron and orbital count
- `--forces`: compute Cartesian nuclear forces (`Ha/a0`)
- `--opt`: optimize Cartesian geometry under MV-FF forces

## Verified Polyatomic and Open-Shell Benchmark Highlights

- `N2` triple-bond breaking (`6-31G*`, `6e/6o`):
  At `R = 2.074 a0`, `E_MVFF = -109.168140 Ha` (`dE = -196.57 kcal/mol`).
  At `R = 7.000 a0`, RHF and RKS-LDA fail by `+553` and `+394 kcal/mol`,
  while MV-FF dissociates to `2 * N(^4S)` with `-0.02 kcal/mol` error.
- `H2O` bent geometry, dipole, double O-H breaking, and optimization:
  - Angle scan (`6-31+G**`, `4e/4o`): minimum at `104.5 deg`
    (`-76.193916 Ha`, dipole `2.261 D`).
  - Double O-H stretch (`6-31G**`, `4e/4o`): dissociates to
    `O(^3P) + 2 H(^2S)` at `6.00 a0` within `-0.04 kcal/mol` (RHF and
    RKS-LDA fail by `+272` and `+311 kcal/mol`).
  - Geometry optimization from distorted guess (`R_OH = 2.1500 a0`,
    `theta = 122.00 deg`) converges in 5 steps to `R_OH = 1.8032 a0`
    (`0.9542 A`, exp `0.9572 A`) and `theta = 104.63 deg` (exp
    `104.52 deg`).
- `O2` open-shell triplet/singlet & 3D magnetic `(J, B)` coupling
  (`6-31G*`, `8e/6o`):
  - Triplet `^3Sigma_g^-`: `-149.850553 Ha` (`<S^2> = 2.0000`).
  - Singlet `^1Delta_g`: `-149.820213 Ha` (`<S^2> = 0.0000`).
  - Gap: `+19.04 kcal/mol` (exp `22.5 kcal/mol`).
  - Exact analytical Biot-Savart current-bivector `(J, B)` spin-spin
    zero-field splitting: `D_SS = +1.313 cm^-1` (CBS ref `+1.44 cm^-1`).
- `(H2O)2` counterpoise-corrected hydrogen bond (`6-31+G**`, BSSE-free):
  At `R_OO = 5.50 a0`, RKS-LDA severely overbinds (`-8.38 kcal/mol`,
  peaking at `-8.48` at `5.00 a0`), RHF underbinds (`-4.17 kcal/mol`,
  shifting the minimum outward to `6.00 a0`), and Iris MV-FF places the
  minimum at `5.50 a0` with `-4.56 kcal/mol` (CBS ref `-5.02 kcal/mol`).
