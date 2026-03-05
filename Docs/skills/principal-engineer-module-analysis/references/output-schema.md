# Output Schema

Use this exact section order.

````markdown
# <Module Analysis Title>

## Module Summary
- Scope:
- Goal:
- Entry points:
- Key collaborators:

## Mermaid - Dependency Flowchart
```mermaid
flowchart LR
    %% Fill with real nodes
```

## Decomposition (Submodules/Responsibilities)
| Submodule | Responsibility | Inputs | Outputs | Dependencies |
|---|---|---|---|---|

## Key Types and Members
| Type | Role | Important Members | Key Methods | Notes |
|---|---|---|---|---|

## Mermaid - Class Diagram
```mermaid
classDiagram
    %% Fill with real types
```

## Internal Flow
1. Startup / initialization:
2. Runtime / steady-state:
3. Shutdown / teardown:
4. Error / fallback paths:

## Mermaid - Sequence Diagram
```mermaid
sequenceDiagram
    %% Fill with real runtime sequence
```

## Evidence Table
| ID | Trace Level | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|

## Risks / Unknowns
- Risk:
- Unknown:
- Assumption:
````

## Acceptance Checklist

A report is acceptable only when all are true:
- All required sections exist and keep this order.
- Three Mermaid code blocks exist and are non-empty.
- Mermaid static validation passes via `scripts/validate_mermaid_blocks.py --strict`.
- If `mmdc` exists, parser/render validation passes.
- Each core conclusion maps to evidence rows.
- Deep mode has >= 12 evidence rows and >= 4 `leaf` rows.
- Deep mode includes at least 2 complete `leaf -> mid -> root` chains.
- Unknowns are explicit; no fabricated internals.
- Terminology is consistent across text and diagrams.

## Default Output Path

If `output_path` is not provided, write to:

`E:/XiaoxiamiEngine/Docs/skills/principal-engineer-module-analysis/module-analysis-mermaid.md`
