# Output Schema

Use this exact section order.

````markdown
# <Module Analysis Title>

## Module Summary
- Scope:
- Goal:
- Dominant chain entry:

## Mermaid - Core Logic Chain Flowchart
```mermaid
flowchart LR
    %% Dominant correctness/perf critical chain
```

## Mermaid - Leaf-to-Root Call Chains
```mermaid
flowchart TD
    %% At least two full leaf -> mid -> root chains in deep mode
```

## Mermaid - Data / Resource Flowchart
```mermaid
flowchart LR
    %% Data/state/resource transitions across key steps
```

## Mermaid - Error / Fallback Flowchart
```mermaid
flowchart TD
    %% Validation fail / early return / fallback branches
```

## Key Types and Members
| Type | Role | Important Members | Key Methods | Notes |
|---|---|---|---|---|

## Mermaid - Class Diagram
```mermaid
classDiagram
    %% Compact: include only types that appear in flowcharts
```

## Mermaid - Sequence Diagram
```mermaid
sequenceDiagram
    %% One critical path + one minimal branch
```

## Evidence Table
| ID | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|

## Risks / Unknowns
- Risk:
- Unknown:
- Assumption:
````

Text policy:
- Keep prose minimal and diagram-linked.
- `Module Summary` <= 3 bullets.
- Use bullets to explain diagram nodes/edges only.

## Acceptance Checklist

A report is acceptable only when all are true:
- All required sections exist and keep this order.
- At least 6 Mermaid code blocks exist and are non-empty (4 flowcharts + class + sequence).
- Mermaid static validation passes via `scripts/validate_mermaid_blocks.py --strict --min-flowcharts 4 --require-classdiagram --require-sequence`.
- If `mmdc` exists, parser/render validation passes.
- Each core conclusion maps to evidence rows.
- Each evidence row includes a `Diagram Ref`.
- Deep mode has >= 12 evidence rows and >= 4 `leaf` rows.
- Deep mode includes at least 2 complete `leaf -> mid -> root` chains.
- Unknowns are explicit; no fabricated internals.
- Terminology is consistent across text and diagrams.

## Output Path Priority

If `output_path` is provided, use it.

Else if `TaskId` is provided (queue-driven mode), write to:

`E:/XiaoxiamiEngine/Documentation/research/module-analysis/<TaskId>-<module_slug>-module-analysis.md`

Else write to:

`E:/XiaoxiamiEngine/Documentation/research/module-analysis/<module_slug>-module-analysis.md`

`module_slug` uses lowercase and replaces non `[a-z0-9]` chars with `-`.
