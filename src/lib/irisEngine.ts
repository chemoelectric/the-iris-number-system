import {
  IrisZetaPoint,
  IrisPrimePoint,
  IrisAxiom,
  CgaMultivector,
  DiscreteSpectrumNumber,
  MaxEntState,
  TheoremProof,
} from '../types';

// ==========================================
// 1. EXACT 64-BLADE 6D CONFORMAL GEOMETRIC ALGEBRA (CGA) ENGINE
// Canonical generators: {e_1, e_2, e_3, e_4, e_⊙, e_∞}
// Metric: e_1^2 = e_2^2 = e_3^2 = 1, e_4^2 = 0,
//         e_⊙^2 = e_∞^2 = 0, e_⊙ · e_∞ = -1
// ==========================================

const CGA_DIM = 6;
const CGA_SIZE = 1 << CGA_DIM; // 64 blades

const CANONICAL_GEN_LABELS = ['e₁', 'e₂', 'e₃', 'e₄', 'e_⊙', 'e_∞'] as const;

export const CGA_BLADE_NAMES: string[] = Array.from({ length: CGA_SIZE }, (_, mask) => {
  if (mask === 0) return '1';
  const parts: string[] = [];
  for (let bit = 0; bit < CGA_DIM; bit++) {
    if ((mask & (1 << bit)) !== 0) {
      parts.push(CANONICAL_GEN_LABELS[bit]);
    }
  }
  return parts.join('∧');
});

function popcount6(x: number): number {
  let c = 0;
  let v = x & 0x3f;
  while (v !== 0) {
    c += v & 1;
    v >>= 1;
  }
  return c;
}

export const CGA_BLADE_GRADES: number[] = Array.from({ length: CGA_SIZE }, (_, mask) =>
  popcount6(mask)
);

// Precomputed internal orthogonal multiplication table (64 x 64)
// Internal orthogonal metric on bits 0..5: (+1, +1, +1, 0, +1, -1)
const DIAG_SIGN_TABLE = new Int8Array(CGA_SIZE * CGA_SIZE);

(function initDiagTable() {
  for (let a = 0; a < CGA_SIZE; a++) {
    for (let b = 0; b < CGA_SIZE; b++) {
      const common = a & b;
      // Bit 3 is e_4 with e_4^2 = 0
      if ((common & (1 << 3)) !== 0) {
        DIAG_SIGN_TABLE[a * CGA_SIZE + b] = 0;
        continue;
      }
      // Count swaps needed to move bits of b past higher bits of a
      let swaps = 0;
      for (let j = 0; j < CGA_DIM; j++) {
        if ((b & (1 << j)) !== 0) {
          swaps += popcount6(a >> (j + 1));
        }
      }
      let sign = (swaps & 1) === 1 ? -1 : 1;
      // Bit 5 is internal negative-square orthogonal generator (square = -1)
      if ((common & (1 << 5)) !== 0) {
        sign = -sign;
      }
      DIAG_SIGN_TABLE[a * CGA_SIZE + b] = sign;
    }
  }
})();

function canonicalToInternal(canon: readonly number[]): Float64Array {
  const diag = new Float64Array(CGA_SIZE);
  for (let low = 0; low < 16; low++) {
    const c00 = canon[low];
    const c01 = canon[low | 16]; // e_⊙ = -0.5 e_+ + 0.5 e_-
    const c10 = canon[low | 32]; // e_∞ = e_+ + e_-
    const c11 = canon[low | 48]; // e_⊙ ∧ e_∞ = - e_+ ∧ e_-

    if (c00 !== 0) diag[low] += c00;
    if (c01 !== 0) {
      diag[low | 16] += -0.5 * c01;
      diag[low | 32] += 0.5 * c01;
    }
    if (c10 !== 0) {
      diag[low | 16] += c10;
      diag[low | 32] += c10;
    }
    if (c11 !== 0) diag[low | 48] += -c11;
  }
  return diag;
}

function internalToCanonical(diag: Float64Array): number[] {
  const canon = new Array<number>(CGA_SIZE).fill(0);
  for (let low = 0; low < 16; low++) {
    const d00 = diag[low];
    const d01 = diag[low | 16]; // e_+ = -e_⊙ + 0.5 e_∞
    const d10 = diag[low | 32]; // e_- = +e_⊙ + 0.5 e_∞
    const d11 = diag[low | 48]; // e_+ ∧ e_- = - e_⊙ ∧ e_∞

    if (d00 !== 0) canon[low] += d00;
    if (d01 !== 0) {
      canon[low | 16] += -d01;
      canon[low | 32] += 0.5 * d01;
    }
    if (d10 !== 0) {
      canon[low | 16] += d10;
      canon[low | 32] += 0.5 * d10;
    }
    if (d11 !== 0) canon[low | 48] += -d11;
  }
  // Clean floating-point noise below 1e-13
  for (let i = 0; i < CGA_SIZE; i++) {
    if (Math.abs(canon[i]) < 1e-13) canon[i] = 0;
  }
  return canon;
}

export function cgaFromBlades(bladesInput: readonly number[], label?: string): CgaMultivector {
  const blades = new Array<number>(CGA_SIZE).fill(0);
  const len = Math.min(bladesInput.length, CGA_SIZE);
  for (let i = 0; i < len; i++) {
    const v = bladesInput[i] || 0;
    blades[i] = Math.abs(v) < 1e-13 ? 0 : v;
  }

  return {
    blades,
    scalar: blades[0],
    e1: blades[1],
    e2: blades[2],
    e3: blades[4],
    e4: blades[8],
    eOdot: blades[16],
    eInf: blades[32],
    e12: blades[3],
    e23: blades[6],
    // e_3 ∧ e_1 = - (e_1 ∧ e_3), where mask 5 is e_1 ∧ e_3
    e31: -blades[5],
    e14: blades[9],
    e24: blades[10],
    e34: blades[12],
    e1Odot: blades[17],
    e2Odot: blades[18],
    e3Odot: blades[20],
    e1Inf: blades[33],
    e2Inf: blades[34],
    e3Inf: blades[36],
    e4Odot: blades[24],
    e4Inf: blades[40],
    eOdotInf: blades[48],
    e123: blades[7],
    e124: blades[11],
    e234: blades[14],
    // e_3 ∧ e_1 ∧ e_4 = - (e_1 ∧ e_3 ∧ e_4), mask 13 is e_1 ∧ e_3 ∧ e_4
    e314: -blades[13],
    pseudoscalar: blades[63],
    label,
  };
}

export function createZeroCga(label?: string): CgaMultivector {
  return cgaFromBlades(new Array<number>(CGA_SIZE).fill(0), label);
}

export function cgaFromTerms(
  terms: Partial<Omit<CgaMultivector, 'blades' | 'label'>>,
  label?: string
): CgaMultivector {
  const b = new Array<number>(CGA_SIZE).fill(0);
  if (terms.scalar) b[0] = terms.scalar;
  if (terms.e1) b[1] = terms.e1;
  if (terms.e2) b[2] = terms.e2;
  if (terms.e3) b[4] = terms.e3;
  if (terms.e4) b[8] = terms.e4;
  if (terms.eOdot) b[16] = terms.eOdot;
  if (terms.eInf) b[32] = terms.eInf;
  if (terms.e12) b[3] = terms.e12;
  if (terms.e23) b[6] = terms.e23;
  if (terms.e31) b[5] = -terms.e31;
  if (terms.e14) b[9] = terms.e14;
  if (terms.e24) b[10] = terms.e24;
  if (terms.e34) b[12] = terms.e34;
  if (terms.e1Odot) b[17] = terms.e1Odot;
  if (terms.e2Odot) b[18] = terms.e2Odot;
  if (terms.e3Odot) b[20] = terms.e3Odot;
  if (terms.e1Inf) b[33] = terms.e1Inf;
  if (terms.e2Inf) b[34] = terms.e2Inf;
  if (terms.e3Inf) b[36] = terms.e3Inf;
  if (terms.e4Odot) b[24] = terms.e4Odot;
  if (terms.e4Inf) b[40] = terms.e4Inf;
  if (terms.eOdotInf) b[48] = terms.eOdotInf;
  if (terms.e123) b[7] = terms.e123;
  if (terms.e124) b[11] = terms.e124;
  if (terms.e234) b[14] = terms.e234;
  if (terms.e314) b[13] = -terms.e314;
  if (terms.pseudoscalar) b[63] = terms.pseudoscalar;
  return cgaFromBlades(b, label);
}

// Quaternion subalgebra embedding matching Volume III:
// i = -e_2 e_3, j = -e_3 e_1, k = -e_1 e_2  =>  i^2 = j^2 = k^2 = i j k = -1, i j = k
export function createQuaternionCga(w: number, i: number, j: number, k: number): CgaMultivector {
  return cgaFromTerms({
    scalar: w,
    e23: -i,
    e31: -j,
    e12: -k,
  });
}

export function extractQuaternionCga(mv: CgaMultivector): {
  w: number;
  i: number;
  j: number;
  k: number;
} {
  return {
    w: mv.scalar,
    i: -mv.e23,
    j: -mv.e31,
    k: -mv.e12,
  };
}

export function createComplexCga(re: number, im: number): CgaMultivector {
  return cgaFromTerms({
    scalar: re,
    e12: -im,
  });
}

// Conformal null point embedding: P(x) = x + (1/2) ||x||^2 e_∞ + e_⊙  (satisfies P^2 = 0)
export function createConformalPointCga(x: number, y: number, z: number): CgaMultivector {
  const r2 = x * x + y * y + z * z;
  return cgaFromTerms({
    e1: x,
    e2: y,
    e3: z,
    eOdot: 1,
    eInf: 0.5 * r2,
  });
}

// Conformal sphere primitive: S(c, r) = P(c) - (1/2) r^2 e_∞  (satisfies S^2 = r^2)
export function createConformalSphereCga(
  cx: number,
  cy: number,
  cz: number,
  radius: number
): CgaMultivector {
  const c2 = cx * cx + cy * cy + cz * cz;
  return cgaFromTerms({
    e1: cx,
    e2: cy,
    e3: cz,
    eOdot: 1,
    eInf: 0.5 * (c2 - radius * radius),
  });
}

export function addCga(m1: CgaMultivector, m2: CgaMultivector): CgaMultivector {
  const out = new Array<number>(CGA_SIZE);
  for (let i = 0; i < CGA_SIZE; i++) {
    out[i] = m1.blades[i] + m2.blades[i];
  }
  return cgaFromBlades(out);
}

export function subCga(m1: CgaMultivector, m2: CgaMultivector): CgaMultivector {
  const out = new Array<number>(CGA_SIZE);
  for (let i = 0; i < CGA_SIZE; i++) {
    out[i] = m1.blades[i] - m2.blades[i];
  }
  return cgaFromBlades(out);
}

export function scaleCga(m: CgaMultivector, s: number): CgaMultivector {
  const out = new Array<number>(CGA_SIZE);
  for (let i = 0; i < CGA_SIZE; i++) {
    out[i] = m.blades[i] * s;
  }
  return cgaFromBlades(out);
}

// Grade projection <M>_k
export function gradeProjectCga(m: CgaMultivector, grade: number): CgaMultivector {
  const out = new Array<number>(CGA_SIZE).fill(0);
  for (let i = 0; i < CGA_SIZE; i++) {
    if (CGA_BLADE_GRADES[i] === grade) {
      out[i] = m.blades[i];
    }
  }
  return cgaFromBlades(out);
}

// Reversion M†: multiplies grade-k blades by (-1)^(k(k-1)/2)
export function reverseCga(m: CgaMultivector): CgaMultivector {
  const out = new Array<number>(CGA_SIZE);
  for (let i = 0; i < CGA_SIZE; i++) {
    const k = CGA_BLADE_GRADES[i];
    const sign = ((k * (k - 1)) / 2) % 2 === 1 ? -1 : 1;
    out[i] = sign * m.blades[i];
  }
  return cgaFromBlades(out);
}

// Full exact 64-blade Geometric Product A B in 6D CGA
export function multiplyCga(A: CgaMultivector, B: CgaMultivector): CgaMultivector {
  const dA = canonicalToInternal(A.blades);
  const dB = canonicalToInternal(B.blades);
  const dC = new Float64Array(CGA_SIZE);

  for (let i = 0; i < CGA_SIZE; i++) {
    const ai = dA[i];
    if (ai === 0) continue;
    const rowOffset = i * CGA_SIZE;
    for (let j = 0; j < CGA_SIZE; j++) {
      const bj = dB[j];
      if (bj === 0) continue;
      const sign = DIAG_SIGN_TABLE[rowOffset + j];
      if (sign !== 0) {
        dC[i ^ j] += sign * ai * bj;
      }
    }
  }

  return cgaFromBlades(internalToCanonical(dC));
}

// Exact Outer (Wedge) Product A ∧ B (grade-increasing component of geometric product)
export function outerCga(A: CgaMultivector, B: CgaMultivector): CgaMultivector {
  const out = new Array<number>(CGA_SIZE).fill(0);
  for (let i = 0; i < CGA_SIZE; i++) {
    const ai = A.blades[i];
    if (ai === 0) continue;
    for (let j = 0; j < CGA_SIZE; j++) {
      const bj = B.blades[j];
      if (bj === 0 || (i & j) !== 0) continue;
      // Disjoint basis blades: compute commutation swap sign directly
      let swaps = 0;
      for (let bit = 0; bit < CGA_DIM; bit++) {
        if ((j & (1 << bit)) !== 0) {
          swaps += popcount6(i >> (bit + 1));
        }
      }
      const sign = (swaps & 1) === 1 ? -1 : 1;
      out[i | j] += sign * ai * bj;
    }
  }
  return cgaFromBlades(out);
}

// Symmetric Inner (Dot) Product for Grade-k/Grade-l blades: sum over |k - l| projections
export function innerCga(A: CgaMultivector, B: CgaMultivector): CgaMultivector {
  const out = new Array<number>(CGA_SIZE).fill(0);
  for (let k = 0; k <= CGA_DIM; k++) {
    const Ak = gradeProjectCga(A, k);
    let akNonZero = false;
    for (let idx = 0; idx < CGA_SIZE; idx++) {
      if (Ak.blades[idx] !== 0) {
        akNonZero = true;
        break;
      }
    }
    if (!akNonZero) continue;

    for (let l = 0; l <= CGA_DIM; l++) {
      if (k === 0 || l === 0) continue;
      const Bl = gradeProjectCga(B, l);
      let blNonZero = false;
      for (let idx = 0; idx < CGA_SIZE; idx++) {
        if (Bl.blades[idx] !== 0) {
          blNonZero = true;
          break;
        }
      }
      if (!blNonZero) continue;

      const prod = multiplyCga(Ak, Bl);
      const targetGrade = Math.abs(k - l);
      for (let idx = 0; idx < CGA_SIZE; idx++) {
        if (CGA_BLADE_GRADES[idx] === targetGrade) {
          out[idx] += prod.blades[idx];
        }
      }
    }
  }
  return cgaFromBlades(out);
}

// Euclidean coefficient norm (L2 across all 64 canonical blades)
export function cgaNorm(m: CgaMultivector): number {
  let sumSq = 0;
  for (let i = 0; i < CGA_SIZE; i++) {
    sumSq += m.blades[i] * m.blades[i];
  }
  return Math.sqrt(sumSq);
}

// Scalar reverse product <M M†>_0 (metric quadratic form)
export function cgaMetricSquare(m: CgaMultivector): number {
  return multiplyCga(m, reverseCga(m)).scalar;
}

export function formatCgaMultivector(m: CgaMultivector, decimals = 3): string {
  const parts: string[] = [];
  for (let i = 0; i < CGA_SIZE; i++) {
    const val = m.blades[i];
    if (Math.abs(val) < 1e-9) continue;
    const absVal = Math.abs(val).toFixed(decimals).replace(/\.?0+$/, '');
    const signStr = val < 0 ? (parts.length === 0 ? '-' : ' - ') : parts.length === 0 ? '' : ' + ';
    if (i === 0) {
      parts.push(`${signStr}${absVal}`);
    } else {
      const coeff = absVal === '1' ? '' : `${absVal}·`;
      parts.push(`${signStr}${coeff}${CGA_BLADE_NAMES[i]}`);
    }
  }
  return parts.length > 0 ? parts.join('') : '0';
}

// ==========================================
// 2. DISCRETE m-res ARITHMETIC & MAIN SCALE PROJECTION (↓)
// ==========================================

export function createDiscreteSpectrumNumber(
  st: number,
  eps = 0,
  omega = 0
): DiscreteSpectrumNumber {
  return { st, eps, omega };
}
export const createMultiscaleResolutionNumber = createDiscreteSpectrumNumber;
export const createNonstandardNumber = createDiscreteSpectrumNumber;
export const createHyperreal = createDiscreteSpectrumNumber;

// Main Scale Projection (↓): eliminates unresolvable residual terms
export function standardPart(h: DiscreteSpectrumNumber): number {
  return h.st;
}

export function addDiscreteSpectrumNumber(
  h1: DiscreteSpectrumNumber,
  h2: DiscreteSpectrumNumber
): DiscreteSpectrumNumber {
  return {
    st: h1.st + h2.st,
    eps: h1.eps + h2.eps,
    omega: h1.omega + h2.omega,
  };
}
export const addMultiscaleResolutionNumber = addDiscreteSpectrumNumber;
export const addNonstandardNumber = addDiscreteSpectrumNumber;
export const addHyperreal = addDiscreteSpectrumNumber;

export function multiplyDiscreteSpectrumNumber(
  h1: DiscreteSpectrumNumber,
  h2: DiscreteSpectrumNumber
): DiscreteSpectrumNumber {
  // Dual/m-res first-order product with ε^2 = 0 and δ^2 = 0 at leading order,
  // and unit scale pairing ε · ω = 1 when coupling reciprocal scales.
  const st = h1.st * h2.st + h1.eps * h2.omega + h1.omega * h2.eps;
  const eps = h1.st * h2.eps + h1.eps * h2.st;
  const omega = h1.st * h2.omega + h1.omega * h2.st;
  return { st, eps, omega };
}
export const multiplyMultiscaleResolutionNumber = multiplyDiscreteSpectrumNumber;
export const multiplyNonstandardNumber = multiplyDiscreteSpectrumNumber;

// ==========================================
// 3. JAYNESIAN PROBABILITY & MAXENT ENGINE
// ==========================================

export function computeMaxEntDistribution(
  numPoints = 50,
  lambda1 = 0.5,
  lambda2 = 0.2
): MaxEntState[] {
  const states: MaxEntState[] = [];
  let Z = 0;

  for (let i = 0; i < numPoints; i++) {
    const x = (i / (numPoints - 1)) * 10;
    const energy = lambda1 * x + lambda2 * x * x;
    const rawP = Math.exp(-energy);
    Z += rawP;

    states.push({
      x,
      prob: rawP,
      entropy: 0,
      energy,
    });
  }

  for (const st of states) {
    st.prob /= Z;
    st.entropy = st.prob > 0 ? -st.prob * Math.log(st.prob) : 0;
  }

  return states;
}

export function computeJaynesianEntropy(states: MaxEntState[]): number {
  return states.reduce((acc, st) => acc + st.entropy, 0);
}

// ==========================================
// 4. DISCRETE DIRICHLET ETA / ZETA & PRIME SPECTRUM
// ==========================================

// Evaluates ζ(σ + it) via Euler-accelerated finite alternating Dirichlet eta sum:
// η(s) = ∑_{n=1}^N (-1)^(n-1) n^(-s),  ζ(s) = η(s) / (1 - 2^(1 - s))
// Valid across the entire critical strip Re(s) > 0, revealing the actual zeros near
// t ≈ 14.135, 21.022, 25.011, 30.425, 32.935, 37.586.
export function computeIrisZeta(sigma: number, t: number, maxTerms = 48): IrisZetaPoint {
  // Compute alternating Dirichlet eta via Euler/Cohen-Villegas-Zagier-style binomial weights
  // on a finite window of length M = min(maxTerms, 48) for rapid convergence in Re(s) > 0.
  const M = Math.max(12, Math.min(maxTerms, 48));

  // Precompute Borwein-style Chebyshev weights d_k for alternating series
  const d = new Float64Array(M + 1);
  let dSum = 0;
  for (let k = 0; k <= M; k++) {
    // Compute term = M * (M + k - 1)! * 4^k / ((M - k)! * (2k)!) iteratively in log space
    let logTerm = Math.log(M) + k * Math.log(4);
    for (let j = M - k + 1; j <= M + k - 1; j++) {
      logTerm += Math.log(j);
    }
    for (let j = 1; j <= 2 * k; j++) {
      logTerm -= Math.log(j);
    }
    const term = k === 0 ? 1 : Math.exp(logTerm);
    dSum += term;
    d[k] = dSum;
  }
  const dM = d[M];

  let etaRe = 0;
  let etaIm = 0;
  for (let k = 0; k < M; k++) {
    const n = k + 1;
    const weight = ((k & 1) === 0 ? 1 : -1) * (dM - d[k]);
    const mag = Math.pow(n, -sigma);
    const angle = -t * Math.log(n);
    etaRe += weight * mag * Math.cos(angle);
    etaIm += weight * mag * Math.sin(angle);
  }
  etaRe /= dM;
  etaIm /= dM;

  // Divide by (1 - 2^(1 - s)) = (1 - 2^(1 - sigma) * exp(-i t ln 2))
  const twoMag = Math.pow(2, 1 - sigma);
  const twoAngle = -t * Math.LN2;
  const denomRe = 1 - twoMag * Math.cos(twoAngle);
  const denomIm = -twoMag * Math.sin(twoAngle);
  const denomNormSq = denomRe * denomRe + denomIm * denomIm;

  let reVal = 0;
  let imVal = 0;
  if (denomNormSq > 1e-12) {
    reVal = (etaRe * denomRe + etaIm * denomIm) / denomNormSq;
    imVal = (etaIm * denomRe - etaRe * denomIm) / denomNormSq;
  }

  const magnitude = Math.hypot(reVal, imVal);
  const phaseAngle = Math.atan2(imVal, reVal) * (180 / Math.PI);

  return {
    t,
    realPart: reVal,
    imagPart: imVal,
    magnitude,
    phaseAngle,
    isZeroCandidate: t > 5 && magnitude < 0.2,
  };
}

export function isPrimeNumber(n: number): boolean {
  if (n <= 1) return false;
  if (n <= 3) return true;
  if (n % 2 === 0 || n % 3 === 0) return false;
  for (let i = 5; i * i <= n; i += 6) {
    if (n % i === 0 || n % (i + 2) === 0) return false;
  }
  return true;
}

// Generates primes plotted on the Sacks Archimedean spiral (r = √p, θ = 2π√p)
// with exact residue class mod 6 and twin-prime pair classification.
export function generateIrisPrimes(count = 150): IrisPrimePoint[] {
  const points: IrisPrimePoint[] = [];
  let n = 2;
  while (points.length < count) {
    if (isPrimeNumber(n)) {
      const r = Math.sqrt(n);
      const angle = 2 * Math.PI * r;
      const x = parseFloat((r * Math.cos(angle)).toFixed(3));
      const y = parseFloat((r * Math.sin(angle)).toFixed(3));
      const isTwin = isPrimeNumber(n - 2) || isPrimeNumber(n + 2);

      points.push({
        n,
        x,
        y,
        isTwin,
        radius: parseFloat(r.toFixed(3)),
        angle,
        residueMod6: n % 6,
        localDensity: parseFloat((1 / Math.log(n + 1)).toFixed(4)),
      });
    }
    n++;
  }
  return points;
}

// ==========================================
// 5. FOUNDATIONAL AXIOMS OF THE IRIS SYSTEM
// ==========================================

export const DEFAULT_IRIS_AXIOMS: IrisAxiom[] = [
  {
    id: 'ax-0',
    name: 'Primordial Postulate 0 (Operation of Measurement & Main Scale Projection)',
    latex: '\\forall x \\in \\mathcal{D}_{\\text{Iris}}, \\quad x \\equiv \\text{Measurement}(\\text{State}_0, \\text{Step}_x), \\quad (\\downarrow)\\varepsilon = 0',
    domain: 'Tautological Discrete Arithmetic',
    category: 'Fundamental',
    description:
      'Every numerical value arises from a finite operational measurement; unresolvable residual quantities vanish under Main Scale Projection (↓).',
  },
  {
    id: 'ax-1',
    name: 'Axiom of 6D Conformal Geometric Algebra (CGA) Canonical Metric',
    latex: 'e_1^2 = e_2^2 = e_3^2 = 1, \\quad e_4^2 = 0, \\quad e_\\odot^2 = e_\\infty^2 = 0, \\quad e_\\odot \\cdot e_\\infty = -1',
    domain: 'Conformal Geometric Algebra (CGA)',
    category: 'CGA',
    description:
      'Canonical 6D CGA generators {e_1, e_2, e_3, e_4, e_⊙, e_∞} spanning Euclidean 3-space, null causal time (e_4^2 = 0), and the conformal null boundary pair.',
  },
  {
    id: 'ax-2',
    name: 'Axiom of Quaternion Subalgebra Embedding',
    latex: 'i = -e_{23}, \\quad j = -e_{31}, \\quad k = -e_{12} \\implies i^2 = j^2 = k^2 = i j k = -1',
    domain: 'Conformal Geometric Algebra (CGA)',
    category: 'CGA',
    description:
      'Hamilton quaternions H arise directly as the even spatial bivector subalgebra of 6D CGA, mediating exact 3D rotations via rotors R x R†.',
  },
  {
    id: 'ax-3',
    name: 'Axiom of Discrete Measurement Grids G_N',
    latex: '\\mathcal{G}_N = \\left\\{ \\frac{k}{N} \\;\\middle|\\; k \\in \\mathbb{Z}, |k| \\le N^2 \\right\\}, \\quad \\delta = \\frac{1}{N}',
    domain: 'Bounded Rational Algebra',
    category: 'Bounded Rational',
    description:
      'Mathematical constructs representing finite-resolution methods of measurement with grid spacing δ = 1/N over discrete integers (without claiming the plenum itself is a literal lattice).',
  },
  {
    id: 'ax-4',
    name: 'Axiom of Jaynesian Maximum Entropy (MaxEnt) Inference',
    latex: 'P(x) = \\frac{1}{Z} \\exp\\left( -\\sum_{k} \\lambda_k A_k(x) \\right), \\quad S[P] = -\\sum_{x} P(x) \\ln P(x)',
    domain: 'Jaynesian MaxEnt Probability',
    category: 'Jaynesian',
    description:
      'Logical probability assignment maximizing Shannon–Jaynes entropy over finite discrete states subject to testable constraints.',
  },
  {
    id: 'ax-5',
    name: 'Axiom of m-res Discrete Difference Calculus',
    latex: '\\Delta_{\\varepsilon} f(x) = (\\downarrow)\\left(\\frac{f(x + \\varepsilon) - f(x)}{\\varepsilon}\\right)',
    domain: 'Discrete Spectrum Algebra',
    category: 'Differential',
    description:
      'Defines derivatives and finite-difference operators on m-res scales via finite step ratios followed by Main Scale Projection (↓), without continuum limits.',
  },
  {
    id: 'ax-6',
    name: 'Axiom of Finite-Extent Direct Contact Causality',
    latex: '\\text{Interaction}(A, B) \\neq 0 \\implies \\mathcal{H}(A) \\cap \\mathcal{H}(B) \\neq \\emptyset, \\quad v \\le c',
    domain: 'Unified Field Theory (D F = J)',
    category: 'Fundamental',
    description:
      'Physical causation acts solely through local pairwise direct contact of finite-extent field entities in chronological order at finite speed c and finite duration.',
  },
  {
    id: 'ax-7',
    name: 'Axiom of the Master Field Equation',
    latex: 'D F = J, \\quad D = \\nabla + \\frac{1}{c} \\partial_t e_4, \\quad F = \\mathbf{E} + I_3 c \\mathbf{B}',
    domain: 'Unified Field Theory (D F = J)',
    category: 'CGA',
    description:
      'Unifies Maxwell electrodynamics, Poynting stress-energy flux, and wave refraction in 6D CGA without zero-extent particles or unphysical action at a distance.',
  },
];

// ==========================================
// 6. FOUNDATIONAL THEOREMS & DEDUCTIONS
// ==========================================

export const PRESET_THEOREMS: TheoremProof[] = [
  {
    id: 'thm-1',
    title: "Euclid's Infinitude of Discrete Primes (Constructive Finite Product)",
    domain: 'Number Theory',
    hypothesis: 'Let P = {p_1, p_2, ..., p_k} be any finite non-empty set of discrete integer primes in Z+.',
    conclusion: 'There exists a discrete prime q in Z+ not belonging to P, so no finite list exhausts the primes.',
    rigorScore: 100,
    summary:
      'Constructive finite-step proof within discrete Iris arithmetic showing that Q = (∏ p_i) + 1 always admits a prime divisor outside any given finite list.',
    createdAt: '2026-08-01',
    steps: [
      {
        id: 's1',
        stepNumber: 1,
        statement: 'Given any finite set of primes P = {p_1, ..., p_k}, construct the finite integer Q = (p_1 · p_2 · ... · p_k) + 1.',
        ruleUsed: 'Axiom of Discrete Measurement Grids G_N',
        justification: 'Finite products and successor addition (+1) are closed operations in discrete positive integer arithmetic.',
        status: 'valid',
        dependencies: [],
      },
      {
        id: 's2',
        stepNumber: 2,
        statement: 'Since Q ≥ 3, Q has a least integer divisor q > 1 by the finite well-ordering of Z+.',
        ruleUsed: 'Primordial Postulate 0 (Operation of Measurement & Main Scale Projection)',
        justification: 'The set of divisors of Q greater than 1 is finite and non-empty (containing Q itself), so its minimum q is prime.',
        status: 'valid',
        dependencies: [1],
      },
      {
        id: 's3',
        stepNumber: 3,
        statement: 'For every p_i in P, dividing Q by p_i leaves remainder 1, so p_i does not divide Q.',
        ruleUsed: 'Euclidean Division in Z+',
        justification: 'If p_i divided Q and p_i divided ∏ p_j, then p_i would divide Q - ∏ p_j = 1, impossible for p_i ≥ 2.',
        status: 'valid',
        dependencies: [1],
      },
      {
        id: 's4',
        stepNumber: 4,
        statement: 'Therefore q ∉ P, proving that every finite set of primes can be strictly extended by a finite construction.',
        ruleUsed: 'Direct Constructive Deduction',
        justification: 'q is prime and divides Q, whereas no element of P divides Q.',
        status: 'valid',
        dependencies: [2, 3],
      },
    ],
    potentialCounterexamples: ['None; deductive theorem in discrete integer arithmetic.'],
    relatedLemmas: ['Fundamental Theorem of Arithmetic', 'Euclidean Division Algorithm'],
    author: 'System',
  },
  {
    id: 'thm-2',
    title: "Fermat's Equation: CGA Norm for n = 2 & Finite Descent for n = 4",
    domain: 'Number Theory',
    hypothesis: 'Let x, y, z be positive integers in Z+ and consider x^n + y^n = z^n.',
    conclusion:
      'For n = 2, primitive solutions correspond to rational CGA planar vectors; for n = 4, no positive integer solution exists (odd primes p ≥ 3 remain outside internal Iris derivation).',
    rigorScore: 100,
    summary:
      'Rigorous internal derivation matching Volume II: exact Euclidean CGA norm parameterization for n = 2, complete Fermat finite descent for n = 4, and an explicit scope boundary for odd prime exponents p ≥ 3.',
    createdAt: '2026-08-01',
    steps: [
      {
        id: 's1',
        stepNumber: 1,
        statement: 'For n = 2, form spatial vector v = x e_1 + y e_2 in 6D CGA; then v^2 = x^2 + y^2 = z^2 matches the scalar norm square.',
        ruleUsed: 'Axiom of 6D Conformal Geometric Algebra (CGA) Canonical Metric',
        justification: 'Because e_1^2 = e_2^2 = 1 and e_1 e_2 + e_2 e_1 = 0, primitive solutions are parameterized by x = u^2 - v^2, y = 2uv, z = u^2 + v^2.',
        status: 'valid',
        dependencies: [],
      },
      {
        id: 's2',
        stepNumber: 2,
        statement: 'For n = 4, suppose x^4 + y^4 = w^2 has a positive coprime solution with minimal positive integer w.',
        ruleUsed: 'Well-Ordering of Positive Integers Z+',
        justification: 'Any solution to x^4 + y^4 = z^4 yields a solution to the stronger equation x^4 + y^4 = w^2 with w = z^2.',
        status: 'valid',
        dependencies: [1],
      },
      {
        id: 's3',
        stepNumber: 3,
        statement: 'Applying the primitive Pythagorean parameterization twice yields coprime integers a, b, c > 0 with a^4 + b^4 = c^2 and 0 < c < w.',
        ruleUsed: 'Primitive Pythagorean Parameterization (Twice Applied)',
        justification: 'Setting x^2 = u^2 - v^2, y^2 = 2uv, w = u^2 + v^2 forces u = r^2 + s^2, v = 2rs (hence r = a^2, s = b^2, u = c^2) with c ≤ √u < w.',
        status: 'valid',
        dependencies: [1, 2],
      },
      {
        id: 's4',
        stepNumber: 4,
        statement: 'The strict inequality 0 < c < w contradicts minimality of w, proving x^4 + y^4 = z^4 has no positive integer solution.',
        ruleUsed: 'Proof by Finite Descent (Contradiction)',
        justification: 'No infinite strictly decreasing chain exists in Z+. Scope boundary: odd prime exponents p ≥ 3 (Wiles–Taylor modularity) are not yet deduced internally within Iris axioms.',
        status: 'valid',
        dependencies: [3],
      },
    ],
    potentialCounterexamples: [
      'Scope Boundary: Odd prime exponents p ≥ 3 require external modular-forms machinery not yet constructed within Iris axioms.',
    ],
    relatedLemmas: ['Primitive Pythagorean Triple Parameterization', 'Fermat Infinite Descent in Z+'],
    author: 'System',
  },
  {
    id: 'thm-3',
    title: 'Fundamental Theorem of Discrete m-res Calculus via Main Scale Projection',
    domain: 'Discrete Analysis',
    hypothesis: 'Let f be a finite-difference differentiable function evaluated on a discrete measurement grid G_N with step δ = 1/N.',
    conclusion: 'The m-res telescoping sum of discrete differences equals the exact endpoint difference f(b) - f(a) under (↓).',
    rigorScore: 100,
    summary:
      'Proves the discrete Fundamental Theorem of Calculus strictly via finite telescoping sums on measurement grids G_N and Main Scale Projection (↓), without continuum limits.',
    createdAt: '2026-08-01',
    steps: [
      {
        id: 's1',
        stepNumber: 1,
        statement: 'Partition [a, b] on grid G_N into M finite steps x_0 = a, x_k = a + k δ, x_M = b with δ = (b - a)/M.',
        ruleUsed: 'Axiom of Discrete Measurement Grids G_N',
        justification: 'Every finite interval is sampled by finitely many discrete measurement nodes without assuming zero-extent points.',
        status: 'valid',
        dependencies: [],
      },
      {
        id: 's2',
        stepNumber: 2,
        statement: 'Define the forward difference quotient D_δ f(x_k) = (f(x_{k+1}) - f(x_k)) / δ for each k = 0, ..., M - 1.',
        ruleUsed: 'Axiom of m-res Discrete Difference Calculus',
        justification: 'Each quotient is a well-defined finite rational ratio on G_N.',
        status: 'valid',
        dependencies: [1],
      },
      {
        id: 's3',
        stepNumber: 3,
        statement: 'Form the discrete Riemann sum S_M = ∑_{k=0}^{M-1} D_δ f(x_k) · δ = ∑_{k=0}^{M-1} (f(x_{k+1}) - f(x_k)) = f(b) - f(a).',
        ruleUsed: 'Exact Finite Telescoping Identity',
        justification: 'Every interior term f(x_k) cancels algebraically with -f(x_k) in the adjacent summand.',
        status: 'valid',
        dependencies: [2],
      },
      {
        id: 's4',
        stepNumber: 4,
        statement: 'Apply Main Scale Projection (↓): (↓) S_M = f(b) - f(a), eliminating any O(δ) residual quadrature terms.',
        ruleUsed: 'Primordial Postulate 0 (Operation of Measurement & Main Scale Projection)',
        justification: 'Telescoping holds identically at every finite resolution δ, so projection onto the measurement scale preserves exactness.',
        status: 'valid',
        dependencies: [3],
      },
    ],
    potentialCounterexamples: ['None; algebraic identity on every finite partition G_N.'],
    relatedLemmas: ['Discrete Summation by Parts', 'Main Scale Projection Linearity'],
    author: 'System',
  },
  {
    id: 'thm-4',
    title: 'Gravitation as Electromagnetic Wave Refraction from D F = J',
    domain: 'Unified Field Theory (D F = J)',
    hypothesis:
      'Let electromagnetic energy density ρ_E induce an optical refractive index n(r) obeying ∇² ln n(r) = -(4πG/c⁴) ρ_E = -(κ/2) ρ_E around an isolated mass M.',
    conclusion:
      'Outside M, n(r) = exp(GM/(rc²)), wave speed v(r) = c / n(r), and the local refractive acceleration g(r) = -c ∇v = (c²/n) ∇(ln n) satisfies Gauss law ∇·g = -4πG ρ_m.',
    rigorScore: 100,
    summary:
      'Derives Newtonian gravitational acceleration and Gauss law directly from electromagnetic wave speed refraction v(r) = c/n(r) with consistent sign and dimensional scaling.',
    createdAt: '2026-08-01',
    steps: [
      {
        id: 's1',
        stepNumber: 1,
        statement: 'Start from the susceptibility Poisson relation ∇² ln n(r) = -(4πG / c⁴) ρ_E with ρ_E = ρ_m c².',
        ruleUsed: 'Axiom of the Master Field Equation',
        justification: 'The logarithmic index field satisfies a linear Poisson equation sourced by local mass-energy density ρ_E.',
        status: 'valid',
        dependencies: [],
      },
      {
        id: 's2',
        stepNumber: 2,
        statement: 'Integrate spherically outside radius R of mass M: ln n(r) = GM / (r c²), so n(r) = exp(GM / (r c²)) ≈ 1 + GM / (r c²).',
        ruleUsed: 'Spherical Green Function Integration',
        justification: 'Boundary condition n(r) → 1 for large r uniquely fixes the exterior solution.',
        status: 'valid',
        dependencies: [1],
      },
      {
        id: 's3',
        stepNumber: 3,
        statement: 'Compute local wave speed v(r) = c / n(r) and its gradient ∇v(r) = -v ∇(ln n) = (GM / (r² c)) r̂ (in weak field).',
        ruleUsed: 'Axiom of m-res Discrete Difference Calculus',
        justification: 'Because n(r) increases inward toward M, v(r) decreases inward and ∇v points radially outward.',
        status: 'valid',
        dependencies: [2],
      },
      {
        id: 's4',
        stepNumber: 4,
        statement: 'Identify gravitational acceleration g(r) = -c ∇v(r) = (c² / n) ∇(ln n) ≈ -(GM / r²) r̂, yielding ∇·g = c² ∇² ln n = -4πG ρ_m.',
        ruleUsed: 'Heaviside–Maxwell Stress-Energy & Refractive Wave Front Bending',
        justification: 'Wave packets refract toward higher refractive index (lower speed), recovering the exact inverse-square inward attraction and Gauss divergence law.',
        status: 'valid',
        dependencies: [1, 3],
      },
    ],
    potentialCounterexamples: [
      'Conclusion Pending New Information: Strong-field nonlinear self-energy terms require higher-order analysis beyond weak-field linearization.',
    ],
    relatedLemmas: ['Poynting Momentum Flux Conservation', 'Effective Optical Deflection Index n_eff ≈ 1 + 2GM/(rc²)'],
    author: 'System',
  },
  {
    id: 'thm-5',
    title: 'Jaynesian Maximum Entropy Canonical Distribution',
    domain: 'Jaynesian MaxEnt Probability',
    hypothesis:
      'Let {x_1, ..., x_M} be a finite discrete state space with testable mean constraint ∑ P_i E_i = <E> and normalization ∑ P_i = 1.',
    conclusion:
      'The unique probability assignment maximizing Shannon–Jaynes entropy S[P] = -∑ P_i ln P_i is P_i = exp(-β E_i) / Z(β).',
    rigorScore: 100,
    summary:
      'Derives the canonical exponential distribution purely by constrained entropy maximization over a finite discrete sample space via Lagrange multipliers and Gibbs inequality.',
    createdAt: '2026-08-01',
    steps: [
      {
        id: 's1',
        stepNumber: 1,
        statement: 'Form the constrained functional L[P, α, β] = -∑ P_i ln P_i - α(∑ P_i - 1) - β(∑ P_i E_i - <E>).',
        ruleUsed: 'Axiom of Jaynesian Maximum Entropy (MaxEnt) Inference',
        justification: 'Lagrange multipliers α and β enforce normalization and testable mean energy without adding unstated assumptions.',
        status: 'valid',
        dependencies: [],
      },
      {
        id: 's2',
        stepNumber: 2,
        statement: 'Set stationary condition ∂L/∂P_i = -(ln P_i + 1) - α - β E_i = 0, giving P_i* = exp(-β E_i) / Z(β) with Z(β) = ∑ exp(-β E_j).',
        ruleUsed: 'Stationarity of Constrained Entropy',
        justification: 'Normalization ∑ P_i* = 1 fixes exp(1 + α) = Z(β).',
        status: 'valid',
        dependencies: [1],
      },
      {
        id: 's3',
        stepNumber: 3,
        statement: 'For any other distribution Q satisfying ∑ Q_i = 1 and ∑ Q_i E_i = <E>, compute S[P*] - S[Q] = ∑ Q_i ln(Q_i / P_i*) ≥ 0.',
        ruleUsed: 'Gibbs / Kullback–Leibler Non-Negativity Inequality',
        justification: 'Since ln(u) ≤ u - 1 with equality iff u = 1, D_KL(Q || P*) ≥ 0 and vanishes uniquely when Q = P*.',
        status: 'valid',
        dependencies: [2],
      },
    ],
    potentialCounterexamples: ['None; strict concavity of finite-sum entropy guarantees uniqueness.'],
    relatedLemmas: ['Gibbs Inequality', 'Partition Function Cumulant Identity -∂(ln Z)/∂β = <E>'],
    author: 'System',
  },
  {
    id: 'thm-6',
    title: 'Isothermal Direct Field Transduction & Equilibrium Detailed Balance',
    domain: 'Unified Field Theory (D F = J)',
    hypothesis:
      'Let an isothermal transducer operate at uniform temperature T within a discrete electromagnetic field environment obeying D F = J and Jaynesian MaxEnt.',
    conclusion:
      'Net electrical work output requires an external free-energy or directed Poynting flux gradient; passive equilibrium rectification at ΔT = 0 yields strictly zero net power.',
    rigorScore: 100,
    summary:
      'Matches Volume IV Chapter on Direct Non-Thermal Field Power Generation: proves exact Gibbs free-energy isothermal transduction (W_elec ≤ -ΔG) and rules out passive equilibrium ratchets by detailed balance.',
    createdAt: '2026-08-01',
    steps: [
      {
        id: 's1',
        stepNumber: 1,
        statement: 'In thermal equilibrium at uniform T, MaxEnt assigns P(x) = Z⁻¹ exp(-E(x)/(k_B T)) to every discrete field and lattice microstate.',
        ruleUsed: 'Axiom of Jaynesian Maximum Entropy (MaxEnt) Inference',
        justification: 'No directional energy gradient exists when all boundaries share temperature T and zero external driving flux.',
        status: 'valid',
        dependencies: [],
      },
      {
        id: 's2',
        stepNumber: 2,
        statement: 'Under symmetric pairwise contact transitions, detailed balance P_i W_{i→j} = P_j W_{j→i} enforces zero net rectified current <I> = 0.',
        ruleUsed: 'Axiom of Finite-Extent Direct Contact Causality',
        justification: 'Any nonlinear diode or asymmetric junction at equilibrium develops counterbalancing thermal fluctuations that cancel average drift.',
        status: 'valid',
        dependencies: [1],
      },
      {
        id: 's3',
        stepNumber: 3,
        statement: 'With an external chemical or electromagnetic free-energy supply (ΔG < 0 or incident Poynting flux S_in), isothermal work obeys P_out ≤ -dG/dt + ∮ S_in · dA.',
        ruleUsed: 'Axiom of the Master Field Equation',
        justification: 'Galvanic/fuel cells and directed wave-packet rectifiers bypass Carnot thermal cycles because they convert ordered free energy directly without intermediate thermalization.',
        status: 'valid',
        dependencies: [2],
      },
    ],
    potentialCounterexamples: ['None; universal conservation bound derived from D F = J and MaxEnt equilibrium symmetry.'],
    relatedLemmas: ['Poynting Energy Conservation Theorem', 'Gibbs Free-Energy Isothermal Bound'],
    author: 'System',
  },
];
