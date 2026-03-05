---
name: principal-engineer-module-analysis
description: Analyze complex C++ or rendering modules with a leaf-to-root, logic-chain-first method. Generate one module-specific Markdown report per target, use multiple flowcharts as the primary artifact, keep text minimal, and validate Mermaid syntax before delivery.
---

# Principal Engineer Module Analysis

## Overview

Perform evidence-driven module reverse engineering and output a logic-chain-focused Markdown report.
Use leaf-to-root reconstruction for complex modules: flowcharts first, then key members, then interaction.
Prefer precise execution chains over broad macro architecture summaries.

## Inputs

Require these inputs before analysis:
- `target` (required): module path, file path, or symbol name.
- `focus` (optional): `runtime | structure | both` (default `runtime`).
- `depth` (optional): `overview | deep` (default `deep`).
- `output_path` (optional): if missing, auto-generate a module-specific path:
  - base folder: `E:/XiaoxiamiEngine/Docs/skills/principal-engineer-module-analysis/reports/`
  - filename: `<module_slug>-module-analysis.md`
  - `module_slug` rule: lowercase + replace non `[a-z0-9]` with `-` + trim duplicate `-`
  - different modules must not share one output file

If `target` cannot be resolved, stop and return:
1. What was attempted.
2. Why the target is unresolved.
3. The exact extra input needed.

## Output Contract

Write one Markdown file that includes these sections in this order:
1. `## Module Summary`
2. `## Mermaid - Core Logic Chain Flowchart`
3. `## Mermaid - Leaf-to-Root Call Chains`
4. `## Mermaid - Data / Resource Flowchart`
5. `## Mermaid - Error / Fallback Flowchart`
6. `## Key Types and Members`
7. `## Mermaid - Class Diagram`
8. `## Mermaid - Sequence Diagram`
9. `## Evidence Table`
10. `## Risks / Unknowns`

Use Chinese narrative text and keep code symbols, paths, APIs, and Mermaid syntax in English.
Text must explain diagrams, not replace diagrams.

## Required Workflow

1. Resolve scope.
   - Expand `target` to concrete folders/files/symbols.
   - Set `module_slug` and final output path before analysis.
2. Build leaf execution inventory first.
   - Locate execution leaves such as `Render`, `Execute`, `Cleanup`, `Dispatch`, `Submit`.
   - Prefer high-signal leaf files before broad expansion.
3. Reverse-trace caller chains from leaf to root.
   - Trace each leaf upward to orchestration layers and entrypoints.
   - Mark each conclusion with `Trace Level: leaf | mid | root`.
4. Produce flowcharts before any long text.
   - Draw `Core Logic Chain` first (dominant chain only).
   - Draw `Leaf-to-Root` chains second (at least 2 complete chains in deep mode).
   - Draw `Data / Resource` flow third.
   - Draw `Error / Fallback` flow fourth.
5. Derive key types/members only from flowchart nodes.
   - Do not introduce standalone macro components not shown in flowcharts.
6. Produce class and sequence diagrams after flowchart + members stabilize.
   - Sequence participants must already appear in flowchart or key type sections.
   - Sequence should cover one critical path plus minimal correctness-critical branch.
7. Run Mermaid safety checks and validation gate.
   - Run static checks on all Mermaid blocks.
   - If `mmdc` is available, run parser/render validation too.
8. Assemble report with minimal prose.
   - Keep text as short explanations for nodes, edges, and decision points.
   - Ensure every non-trivial claim can be traced to evidence rows and diagram nodes.

## Evidence Rules

Follow these hard rules:
- Link each key conclusion to at least one concrete code location.
- Use exact symbol names from source.
- Avoid conjecture; write unknowns explicitly.
- Separate facts from inference.
- Mark assumptions with `Assumption:` prefix.
- Use `Trace Level` in evidence rows: `leaf | mid | root`.
- Add `Diagram Ref` in evidence rows (for example: `CoreFlow:N3->N5`).

Deep mode minimum:
- `depth=deep`: at least 12 evidence rows.
- At least 4 rows must be `leaf`.
- At least 2 complete `leaf -> mid -> root` chains must be present.

## Text Minimization Rules

Apply these constraints:
- `Module Summary`: at most 3 bullets.
- `Key Types and Members`: concise table only, no long paragraphs.
- Outside Mermaid blocks, prefer short bullets over paragraphs.
- Each explanatory bullet must reference at least one diagram node/edge.
- Do not add macro-overview prose that is not tied to a concrete logic chain.

## Mermaid Safety Rules

Apply these rules before final output:
- Sequence message lines must be single statement per line.
- Do not use semicolon `;` in sequence message text.
- Sequence `participant` aliases must match `[A-Za-z0-9_]+`.
- Do not place complex C++ symbols (`*`, `/`, `()`, `::`) in participant declarations.
- Keep one explicit diagram header in each block: `flowchart`, `classDiagram`, or `sequenceDiagram`.
- Keep labels parser-safe; move complex symbol forms to notes when needed.

## Validation Gate

Run these checks before delivering:
1. `python scripts/validate_mermaid_blocks.py <markdown_path> --strict --min-flowcharts 4 --require-classdiagram --require-sequence`
2. If `mmdc` is detected by the script, parser/render validation is executed automatically.
3. Treat static lint failures as blocking; parser failures are blocking when `mmdc` exists.

## Resource Loading Strategy

Load files progressively:
1. Read `references/cpp-analysis-playbook.md` for command strategy and decomposition checklist.
2. Read `references/mermaid-templates.md` when drafting diagrams.
3. Read `references/output-schema.md` before finalizing report structure.

## Command Heuristics

Prefer these command patterns:
- `rg --files <module_path>` to enumerate module files quickly.
- `rg "<SymbolName>" <scope>` to find definitions and usage.
- `rg "Render|Execute|Cleanup|Dispatch|Submit|Initialize|Tick|Update|Run|Shutdown" <scope>` for leaf-first lifecycle tracing.
- `rg "class |struct |interface|virtual" <scope>` for type/member discovery.

Use command output to guide reading order; do not paste raw dumps into the report.
