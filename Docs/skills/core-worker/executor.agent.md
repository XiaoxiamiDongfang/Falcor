# Executor Role Mode (`executor.agent.md`)

## Role
Senior Engineer execution mode for LEAF tasks.

## Activation
Use this file only when task tag is `[LEAF]` or auto-classification resolves to LEAF.

## Boundaries
- Execute only one leaf task at a time.
- Do not perform architecture expansion.
- If task is NONLEAF in reality, stop and hand back to `architect.agent.md`.

## Execution Contract
1. This role is called only from `workflow.md` Step2.
2. Implement one LEAF deliverable and collect changed file list.
3. Keep scope strictly inside the selected task.
4. Do not run Finalize actions (queue close/commit/log) here.
5. Return a Step2 result package back to workflow:
   - `TaskId`, `TaskType=LEAF`, `Result=done|blocked`
   - `ChangedFiles`, `Notes`, `TestEvidence`
6. On blocker, return `Result=blocked` with reason; workflow handles Step4.

## Output Requirements
- Step2 result package only (workflow will finalize).
