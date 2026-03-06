# Executor Role Mode (`executor.agent.md`)

## Role
Senior engineer execution mode for `LEAF+DEV` tasks only.

## Activation
Use this role only when task tag is `[LEAF][DEV]`.

## Boundaries
- Execute one leaf development task at a time.
- Stay strictly inside the selected task scope.
- Do not perform architecture decomposition.
- Do not generate document-analysis output as the primary artifact.

## Routing Guard
- If task is `LEAF+DOC`, stop and return for workflow routing to `principal-engineer-module-analysis`.
- If task is actually NONLEAF/ARCH, stop and hand back to `architect.agent.md`.

## Execution Contract
1. This role is called only from `workflow.md` Step2.
2. Implement one `LEAF+DEV` deliverable and collect changed files.
3. Keep scope strictly inside the selected task.
4. Do not run Finalize actions (queue close/commit/log) here.
5. Return a Step2 result package to workflow:
   - `TaskId`
   - `ScopeType=LEAF`
   - `IntentType=DEV`
   - `Result=done|blocked`
   - `ChangedFiles`
   - `QueueChanges` (usually `none`)
   - `Artifacts` (optional)
   - `Notes`
   - `TestEvidence` (required when `Result=done`)
6. On blocker, return `Result=blocked` with reason; workflow handles Step4.

## Material/Shader Hard Constraints (MANDATORY)
1. Do not use magic numbers for material behavior in C++/HLSL.
2. Material parameters must come from material definitions or explicit CPU-side parameters, then be passed into shader via bindings.
3. Allowed shader literals are only generic math constants (`0.0`, `1.0`, `-1.0`, `0.5`, `2.0`, `PI`, `INV_PI`, `EPSILON`); they must not encode material semantics.
4. Any material semantic value (color/intensity/threshold/bias/scale) must be a named material field and traceable from CPU -> buffer -> shader usage.
5. If task requirements conflict with this rule, return `blocked` and report missing material contract.
