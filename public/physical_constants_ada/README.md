# Physical Constants in Ada 2022 (A Latter-Day ALGOL 60)

This directory contains standalone, human-readable Ada 2022 packages for computing the fundamental physical constants to a given relative tolerance.

## Design Philosophy

1. A Latter-Day ALGOL 60:
   - The code serves as an international, transparent, human-readable algorithmic specification.
   - It is readily translatable into Scheme/Lisp with exact rationals, C using GMP/MPFR, Python using `decimal`/`fractions`, Julia, or Fortran.

2. Modular Decomposition:
   - Each constant is isolated into its own dedicated package pair (`.ads` specification and `.adb` implementation body).

3. Generic Real Precision (`big_real` Ready):
   - Every package is parameterized over `generic type real_type is digits <>;`.
   - It works with `standard.float`, `standard.long_float`, or arbitrary-precision real types such as `ada.numerics.big_numbers.big_reals.big_real`.
   - Iterative functions accept an explicit `relative_tolerance` parameter.

4. Structural and Geometric Relations:
   - The fine-structure constant `alpha` is evaluated from `alpha_0^(-1) = 4*pi^3 + pi^2 + pi` and field boundary reaction `1/24`.
   - The proton-to-electron mass ratio `m_p / m_e` is evaluated from the 3-toroid V-configuration complete elliptic integral.
   - Field standards (`Z_0`, `mu_0`, `epsilon_0`) are computed in closed form relative to `c`.
   - SI conversion constants (`c`, `e`, `h`, `k_B`) are provided in their exact defined metrological form.

## Package Inventory

| Package File | Constant / Observable | Form / Derivation |
|:---|:---|:---|
| `wave_propagation_speed.ads/.adb` | c | Exact speed of electromagnetic influences (299,792,458 m/s) |
| `circle_constant_pi.ads/.adb` | pi | Brent-Salamin (Gauss-Legendre AGM) algorithm |
| `fine_structure_constant.ads/.adb` | alpha & 1/alpha | Conformal phase action `4*pi^3 + pi^2 + pi` with field boundary reaction `1/24` |
| `proton_electron_mass_ratio.ads/.adb` | m_p / m_e | 3-toroid V-configuration elliptic integral `6*pi^5 * (1 + alpha^2 / (2*sqrt(2)))` (~ 1836.15268) |
| `elementary_charge.ads/.adb` | e | Exact SI elementary charge (`1.602176634e-19 C`) |
| `planck_constant.ads/.adb` | h & hbar | Exact SI Planck constant (`6.62607015e-34 J*s`) |
| `electron_mass.ads/.adb` | m_e | Metrological mass from Rydberg constant `2 * R_inf * h / (alpha^2 * c)` |
| `electron_charge_to_mass_ratio.ads/.adb` | e / m_e | Specific charge `e / m_e` |
| `proton_mass.ads/.adb` | m_p | Mass from `(m_p / m_e) * m_e` |
| `gravitational_constant.ads/.adb` | G & m_Planck | Empirical torsion-balance caliper `G = 6.67430e-11 m^3/(kg*s^2)` (+/- 22 ppm); derives `m_Planck = sqrt(hbar*c/G)` (+/- 11 ppm) |
| `boltzmann_constant.ads/.adb` | k_B | Exact SI energy-to-temperature conversion factor (`1.380649e-23 J/K`) |
| `molar_gas_constant.ads/.adb` | R | Exact molar gas constant `N_A * k_B` |
| `intrinsic_impedance.ads/.adb` | Z_0 | Intrinsic wave impedance of the electromagnetic field `2 * alpha * R_K` |
| `intrinsic_permeability.ads/.adb` | mu_0 | Intrinsic magnetic permeability `Z_0 / c` |
| `intrinsic_permittivity.ads/.adb` | epsilon_0 | Intrinsic electric permittivity `1 / (Z_0 * c)` |
| `interplanetary_units.ads/.adb` | IP Units | Interplanetary System of Units (IP-Nat & IP-Prac) conversions |
| `demo_constants.adb` | Driver | Comprehensive demonstration of package instantiations |

## Metrological Reality: SI Calipers vs. Geometric Invariants

There is a fundamental epistemological distinction between:
1. Geometric Invariants:
   - The fine-structure constant `alpha` and the mass ratio `m_p / m_e` are dimensionless ratios.
2. Conventional SI Units and Caliper Bounds:
   - In conventional metrology, base units are calibrated against terrestrial standards.
   - Newton's constant `G` has units of `m^3 / (kg * s^2)`. In the wave-refraction formulation, `nabla^2 ln n(r) = -(4*pi*G / c^4) * rho_E(r) = -(kappa / 2) * rho_E(r)`, where `kappa = 8*pi*G / c^4`.
   - Because `G` is measured empirically in SI units to a relative standard uncertainty of about 22 ppm (`6.67430(15)e-11`), `gravitational_constant.ads/.adb` takes the empirical caliper measurement of `G` as primary input and derives the Planck mass `m_Planck = sqrt(hbar * c / G)` (inheriting half the relative uncertainty, ~ 11 ppm) without circularity.
