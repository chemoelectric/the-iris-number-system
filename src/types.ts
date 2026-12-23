// Iris Number System Core Types

// 6D Conformal Geometric Algebra (CGA) Multivector (full 64-blade algebra)
// Canonical generators: {e_1, e_2, e_3, e_4, e_⊙, e_∞}
// Metric: e_1^2 = e_2^2 = e_3^2 = 1, e_4^2 = 0, e_⊙^2 = e_∞^2 = 0, e_⊙ · e_∞ = -1
export interface CgaMultivector {
  // Full canonical 64-element blade array indexed by 6-bit mask:
  // bit 0: e_1, bit 1: e_2, bit 2: e_3, bit 3: e_4, bit 4: e_⊙, bit 5: e_∞
  blades: number[];
  scalar: number; // Grade 0 (mask 0)
  e1: number; e2: number; e3: number; e4: number; eOdot: number; eInf: number; // Grade 1
  e12: number; e23: number; e31: number; e14: number; e24: number; e34: number;
  e1Odot: number; e2Odot: number; e3Odot: number; e1Inf: number; e2Inf: number; e3Inf: number;
  e4Odot: number; e4Inf: number; eOdotInf: number; // Grade 2 (note e31 = e_3 ∧ e_1 = -e_1 ∧ e_3)
  e123: number; e124: number; e234: number; e314: number; // Selected Grade 3 blades
  pseudoscalar: number; // Grade 6 (mask 63: e_1 ∧ e_2 ∧ e_3 ∧ e_4 ∧ e_⊙ ∧ e_∞)
  label?: string;
}

// Discrete m-res Number: x = st + a * ε + b * δ  (nilpotent residual ε^2 = 0, grid step δ = 1/N)
export interface DiscreteSpectrumNumber {
  st: number; // Main scale (↓) component
  eps: number; // Nilpotent residual coefficient ε
  omega: number; // Grid resolution scale coefficient δ = 1/N
  label?: string;
}
export type MultiscaleResolutionNumber = DiscreteSpectrumNumber;
export type NonstandardNumber = MultiscaleResolutionNumber;
export type HyperrealNumber = DiscreteSpectrumNumber;

// Jaynesian MaxEnt Probability Distribution Point
export interface MaxEntState {
  x: number;
  prob: number; // P(x) = (1/Z) exp(- sum lambda_k A_k(x))
  entropy: number; // - P(x) ln P(x)
  energy: number;
}

export type IrisDomain =
  | 'Tautological Discrete Arithmetic'
  | 'Discrete Spectrum Algebra'
  | 'Conformal Geometric Algebra (CGA)'
  | 'Jaynesian MaxEnt Probability'
  | 'Bounded Rational Algebra'
  | 'Spectral Topology'
  | 'Unified Field Theory (D F = J)'
  | 'Number Theory'
  | 'Discrete Analysis'
  | 'Abstract Algebra';

export interface IrisAxiom {
  id: string;
  name: string;
  latex: string;
  domain: IrisDomain;
  description: string;
  category:
    | 'Fundamental'
    | 'CGA'
    | 'Jaynesian'
    | 'Bounded Rational'
    | 'Duality'
    | 'Convergence'
    | 'Modular'
    | 'Differential';
}

export interface DeductionStep {
  id: string;
  stepNumber: number;
  statement: string;
  ruleUsed: string;
  justification: string;
  status: 'valid' | 'invalid' | 'hypothetical' | 'pending';
  dependencies: number[];
  notes?: string;
}

export interface TheoremProof {
  id: string;
  title: string;
  domain: IrisDomain;
  hypothesis: string;
  conclusion: string;
  rigorScore: number; // 0 - 100
  summary: string;
  steps: DeductionStep[];
  potentialCounterexamples?: string[];
  relatedLemmas?: string[];
  author?: 'System' | 'Inference Engine' | 'User';
  createdAt: string;
}

export interface IrisZetaPoint {
  t: number; // Im(s) parameter
  realPart: number;
  imagPart: number;
  magnitude: number;
  phaseAngle: number; // in degrees
  isZeroCandidate?: boolean;
}

export interface IrisPrimePoint {
  n: number;
  x: number;
  y: number;
  isTwin: boolean;
  radius: number;
  angle: number;
  residueMod6: number;
  localDensity: number;
}

export interface TextbookSection {
  id: string;
  title: string;
  contentAsciiDoc: string;
  subsections?: { id: string; title: string; contentAsciiDoc: string }[];
}

export interface TextbookChapter {
  id: string;
  title: string;
  summary?: string;
  sections: TextbookSection[];
}

export interface Textbook {
  id: string;
  title: string;
  subtitle?: string;
  author: string;
  version: string;
  lastUpdated: string;
  description: string;
  filename?: string;
  chapters: TextbookChapter[];
}

export interface ActiveView {
  tab:
    | 'textbook'
    | 'deduction'
    | 'sandbox'
    | 'spectral'
    | 'assistant'
    | 'library'
    | 'axioms'
    | 'aerodynamics';
}
