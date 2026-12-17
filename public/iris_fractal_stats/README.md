# Jaynes-Bretthorst Fractal Statistics Verification Engine (C99)

Standalone C99 verification program for discrete multiscale Bayesian
statistics and deterministic self-similar experimental design on finite
grids `G_N`.

## Build and Run

```sh
make
./iris_fractal_stats
make clean
```

Compiled with `-std=c99 -O3 -Wall -Wextra -Werror -pedantic -lm`.

## Experiments Verified

1. _Thue-Morse Orthogonality and Bretthorst Precision (`N = 64`)_:
   Verifies exact polynomial-drift orthogonality up to degree `k - 1 = 5`
   and compares exact generalized Bretthorst precision `s_xx(H = 0.85)`
   across blocked, randomized, alternating, and Thue-Morse designs.
2. _Multiscale Bayesian Replacement for Nested ANOVA (`N = 128`)_:
   Computes exact marginalized evidences across Haar scale subspaces for
   white noise, unbroken fractal scaling, and localized scale-break
   models. Verifies 100/100 scale-break pinpointing, ~0.797 mean `H`
   recovery for true `H = 0.80`, and 0/100 negative variance components
   (versus 100/100 negative classical nested-ANOVA variance estimates).
3. _H-Marginalized Treatment Inference (`N = 64`)_:
   Compares naive white-noise Student-t inference against exact
   `H`-marginalized generalized Bretthorst inference under persistent
   fractal noise (`H = 0.85`): null 95% credible-interval coverage rises
   from 55.5% (20.5% false detections) to 93.0% (0.0% false detections),
   and deterministic designs outperform randomized ordering.
4. _Sampling Schedules on `G_256` (`N = 24`)_:
   Compares uniform stride, contiguous block, and geometric/Cantor
   schedules on both pure `H` estimation and exact `fGn` vs. `AR(1)`
   Bayes-factor model discrimination.
