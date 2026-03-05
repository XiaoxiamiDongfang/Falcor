# C++ Module Analysis Playbook

## Goal

Build a principal-engineer-grade, logic-chain-focused explanation of how a target module runs.
Primary artifact is flowcharts; text is only diagram explanation.

## 1) Scope Resolution

1. Normalize `target` into concrete paths/symbols.
2. Generate `module_slug` and set module-specific output path.
3. Identify nearest entrypoints (executable entry, module facade, public API).
4. Define analysis boundary:
   - In scope: module internals and direct collaborators.
   - Out of scope: unrelated subsystems unless required by a flow hand-off.

## 2) Leaf-First Evidence Harvest

Run high-yield searches first (focus execution leaves):

```bash
rg --files <target_path>
rg "class |struct |enum |interface" <target_path>
rg "Render|Execute|Cleanup|Dispatch|Submit|Process|Run" <target_path>
rg "Initialize|Init|Tick|Update|Shutdown|Destroy" <target_path>
```

Then reverse trace caller chains from leaf to root:

```bash
rg "<LeafFunction>" <repo_root>
rg "<MidLayerFunction>" <repo_root>
```

## 3) Build Leaf-to-Root Call Chains

For each leaf function:
1. Identify direct caller(s) (mid layer).
2. Continue upward until orchestration/root entrypoint.
3. Record each hop as `Trace Level: leaf | mid | root`.
4. Keep at least two complete chains in deep mode.

## 4) Flowchart-First Protocol (Mandatory Order)

Produce diagrams in this order:
1. Core logic chain flowchart (dominant path only).
2. Leaf-to-root call chain flowchart (multi-chain coverage).
3. Data/resource flowchart (state and ownership transitions).
4. Error/fallback flowchart (fail/early-return paths).

Only after 4 flowcharts are stable:
5. Key types/members table.
6. Class diagram.
7. Sequence diagram (short, one critical path).

## 5) Flowchart Content Checklist

For each logic node/component, capture:
- One responsibility sentence.
- Inputs/outputs (data, handles, events, resources).
- Upstream caller and downstream callee.
- Lifecycle hook where it runs (`Initialize`, `Tick`, `Shutdown`, etc.).

Use flowchart nodes as the only source for selecting key types.

## 6) Type and Member Deconstruction

For each key type:
- Type role (orchestrator, state holder, adapter, executor).
- Core members and ownership semantics.
- Public methods and side effects.
- Hidden invariants or coupling risks.

Member-level rules:
- Prefer meaning over listing every field.
- Highlight fields that gate behavior, carry state, or control resources.

## 7) Interaction Reconstruction (After Flow + Types)

Prefer one critical path first, then branch:
1. Entry event/function.
2. Sequence of calls.
3. State mutations and resource transitions.
4. Exit/commit points.

Track failure paths explicitly:
- Validation failures.
- Null/missing dependency branches.
- Early return conditions.

## 8) Complex Module Strategy (Logic Chain > Macro Overview)

When the module is too large:
1. Start from 3-5 concrete leaf nodes only.
2. Build one dominant chain to root first.
3. Freeze that chain as baseline flowchart.
4. Add adjacent branches incrementally only when they alter correctness/perf.
5. Do not expand unrelated subsystems in the first pass.
6. If a branch cannot be proven by evidence, mark unknown and skip diagram expansion.

## 9) Text Minimization Policy

- Keep prose to short bullets that explain diagram nodes/edges.
- Avoid long macro architecture descriptions.
- `Module Summary` should be <= 3 bullets.
- Prefer adding one more flowchart over adding one long paragraph.

## 10) Facts vs Inference

Use this discipline:
- Fact: directly seen in code.
- Inference: logical conclusion from multiple facts.
- Assumption: gap-filling statement pending confirmation.

Never present inference as fact.

## 11) Evidence Table Requirements

Each critical claim needs a row with:
- Claim ID
- Trace Level (`leaf | mid | root`)
- Diagram Ref (`<DiagramName>:<NodeOrEdgeRef>`)
- Claim summary
- Evidence path
- Symbol
- Why evidence supports claim

Minimum target:
- Overview analysis: >= 6 rows
- Deep analysis: >= 12 rows
- Deep analysis: >= 4 rows must be `leaf`
- Deep analysis: >= 2 complete `leaf -> mid -> root` chains

## 12) Quality Bar Before Final Output

Pass all checks:
- Module boundary is explicit.
- Four flowcharts are produced before class and sequence diagrams.
- At least 6 Mermaid diagrams are present and non-contradictory.
- Key types and members align with the class diagram.
- Lifecycle path aligns with sequence diagram.
- Sequence participants already exist in flowchart/type sections.
- Text is concise and diagram-referential.
- Unknowns and risks are explicit.
