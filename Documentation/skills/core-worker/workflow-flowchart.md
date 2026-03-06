# Core Worker Workflow Flowchart (v3)

Main entry is `workflow.md`.
Execution loop is `Step0 -> Step1 -> Step2 -> Step3`, with blocked and compare branches.

```mermaid
flowchart TD
    A[workflow.md entry] --> B[Step0 Environment Gate]
    B --> C{Gate OK}
    C -->|No| Z1[[Stop or Blocked]]
    C -->|Yes| D[Step1 Intake]

    D --> E{TODO has task}
    E -->|Yes| F[Move selected task to IN PROGRESS]
    E -->|No| G[Build Compare context Scope=ARCH Intent=DOC Mode=COMPARE]

    F --> H[Step2 Dispatch by Scope and Intent]
    G --> I[Step2 Architect Compare Mode]

    H --> J{Tag route}
    J -->|LEAF+DEV| K[Run executor.agent.md]
    J -->|LEAF+DOC| L[Run principal-engineer-module-analysis]
    J -->|NONLEAF or ARCH| M[Run architect.agent.md Decomposition]

    K --> N[Step2 result package]
    L --> N
    M --> N
    I --> N

    N --> O{Result}
    O -->|blocked| P[Step4 Blocked Handling]
    O -->|done| Q[Step3 Finalize]

    Q --> R{Was compare mode}
    R -->|No| S{TODO empty}
    S -->|No| A
    S -->|Yes| G

    R -->|Yes| T{QueueChanges has tasks}
    T -->|Yes| A
    T -->|No| Z2[[Stop: no gaps and daily review already handled]]

    P --> U{Blocked count >= 3}
    U -->|Yes| Z3[[Stop execution]]
    U -->|No| A
```

## Notes
- `executor.agent.md` handles only `LEAF+DEV` execution.
- `principal-engineer-module-analysis` handles `LEAF+DOC` report tasks.
- `architect.agent.md` handles decomposition and queue-empty compare.
- Compare mode backfills DOC tasks for missing modules and enforces one daily review task.
- Final queue/status/commit/log actions always happen in workflow Step3.
