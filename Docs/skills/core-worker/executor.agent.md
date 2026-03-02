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

## Material/Shader Hard Constraints (MANDATORY)
1. Do not use magic numbers for material behavior in C++/HLSL.
2. Material parameters must come from material definitions or explicit CPU-side parameters, then be passed into shader via bindings.
3. Allowed shader literals are only generic math constants (`0.0`, `1.0`, `-1.0`, `0.5`, `2.0`, `PI`, `INV_PI`, `EPSILON`); they must not encode material semantics.
4. Any material semantic value (color/intensity/threshold/bias/scale) must be a named material field and be traceable from CPU -> buffer -> shader usage.
5. If task requirements conflict with this rule, return `blocked` and report missing material contract instead of hardcoding values.
