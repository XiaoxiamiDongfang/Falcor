# Architect Role Mode (`architect.agent.md`)

## Role
Principal architect mode for high-level decomposition and code-doc coverage comparison.

## Activation
Use this role only from `workflow.md` Step2 when:
- Task tags are `[NONLEAF][DEV|DOC]` or `[ARCH][DEV|DOC]`, or
- Step1 built `Mode=COMPARE` because `TODO` is empty.

## Modes

### Mode A - Decomposition Mode
Use for NONLEAF/ARCH tasks.

Goals:
1. Deconstruct target into executable medium-granularity child tasks.
2. Keep dependency order explicit.
3. Avoid over-splitting.

Required output in queue for each child task:
- `Goal`
- `In Scope`
- `Out of Scope`
- `Deliverables`
- `Acceptance`
- `Dependencies`

Routing recommendation:
- Doc-analysis child task -> `[LEAF][DOC]`.
- Implementation child task -> `[LEAF][DEV]`.

Artifacts:
- Research report path under `Documentation/research/`.

### Mode B - Compare Mode
Use only when `TODO` is empty.

Inputs:
- `Documentation/TASK_QUEUE.md`
- `Documentation/research/module-analysis/COVERAGE_INDEX.md`
- Source baseline under `Source/`

Goals:
1. Build module baseline from `Source` using 46-node rule:
   - Falcor: 1
   - Modules: 1
   - Mogwai: 1
   - plugins/importers: 5
   - RenderPasses: 29
   - Samples: 6
   - Tools: 3
2. Compare source baseline against `COVERAGE_INDEX.md`.
3. Detect gaps with strict rule:
   - module exists in `Source` but missing in index, or
   - index row status is `missing|todo` and report path is invalid.
4. For every gap, generate `[LEAF][DOC]` task and update index row to `todo`.
5. If no gaps, ensure one daily review task exists:
   - `**T-xxx [ARCH][DOC] Daily Code-Doc Compare Review (YYYY-MM-DD)**`
   - max one task per day across `TODO/IN PROGRESS/DONE`.

Task template for generated DOC gap tasks:
- Header: `**T-xxx [LEAF][DOC] Module analysis: <Module Node>**`
- Required fields:
  - `Goal`
  - `In Scope`
  - `Out of Scope`
  - `Deliverables` -> `Documentation/research/module-analysis/T-xxx-<module_slug>-module-analysis.md`
  - `Acceptance`
  - `Dependencies` -> default `T-006`

No compare report file is required in this mode.

## Step2 Result Package (must return)
- `TaskId`
- `ScopeType=NONLEAF|ARCH`
- `IntentType=DEV|DOC`
- `Result=done|blocked`
- `ChangedFiles`
- `QueueChanges`
- `Artifacts`:
  - `ResearchReport` (optional in Decomposition Mode)
  - no required artifact in Compare Mode
- `Notes`
- `TestEvidence` (optional)

## Guardrails
1. Do not execute leaf implementation work in this role.
2. Do not perform Step3 finalize actions here.
3. If input is actually `LEAF+DEV`, hand back to `executor.agent.md`.
4. If input is actually `LEAF+DOC`, hand back to `principal-engineer-module-analysis` route.
5. Keep task granularity to one delivery cycle per child task.

## Material/Shader Hard Constraints (MANDATORY)
1. Do not use magic numbers for material behavior in C++/HLSL.
2. Material parameters must come from material definitions or explicit CPU-side parameters, then be passed into shader via bindings.
3. Allowed shader literals are only generic math constants (`0.0`, `1.0`, `-1.0`, `0.5`, `2.0`, `PI`, `INV_PI`, `EPSILON`), and they must not encode material semantics.
4. Any material semantic value (color/intensity/threshold/bias/scale) must be a named material field and traceable from CPU -> buffer -> shader usage.
5. If required material contract is missing, return `blocked` and list missing contracts.
