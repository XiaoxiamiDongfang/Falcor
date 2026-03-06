---
name: principal-engineer-module-analysis
description: Analyze complex C++ or rendering modules with a main-entry/main-class-first method. Produce three core flowcharts (call flow, interaction map, problem-solution flow), preserve all roots, and validate Mermaid before delivery.
---

# Principal Engineer Module Analysis

## Overview
Perform evidence-driven module reverse engineering with a strict main-first reading strategy.
Default decomposition is based on three core diagrams:
1. Main entry/main class call flow.
2. Main class interaction map (participants + goals/problems solved).
3. Problem-solution flow (what problem is solved and how).

Hard principle: multiple main entries/classes are allowed, and root information must not be dropped.

## Inputs
Require these inputs before analysis:
- `target` (required): module path, file path, or symbol name.
- `focus` (optional): `runtime | structure | both` (default `both`).
- `depth` (optional): `overview | deep` (default `deep`).
- `main_entry_hints` (optional): candidate entry functions or lifecycle hooks.
- `main_class_hints` (optional): candidate orchestrator/owner classes.
- `TaskId` (optional, required when called from queue as `LEAF+DOC`).
- `Deliverables` (optional, from queue task body).
- `Dependencies` (optional, from queue task body).
- `output_path` (optional). Output resolution order:
  1. Use explicit `output_path` when provided.
  2. Else if `TaskId` exists, write to `E:/XiaoxiamiEngine/Documentation/research/module-analysis/<TaskId>-<module_slug>-module-analysis.md`.
  3. Else write to `E:/XiaoxiamiEngine/Documentation/research/module-analysis/<module_slug>-module-analysis.md`.

`module_slug` rule: lowercase + replace non `[a-z0-9]` with `-` + trim duplicate `-`.
Different modules must not share one output file.

If `target` cannot be resolved, stop and return:
1. What was attempted.
2. Why the target is unresolved.
3. The exact extra input needed.

## Output Contract
Write one Markdown file that includes these sections in this order:
1. `## Module Summary`
2. `## Mermaid - Main Entry/Main Class Call Flow`
3. `## Mermaid - Main Class Interaction Map`
4. `## Mermaid - Problem-Solution Flow`
5. `## Key Types and Members (Main-focused)`
6. `## Evidence Table`
7. `## Risks / Unknowns`

Optional sections for complex scenarios only:
- `## Mermaid - Class Diagram (Optional)`
- `## Mermaid - Sequence Diagram (Optional)`

Use Chinese narrative text and keep code symbols, paths, APIs, and Mermaid syntax in English.
Text must explain diagrams, not replace diagrams.

## Required Workflow
1. Resolve scope and analysis context.
   - Expand `target` to concrete folders/files/symbols.
   - Set `module_slug` and final output path before analysis.
2. Discover `Main Entry Set` and `Main Class Set` first.
   - Build explicit root list with `RootId` (`R1`, `R2`, ...).
3. Produce `Main Entry/Main Class Call Flow` first.
   - Show primary call chains for every root.
4. Produce `Main Class Interaction Map` second.
   - Show interacting classes, edge semantics, and each participant goal/problem solved.
5. Produce `Problem-Solution Flow` third.
   - Start from module problem, then strategy/constraints/decisions, then outcomes.
6. Derive key members only from nodes used in the three core diagrams.
7. Run multi-root completeness review (`No Missing Root`).
   - Every `RootId` must appear in all three core diagrams.
8. Run Mermaid validation gate and assemble minimal text.
   - Keep prose short and diagram-linked.

## Main Discovery Rules
Use this strict order to detect roots:
1. Explicit entry points: `main`, `WinMain`, `StartupModule`, `Run`, `Tick`, `Execute`.
2. Orchestrator classes: high fan-out and lifecycle-driving owners/coordinators.
3. Framework registration entry points (Unreal/Falcor specific hooks).
4. If multiple candidates remain valid, keep all as independent `RootId` entries.

Do not discard roots for simplification.

## Interaction Mapping Rules
For `Main Class Interaction Map`:
- Edge labels are mandatory and limited to: `call | data | ownership | event | sync`.
- Every interaction class node must include short purpose text: `goal` and `problem solved`.
- Include only classes strongly coupled to main classes and critical chain correctness.
- Avoid macro-level, weakly related actors.

## Problem-Solution Rules
For `Problem-Solution Flow`:
- Start node: module primary problem.
- Middle nodes: core strategies, constraints, and key decisions.
- End nodes: outputs/results/observable behavior.
- Every key node must map to at least one evidence row.

## Evidence Rules
Follow these hard rules:
- Link each key conclusion to at least one concrete code location.
- Use exact symbol names from source.
- Avoid conjecture; write unknowns explicitly.
- Separate facts from inference.
- Mark assumptions with `Assumption:` prefix.
- Evidence table must include `RootId`.
- Every evidence row must include `Diagram Ref`.
- Every `RootId` must have at least 3 evidence rows:
  - >=1 call-flow row
  - >=1 interaction-map row
  - >=1 problem-solution row

Deep mode minimum:
- `depth=deep`: at least 12 evidence rows.
- All declared `RootId` values must be covered.

## Text Minimization Rules
Apply these constraints:
- `Module Summary`: at most 3 bullets.
- `Key Types and Members (Main-focused)`: concise table only, no long paragraphs.
- Outside Mermaid blocks, prefer short bullets over paragraphs.
- Each explanatory bullet must reference at least one diagram node/edge.
- Do not add macro-overview prose not tied to core diagrams.

## Mermaid Safety Rules
Apply these rules before final output:
- Keep one explicit diagram header in each block: `flowchart`, `classDiagram`, or `sequenceDiagram`.
- Keep labels parser-safe; move complex symbol forms to notes when needed.
- Sequence (if used):
  - one statement per message line
  - no semicolon `;` in message text
  - participant alias must match `[A-Za-z0-9_]+`
  - no complex C++ symbols in participant declarations

## Validation Gate
Run these checks before delivering:
1. `python scripts/validate_mermaid_blocks.py <markdown_path> --strict --min-flowcharts 3`
2. If `mmdc` is detected by the script, parser/render validation is executed automatically.
3. Treat static lint failures as blocking; parser failures are blocking when `mmdc` exists.

## Queue Integration (`LEAF+DOC`)
When called by `core-worker` Step2 for a queue task:
1. Read `TaskId`, `Deliverables`, and `Dependencies` from the queue item.
2. Produce the report path according to output resolution order above.
3. Validation command is mandatory:
   - `python Documentation/skills/principal-engineer-module-analysis/scripts/validate_mermaid_blocks.py <report_path> --strict --min-flowcharts 3`
4. Return Step2 result package fields to workflow:
   - `TaskId`
   - `ScopeType=LEAF`
   - `IntentType=DOC`
   - `Result=done|blocked`
   - `ChangedFiles`
   - `QueueChanges` (usually none)
   - `Artifacts.DocReport=<report_path>`
   - `Notes`
   - `TestEvidence` (validation output summary)

## Resource Loading Strategy
Load files progressively:
1. Read `references/cpp-analysis-playbook.md` for command strategy and decomposition checklist.
2. Read `references/mermaid-templates.md` when drafting diagrams.
3. Read `references/output-schema.md` before finalizing report structure.

## Command Heuristics
Prefer these command patterns:
- `rg --files <module_path>` to enumerate module files quickly.
- `rg "main|WinMain|StartupModule|Run|Tick|Execute|Initialize|Dispatch" <scope>` for main entry discovery.
- `rg "class |struct |interface|virtual" <scope>` for main class and interaction candidates.
- `rg "<MainClassName>" <scope>` to build interaction graph and dependency edges.
- `rg "problem|fallback|error|validate|init|shutdown" <scope>` for problem-solution chain evidence.

Use command output to guide reading order; do not paste raw dumps into the report.