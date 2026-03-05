# Mermaid Templates (Flowchart-First, Parser-Safe)

Use these templates as the baseline. Replace placeholders with real symbols and keep aliases simple.

## 1) Core Logic Chain (`flowchart`)

```mermaid
flowchart LR
    N1[Entry Trigger]
    N2[Root Orchestrator]
    N3[Mid Stage A]
    N4[Mid Stage B]
    N5[Leaf Execute]
    N6[Commit Output]

    N1 --> N2
    N2 --> N3
    N3 --> N5
    N5 --> N4
    N4 --> N6
```

Guidelines:
- Keep this chart focused on one dominant chain.
- Prefer node IDs (`N1`, `N2`) so evidence can reference edges directly.
- Do not mix unrelated side systems here.

## 2) Leaf-to-Root Call Chains (`flowchart`)

```mermaid
flowchart TD
    L1[Leaf Execute A] --> M1[Mid Caller A] --> R1[Root Entry A]
    L2[Leaf Execute B] --> M2[Mid Caller B] --> R2[Root Entry B]
```

Guidelines:
- Deep mode should include at least two complete chains.
- Keep one chain per path, avoid crowding.

## 3) Data / Resource Flow (`flowchart`)

```mermaid
flowchart LR
    D1[Input Data]
    D2[Transform Stage]
    D3[(Shared Resource)]
    D4[Output Buffer]

    D1 --> D2
    D2 --> D3
    D3 --> D4
```

Guidelines:
- Show ownership/state transitions, not control flow.
- Use `[(...)]` only for shared persistent resources.

## 4) Error / Fallback Flow (`flowchart`)

```mermaid
flowchart TD
    E1[Validate]
    E2{Valid}
    E3[Main Path]
    E4[Fallback Path]
    E5[Early Return]

    E1 --> E2
    E2 -->|yes| E3
    E2 -->|no| E4
    E4 --> E5
```

Guidelines:
- Include only correctness-critical branch logic.
- Show early return and fallback conditions explicitly.

## 5) Type Structure (`classDiagram`)

```mermaid
classDiagram
    class RootOrchestrator {
        +Run()
        -state
    }

    class MidStage {
        +Build()
        +Dispatch()
        -config
    }

    class LeafExecutor {
        +Execute()
        +Cleanup()
        -runtimeState
    }

    RootOrchestrator --> MidStage : orchestrates
    MidStage --> LeafExecutor : invokes
```

Guidelines:
- Include only types that already appear in flowcharts.
- Keep members concise; skip non-critical fields.

## 6) Runtime Interaction (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant ROOT
    participant MID
    participant LEAF
    participant RES

    Note over ROOT,RES: Aliases map to concrete symbols in text
    ROOT->>MID: StartChain
    MID->>LEAF: ExecuteLeaf
    LEAF->>RES: WriteResult
    RES-->>MID: Ack
    MID-->>ROOT: ChainDone
```

Guidelines:
- Use parser-safe participant aliases: `[A-Za-z0-9_]+`.
- Keep one message per line and avoid semicolon `;`.
- Sequence should stay short and mirror the core flowchart.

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
1. Produce 4 flowcharts before class/sequence diagrams.
2. Participants and types must come from flowchart nodes.
3. Use diagram node IDs in evidence references (for example `CoreFlow:N3->N5`).
4. All Mermaid blocks pass `scripts/validate_mermaid_blocks.py --strict --min-flowcharts 4 --require-classdiagram --require-sequence`.
