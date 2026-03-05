---
name: principal-engineer-module-analysis
description: Analyze complex C++ or rendering modules using a leaf-to-root method. Start from execution leaves (Render/Execute/Cleanup/Dispatch), reverse-trace to orchestration entrypoints, and generate an evidence-backed Markdown report that outputs flowchart first, then key types/members, then interaction sequence with Mermaid syntax validation.
---

# Principal Engineer Module Analysis

## Overview

Perform evidence-driven module reverse engineering and output a decision-ready Markdown report.
Use leaf-to-root reconstruction for complex modules: build dependency flow first, then type/member structure, then runtime interaction.

## Inputs

Require these inputs before analysis:
- `target` (required): module path, file path, or symbol name.
- `focus` (optional): `runtime | structure | both` (default `both`).
- `depth` (optional): `overview | deep` (default `deep`).
- `output_path` (optional): default `E:/XiaoxiamiEngine/Docs/skills/principal-engineer-module-analysis/module-analysis-mermaid.md`.

If `target` cannot be resolved, stop and return:
1. What was attempted.
2. Why the target is unresolved.
3. The exact extra input needed.

## Output Contract

Write one Markdown file that always includes these sections in this order:
1. `## Module Summary`
2. `## Mermaid - Dependency Flowchart`
3. `## Decomposition (Submodules/Responsibilities)`
4. `## Key Types and Members`
5. `## Mermaid - Class Diagram`
6. `## Internal Flow`
7. `## Mermaid - Sequence Diagram`
8. `## Evidence Table`
9. `## Risks / Unknowns`

Use Chinese narrative text and keep code symbols, paths, APIs, and Mermaid syntax in English.

## Required Workflow

1. Resolve scope.
   - Expand `target` to concrete folders/files/symbols.
   - Identify module entrypoints, boundaries, and collaborators.
2. Build leaf execution inventory first.
   - Locate execution leaves such as `Render`, `Execute`, `Cleanup`, `Dispatch`, `Submit`.
   - Prefer high-signal leaf files before broad expansion.
3. Reverse-trace caller chains from leaf to root.
   - Trace each leaf upward to orchestration layers and entrypoints.
   - Mark each conclusion with `Trace Level: leaf | mid | root`.
4. Produce Mermaid dependency flowchart first.
   - Draw leaf-to-root control/data dependencies before type decomposition.
   - Ensure every flowchart node maps to at least one evidence row.
5. Decompose architecture and key types/members from flowchart nodes.
   - Map responsibilities by submodule/layer.
   - Identify key classes/structs/interfaces and ownership-critical members.
6. Trace internal interaction flow and produce sequence diagram last.
   - Sequence participants must already appear in flowchart and type sections.
   - Use sequence only for validated dominant path plus correctness-critical branches.
7. Run Mermaid safety checks and validation gate.
   - Run static checks on all Mermaid blocks.
   - If `mmdc` is available, run parser/render validation too.
8. Assemble report and self-check.
   - Fill all required sections.
   - Ensure every non-trivial claim can be traced to evidence rows.

## Evidence Rules

Follow these hard rules:
- Link each key conclusion to at least one concrete code location.
- Use exact symbol names from source.
- Avoid conjecture; write unknowns explicitly.
- Separate facts from inference.
- Mark assumptions with `Assumption:` prefix.
- Use `Trace Level` in evidence rows: `leaf | mid | root`.

Deep mode minimum:
- `depth=deep`: at least 12 evidence rows.
- At least 4 rows must be `leaf`.
- At least 2 complete `leaf -> mid -> root` chains must be present.

## Mermaid Safety Rules

Apply these rules before final output:
- Sequence message lines must be single statement per line.
- Do not use semicolon `;` in sequence message text.
- Sequence `participant` aliases must match `[A-Za-z0-9_]+`.
- Do not place complex C++ symbols (`*`, `/`, `()`, `::`) in participant declarations.
- Keep one explicit diagram header in each block: `flowchart`, `classDiagram`, or `sequenceDiagram`.

## Validation Gate

Run these checks before delivering:
1. `python scripts/validate_mermaid_blocks.py <markdown_path> --strict`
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
