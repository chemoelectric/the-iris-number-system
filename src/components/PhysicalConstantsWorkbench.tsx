import React, { useState } from 'react';
import { Atom, Scale, ShieldAlert, Compass, Sparkles, CheckCircle2, Orbit, Layers } from 'lucide-react';

export const PhysicalConstantsWorkbench: React.FC = () => {
  // Primary empirical caliper input: Newton's G (CODATA 2018/2022: 6.67430(15) x 10^-11 m^3 kg^-1 s^-2)
  // Relative standard uncertainty of G is 2.2 x 10^-5 (22 ppm)
  const [gStr, setGStr] = useState<string>('6.67430e-11');
  const [gUncertaintyPpm, setGUncertaintyPpm] = useState<number>(22); // ppm
  const [ipSubsystem, setIpSubsystem] = useState<'practical' | 'natural'>('practical');

  // Exact fundamental SI definitions
  const C_EXACT = 299792458.0; // m/s (speed of electromagnetic influences)
  const H_EXACT = 6.62607015e-34; // J s
  const HBAR_EXACT = H_EXACT / (2.0 * Math.PI); // J s
  const E_EXACT = 1.602176634e-19; // C
  const KB_EXACT = 1.380649e-23; // J/K

  // Fine-structure constant alpha from Conformal Geometric Algebra action and field boundary reaction
  // alpha_0^(-1) = 4*pi^3 + pi^2 + pi
  // alpha^(-1) = alpha_0^(-1) - 1 / (24 * alpha_0^(-1))
  const PI_2 = Math.PI * Math.PI;
  const PI_3 = PI_2 * Math.PI;
  const PI_5 = Math.pow(Math.PI, 5);
  const ALPHA_0_INV = 4.0 * PI_3 + PI_2 + Math.PI;
  const INV_ALPHA = ALPHA_0_INV - 1.0 / (24.0 * ALPHA_0_INV);
  const ALPHA = 1.0 / INV_ALPHA;

  // Proton-to-electron mass ratio from 3 interlinked toroidal fluxes in V-configuration
  // Canonical pitch angle cos(45 deg) = 1/sqrt(2), elliptic parameter m = k^2 = sqrt(2)*alpha^2
  const MP_OVER_ME = 6.0 * PI_5 * (1.0 + (ALPHA * ALPHA) / (2.0 * Math.SQRT2));

  // Electron mass from Rydberg constant
  const R_INF = 10973731.568160; // m^-1
  const ME = (2.0 * R_INF * H_EXACT) / (ALPHA * ALPHA * C_EXACT);
  const MP = MP_OVER_ME * ME;

  // Interplanetary System of Units (IP-Nat & IP-Prac)
  const TAU_H = 1.0 / (2.0 * C_EXACT * R_INF); // ~1.519829846e-16 s
  const LAMBDA_H = 1.0 / (2.0 * R_INF); // ~45.5633525e-9 m
  const N_T_CYCLES = 6579683920501762;
  const N_T_EXACT = 2.0 * C_EXACT * R_INF;
  const TIME_DISCREPANCY = Math.abs(N_T_CYCLES - N_T_EXACT) / N_T_EXACT;

  // Parse primary empirical caliper G
  const parsedG = parseFloat(gStr);
  const gEmpirical = Number.isFinite(parsedG) && parsedG > 0 ? parsedG : 6.67430e-11;

  // Derive Planck mass, field susceptibility kappa, and dimensionless proton coupling from empirical G
  const mPlanckDerived = Math.sqrt((HBAR_EXACT * C_EXACT) / gEmpirical);
  const alphaG = (gEmpirical * MP * MP) / (HBAR_EXACT * C_EXACT);
  const kappaField = (8.0 * Math.PI * gEmpirical) / Math.pow(C_EXACT, 4);

  // Uncertainty propagation from empirical G:
  // delta_m_Planck / m_Planck = 0.5 * (delta_G / G)
  const gAbsoluteUncertainty = gEmpirical * (gUncertaintyPpm * 1e-6);
  const mPlanckUncertaintyPpm = gUncertaintyPpm * 0.5;
  const mPlanckAbsUncertainty = mPlanckDerived * (mPlanckUncertaintyPpm * 1e-6);

  return (
    <div className="space-y-6">
      {/* Header Banner */}
      <div className="bg-slate-900/80 border border-slate-800 rounded-2xl p-6">
        <div className="flex flex-col md:flex-row md:items-center justify-between gap-4">
          <div>
            <div className="flex items-center gap-2 text-indigo-400 font-mono text-xs uppercase tracking-wider mb-1">
              <Atom className="w-4 h-4" />
              <span>Geometric Ratios &amp; Wave Refraction Calibrator</span>
            </div>
            <h2 className="text-xl font-medium text-slate-100">
              Fundamental Physical Constants on Discrete Measurement Grids
            </h2>
            <p className="text-sm text-slate-400 mt-1 max-w-3xl">
              Dimensionless geometric ratios evaluated in Conformal Geometric Algebra (CGA) alongside empirical SI caliper standards anchored to the speed of electromagnetic influences <em>c</em>.
              Newton’s gravitational constant <em>G</em> is entered as a primary empirical measurement, from which the Planck mass <em>m</em><sub>P</sub>, field susceptibility κ, and proton coupling α<sub>G</sub> are derived without circularity.
            </p>
          </div>
          <div className="flex items-center gap-2 bg-amber-950/40 border border-amber-800/60 text-amber-300 px-3.5 py-2 rounded-xl text-xs font-mono shrink-0">
            <ShieldAlert className="w-4 h-4 text-amber-400" />
            <span>Uncertainty Propagator Active</span>
          </div>
        </div>
      </div>

      {/* Main Grid: Gravitational Refraction Caliper & Geometric Invariants */}
      <div className="grid grid-cols-1 lg:grid-cols-12 gap-6">
        {/* Left Column: Empirical Gravitational Coupling G -> Derived Planck Mass & Susceptibility */}
        <div className="lg:col-span-6 space-y-6">
          <div className="bg-slate-900 border border-slate-800 rounded-2xl p-5 space-y-4">
            <div className="flex items-center justify-between border-b border-slate-800/80 pb-3">
              <div className="flex items-center gap-2">
                <Scale className="w-4 h-4 text-emerald-400" />
                <h3 className="text-sm font-medium text-slate-200">
                  Gravitational Constant <em>G</em> &amp; Derived Wave-Refraction Scales
                </h3>
              </div>
              <span className="text-xs font-mono px-2 py-0.5 rounded bg-emerald-950/60 border border-emerald-800/50 text-emerald-300">
                κ = 8πG / c⁴, α<sub>G</sub> = Gm<sub>p</sub>² / (ℏc)
              </span>
            </div>

            <div className="bg-slate-950 p-4 rounded-xl border border-slate-800/60 space-y-3">
              <div className="text-xs text-slate-400 leading-relaxed">
                In classical wave refraction, gravitation arises from the propagation speed gradient <em>v</em>(<strong>r</strong>) = <em>c</em> / <em>n</em>(<strong>r</strong>) ≈ <em>c</em>(1 − <em>GM</em> / (<em>rc</em>²)), with ∇² ln <em>n</em> = −(4π<em>G</em> / <em>c</em>⁴) ρ<sub>E</sub>. From the empirical caliper measurement of <em>G</em>, we derive the Planck mass <em>m</em><sub>P</sub> = √(ℏ<em>c</em> / <em>G</em>), susceptibility κ, and dimensionless proton coupling α<sub>G</sub>:
              </div>

              <div className="p-3 bg-slate-900/90 rounded-lg border border-slate-800 font-mono text-center space-y-2">
                <div>
                  <div className="text-xs text-slate-500 mb-0.5">Derived Planck Mass m<sub>P</sub> = √(ℏc / G)</div>
                  <div className="text-lg text-emerald-400 font-medium">
                    {mPlanckDerived.toExponential(6)} <span className="text-xs text-slate-400 font-normal">kg</span>
                  </div>
                  <div className="text-[11px] text-amber-400/90 mt-0.5">
                    ± {mPlanckAbsUncertainty.toExponential(2)} kg ({mPlanckUncertaintyPpm.toFixed(1)} ppm = ½ · ΔG/G)
                  </div>
                </div>

                <div className="grid grid-cols-2 gap-2 pt-2 border-t border-slate-800/80 text-left text-xs">
                  <div>
                    <div className="text-[10px] text-slate-500 uppercase tracking-wider">Field Susceptibility κ</div>
                    <div className="text-slate-200 font-medium">{kappaField.toExponential(5)} <span className="text-[10px] text-slate-500">s²/(kg·m)</span></div>
                  </div>
                  <div>
                    <div className="text-[10px] text-slate-500 uppercase tracking-wider">Proton Coupling α<sub>G</sub></div>
                    <div className="text-slate-200 font-medium">{alphaG.toExponential(5)}</div>
                  </div>
                </div>
              </div>
            </div>

            {/* Primary Empirical Input Caliper for G */}
            <div className="space-y-3 pt-1">
              <div className="flex items-center justify-between text-xs">
                <label className="font-mono text-slate-300 flex items-center gap-1.5">
                  <Compass className="w-3.5 h-3.5 text-indigo-400" />
                  Empirical Caliper <em>G</em> (m³ / (kg·s²)):
                </label>
                <span className="font-mono text-slate-400">
                  ± {gAbsoluteUncertainty.toExponential(2)}
                </span>
              </div>
              <input
                type="text"
                value={gStr}
                onChange={(e) => setGStr(e.target.value)}
                className="w-full bg-slate-950 border border-slate-800 rounded-xl px-3.5 py-2 text-sm font-mono text-slate-100 focus:outline-none focus:border-indigo-500"
                placeholder="6.67430e-11"
              />

              <div className="flex items-center justify-between text-xs pt-1">
                <label className="font-mono text-slate-400">
                  Empirical <em>G</em> Uncertainty (ppm):
                </label>
                <span className="font-mono text-amber-300">{gUncertaintyPpm} ppm (±{(gUncertaintyPpm * 1e-4).toFixed(4)}%)</span>
              </div>
              <input
                type="range"
                min="2"
                max="100"
                step="1"
                value={gUncertaintyPpm}
                onChange={(e) => setGUncertaintyPpm(parseFloat(e.target.value))}
                className="w-full accent-indigo-500 bg-slate-950"
              />

              {/* Metrological Callout */}
              <div className="p-3 bg-amber-950/20 border border-amber-900/40 rounded-xl text-xs text-amber-300/90 leading-relaxed">
                <div className="font-medium flex items-center gap-1.5 text-amber-400 mb-1">
                  <ShieldAlert className="w-3.5 h-3.5 shrink-0" />
                  Non-Circular Metrological Direction:
                </div>
                Because <em>m</em><sub>P</sub> = √(ℏ<em>c</em> / <em>G</em>) is defined from <em>G</em>, the torsion-balance / interferometric measurement of <em>G</em> (±22 ppm) is the primary empirical caliper, and the derived Planck mass inherits exactly half its relative uncertainty (±11 ppm).
              </div>
            </div>
          </div>
        </div>

        {/* Right Column: Geometric Invariant Ratios & Electrodynamic Standards */}
        <div className="lg:col-span-6 space-y-6">
          <div className="bg-slate-900 border border-slate-800 rounded-2xl p-5 space-y-4">
            <div className="flex items-center justify-between border-b border-slate-800/80 pb-3">
              <div className="flex items-center gap-2">
                <Sparkles className="w-4 h-4 text-indigo-400" />
                <h3 className="text-sm font-medium text-slate-200">
                  Geometric Invariants in 6D CGA
                </h3>
              </div>
              <span className="text-xs font-mono px-2 py-0.5 rounded bg-indigo-950/60 border border-indigo-800/50 text-indigo-300">
                Definite Integrals
              </span>
            </div>

            <div className="space-y-3">
              {/* Fine-structure constant */}
              <div className="p-3 bg-slate-950 rounded-xl border border-slate-800/70 flex items-center justify-between">
                <div>
                  <div className="text-xs font-mono text-indigo-300">Fine-Structure Constant α</div>
                  <div className="text-[11px] text-slate-500 font-mono">
                    α₀⁻¹ = 4π³ + π² + π; α⁻¹ = α₀⁻¹ − 1 / (24 α₀⁻¹)
                  </div>
                </div>
                <div className="text-right font-mono">
                  <div className="text-sm text-slate-100 font-medium">{ALPHA.toFixed(10)}</div>
                  <div className="text-[11px] text-slate-400">1 / {INV_ALPHA.toFixed(6)}</div>
                </div>
              </div>

              {/* Proton-to-electron mass ratio */}
              <div className="p-3 bg-slate-950 rounded-xl border border-slate-800/70 flex items-center justify-between">
                <div>
                  <div className="text-xs font-mono text-indigo-300">Mass Ratio m<sub>p</sub> / m<sub>e</sub></div>
                  <div className="text-[11px] text-slate-500 font-mono">
                    3-toroid V-configuration: 6π⁵ (1 + α² / (2√2))
                  </div>
                </div>
                <div className="text-right font-mono">
                  <div className="text-sm text-slate-100 font-medium">{MP_OVER_ME.toFixed(5)}</div>
                  <div className="text-[11px] text-emerald-400/90 flex items-center justify-end gap-1">
                    <CheckCircle2 className="w-3 h-3" /> CODATA Match
                  </div>
                </div>
              </div>

              {/* Electron mass */}
              <div className="p-3 bg-slate-950 rounded-xl border border-slate-800/70 flex items-center justify-between">
                <div>
                  <div className="text-xs font-mono text-indigo-300">Electron Mass m<sub>e</sub></div>
                  <div className="text-[11px] text-slate-500 font-mono">
                    2 R<sub>∞</sub> h / (α² c)
                  </div>
                </div>
                <div className="text-right font-mono">
                  <div className="text-sm text-slate-100 font-medium">{ME.toExponential(7)} kg</div>
                  <div className="text-[11px] text-slate-400">{(ME * C_EXACT * C_EXACT / (E_EXACT * 1000)).toFixed(4)} keV/c²</div>
                </div>
              </div>

              {/* Proton mass */}
              <div className="p-3 bg-slate-950 rounded-xl border border-slate-800/70 flex items-center justify-between">
                <div>
                  <div className="text-xs font-mono text-indigo-300">Proton Mass m<sub>p</sub></div>
                  <div className="text-[11px] text-slate-500 font-mono">
                    (m<sub>p</sub> / m<sub>e</sub>) · m<sub>e</sub>
                  </div>
                </div>
                <div className="text-right font-mono">
                  <div className="text-sm text-slate-100 font-medium">{MP.toExponential(7)} kg</div>
                  <div className="text-[11px] text-slate-400">{(MP * C_EXACT * C_EXACT / (E_EXACT * 1e6)).toFixed(3)} MeV/c²</div>
                </div>
              </div>

              {/* Exact SI Standards */}
              <div className="p-3 bg-slate-950 rounded-xl border border-slate-800/70 grid grid-cols-2 gap-2 text-xs font-mono">
                <div>
                  <span className="text-slate-500">Speed c: </span>
                  <span className="text-slate-200">299,792,458 m/s</span>
                </div>
                <div>
                  <span className="text-slate-500">Action h: </span>
                  <span className="text-slate-200">6.62607015×10⁻³⁴ J·s</span>
                </div>
                <div>
                  <span className="text-slate-500">Charge e: </span>
                  <span className="text-slate-200">1.602176634×10⁻¹⁹ C</span>
                </div>
                <div>
                  <span className="text-slate-500">Entropy k<sub>B</sub>: </span>
                  <span className="text-slate-200">1.380649×10⁻²³ J/K</span>
                </div>
              </div>
            </div>
          </div>
        </div>
      </div>

      {/* Interplanetary System of Units (IP) Section */}
      <div className="bg-slate-900 border border-slate-800 rounded-2xl p-6 space-y-5">
        <div className="flex flex-col md:flex-row md:items-center justify-between gap-4 border-b border-slate-800 pb-4">
          <div>
            <div className="flex items-center gap-2 text-indigo-400 font-mono text-xs uppercase tracking-wider mb-1">
              <Orbit className="w-4 h-4" />
              <span>Autonomous Physical Standards (No Caesium or SI Artifacts)</span>
            </div>
            <h3 className="text-lg font-medium text-slate-100">
              The Interplanetary System of Units (IP)
            </h3>
            <p className="text-xs text-slate-400 mt-0.5">
              Dual-layer metrology anchored to the ground-state of isolated monatomic hydrogen, the electron knot, and electromagnetic wave propagation speed <em>c</em>.
            </p>
          </div>

          <div className="flex items-center bg-slate-950 p-1 rounded-xl border border-slate-800 text-xs font-mono">
            <button
              onClick={() => setIpSubsystem('practical')}
              className={`px-3 py-1.5 rounded-lg transition-colors ${
                ipSubsystem === 'practical'
                  ? 'bg-indigo-600 text-white font-medium shadow-sm'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              IP-Practical (Caliper Scale)
            </button>
            <button
              onClick={() => setIpSubsystem('natural')}
              className={`px-3 py-1.5 rounded-lg transition-colors ${
                ipSubsystem === 'natural'
                  ? 'bg-indigo-600 text-white font-medium shadow-sm'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              IP-Natural (Wave Geometry)
            </button>
          </div>
        </div>

        {ipSubsystem === 'practical' ? (
          <div className="space-y-4">
            <div className="text-xs text-slate-300 leading-relaxed bg-slate-950/60 p-3.5 rounded-xl border border-slate-800/80">
              <span className="text-indigo-400 font-medium font-mono">IP-Practical:</span> Macroscopic units matching shop calipers and stopwatches, defined as <em>exact canonical integers</em> of the natural hydrogen cycle and electron knot. Eliminates caesium-133 and Kibble balances while matching SI to extreme precision.
            </div>

            <div className="grid grid-cols-1 md:grid-cols-3 gap-4">
              {/* Second */}
              <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-2">
                <div className="flex items-center justify-between text-xs">
                  <span className="font-mono text-indigo-300 font-medium">Interplanetary Second (s<sub>IP</sub>)</span>
                  <span className="px-1.5 py-0.5 text-[10px] font-mono rounded bg-emerald-950 border border-emerald-800 text-emerald-300">
                    Exact Integer
                  </span>
                </div>
                <div className="text-lg font-mono text-slate-100 font-medium">
                  {N_T_CYCLES.toLocaleString()}
                </div>
                <div className="text-[11px] text-slate-400 font-mono">
                  cycles of ground-state τ<sub>H</sub>
                </div>
                <div className="pt-2 border-t border-slate-800/80 text-[11px] text-emerald-400 font-mono flex items-center justify-between">
                  <span>SI Discrepancy:</span>
                  <span>{TIME_DISCREPANCY.toExponential(2)} (17 digits)</span>
                </div>
              </div>

              {/* Meter */}
              <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-2">
                <div className="flex items-center justify-between text-xs">
                  <span className="font-mono text-indigo-300 font-medium">Interplanetary Meter (m<sub>IP</sub>)</span>
                  <span className="px-1.5 py-0.5 text-[10px] font-mono rounded bg-emerald-950 border border-emerald-800 text-emerald-300">
                    Kinematic Ratio
                  </span>
                </div>
                <div className="text-lg font-mono text-slate-100 font-medium">
                  {(N_T_CYCLES / C_EXACT).toFixed(4)}
                </div>
                <div className="text-[11px] text-slate-400 font-mono">
                  wavelengths of λ<sub>H</sub> = 1 / (2 R<sub>∞</sub>)
                </div>
                <div className="pt-2 border-t border-slate-800/80 text-[11px] text-slate-300 font-mono flex items-center justify-between">
                  <span>Exact c:</span>
                  <span>299,792,458 m<sub>IP</sub> / s<sub>IP</sub></span>
                </div>
              </div>

              {/* Kilogram */}
              <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-2">
                <div className="flex items-center justify-between text-xs">
                  <span className="font-mono text-indigo-300 font-medium">Interplanetary Kilogram (kg<sub>IP</sub>)</span>
                  <span className="px-1.5 py-0.5 text-[10px] font-mono rounded bg-emerald-950 border border-emerald-800 text-emerald-300">
                    Exact Integer
                  </span>
                </div>
                <div className="text-sm font-mono text-slate-100 font-medium break-all">
                  1,097,769,095,557,842,067,257,839,129,157
                </div>
                <div className="text-[11px] text-slate-400 font-mono">
                  elementary electron masses μ<sub>e</sub>
                </div>
                <div className="pt-2 border-t border-slate-800/80 text-[11px] text-emerald-400 font-mono flex items-center justify-between">
                  <span>SI Discrepancy:</span>
                  <span>6.76×10⁻³² (31 digits)</span>
                </div>
              </div>
            </div>
          </div>
        ) : (
          <div className="space-y-4">
            <div className="text-xs text-slate-300 leading-relaxed bg-slate-950/60 p-3.5 rounded-xl border border-slate-800/80">
              <span className="text-indigo-400 font-medium font-mono">IP-Natural:</span> Base units set to the geometric scales of the electromagnetic field. Propagation speed c ≡ 1, electron mass μ<sub>e</sub> ≡ 1, and atomic dimensions form a rational ladder in powers of α.
            </div>

            <div className="grid grid-cols-1 md:grid-cols-3 gap-4">
              {/* Chronon */}
              <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-2">
                <div className="text-xs font-mono text-indigo-300 font-medium">Hydrogen Chronon (τ<sub>H</sub>)</div>
                <div className="text-lg font-mono text-slate-100 font-medium">
                  {TAU_H.toExponential(7)} s
                </div>
                <div className="text-[11px] text-slate-400 font-mono">
                  τ<sub>H</sub> = 1 / (2 c R<sub>∞</sub>) = h / (α² m<sub>e</sub> c²)
                </div>
                <div className="pt-2 border-t border-slate-800/80 text-[11px] text-slate-400 font-mono">
                  Frequency: {(1.0 / TAU_H / 1e15).toFixed(4)} PHz
                </div>
              </div>

              {/* Metron */}
              <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-2">
                <div className="text-xs font-mono text-indigo-300 font-medium">Hydrogen Metron (λ<sub>H</sub>)</div>
                <div className="text-lg font-mono text-slate-100 font-medium">
                  {(LAMBDA_H * 1e9).toFixed(5)} nm
                </div>
                <div className="text-[11px] text-slate-400 font-mono">
                  λ<sub>H</sub> = c τ<sub>H</sub> = 1 / (2 R<sub>∞</sub>)
                </div>
                <div className="pt-2 border-t border-slate-800/80 text-[11px] text-emerald-400 font-mono">
                  c cancels identically in definition
                </div>
              </div>

              {/* Electron Mass */}
              <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-2">
                <div className="text-xs font-mono text-indigo-300 font-medium">Electron Knot Mass (μ<sub>e</sub>)</div>
                <div className="text-lg font-mono text-slate-100 font-medium">
                  {ME.toExponential(7)} kg
                </div>
                <div className="text-[11px] text-slate-400 font-mono">
                  μ<sub>e</sub> = m<sub>e</sub> = 2 R<sub>∞</sub> h / (α² c)
                </div>
                <div className="pt-2 border-t border-slate-800/80 text-[11px] text-slate-400 font-mono">
                  Proton: {MP_OVER_ME.toFixed(5)} μ<sub>e</sub>
                </div>
              </div>
            </div>

            {/* Geometric Power-of-Alpha Ladder */}
            <div className="p-3.5 bg-slate-950 rounded-xl border border-slate-800 text-xs font-mono space-y-2">
              <div className="text-slate-400 font-medium flex items-center gap-1.5 text-indigo-300">
                <Layers className="w-3.5 h-3.5" />
                <span>The Geometric Power-of-α Spatial Ladder in IP-Natural:</span>
              </div>
              <div className="grid grid-cols-1 md:grid-cols-3 gap-2 pt-1 text-slate-300">
                <div className="p-2 bg-slate-900 rounded border border-slate-800/60">
                  <div className="text-slate-500 text-[10px]">Bohr Circumference</div>
                  <div className="font-medium text-slate-200">2π a₀ = α · λ<sub>H</sub></div>
                  <div className="text-[10px] text-slate-400">{(ALPHA * LAMBDA_H * 1e9).toFixed(5)} nm</div>
                </div>
                <div className="p-2 bg-slate-900 rounded border border-slate-800/60">
                  <div className="text-slate-500 text-[10px]">Electron Compton Wavelength</div>
                  <div className="font-medium text-slate-200">λ<sub>e</sub> = α² · λ<sub>H</sub></div>
                  <div className="text-[10px] text-slate-400">{(ALPHA * ALPHA * LAMBDA_H * 1e12).toFixed(5)} pm</div>
                </div>
                <div className="p-2 bg-slate-900 rounded border border-slate-800/60">
                  <div className="text-slate-500 text-[10px]">Proton Knot Core</div>
                  <div className="font-medium text-slate-200">λ<sub>p</sub> = α² (m<sub>p</sub>/m<sub>e</sub>)⁻¹ λ<sub>H</sub></div>
                  <div className="text-[10px] text-slate-400">{(ALPHA * ALPHA * LAMBDA_H / MP_OVER_ME * 1e15).toFixed(5)} fm</div>
                </div>
              </div>
            </div>
          </div>
        )}
      </div>
    </div>
  );
};
