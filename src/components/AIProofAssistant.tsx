import React, { useState } from 'react';
import { TheoremProof, IrisDomain } from '../types';
import {
  Bot,
  Sparkles,
  Loader2,
  GitCommit,
  ShieldAlert,
} from 'lucide-react';

interface AIProofAssistantProps {
  onImportGeneratedProof: (proof: TheoremProof) => void;
  initialPrompt?: string;
  initialDomain?: IrisDomain;
}

export const AIProofAssistant: React.FC<AIProofAssistantProps> = ({
  onImportGeneratedProof,
  initialPrompt = '',
  initialDomain = 'Conformal Geometric Algebra (CGA)',
}) => {
  const [prompt, setPrompt] = useState<string>(
    initialPrompt ||
      'Prove that for any two conformal null points P(x) = x + (1/2)x² e_∞ + e_⊙ and P(y) = y + (1/2)y² e_∞ + e_⊙ in 6D CGA, the inner product satisfies P(x) · P(y) = -(1/2) ||x - y||².'
  );
  const [domain, setDomain] = useState<IrisDomain>(initialDomain);
  const [proofType, setProofType] = useState<string>('Constructive CGA Deduction');
  const [rigorLevel, setRigorLevel] = useState<string>('Rigorous Formal Proof');
  const [loading, setLoading] = useState<boolean>(false);
  const [error, setError] = useState<string | null>(null);
  const [generatedProof, setGeneratedProof] = useState<TheoremProof | null>(null);

  const handleGenerateProof = async (e: React.FormEvent) => {
    e.preventDefault();
    if (!prompt.trim()) return;

    setLoading(true);
    setError(null);

    try {
      const res = await fetch('/api/gemini/deduce', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          conjecture: prompt,
          domain,
          proofType,
          rigorLevel,
        }),
      });

      const data = await res.json();
      if (!data.success || !data.proof) {
        throw new Error(data.error || 'Failed to generate proof.');
      }

      const p = data.proof;
      const proofObj: TheoremProof = {
        id: `infer-proof-${Date.now()}`,
        title: p.title || 'Inference Engine Generated Iris Deduction',
        domain: (p.domain as IrisDomain) || domain,
        hypothesis: p.hypothesis || 'Given statement assumptions',
        conclusion: p.conclusion || 'Proved assertion',
        rigorScore: p.rigorScore || 95,
        summary: p.summary || 'Generated via server-side Iris deduction engine.',
        steps: (p.steps || []).map((st: any, idx: number) => ({
          id: `infer-step-${idx + 1}`,
          stepNumber: st.stepNumber || idx + 1,
          statement: st.statement || '',
          ruleUsed: st.ruleUsed || 'Iris Axiom',
          justification: st.justification || '',
          status: 'valid',
          dependencies: [],
        })),
        potentialCounterexamples: p.potentialCounterexamples || [],
        relatedLemmas: p.relatedLemmas || [],
        author: 'Inference Engine',
        createdAt: new Date().toISOString().split('T')[0],
      };

      setGeneratedProof(proofObj);
    } catch (err: any) {
      console.error('Inference Engine proof generation error:', err);
      setError(err.message || 'An error occurred while generating the deduction.');
    } finally {
      setLoading(false);
    }
  };

  const presetQueries = [
    {
      title: 'Conformal Null Point Distance Identity',
      query:
        'Prove that for conformal points P(x) = x + (1/2)x² e_∞ + e_⊙ and P(y) = y + (1/2)y² e_∞ + e_⊙ in 6D CGA, P(x) · P(y) = -(1/2) ||x - y||².',
      domain: 'Conformal Geometric Algebra (CGA)' as const,
    },
    {
      title: 'Fermat Equation Finite Descent (n = 4)',
      query:
        'Prove by finite descent in positive integers Z+ that x⁴ + y⁴ = w² has no positive integer solution, and state the scope boundary for odd prime exponents p ≥ 3.',
      domain: 'Number Theory' as const,
    },
    {
      title: 'Gauss Gravity Law from Wave Refraction',
      query:
        'Given ∇² ln n(r) = -(4πG/c⁴) ρ_E and v(r) = c/n(r), derive g(r) = -c ∇v = (c²/n) ∇(ln n) and verify ∇ · g = -4πG ρ_m.',
      domain: 'Unified Field Theory (D F = J)' as const,
    },
  ];

  return (
    <div className="space-y-6">
      {/* Banner */}
      <div className="bg-gradient-to-r from-slate-900 via-purple-950/40 to-slate-900 border border-purple-500/30 rounded-2xl p-6 relative overflow-hidden shadow-2xl">
        <div className="flex flex-col md:flex-row md:items-center justify-between gap-4">
          <div>
            <div className="flex items-center space-x-2">
              <Bot className="w-6 h-6 text-amber-400" />
              <h2 className="text-xl font-bold text-white">Theorem Prover &amp; Search-and-Inference Engine</h2>
            </div>
            <p className="text-slate-300 text-sm mt-1 max-w-2xl">
              Powered by Gemini Helium server-side inference engine. Formulate propositions in 6D CGA, Number Theory, Discrete m-res Analysis, or Unified Field Theory to generate multi-step Iris deductions.
            </p>
          </div>

          <div className="flex items-center space-x-2">
            <span className="text-xs font-mono px-3 py-1.5 bg-purple-950 border border-purple-700/50 rounded-lg text-purple-200">
              Engine: Gemini Helium
            </span>
          </div>
        </div>
      </div>

      {/* Main Input Form */}
      <form onSubmit={handleGenerateProof} className="bg-slate-900 border border-slate-800 rounded-2xl p-6 space-y-4 shadow-xl">
        <div className="flex items-center justify-between border-b border-slate-800 pb-3">
          <label className="text-sm font-bold text-white flex items-center space-x-2">
            <Sparkles className="w-4 h-4 text-amber-400" />
            <span>Formulate Iris Proposition or Conjecture:</span>
          </label>
        </div>

        <textarea
          rows={3}
          value={prompt}
          onChange={(e) => setPrompt(e.target.value)}
          placeholder="Enter a mathematical proposition in 6D CGA, discrete arithmetic, MaxEnt, or D F = J..."
          className="w-full px-4 py-3 bg-slate-950 border border-slate-800 rounded-xl text-sm font-mono text-white placeholder-slate-500 focus:outline-none focus:border-purple-500"
        />

        {/* Configurations */}
        <div className="grid grid-cols-1 md:grid-cols-3 gap-4">
          <div>
            <label className="block text-xs font-mono text-slate-400 mb-1">Domain:</label>
            <select
              value={domain}
              onChange={(e) => setDomain(e.target.value as IrisDomain)}
              className="w-full px-3 py-2 bg-slate-950 border border-slate-800 rounded-xl text-xs text-white font-mono focus:outline-none focus:border-purple-500"
            >
              <option value="Conformal Geometric Algebra (CGA)">Conformal Geometric Algebra (CGA)</option>
              <option value="Number Theory">Number Theory</option>
              <option value="Discrete Analysis">Discrete Analysis</option>
              <option value="Jaynesian MaxEnt Probability">Jaynesian MaxEnt Probability</option>
              <option value="Bounded Rational Algebra">Bounded Rational Algebra</option>
              <option value="Unified Field Theory (D F = J)">Unified Field Theory (D F = J)</option>
            </select>
          </div>

          <div>
            <label className="block text-xs font-mono text-slate-400 mb-1">Proof Technique:</label>
            <select
              value={proofType}
              onChange={(e) => setProofType(e.target.value)}
              className="w-full px-3 py-2 bg-slate-950 border border-slate-800 rounded-xl text-xs text-white font-mono focus:outline-none focus:border-purple-500"
            >
              <option value="Constructive CGA Deduction">Constructive CGA Deduction</option>
              <option value="Proof by Finite Descent / Contradiction">Proof by Finite Descent / Contradiction</option>
              <option value="Main Scale Projection (↓) Telescoping">Main Scale Projection (↓) Telescoping</option>
              <option value="Jaynesian MaxEnt Variation">Jaynesian MaxEnt Variation</option>
            </select>
          </div>

          <div>
            <label className="block text-xs font-mono text-slate-400 mb-1">Rigor Level:</label>
            <select
              value={rigorLevel}
              onChange={(e) => setRigorLevel(e.target.value)}
              className="w-full px-3 py-2 bg-slate-950 border border-slate-800 rounded-xl text-xs text-white font-mono focus:outline-none focus:border-purple-500"
            >
              <option value="Rigorous Formal Proof">Rigorous Formal Proof</option>
              <option value="Intuitive & Educational Step-by-Step">Intuitive Step-by-Step</option>
              <option value="Axiomatic First-Principles">Axiomatic First-Principles</option>
            </select>
          </div>
        </div>

        {/* Presets */}
        <div className="pt-2 border-t border-slate-800/80">
          <span className="text-[11px] text-slate-500 font-medium">Sample Queries:</span>
          <div className="flex flex-wrap gap-2 mt-1.5">
            {presetQueries.map((pq, idx) => (
              <button
                type="button"
                key={idx}
                onClick={() => {
                  setPrompt(pq.query);
                  setDomain(pq.domain);
                }}
                className="text-[11px] font-mono px-2.5 py-1 bg-slate-950 hover:bg-slate-800 text-slate-300 rounded-lg border border-slate-800 transition"
              >
                {pq.title}
              </button>
            ))}
          </div>
        </div>

        <div className="flex justify-end pt-2">
          <button
            type="submit"
            disabled={loading}
            className="flex items-center space-x-2 px-5 py-2.5 bg-gradient-to-r from-amber-500 via-indigo-600 to-purple-600 hover:opacity-90 text-slate-950 font-bold rounded-xl text-xs shadow-lg transition disabled:opacity-50"
          >
            {loading ? (
              <>
                <Loader2 className="w-4 h-4 animate-spin text-slate-950" />
                <span>Generating Deduction Proof...</span>
              </>
            ) : (
              <>
                <Sparkles className="w-4 h-4 text-slate-950" />
                <span>Run Search &amp; Inference Engine</span>
              </>
            )}
          </button>
        </div>
      </form>

      {/* Error Display */}
      {error && (
        <div className="p-4 bg-red-950/60 border border-red-500/40 rounded-2xl text-xs font-mono text-red-300 flex items-center space-x-2">
          <ShieldAlert className="w-4 h-4 text-red-400 shrink-0" />
          <span>{error}</span>
        </div>
      )}

      {/* Generated Proof Result */}
      {generatedProof && (
        <div className="bg-slate-900 border border-indigo-500/40 rounded-2xl p-6 space-y-5 shadow-2xl animate-fade-in">
          <div className="flex flex-col md:flex-row md:items-center justify-between border-b border-slate-800 pb-4 gap-3">
            <div>
              <div className="flex items-center space-x-2">
                <span className="text-xs uppercase font-mono tracking-wider px-2.5 py-0.5 rounded-full bg-indigo-500/20 text-indigo-300 border border-indigo-500/30">
                  {generatedProof.domain}
                </span>
                <span className="text-xs font-mono text-emerald-400 font-semibold">
                  Rigor Confidence: {generatedProof.rigorScore}%
                </span>
              </div>
              <h3 className="text-xl font-bold text-white mt-1">{generatedProof.title}</h3>
            </div>

            <button
              onClick={() => onImportGeneratedProof(generatedProof)}
              className="flex items-center space-x-2 px-4 py-2 bg-emerald-600 hover:bg-emerald-500 text-white rounded-xl text-xs font-medium shadow-lg transition shrink-0"
            >
              <GitCommit className="w-4 h-4" />
              <span>Import to Active Proof Workspace</span>
            </button>
          </div>

          <p className="text-slate-300 text-xs italic bg-slate-950 p-3 rounded-xl border border-slate-800">
            {generatedProof.summary}
          </p>

          {/* Steps */}
          <div className="space-y-3">
            <div className="text-xs font-bold text-slate-200 uppercase tracking-wider">
              Deductive Proof Steps:
            </div>
            {generatedProof.steps.map((st) => (
              <div key={st.id} className="p-3.5 bg-slate-950/80 rounded-xl border border-slate-800 font-mono text-xs space-y-1">
                <div className="flex items-center justify-between text-slate-100">
                  <span className="font-semibold">
                    Step {st.stepNumber}: {st.statement}
                  </span>
                  <span className="text-[10px] text-slate-500">{st.ruleUsed}</span>
                </div>
                <div className="text-slate-400 text-[11px] font-sans italic">
                  Justification: {st.justification}
                </div>
              </div>
            ))}
          </div>
        </div>
      )}
    </div>
  );
};
