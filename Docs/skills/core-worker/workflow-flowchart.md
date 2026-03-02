# Core Worker Workflow Flowchart

主入口现在是 `workflow.md`。  
执行顺序：Step0 -> Step1 -> Step2（按任务类型选 agent）-> 返回 Step3 Finalize。

```mermaid
flowchart TD
    A[workflow.md entry] --> B[Step0 Environment Gate]
    B --> C{Gate OK}
    C -->|No| Z1[[Stop or Blocked]]
    C -->|Yes| D[Step1 Intake: pick task and set IN PROGRESS]

    D --> E[Step2 Dispatch by task type]
    E --> F{Task type}
    F -->|LEAF| G[Run executor.agent.md]
    F -->|NONLEAF or ARCH| H[Run architect.agent.md]
    F -->|No tag| I[Auto classify then route]
    I --> F

    G --> J[Return Step2 result package]
    H --> J

    J --> K{Result}
    K -->|done| L[Back to workflow Step3 Finalize]
    K -->|blocked| M[workflow Step4 Blocked Handling]

    L --> N{TODO empty}
    N -->|Yes| Z2[[Stop: queue done]]
    N -->|No| A

    M --> O{Blocked count >= 3}
    O -->|Yes| Z3[[Stop execution]]
    O -->|No| A
```

## Notes

- `executor.agent.md` and `architect.agent.md` only do Step2 work.
- Final queue/status/commit/log actions happen in workflow Step3.
- If task type is uncertain, default route is NONLEAF.
