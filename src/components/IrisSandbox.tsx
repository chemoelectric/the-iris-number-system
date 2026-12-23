import React, { useState } from 'react';
import { NonstandardNumber } from '../types';
import {
  cgaFromTerms,
  createQuaternionCga,
  extractQuaternionCga,
  createConformalPointCga,
  createConformalSphereCga,
  multiplyCga,
  outerCga,
  innerCga,
  addCga,
  subCga,
  reverseCga,
  cgaNorm,
  cgaMetricSquare,
  formatCgaMultivector,
  CGA_BLADE_NAMES,
  CGA_BLADE_GRADES,
  standardPart,
  addNonstandardNumber,
  multiplyNonstandardNumber,
  computeMaxEntDistribution,
  computeJaynesianEntropy,
} from '../lib/irisEngine';
import { Calculator, Zap } from 'lucide-react';
import { MresNumericalWorkbench } from './MresNumericalWorkbench';
import { PhysicalConstantsWorkbench } from './PhysicalConstantsWorkbench';

interface CgaEditorState {
  scalar: number;
  e1: number;
  e2: number;
  e3: number;
  e4: number;
  eOdot: number;
  eInf: number;
  e12: number;
  e23: number;
  e31: number;
  eOdotInf: number;
}

const DEFAULT_A: CgaEditorState = {
  scalar: 0,
  e1: 1,
  e2: 2,
  e3: 0,
  e4: 0,
  eOdot: 1,
  eInf: 2.5, // Conformal point P(1, 2, 0) => 0.5*(1+4) = 2.5
  e12: 0,
  e23: 0,
  e31: 0,
  eOdotInf: 0,
};

const DEFAULT_B: CgaEditorState = {
  scalar: 0,
  e1: 4,
  e2: 6,
  e3: 0,
  e4: 0,
  eOdot: 1,
  eInf: 26, // Conformal point P(4, 6, 0) => 0.5*(16+36) = 26; distance = 5 => P_A · P_B = -12.5
  e12: 0,
  e23: 0,
  e31: 0,
  eOdotInf: 0,
};

const CGA_FIELDS: { key: keyof CgaEditorState; label: string }[] = [
  { key: 'scalar', label: '1 (G0)' },
  { key: 'e1', label: 'e₁' },
  { key: 'e2', label: 'e₂' },
  { key: 'e3', label: 'e₃' },
  { key: 'e4', label: 'e₄ (null)' },
  { key: 'eOdot', label: 'e_⊙' },
  { key: 'eInf', label: 'e_∞' },
  { key: 'e12', label: 'e₁₂' },
  { key: 'e23', label: 'e₂₃' },
  { key: 'e31', label: 'e₃₁' },
  { key: 'eOdotInf', label: 'e_⊙∧e_∞' },
];

export const IrisSandbox: React.FC = () => {
  const [activeSubTab, setActiveSubTab] = useState<
    'cga64' | 'quat' | 'nonstandard' | 'maxent' | 'mres' | 'constants'
  >('cga64');

  // ================= 64-BLADE 6D CGA STATE =================
  const [cgaAInput, setCgaAInput] = useState<CgaEditorState>(DEFAULT_A);
  const [cgaBInput, setCgaBInput] = useState<CgaEditorState>(DEFAULT_B);
  const [cgaOp, setCgaOp] = useState<'geo' | 'outer' | 'inner' | 'add' | 'sub' | 'rev'>('geo');

  const mvInputA = cgaFromTerms(cgaAInput, 'A');
  const mvInputB = cgaFromTerms(cgaBInput, 'B');

  let cgaResult = multiplyCga(mvInputA, mvInputB);
  if (cgaOp === 'outer') cgaResult = outerCga(mvInputA, mvInputB);
  else if (cgaOp === 'inner') cgaResult = innerCga(mvInputA, mvInputB);
  else if (cgaOp === 'add') cgaResult = addCga(mvInputA, mvInputB);
  else if (cgaOp === 'sub') cgaResult = subCga(mvInputA, mvInputB);
  else if (cgaOp === 'rev') cgaResult = reverseCga(mvInputA);

  const nonZeroBlades = cgaResult.blades
    .map((val, idx) => ({
      idx,
      name: CGA_BLADE_NAMES[idx],
      grade: CGA_BLADE_GRADES[idx],
      val,
    }))
    .filter((b) => Math.abs(b.val) > 1e-9);

  const applyCgaPreset = (preset: 'points' | 'sphere' | 'nullPair' | 'rotor') => {
    if (preset === 'points') {
      const p1 = createConformalPointCga(1, 2, 0);
      const p2 = createConformalPointCga(4, 6, 0);
      setCgaAInput({
        scalar: 0,
        e1: p1.e1,
        e2: p1.e2,
        e3: p1.e3,
        e4: 0,
        eOdot: p1.eOdot,
        eInf: p1.eInf,
        e12: 0,
        e23: 0,
        e31: 0,
        eOdotInf: 0,
      });
      setCgaBInput({
        scalar: 0,
        e1: p2.e1,
        e2: p2.e2,
        e3: p2.e3,
        e4: 0,
        eOdot: p2.eOdot,
        eInf: p2.eInf,
        e12: 0,
        e23: 0,
        e31: 0,
        eOdotInf: 0,
      });
      setCgaOp('inner');
    } else if (preset === 'sphere') {
      const s = createConformalSphereCga(0, 0, 0, 3);
      const state: CgaEditorState = {
        scalar: 0,
        e1: s.e1,
        e2: s.e2,
        e3: s.e3,
        e4: 0,
        eOdot: s.eOdot,
        eInf: s.eInf,
        e12: 0,
        e23: 0,
        e31: 0,
        eOdotInf: 0,
      };
      setCgaAInput(state);
      setCgaBInput(state);
      setCgaOp('geo');
    } else if (preset === 'nullPair') {
      setCgaAInput({
        scalar: 0,
        e1: 0,
        e2: 0,
        e3: 0,
        e4: 0,
        eOdot: 1,
        eInf: 0,
        e12: 0,
        e23: 0,
        e31: 0,
        eOdotInf: 0,
      });
      setCgaBInput({
        scalar: 0,
        e1: 0,
        e2: 0,
        e3: 0,
        e4: 0,
        eOdot: 0,
        eInf: 1,
        e12: 0,
        e23: 0,
        e31: 0,
        eOdotInf: 0,
      });
      setCgaOp('geo');
    } else {
      const c = Number(Math.cos(Math.PI / 4).toFixed(4));
      const s = Number(Math.sin(Math.PI / 4).toFixed(4));
      setCgaAInput({
        scalar: c,
        e1: 0,
        e2: 0,
        e3: 0,
        e4: 0,
        eOdot: 0,
        eInf: 0,
        e12: -s,
        e23: 0,
        e31: 0,
        eOdotInf: 0,
      });
      setCgaBInput({
        scalar: 0,
        e1: 1,
        e2: 0,
        e3: 0,
        e4: 0,
        eOdot: 0,
        eInf: 0,
        e12: 0,
        e23: 0,
        e31: 0,
        eOdotInf: 0,
      });
      setCgaOp('geo');
    }
  };

  // ================= QUATERNION SUBALGEBRA STATE =================
  const [q1, setQ1] = useState({ w: 1, i: 2, j: -1, k: 0.5 });
  const [q2, setQ2] = useState({ w: 0.5, i: 1, j: 1, k: -1 });

  const mvA = createQuaternionCga(q1.w, q1.i, q1.j, q1.k);
  const mvB = createQuaternionCga(q2.w, q2.i, q2.j, q2.k);
  const mvProd = multiplyCga(mvA, mvB);
  const qProd = extractQuaternionCga(mvProd);
  const mvNormProd = cgaNorm(mvProd);

  // ================= DISCRETE m-res STATE =================
  const [hr1, setHr1] = useState<NonstandardNumber>({ st: 5, eps: 2, omega: 0 });
  const [hr2, setHr2] = useState<NonstandardNumber>({ st: 3, eps: -1, omega: 0 });

  const hrSum = addNonstandardNumber(hr1, hr2);
  const hrProd = multiplyNonstandardNumber(hr1, hr2);

  // ================= MAXENT STATE =================
  const [lambda1, setLambda1] = useState<number>(0.5);
  const [lambda2, setLambda2] = useState<number>(0.2);

  const maxEntStates = computeMaxEntDistribution(40, lambda1, lambda2);
  const totalEntropy = computeJaynesianEntropy(maxEntStates);

  return (
    <div className="space-y-6">
      {/* Header Banner */}
      <div className="bg-slate-900 border border-slate-800 rounded-2xl p-6 relative overflow-hidden">
        <div className="flex flex-col md:flex-row md:items-center justify-between gap-4 relative z-10">
          <div>
            <div className="flex items-center space-x-2">
              <Calculator className="w-6 h-6 text-indigo-400" />
              <h2 className="text-xl font-bold text-white">Iris Multi-Algebra Calculator</h2>
            </div>
            <p className="text-slate-400 text-sm mt-1 max-w-2xl">
              Exact 64-blade 6D Conformal Geometric Algebra over canonical {'{e₁, e₂, e₃, e₄, e_⊙, e_∞}'}, Hamilton quaternion bivectors, discrete m-res arithmetic, and Jaynesian MaxEnt distributions.
            </p>
          </div>

          {/* SubTab Selector */}
          <div className="flex flex-wrap items-center bg-slate-950 p-1 rounded-xl border border-slate-800 shrink-0 gap-1">
            <button
              onClick={() => setActiveSubTab('cga64')}
              className={`px-3 py-1.5 text-xs font-mono font-medium rounded-lg transition ${
                activeSubTab === 'cga64'
                  ? 'bg-indigo-600 text-white shadow'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              6D CGA (64-Blade)
            </button>
            <button
              onClick={() => setActiveSubTab('quat')}
              className={`px-3 py-1.5 text-xs font-mono font-medium rounded-lg transition ${
                activeSubTab === 'quat'
                  ? 'bg-indigo-600 text-white shadow'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              Quaternions ℍ ⊂ CGA
            </button>
            <button
              onClick={() => setActiveSubTab('nonstandard')}
              className={`px-3 py-1.5 text-xs font-mono font-medium rounded-lg transition ${
                activeSubTab === 'nonstandard'
                  ? 'bg-indigo-600 text-white shadow'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              Discrete m-res
            </button>
            <button
              onClick={() => setActiveSubTab('maxent')}
              className={`px-3 py-1.5 text-xs font-mono font-medium rounded-lg transition ${
                activeSubTab === 'maxent'
                  ? 'bg-indigo-600 text-white shadow'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              Jaynesian MaxEnt
            </button>
            <button
              onClick={() => setActiveSubTab('mres')}
              className={`px-3 py-1.5 text-xs font-mono font-medium rounded-lg transition ${
                activeSubTab === 'mres'
                  ? 'bg-emerald-600 text-white shadow'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              m-res Graded Analysis
            </button>
            <button
              onClick={() => setActiveSubTab('constants')}
              className={`px-3 py-1.5 text-xs font-mono font-medium rounded-lg transition ${
                activeSubTab === 'constants'
                  ? 'bg-amber-600 text-white shadow'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              Physical Constants &amp; G Caliper
            </button>
          </div>
        </div>
      </div>

      {/* FULL 64-BLADE 6D CGA CALCULATOR */}
      {activeSubTab === 'cga64' && (
        <div className="grid grid-cols-1 lg:grid-cols-12 gap-6">
          <div className="lg:col-span-6 space-y-5">
            {/* Presets */}
            <div className="bg-slate-900 border border-slate-800 rounded-2xl p-4 flex flex-wrap items-center gap-2">
              <span className="text-xs font-mono text-slate-400 mr-1">Presets:</span>
              <button
                onClick={() => applyCgaPreset('points')}
                className="px-2.5 py-1 text-xs font-mono bg-slate-800 hover:bg-slate-700 text-slate-200 rounded-lg transition"
              >
                Conformal Points P₁ · P₂
              </button>
              <button
                onClick={() => applyCgaPreset('sphere')}
                className="px-2.5 py-1 text-xs font-mono bg-slate-800 hover:bg-slate-700 text-slate-200 rounded-lg transition"
              >
                Sphere S(0, 3)² = 9
              </button>
              <button
                onClick={() => applyCgaPreset('nullPair')}
                className="px-2.5 py-1 text-xs font-mono bg-slate-800 hover:bg-slate-700 text-slate-200 rounded-lg transition"
              >
                Null Pair e_⊙ · e_∞
              </button>
              <button
                onClick={() => applyCgaPreset('rotor')}
                className="px-2.5 py-1 text-xs font-mono bg-slate-800 hover:bg-slate-700 text-slate-200 rounded-lg transition"
              >
                90° Rotor R · e₁
              </button>
            </div>

            {/* Multivector A */}
            <div className="bg-slate-900 border border-slate-800 rounded-2xl p-5 space-y-3 shadow-xl">
              <div className="flex items-center justify-between border-b border-slate-800 pb-2.5">
                <span className="font-semibold text-sm text-amber-300 font-mono">Multivector A</span>
                <span className="text-[11px] font-mono text-slate-400">
                  ⟨A A†⟩₀ = {cgaMetricSquare(mvInputA).toFixed(3)}
                </span>
              </div>
              <div className="grid grid-cols-3 sm:grid-cols-4 gap-2">
                {CGA_FIELDS.map((f) => (
                  <div key={f.key}>
                    <label className="text-[10px] font-mono text-slate-400">{f.label}:</label>
                    <input
                      type="number"
                      step="0.5"
                      value={cgaAInput[f.key]}
                      onChange={(e) =>
                        setCgaAInput({ ...cgaAInput, [f.key]: parseFloat(e.target.value) || 0 })
                      }
                      className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                    />
                  </div>
                ))}
              </div>
            </div>

            {/* Operation Selector */}
            <div className="bg-slate-900 border border-slate-800 rounded-2xl p-4 flex flex-wrap items-center justify-between gap-2">
              <span className="text-xs font-semibold text-slate-400">Operator:</span>
              <div className="flex flex-wrap gap-1.5">
                {[
                  { id: 'geo', label: 'A B (Geometric)' },
                  { id: 'outer', label: 'A ∧ B (Outer)' },
                  { id: 'inner', label: 'A · B (Inner)' },
                  { id: 'add', label: 'A + B' },
                  { id: 'sub', label: 'A - B' },
                  { id: 'rev', label: 'A† (Reverse)' },
                ].map((op) => (
                  <button
                    key={op.id}
                    onClick={() => setCgaOp(op.id as any)}
                    className={`px-2.5 py-1.5 text-xs font-mono font-medium rounded-lg transition ${
                      cgaOp === op.id
                        ? 'bg-indigo-600 text-white shadow'
                        : 'bg-slate-800 text-slate-400 hover:bg-slate-700'
                    }`}
                  >
                    {op.label}
                  </button>
                ))}
              </div>
            </div>

            {/* Multivector B */}
            {cgaOp !== 'rev' && (
              <div className="bg-slate-900 border border-slate-800 rounded-2xl p-5 space-y-3 shadow-xl">
                <div className="flex items-center justify-between border-b border-slate-800 pb-2.5">
                  <span className="font-semibold text-sm text-indigo-300 font-mono">Multivector B</span>
                  <span className="text-[11px] font-mono text-slate-400">
                    ⟨B B†⟩₀ = {cgaMetricSquare(mvInputB).toFixed(3)}
                  </span>
                </div>
                <div className="grid grid-cols-3 sm:grid-cols-4 gap-2">
                  {CGA_FIELDS.map((f) => (
                    <div key={f.key}>
                      <label className="text-[10px] font-mono text-slate-400">{f.label}:</label>
                      <input
                        type="number"
                        step="0.5"
                        value={cgaBInput[f.key]}
                        onChange={(e) =>
                          setCgaBInput({ ...cgaBInput, [f.key]: parseFloat(e.target.value) || 0 })
                        }
                        className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                      />
                    </div>
                  ))}
                </div>
              </div>
            )}
          </div>

          {/* Result Panel */}
          <div className="lg:col-span-6 space-y-5">
            <div className="bg-slate-900 border border-indigo-500/30 rounded-2xl p-6 shadow-2xl space-y-4">
              <div className="flex items-center justify-between border-b border-slate-800 pb-3">
                <div className="flex items-center space-x-2">
                  <Zap className="w-5 h-5 text-amber-400" />
                  <h3 className="font-bold text-white text-base">Exact 64-Blade Result</h3>
                </div>
                <span className="text-xs font-mono text-indigo-300 bg-indigo-500/20 px-2.5 py-1 rounded border border-indigo-500/30">
                  L₂ Norm: {cgaNorm(cgaResult).toFixed(4)}
                </span>
              </div>

              <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-2">
                <div className="text-[11px] font-mono text-slate-400 uppercase">Canonical Basis Expansion:</div>
                <div className="font-mono text-base md:text-lg text-amber-200 font-bold break-words">
                  {formatCgaMultivector(cgaResult, 4)}
                </div>
              </div>

              {/* Active Blade Decomposition Table */}
              <div className="space-y-2">
                <div className="text-xs font-mono text-slate-400">
                  Non-Zero Canonical Blades ({nonZeroBlades.length} / 64):
                </div>
                {nonZeroBlades.length === 0 ? (
                  <div className="p-3 bg-slate-950 rounded-xl border border-slate-800 text-xs font-mono text-slate-500">
                    0 (all 64 blades vanish)
                  </div>
                ) : (
                  <div className="grid grid-cols-1 sm:grid-cols-2 gap-2 max-h-64 overflow-y-auto pr-1">
                    {nonZeroBlades.map((b) => (
                      <div
                        key={b.idx}
                        className="flex items-center justify-between p-2.5 bg-slate-950 rounded-lg border border-slate-800 font-mono text-xs"
                      >
                        <div className="flex items-center space-x-2">
                          <span className="text-[10px] px-1.5 py-0.5 bg-slate-800 text-slate-400 rounded">
                            G{b.grade}
                          </span>
                          <span className="text-indigo-300">{b.name}</span>
                        </div>
                        <span className="text-amber-300 font-bold">{b.val.toFixed(4)}</span>
                      </div>
                    ))}
                  </div>
                )}
              </div>

              <p className="text-xs text-slate-400 leading-relaxed pt-2 border-t border-slate-800">
                Canonical metric: e₁² = e₂² = e₃² = +1, e₄² = 0 (null causal time), e_⊙² = e_∞² = 0, and e_⊙ · e_∞ = -1. For conformal points P(x), P(y), the inner product P(x) · P(y) = -(1/2)‖x - y‖² computes squared Euclidean distance directly.
              </p>
            </div>
          </div>
        </div>
      )}

      {/* QUATERNION SUBALGEBRA SECTION */}
      {activeSubTab === 'quat' && (
        <div className="grid grid-cols-1 lg:grid-cols-12 gap-6">
          <div className="lg:col-span-6 space-y-6">
            <div className="bg-slate-900 border border-slate-800 rounded-2xl p-5 space-y-4 shadow-xl">
              <div className="flex items-center justify-between border-b border-slate-800 pb-3">
                <h3 className="font-bold text-white text-sm">Quaternion Subalgebra ℍ ⊂ 6D CGA</h3>
                <span className="text-xs font-mono text-indigo-400">i = -e₂₃, j = -e₃₁, k = -e₁₂</span>
              </div>

              <div className="space-y-3">
                <div className="text-xs font-mono text-slate-300">
                  Quaternion Q₁ = w₁ - i₁·e₂₃ - j₁·e₃₁ - k₁·e₁₂
                </div>
                <div className="grid grid-cols-4 gap-2">
                  {(['w', 'i', 'j', 'k'] as const).map((comp) => (
                    <div key={comp}>
                      <label className="text-[10px] font-mono text-slate-400 uppercase">{comp}₁:</label>
                      <input
                        type="number"
                        step="0.1"
                        value={q1[comp]}
                        onChange={(e) => setQ1({ ...q1, [comp]: parseFloat(e.target.value) || 0 })}
                        className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                      />
                    </div>
                  ))}
                </div>
              </div>

              <div className="space-y-3 pt-3 border-t border-slate-800">
                <div className="text-xs font-mono text-slate-300">
                  Quaternion Q₂ = w₂ - i₂·e₂₃ - j₂·e₃₁ - k₂·e₁₂
                </div>
                <div className="grid grid-cols-4 gap-2">
                  {(['w', 'i', 'j', 'k'] as const).map((comp) => (
                    <div key={comp}>
                      <label className="text-[10px] font-mono text-slate-400 uppercase">{comp}₂:</label>
                      <input
                        type="number"
                        step="0.1"
                        value={q2[comp]}
                        onChange={(e) => setQ2({ ...q2, [comp]: parseFloat(e.target.value) || 0 })}
                        className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                      />
                    </div>
                  ))}
                </div>
              </div>
            </div>
          </div>

          <div className="lg:col-span-6 space-y-6">
            <div className="bg-slate-900 border border-indigo-500/30 rounded-2xl p-6 shadow-2xl space-y-4">
              <div className="flex items-center justify-between border-b border-slate-800 pb-3">
                <h3 className="font-bold text-white text-base">CGA Geometric Product Q₁ Q₂</h3>
                <span className="text-xs font-mono text-emerald-400">Norm: {mvNormProd.toFixed(4)}</span>
              </div>

              <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-2 font-mono text-xs">
                <div className="text-amber-300 font-bold text-sm">
                  w (Scalar 1): {qProd.w.toFixed(3)}
                </div>
                <div className="text-indigo-300">
                  i (-e₂₃): {qProd.i.toFixed(3)}
                </div>
                <div className="text-indigo-300">
                  j (-e₃₁): {qProd.j.toFixed(3)}
                </div>
                <div className="text-indigo-300">
                  k (-e₁₂): {qProd.k.toFixed(3)}
                </div>
              </div>

              <p className="text-xs text-slate-400 leading-relaxed">
                Matching Volume III, setting i = -e₂₃, j = -e₃₁, k = -e₁₂ satisfies the exact Hamilton relations i² = j² = k² = ijk = -1 and ij = k directly inside the full 64-blade 6D CGA product.
              </p>
            </div>
          </div>
        </div>
      )}

      {/* DISCRETE m-res SECTION */}
      {activeSubTab === 'nonstandard' && (
        <div className="grid grid-cols-1 lg:grid-cols-12 gap-6">
          <div className="lg:col-span-6 space-y-6">
            <div className="bg-slate-900 border border-slate-800 rounded-2xl p-5 space-y-4 shadow-xl">
              <div className="border-b border-slate-800 pb-3">
                <h3 className="font-bold text-white text-sm">Discrete m-res Element x = st(x) + a·ε + b·ω</h3>
                <p className="text-xs text-slate-400 mt-1">
                  Main scale component under (↓), nilpotent residual ε (ε² = 0), and reciprocal grid scale ω = N (with ε·ω = 1).
                </p>
              </div>

              <div className="space-y-3">
                <div className="text-xs font-mono text-slate-300">
                  Element D₁ = {hr1.st} + {hr1.eps}·ε + {hr1.omega}·ω
                </div>
                <div className="grid grid-cols-3 gap-2">
                  <div>
                    <label className="text-[10px] font-mono text-slate-400">Main Scale:</label>
                    <input
                      type="number"
                      value={hr1.st}
                      onChange={(e) => setHr1({ ...hr1, st: parseFloat(e.target.value) || 0 })}
                      className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                    />
                  </div>
                  <div>
                    <label className="text-[10px] font-mono text-slate-400">Residual ε:</label>
                    <input
                      type="number"
                      value={hr1.eps}
                      onChange={(e) => setHr1({ ...hr1, eps: parseFloat(e.target.value) || 0 })}
                      className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                    />
                  </div>
                  <div>
                    <label className="text-[10px] font-mono text-slate-400">Scale ω:</label>
                    <input
                      type="number"
                      value={hr1.omega}
                      onChange={(e) => setHr1({ ...hr1, omega: parseFloat(e.target.value) || 0 })}
                      className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                    />
                  </div>
                </div>
              </div>

              <div className="space-y-3 pt-3 border-t border-slate-800">
                <div className="text-xs font-mono text-slate-300">
                  Element D₂ = {hr2.st} + {hr2.eps}·ε + {hr2.omega}·ω
                </div>
                <div className="grid grid-cols-3 gap-2">
                  <div>
                    <label className="text-[10px] font-mono text-slate-400">Main Scale:</label>
                    <input
                      type="number"
                      value={hr2.st}
                      onChange={(e) => setHr2({ ...hr2, st: parseFloat(e.target.value) || 0 })}
                      className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                    />
                  </div>
                  <div>
                    <label className="text-[10px] font-mono text-slate-400">Residual ε:</label>
                    <input
                      type="number"
                      value={hr2.eps}
                      onChange={(e) => setHr2({ ...hr2, eps: parseFloat(e.target.value) || 0 })}
                      className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                    />
                  </div>
                  <div>
                    <label className="text-[10px] font-mono text-slate-400">Scale ω:</label>
                    <input
                      type="number"
                      value={hr2.omega}
                      onChange={(e) => setHr2({ ...hr2, omega: parseFloat(e.target.value) || 0 })}
                      className="w-full px-2 py-1 bg-slate-950 border border-slate-800 rounded text-xs text-white font-mono"
                    />
                  </div>
                </div>
              </div>
            </div>
          </div>

          <div className="lg:col-span-6 space-y-6">
            <div className="bg-slate-900 border border-indigo-500/30 rounded-2xl p-6 shadow-2xl space-y-4">
              <h3 className="font-bold text-white text-base border-b border-slate-800 pb-3">
                m-res Evaluation &amp; Main Scale Projection (↓)
              </h3>

              <div className="space-y-3">
                <div className="p-3 bg-slate-950 rounded-xl border border-slate-800 font-mono text-xs">
                  <div className="text-indigo-400 font-bold">D₁ + D₂:</div>
                  <div className="text-white text-sm font-bold mt-1">
                    {hrSum.st} + ({hrSum.eps})·ε + ({hrSum.omega})·ω
                  </div>
                  <div className="text-slate-400 text-[11px] mt-1">
                    (↓)(D₁ + D₂) = <span className="text-emerald-400 font-bold">{standardPart(hrSum)}</span>
                  </div>
                </div>

                <div className="p-3 bg-slate-950 rounded-xl border border-slate-800 font-mono text-xs">
                  <div className="text-indigo-400 font-bold">D₁ · D₂ (with ε · ω = 1):</div>
                  <div className="text-white text-sm font-bold mt-1">
                    {hrProd.st} + ({hrProd.eps})·ε + ({hrProd.omega})·ω
                  </div>
                  <div className="text-slate-400 text-[11px] mt-1">
                    (↓)(D₁ · D₂) = <span className="text-emerald-400 font-bold">{standardPart(hrProd)}</span>
                  </div>
                </div>
              </div>
            </div>
          </div>
        </div>
      )}

      {/* JAYNESIAN MAXENT SECTION */}
      {activeSubTab === 'maxent' && (
        <div className="grid grid-cols-1 lg:grid-cols-12 gap-6">
          <div className="lg:col-span-5 space-y-6">
            <div className="bg-slate-900 border border-slate-800 rounded-2xl p-5 space-y-4 shadow-xl">
              <div className="border-b border-slate-800 pb-3">
                <h3 className="font-bold text-white text-sm">Jaynesian MaxEnt Lagrange Multipliers</h3>
                <p className="text-xs text-slate-400 mt-1">P(x) = (1/Z) exp(- λ₁·x - λ₂·x²)</p>
              </div>

              <div className="space-y-3">
                <div>
                  <label className="text-xs font-mono text-slate-400 flex justify-between">
                    <span>Linear Constraint λ₁:</span>
                    <span className="text-indigo-300 font-bold">{lambda1.toFixed(2)}</span>
                  </label>
                  <input
                    type="range"
                    min="0.01"
                    max="2"
                    step="0.05"
                    value={lambda1}
                    onChange={(e) => setLambda1(parseFloat(e.target.value))}
                    className="w-full accent-indigo-400 cursor-pointer"
                  />
                </div>

                <div>
                  <label className="text-xs font-mono text-slate-400 flex justify-between">
                    <span>Quadratic Constraint λ₂:</span>
                    <span className="text-indigo-300 font-bold">{lambda2.toFixed(2)}</span>
                  </label>
                  <input
                    type="range"
                    min="0.01"
                    max="1"
                    step="0.02"
                    value={lambda2}
                    onChange={(e) => setLambda2(parseFloat(e.target.value))}
                    className="w-full accent-indigo-400 cursor-pointer"
                  />
                </div>
              </div>

              <div className="pt-3 border-t border-slate-800">
                <div className="text-xs font-mono text-slate-400">
                  Total Information Entropy S[P]:{' '}
                  <span className="text-amber-300 font-bold text-sm">{totalEntropy.toFixed(4)} nats</span>
                </div>
              </div>
            </div>
          </div>

          <div className="lg:col-span-7 space-y-6">
            <div className="bg-slate-900 border border-slate-800 rounded-2xl p-6 shadow-2xl space-y-4">
              <h3 className="font-bold text-white text-sm">MaxEnt Probability Mass P(x) on Discrete Grid</h3>

              <div className="w-full h-52 bg-slate-950 rounded-xl border border-slate-800 p-2 relative flex items-end justify-between overflow-hidden">
                {maxEntStates.map((st, i) => {
                  const heightPct = Math.min(100, Math.max(2, st.prob * 500));
                  return (
                    <div
                      key={i}
                      style={{ height: `${heightPct}%` }}
                      className="w-2 bg-indigo-500 hover:bg-amber-400 transition-all rounded-t"
                      title={`x=${st.x.toFixed(2)}, P(x)=${st.prob.toFixed(4)}`}
                    />
                  );
                })}
              </div>

              <p className="text-xs text-slate-400 leading-relaxed">
                The unbiased Jaynesian logical distribution maximizes discrete entropy S[P] = -∑ P_i ln P_i subject to testable moment constraints on a finite measurement grid.
              </p>
            </div>
          </div>
        </div>
      )}

      {/* m-res GRADED NUMERICAL ANALYSIS SECTION */}
      {activeSubTab === 'mres' && <MresNumericalWorkbench />}
      {activeSubTab === 'constants' && <PhysicalConstantsWorkbench />}
    </div>
  );
};
