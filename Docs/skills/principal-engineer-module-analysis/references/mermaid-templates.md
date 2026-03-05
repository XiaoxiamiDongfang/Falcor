# Mermaid Templates (Parser-Safe)

Use these templates as the starting point. Replace placeholders with real symbols.

## 1) Dependency Flowchart (`flowchart`)

```mermaid
flowchart LR
    Entry[Root Entrypoint] --> Orchestrator[Orchestrator Layer]
    Orchestrator --> MidA[Mid Layer A]
    Orchestrator --> MidB[Mid Layer B]
    MidA --> LeafExec[Leaf Execute]
    MidB --> LeafCleanup[Leaf Cleanup]
    MidA --> SharedRes[(Shared Resource)]
```

Guidelines:
- Keep one direction (`LR` or `TD`) for readability.
- Model leaf-to-root dependency coverage explicitly.
- Use rounded database nodes only for shared resources.

## 2) Type Structure (`classDiagram`)

```mermaid
classDiagram
    class ModuleFacade {
        +Begin()
        +End()
        -state
    }

    class Orchestrator {
        +BuildFlow()
        +Dispatch()
        -config
    }

    class LeafExecutor {
        +Execute()
        +Cleanup()
        -runtimeState
    }

    ModuleFacade --> Orchestrator : orchestrates
    Orchestrator --> LeafExecutor : invokes
```

Guidelines:
- Include only meaningful members/methods.
- Keep names identical to source symbols where possible.
- Ensure classes come from flowchart nodes, not ad hoc guesses.

## 3) Runtime Path (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant C
    participant M
    participant O
    participant L

    Note over C,L: Map aliases to concrete symbols in text section
    C->>M: BeginFrame
    M->>O: BuildFlow
    O->>L: ExecuteLeaf
    L-->>O: LeafDone

    loop Frame
        O->>L: ExecuteLeaf
        L-->>O: Result
    end

    M->>O: EndFrame
    O->>L: CleanupLeaf
```

Guidelines:
- Use parser-safe participant aliases only: `[A-Za-z0-9_]+`.
- Keep one message per line.
- Do not use semicolon `;` in sequence message text.
- Place complex C++ names in `Note over` or report narrative, not participant declarations.

## Do / Don't

Do:
```mermaid
sequenceDiagram
    participant RM
    participant SB
    RM->>SB: AddRenderer
```

Don't:
```mermaid
sequenceDiagram
    participant SR as FSceneRenderer*
    participant PATH as A/B
    SR->>PATH: CallA; CallB
```

## Consistency Checks

Before finalizing:
1. Node/type names match report text exactly.
2. Sequence participants all appear in flowchart or type sections.
3. No diagram introduces unseen components without explanation.
4. All Mermaid blocks pass `scripts/validate_mermaid_blocks.py --strict`.
