# C++ Module Analysis Playbook

## Goal

Build a principal-engineer-grade explanation of how a target module works, what it owns, and how data/control move through it.

## 1) Scope Resolution

1. Normalize `target` into concrete paths/symbols.
2. Identify nearest entrypoints (executable entry, module facade, public API).
3. Define analysis boundary:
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

## 4) Flowchart-First Decomposition Checklist

For each submodule/component, capture:
- Responsibility sentence (single clear purpose).
- Inputs/outputs (data, handles, events, resources).
- Lifecycle hooks (`Initialize`, `Tick`, `Shutdown`, etc.).
- Upstream dependencies (who calls it).
- Downstream dependencies (what it calls/controls).

Draw dependency flowchart before type/member tables. Use flowchart nodes as the only source for selecting key types.

## 5) Type and Member Deconstruction

For each key type:
- Type role (orchestrator, state holder, adapter, executor).
- Core members and ownership semantics.
- Public methods and side effects.
- Hidden invariants or coupling risks.

Member-level rules:
- Prefer meaning over listing every field.
- Highlight fields that gate behavior, carry state, or control resources.

## 6) Internal Flow Reconstruction (After Flow + Types)

Prefer one critical path first, then branch:
1. Entry event/function.
2. Sequence of calls.
3. State mutations and resource transitions.
4. Exit/commit points.

Track failure paths explicitly:
- Validation failures.
- Null/missing dependency branches.
- Early return conditions.

## 7) Complex Module Strategy (Avoid Coarse, Unstable Macros)

When the module is too large:
1. Start from 3-5 concrete leaf nodes only.
2. Build one dominant chain to root first.
3. Freeze that chain as baseline flowchart.
4. Add adjacent branches incrementally only when they alter correctness/perf.
5. Do not expand unrelated subsystems in the first pass.

## 8) Facts vs Inference

Use this discipline:
- Fact: directly seen in code.
- Inference: logical conclusion from multiple facts.
- Assumption: gap-filling statement pending confirmation.

Never present inference as fact.

## 9) Evidence Table Requirements

Each critical claim needs a row with:
- Claim ID
- Trace Level (`leaf | mid | root`)
- Claim summary
- Evidence path
- Symbol
- Why evidence supports claim

Minimum target:
- Overview analysis: >= 6 rows
- Deep analysis: >= 12 rows
- Deep analysis: >= 4 rows must be `leaf`
- Deep analysis: >= 2 complete `leaf -> mid -> root` chains

## 10) Quality Bar Before Final Output

Pass all checks:
- Module boundary is explicit.
- Dependency flowchart is produced before class and sequence diagrams.
- Three Mermaid diagrams are present and non-contradictory.
- Key types and members align with the class diagram.
- Lifecycle path aligns with sequence diagram.
- Sequence participants already exist in flowchart/type sections.
- Unknowns and risks are explicit.
