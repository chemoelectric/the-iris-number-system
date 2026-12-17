# Iris Pure Unified Field Theory + Jaynesian MaxEnt MV-FF Suite

Standalone, zero-dependency C99 implementation of the parameter-free
Iris Direct-Sheath Multivector Field Functional (MV-FF), constructed
strictly from the Unified Field Theory (`D F = J` in 6D CGA on discrete
grid `G_N`, Heaviside's Maxwell equations, Gauss's law, direct-contact
helicity topology) and Jaynesian Maximum Entropy (MaxEnt), with zero
wavefunctions (a faulty theory), zero determinant postulates, and zero
speculative spacetime postulates. Benchmarked head-to-head against
external Restricted Kohn-Sham LDA (Slater exchange + VWN5 correlation on
a 3D Becke spherical quadrature grid) and Restricted Hartree-Fock (RHF).

## Included Programs

1. `iris_mvff_benchmark` (`iris_mvff_benchmark.c`, `mvff_integrals.c`,
   `mvff_scf.c`, `mvff_uft.c`, `mvff_types.h`):
   Canonical 1- to 4-electron diatomic benchmarks:
   - `H2+` dissociation (`6-31G**`, exact zero self-interaction error)
   - `H2` covalent stretch (`6-31G**`, `0.00 kcal/mol` asymptotic error)
   - `He2` counterpoise van der Waals dispersion (`6-31+G**`)
   - `LiH` polar bond breaking and dipole turnaround (`6-31G**`)

2. `iris_mvff_poly` (`iris_mvff_poly.c`, `mvff_integrals.c`,
   `mvff_scf.c`, `mvff_uft.c`, `mvff_cube.c`, `mvff_types.h`):
   General 3D polyatomic, open-shell paramagnetic, nuclear-force,
   Gaussian `.cube` volumetric export, and finite-temperature Jaynesian
   MaxEnt engine for elements H-Ne with contracted `6-31G(d,p)` and
   `6-31+G(d,p)` basis sets, analytical Obara-Saika integrals,
   neutral-atom SAD initial guess with bipartite helicity coloring,
   dual-channel DIIS, exact Jaynesian MaxEnt direct-contact pair
   distribution `P_2^|| = rho_s rho_s - Gamma_s^2`, classical Maxwell
   Casimir-Polder coupled-oscillator fluctuation energy `E_fluct`,
   corresponding-sheath unpaired extractor, 3D Heaviside-Maxwell
   Biot-Savart magnetic dipolar splitting `D_SS`, Barzilai-Borwein
   Cartesian nuclear-force geometry optimization, Gaussian `.cube`
   export (electron charge density, exact electrostatic potential, and
   analytic electric field magnitude), and discrete MaxEnt
   thermodynamics (`Z`, `<E>`, `F`, `S`, `C_V`).

## Build and Run

```bash
make
./iris_mvff_benchmark
./iris_mvff_poly --benchmark
```

### Standard `.xyz` CLI Mode

```bash
./iris_mvff_poly examples/n2.xyz
./iris_mvff_poly examples/o2.xyz --unpaired 2
./iris_mvff_poly examples/ch4.xyz --paired
./iris_mvff_poly examples/h2o_distorted.xyz --paired --forces --maxent 298.15
./iris_mvff_poly examples/h2o_distorted.xyz --opt --show-coord
./iris_mvff_poly --opt examples/h2o_distorted.xyz --opt-out h2o_opt.xyz
./iris_mvff_poly examples/ch4.xyz --paired --cube-dens ch4_dens.cube --cube-esp ch4_esp.cube --cube-efield ch4_ef.cube
```

Options (may appear before or after `<file.xyz>`):
- `--unpaired K`: excess parallel-helicity sheaths `N_+ - N_-` (default `0`)
- `--paired`: enforce identical spatial channels `u^(+) = u^(-)`
- `--diffuse`: use `6-31+G(d,p)` diffuse shells
- `--forces`: compute Cartesian nuclear forces (`Ha/a0`)
- `--opt`: optimize Cartesian geometry under UFT nuclear forces, printing
  step-by-step progress, final coordinates (Angstrom), and bond distances
- `--opt-steps N`: maximum geometry optimization steps (default `20`)
- `--show-coord`: print a complete `.xyz` file block (atom count, comment
  line, and Angstrom coordinates) for the final (or relaxed) geometry
- `--opt-out FILE`: write the optimized geometry to a standard `.xyz` file
- `--maxent T`: compute discrete Jaynesian MaxEnt thermodynamics at `T` (K)
- `--cube-dens FILE`: write 3D electron charge density `rho(r)` (`e/a0^3`)
  in standard Gaussian `.cube` format (Bohr coordinates)
- `--cube-esp FILE`: write 3D molecular electrostatic potential
  `V_ESP(r)` (`Ha/e`) in standard Gaussian `.cube` format
- `--cube-efield FILE`: write 3D analytic electric field magnitude
  `|E(r)| = |-grad V_ESP(r)|` (`Ha/(e a0)`) in Gaussian `.cube` format
- `--cube-step A0`: cube voxel spacing in Bohr (default `0.25`)
- `--cube-pad A0`: cube bounding-box padding in Bohr (default `4.0`)
- `--help`, `-h`: show usage summary

## Verified Benchmark Highlights (Zero Empirical Parameters)

- `H2+` (`6-31G**`): exact zero self-interaction (`E_fluct = 0.000000 Ha`),
  `R = 2.00 a0 -> -60.32 kcal/mol`, `R = 10.00 a0 -> -0.08 kcal/mol`.
- `H2` (`6-31G**`): `R = 1.40 a0 -> -101.13 kcal/mol`, `R = 10.00 a0 ->
  0.00 kcal/mol` (RHF `+155.87`, LDA `+73.30 kcal/mol`).
- `He2` (`6-31+G**`, counterpoise): repulsive static steric wall
  (`+130.79 K` at `4.50 a0`), Casimir-Polder dispersion well `-3.86 K`
  at `6.00 a0`, `-0.36 K` at `10.00 a0` (RHF purely repulsive).
- `LiH` (`6-31G**`): equilibrium dipole `5.937 D` (exp `5.88 D`),
  dissociates cleanly to neutral `Li + H` at `12.00 a0` (`-0.03 kcal/mol`,
  `0.004 D`, vs RHF `+89.36 kcal/mol`).
- `N2` triple-bond stretch (`6-31G*`): `-213.41 kcal/mol` at `2.074 a0`
  (exp `-225 kcal/mol`), `-0.16 kcal/mol` at `7.000 a0` (vs RHF
  `+676.71`, LDA `+569.47 kcal/mol`).
- `H2O` (`6-31G**`):
  - Geometry opt from `(1.90 a0, 96 deg)` -> `R_OH = 1.8149 a0`
    (`0.9604 A`, exp `0.9572 A`), `theta = 103.79 deg` (exp `104.52 deg`).
  - Symmetric double O-H stretch: `-215.84 kcal/mol` at `1.8089 a0`,
    `-0.02 kcal/mol` and `0.006 D` at `6.0000 a0` (RHF `+293.27`,
    LDA `+332.27 kcal/mol`).
  - Discrete Jaynesian MaxEnt bending (11 states, `298.15 K`):
    `Z = 2.14763`, `<dE> = 0.2971 kcal/mol`, `S = 2.5153 cal/(mol K)`,
    `Cv = 1.0008 cal/(mol K)`.
- `O2` (`6-31G*`, `R = 2.282 a0`): parallel `(9+, 7-)` ground state
  lies `+32.84 kcal/mol` below paired `(8+, 8-)`; 3D Heaviside-Maxwell
  Biot-Savart dipolar splitting `D_SS = +1.5614 cm^-1` (measured direct
  dipolar `+1.44 cm^-1`).
- `CH4` (`6-31G**`): `E_UFT = -40.369838 Ha`, atomization `-401.86 kcal/mol`,
  dipole `0.0000 D`.
- `(H2O)2` counterpoise hydrogen bond (`6-31+G**`): `-4.40 kcal/mol`
  minimum near `5.50-6.00 a0` (`-4.35` at `5.50`, `-4.40` at `6.00`),
  `-0.93 kcal/mol` at `10.00 a0`.
