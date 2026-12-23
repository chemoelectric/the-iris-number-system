import React from 'react';
import { X, Sparkles, ShieldCheck } from 'lucide-react';

interface InfoModalProps {
  isOpen: boolean;
  onClose: () => void;
}

export const InfoModal: React.FC<InfoModalProps> = ({ isOpen, onClose }) => {
  if (!isOpen) return null;

  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-slate-950/80 backdrop-blur-md">
      <div className="bg-slate-900 border border-slate-800 rounded-2xl max-w-3xl w-full max-h-[85vh] overflow-y-auto p-6 space-y-6 shadow-2xl relative text-slate-100">
        {/* Header */}
        <div className="flex items-center justify-between border-b border-slate-800 pb-4">
          <div className="flex items-center space-x-3">
            <div className="p-2 bg-indigo-600/20 rounded-xl border border-indigo-500/30 text-indigo-400">
              <Sparkles className="w-5 h-5" />
            </div>
            <div>
              <h3 className="text-lg font-bold text-white">Iris Number System Foundations</h3>
              <p className="text-xs text-slate-400">
                6D Conformal Geometric Algebra (CGA), m-res Measurement Grids, Jaynesian MaxEnt &amp; Unified Field Theory
              </p>
            </div>
          </div>
          <button
            onClick={onClose}
            className="p-1.5 text-slate-400 hover:text-white bg-slate-800 rounded-lg transition"
          >
            <X className="w-5 h-5" />
          </button>
        </div>

        {/* Foundations Content */}
        <div className="space-y-4 text-xs leading-relaxed text-slate-300 font-sans">
          <p>
            The <strong className="text-amber-300">Iris Number System (INS)</strong> is a constructive mathematical and physical framework grounded in finite operations of measurement, canonical 6D Conformal Geometric Algebra, Jaynesian logical inference, and direct-contact wave electrodynamics:
          </p>

          <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-3 font-mono text-[11px]">
            <div className="text-indigo-400 font-semibold uppercase tracking-wider text-[10px]">
              1. 6D Conformal Geometric Algebra (CGA) &amp; Quaternions H
            </div>
            <div className="text-amber-200 font-bold">
              Canonical Generators: {'{e₁, e₂, e₃, e₄, e_⊙, e_∞}'} (e₁² = e₂² = e₃² = 1, e₄² = 0, e_⊙² = e_∞² = 0, e_⊙ · e_∞ = -1)
            </div>
            <p className="text-slate-400 text-[10px]">
              Quaternions i, j, k emerge directly as spatial bivectors i = -e₂₃, j = -e₃₁, k = -e₁₂, satisfying i² = j² = k² = ijk = -1 and mediating exact 3D rotations via rotors R x R†.
            </p>
          </div>

          <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-3 font-mono text-[11px]">
            <div className="text-indigo-400 font-semibold uppercase tracking-wider text-[10px]">
              2. Discrete Measurement Grids G_N &amp; Main Scale Projection (↓)
            </div>
            <div className="text-amber-200 font-bold">
              G_N = {'{ k/N | k ∈ ℤ, |k| ≤ N² }'}, δ = 1/N, (↓) ε = 0
            </div>
            <p className="text-slate-400 text-[10px]">
              Iris grids G_N are mathematical constructs representing finite-resolution methods of measurement (not literal claims about the architecture of the physical plenum). Unresolvable residuals vanish under Main Scale Projection (↓).
            </p>
          </div>

          <div className="p-4 bg-slate-950 rounded-xl border border-slate-800 space-y-3 font-mono text-[11px]">
            <div className="text-indigo-400 font-semibold uppercase tracking-wider text-[10px]">
              3. Jaynesian Probability &amp; Maximum Entropy (MaxEnt)
            </div>
            <div className="text-amber-200 font-bold">
              P(x) = (1/Z) exp(- ∑ λ_k A_k(x)), S[P] = - ∑ P(x) ln P(x)
            </div>
            <p className="text-slate-400 text-[10px]">
              Logical probability distributions maximize discrete entropy under testable constraints, cleanly distinguishing inductive/abductive expectations from deductive theorems proved within closed axiomatic systems.
            </p>
          </div>

          <div className="p-4 bg-slate-950 rounded-xl border border-emerald-900/50 bg-emerald-950/10 space-y-3 font-mono text-[11px]">
            <div className="text-emerald-400 font-semibold uppercase tracking-wider text-[10px]">
              4. Unified Field Theory (D F = J) &amp; Direct Contact Causality
            </div>
            <div className="text-amber-200 font-bold">
              D F = J, v(r) = c / n(r), g(r) = -c ∇v = (c²/n) ∇(ln n)
            </div>
            <p className="text-slate-400 text-[10px]">
              Physical causation acts exclusively through local pairwise direct contact of finite-extent field distributions in chronological order at finite speed c and finite duration, unifying Maxwell electrodynamics, gravitation as wave refraction, and isothermal direct field transduction.
            </p>
          </div>

          <div className="space-y-2">
            <h4 className="font-bold text-slate-200 text-sm flex items-center space-x-2">
              <ShieldCheck className="w-4 h-4 text-emerald-400" />
              <span>Core Verified Foundations</span>
            </h4>
            <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
              <div className="p-3 bg-slate-950/60 rounded-xl border border-slate-800">
                <div className="font-bold text-amber-300">Exact 64-Blade 6D CGA</div>
                <div className="text-[11px] text-slate-400 mt-1">
                  Full associative geometric, outer, and inner products over canonical {'{e₁, e₂, e₃, e₄, e_⊙, e_∞}'}.
                </div>
              </div>
              <div className="p-3 bg-slate-950/60 rounded-xl border border-slate-800">
                <div className="font-bold text-amber-300">Number Theory &amp; Scope Honesty</div>
                <div className="text-[11px] text-slate-400 mt-1">
                  Internal proofs for Euclid, Fermat n = 2 and n = 4 (finite descent), with explicit boundaries for open conjectures.
                </div>
              </div>
              <div className="p-3 bg-slate-950/60 rounded-xl border border-slate-800">
                <div className="font-bold text-amber-300">m-res Discrete Calculus</div>
                <div className="text-[11px] text-slate-400 mt-1">
                  Exact finite-difference telescoping and Main Scale Projection (↓) without unphysical continuum limits.
                </div>
              </div>
              <div className="p-3 bg-slate-950/60 rounded-xl border border-slate-800">
                <div className="font-bold text-amber-300">Isothermal Field Transduction</div>
                <div className="text-[11px] text-slate-400 mt-1">
                  Gibbs free-energy work bounds and MaxEnt detailed balance ruling out passive equilibrium ratchets.
                </div>
              </div>
            </div>
          </div>
        </div>

        {/* Footer */}
        <div className="pt-4 border-t border-slate-800 flex justify-end">
          <button
            onClick={onClose}
            className="px-4 py-2 bg-indigo-600 hover:bg-indigo-500 text-white rounded-xl text-xs font-medium transition"
          >
            Acknowledge &amp; Return to Workspace
          </button>
        </div>
      </div>
    </div>
  );
};
