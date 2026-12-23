import express from "express";
import path from "path";
import { createServer as createViteServer } from "vite";
import { GoogleGenAI } from "@google/genai";
import dotenv from "dotenv";
import {
  getGitHubStatus,
  previewWorkspaceChanges,
  pushWorkspaceToGitHub,
} from "./githubSync";

dotenv.config();

async function startServer() {
  const app = express();
  const PORT = 3000;

  app.use(express.json());

  const requireLocalhostOnly = (
    req: express.Request,
    res: express.Response,
    next: express.NextFunction
  ) => {
    const remoteAddr = req.socket?.remoteAddress || "";
    const isLoopback =
      remoteAddr === "127.0.0.1" ||
      remoteAddr === "::1" ||
      remoteAddr === "::ffff:127.0.0.1";
    const hostHeader = req.headers.host || "";
    const isLocalHostHeader =
      hostHeader === `localhost:${PORT}` || hostHeader === `127.0.0.1:${PORT}`;
    const hasProxyHeaders = Boolean(
      req.headers["x-forwarded-for"] ||
        req.headers["x-forwarded-host"] ||
        req.headers["forwarded"]
    );
    if (!isLoopback || !isLocalHostHeader || hasProxyHeaders) {
      return res.status(403).json({ error: "Forbidden: localhost access only." });
    }
    return next();
  };

  app.get("/api/github/status", requireLocalhostOnly, async (_req, res) => {
    try {
      const status = await getGitHubStatus();
      return res.json(status);
    } catch (err: any) {
      return res.status(500).json({ error: err?.message || "Failed to check GitHub status." });
    }
  });

  app.get("/api/github/diff", requireLocalhostOnly, async (req, res) => {
    try {
      const branch = typeof req.query.branch === "string" ? req.query.branch : "main";
      const diff = await previewWorkspaceChanges(branch);
      return res.json(diff);
    } catch (err: any) {
      return res.status(400).json({ error: err?.message || "Failed to inspect workspace diff." });
    }
  });

  app.post("/api/github/push", requireLocalhostOnly, async (req, res) => {
    try {
      const { branch, message } = req.body || {};
      const result = await pushWorkspaceToGitHub(branch || "main", message || "");
      return res.json(result);
    } catch (err: any) {
      return res.status(400).json({ error: err?.message || "Failed to push to GitHub." });
    }
  });

  // Initialize Gemini client lazily/safely
  const getGenAI = () => {
    const apiKey = process.env.GEMINI_API_KEY;
    if (!apiKey) {
      throw new Error("GEMINI_API_KEY environment variable is missing.");
    }
    return new GoogleGenAI({
      apiKey,
      httpOptions: {
        headers: {
          "User-Agent": "aistudio-build",
        },
      },
    });
  };

  // API Endpoint for Search & Inference Engine Iris Deduction & Proof Generation
  app.post("/api/gemini/deduce", async (req, res) => {
    try {
      const { conjecture, domain, proofType, rigorLevel, currentSteps } = req.body;

      if (!conjecture) {
        return res.status(400).json({ error: "Conjecture or statement is required." });
      }

      const ai = getGenAI();

      const systemInstruction = `
You are a search-and-inference engine specializing in the Iris Number System (INS).
The Iris Number System is a constructive mathematical and physical framework unifying discrete arithmetic, 6D Conformal Geometric Algebra (CGA) over canonical generators {e_1, e_2, e_3, e_4, e_⊙, e_∞}, Jaynesian logical (Maximum Entropy / MaxEnt) probability, Multiscale Resolution Analysis (m-res) on discrete measurement grids G_N, quaternion bivector subalgebras, and the Unified Field Theory (Master Field Equation D F = J, Newton's laws of motion, gravitation as electromagnetic wave refraction, Maxwell electrodynamics without "photons", direct contact causality, isothermal transduction, and conservation laws).

Core Axiomatic Pillars:
1. 6D Conformal Geometric Algebra (CGA): Canonical generators {e_1, e_2, e_3, e_4, e_⊙, e_∞}, where e_1^2 = e_2^2 = e_3^2 = 1, e_4^2 = 0 (null causal time), and e_⊙^2 = e_∞^2 = 0 with e_⊙ · e_∞ = -1. Keep any internal diagonal basis strictly hidden from exposition. Quaternions H are embedded as spatial bivectors i = -e_23, j = -e_31, k = -e_12 (satisfying i^2 = j^2 = k^2 = ijk = -1).
2. Primordial Postulate 0 & m-res Measurement Grids: Numerical quantities arise from finite operations of measurement. Discrete grids G_N are mathematical constructs representing methods of measurement (not literal claims about the structure of the physical plenum). Unresolvable residual terms vanish under Main Scale Projection (↓) without unphysical continuum limits.
3. Jaynesian MaxEnt Probability: Logical probability distributions P(x) = (1/Z) exp(- sum λ_k A_k(x)) maximize discrete entropy S[P] = - sum P ln P under testable constraints. Distinguish sharply between a Jaynesian MaxEnt expectation (a plausible inductive/abductive inference) and a deductive theorem proved from closed explicit axioms. Never conflate positive expected value with a deterministic proof of an open conjecture.
4. Unified Field Theory: Newton's laws, Maxwell wave electrodynamics D F = J, gravitation as wave refraction, and local pairwise direct contact at finite speed c and finite duration. Avoid banned continuum/instantaneous/photon/light-cone/aperture terminology.

CRITICAL DIRECTIVE: Stay strictly within the Iris Number System foundations. If a theorem (such as Fermat's Last Theorem for odd prime exponents p ≥ 3, Twin Prime infinitude, or Legendre's conjecture) requires external machinery or remains open to deterministic internal proof, state that scope boundary explicitly rather than fabricating a tautology.

Return your response in structured JSON with the following schema:
{
  "title": "Title of the Theorem / Deduction",
  "domain": "${domain || "Number Theory"}",
  "hypothesis": "Formal mathematical statement of assumptions",
  "conclusion": "Formal mathematical statement of conclusion",
  "rigorScore": 95,
  "summary": "High-level summary and explicit scope status (Theorem vs. Conclusion Pending New Information)",
  "steps": [
    {
      "stepNumber": 1,
      "statement": "Mathematical expression or proposition",
      "ruleUsed": "Axiom/Lemma name (e.g. 6D CGA Canonical Metric, Primordial Postulate 0, Jaynesian MaxEnt, Main Scale Projection)",
      "justification": "Detailed explanation of why this step follows logically from previous steps or axioms",
      "status": "valid"
    }
  ],
  "potentialCounterexamples": ["Description of edge cases or scope boundaries if any"],
  "relatedLemmas": ["List of auxiliary lemmas derived during this deduction"]
}
`;

      const prompt = `
Generate a formal deduction for the following query:
Proposition: "${conjecture}"
Domain: ${domain || "Number Theory"}
Proof Technique: ${proofType || "Constructive Deduction"}
Rigor Level: ${rigorLevel || "Rigorous Formal Proof"}

${currentSteps && currentSteps.length > 0 ? `Existing partial proof steps:\n${JSON.stringify(currentSteps)}` : ""}

Use canonical 6D Conformal Geometric Algebra notation {e_1, e_2, e_3, e_4, e_⊙, e_∞}, Main Scale Projection (↓), discrete measurement grids G_N, and Jaynesian MaxEnt inference where applicable.
`;

      const response = await ai.models.generateContent({
        model: "gemini-helium",
        contents: prompt,
        config: {
          systemInstruction,
          responseMimeType: "application/json",
        },
      });

      const jsonText = response.text || "{}";
      const parsedData = JSON.parse(jsonText);

      return res.json({ success: true, proof: parsedData });
    } catch (err: any) {
      console.error("Gemini deduction error:", err);
      return res.status(500).json({
        error: err.message || "Failed to generate mathematical deduction via inference engine.",
      });
    }
  });

  // API Endpoint for Step Verification
  app.post("/api/gemini/verify-step", async (req, res) => {
    try {
      const { stepStatement, previousSteps, domain } = req.body;

      const ai = getGenAI();

      const prompt = `
In the Iris Number System (${domain || "Number Theory"}), strictly grounded in 6D Conformal Geometric Algebra (CGA) over canonical generators {e_1, e_2, e_3, e_4, e_⊙, e_∞}, Primordial Postulate 0, discrete measurement grids G_N, Jaynesian MaxEnt inference, and the Unified Field Theory (D F = J, Newton's laws, Maxwell electrodynamics, conservation laws), check the logical validity of the following proposed proof step:
Proposed Step: "${stepStatement}"
Previous Valid Steps: ${JSON.stringify(previousSteps || [])}

Do not accept invalid conflations of probabilistic expectations with deterministic proofs.
Return JSON format:
{
  "isValid": true/false,
  "confidence": 0.95,
  "explanation": "Detailed mathematical feedback on the validity or flaw in the step.",
  "suggestedCorrection": "Optional corrected statement if invalid"
}
`;

      const response = await ai.models.generateContent({
        model: "gemini-helium",
        contents: prompt,
        config: {
          responseMimeType: "application/json",
        },
      });

      const parsed = JSON.parse(response.text || "{}");
      return res.json({ success: true, result: parsed });
    } catch (err: any) {
      console.error("Step verification error:", err);
      return res.status(500).json({ error: err.message || "Verification failed." });
    }
  });

  // API endpoint for dynamic synchronized AsciiDoc textbook download
  app.get(["/Iris_Number_System.adoc", "/public/Iris_Number_System.adoc"], async (req, res) => {
    try {
      const { generateFullAsciiDoc } = await import("./src/data/textbookData");
      const adoc = generateFullAsciiDoc();
      res.setHeader("Content-Type", "text/plain; charset=utf-8");
      res.setHeader("Content-Disposition", 'inline; filename="Iris_Number_System.adoc"');
      return res.send(adoc);
    } catch (err: any) {
      console.error("Textbook adoc serving error:", err);
      return res.status(500).send("Error serving textbook adoc.");
    }
  });

  // Direct download endpoint for backup archive
  app.get(["/download-backup", "/api/download-backup"], (req, res) => {
    try {
      const backupPath = path.join(process.cwd(), "public", "iris_number_system_complete_backup.tar.gz");
      res.setHeader("Content-Type", "application/gzip");
      res.setHeader("Content-Disposition", 'attachment; filename="iris_number_system_complete_backup.tar.gz"');
      return res.sendFile(backupPath);
    } catch (err: any) {
      console.error("Backup serving error:", err);
      return res.status(500).send("Error serving backup archive.");
    }
  });

  // Vite middleware in development mode
  if (process.env.NODE_ENV !== "production") {
    const vite = await createViteServer({
      server: { middlewareMode: true, hmr: false },
      appType: "spa",
    });
    app.use(vite.middlewares);
  } else {
    const distPath = path.join(process.cwd(), "dist");
    app.use(express.static(distPath));
    app.get("*", (req, res) => {
      res.sendFile(path.join(distPath, "index.html"));
    });
  }

  app.listen(PORT, "0.0.0.0", () => {
    console.log(`Iris Server running on http://0.0.0.0:${PORT}`);
  });
}

startServer();
