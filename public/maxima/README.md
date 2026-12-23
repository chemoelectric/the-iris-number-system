# Maxima Package for the Iris Number System and the Master Field Equation

This directory contains the native Maxima package `iris.mac` and verification scripts for performing symbolic and constructive calculations within the Iris Number System and the Master Field Equation.

---

## 1. Mathematical Formulation

### Canonical 6D CGA Generators & Metric
The canonical generator set is:
\[
\{ e_1, e_2, e_3, e_4, e_\odot, e_\infty \}
\]
with metric relations:
\[
e_1^2 = e_2^2 = e_3^2 = 1, \qquad e_4^2 = 0, \qquad e_\odot^2 = 0, \qquad e_\infty^2 = 0, \qquad e_\odot \cdot e_\infty = -1
\]

### Master Field Equation
\[
\mathcal{D}\mathcal{F}_{\text{total}} = \mathcal{J}_{\text{total}}
\]
where:
\[
\mathcal{D} = \nabla + e_4 \frac{1}{c} D_t, \qquad D_t = \frac{\partial}{\partial t} - \mathbf{u} \cdot \nabla
\]
\[
\mathcal{F}_{\text{total}} = \mathbf{E} e_4 + c \mathbf{B} (e_1 \wedge e_2 \wedge e_3)
\]
\[
\mathcal{J}_{\text{total}} = \rho_0 \mathbf{U}, \qquad \mathbf{U} = \mathbf{u} + c e_4
\]

---

## 2. Features in `iris.mac`

- Strict Symbolic Rational Mode: Configures `keepfloat: false`, `ratmx: true`, and `algebraic: true` with exact symbolic `%pi`.
- Canonical 6D CGA Algebra:
  - Non-commutative symbolic rules with $e_4^2 = 0$ (null causal time generator), $e_\odot^2 = 0$, $e_\infty^2 = 0$, and $e_\odot \cdot e_\infty = -1$.
  - Anti-commutation rules $e_a e_b = -e_b e_a$ for distinct orthogonal generators.
- Field & Current Constructors:
  - `make_electric_field(Ex, Ey, Ez)`: Creates $\mathbf{E} e_4$.
  - `make_magnetic_field(Bx, By, Bz, c)`: Creates $c \mathbf{B} (e_1 \wedge e_2 \wedge e_3)$.
  - `make_F_total(...)`: Creates $\mathcal{F}_{\text{total}} = \mathbf{E}e_4 + c\mathbf{B}(e_1 \wedge e_2 \wedge e_3)$.
  - `make_velocity_4vector(ux, uy, uz, c)`: Creates $\mathbf{U} = \mathbf{u} + ce_4$.
  - `make_J_total(rho_0, ux, uy, uz, c)`: Creates $\mathcal{J}_{\text{total}} = \rho_0 \mathbf{U}$.
- Electrodynamics & Momentum Flux:
  - `poynting_vector(Ex, Ey, Ez, Bx, By, Bz, mu0)`: Calculates $\mathbf{S} = \frac{1}{\mu_0}(\mathbf{E} \times \mathbf{B})$.
  - `radiation_pressure(S, c)`: Calculates wave radiation pressure $P_\text{rad} = \frac{S}{c}$.
- Discrete Measurement-Grid Calculus:
  - `iris_downarrow(expr)` and `iris_downarrow(expr, step)`: Main Scale Projection mapping that eliminates $O(\text{eps})$ and $O(1/\omega)$ m-res residual terms algebraically.
  - `iris_grid_val(k, omega)`: Rational coordinate $k/\omega$ on a measurement grid of resolution $\omega$.
  - `msra_diff(f, x, omega)`: Exact finite-difference quotient $\omega \cdot [f(x + 1/\omega) - f(x)]$.
- Fundamental Physical Constant Derivations:
  - `alpha_reciprocal()` and `alpha_coupling()`: Closed-form fine-structure constant expression.
  - `proton_electron_mass_ratio_exact()` and `proton_electron_mass_ratio_trunc()`: 3-toroid V-configuration complete elliptic integral (parameter $m = k^2 = \sqrt{2}\alpha^2$) and truncated series ($\approx 1836.15268$).
  - `gravitational_susceptibility(G, c)`: Field wave-refraction susceptibility coefficient $\kappa = 8\pi G / c^4$.
  - `gravitational_proton_coupling(G, mp, hbar, c)`: Dimensionless proton gravitational coupling $\alpha_G = (G m_p^2) / (\hbar c)$.
  - `electron_specific_charge(q, m)`: Scale-invariant charge-to-mass coupling ratio.

---

## 3. Usage Instructions

### Loading in an Interactive Maxima Session

Start `maxima` and load the package:

```maxima
(%i1) load("public/maxima/iris.mac")$
```

### Running the Demonstration Script

Execute the demo in batch mode from the terminal:

```bash
maxima -b public/maxima/demo_constants.mac
```

---

## 4. Example Maxima Commands

```maxima
/* Null property of e4 (null causal time generator) */
ratsimp(e4 . e4);
/* Returns: 0 */

/* Null boundary pair properties */
ratsimp(e_odot . e_odot);
/* Returns: 0 */
ratsimp(e_inf . e_inf);
/* Returns: 0 */
cl_dot(e_odot, e_inf);
/* Returns: -1 */

/* Construct unified field */
make_F_total(Ex, Ey, Ez, Bx, By, Bz, c);

/* Discrete difference quotient and Main Scale Projection of x^3 */
dq: msra_diff(x^3, x, omega);
/* Returns: (3*omega^2*x^2 + 3*omega*x + 1)/omega^2 */
iris_downarrow(dq);
/* Returns: 3*x^2 */

/* Evaluate proton-to-electron mass ratio using exact %pi */
float(proton_electron_mass_ratio_exact());
/* Returns: ~1836.15268 */
```
