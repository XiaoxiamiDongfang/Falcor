# Workflow (Unified Scheduler v3)

This file defines the global workflow constraints shared by all role modes.
Default repo root is `E:/XiaoxiamiEngine`.

## Main Entry Rule
Run in order: Step0 -> Step1 -> Step2 -> Step3.
- If Step2 returns `blocked`, switch to Step4.
- If `TODO` is empty in Step1, switch to Architect Compare Mode (still Step2+Step3, not direct stop).

## Required Inputs
- Queue file: `<repo_root>/Documentation/TASK_QUEUE.md`
- Issue register: `<repo_root>/Documentation/issues.md`
- Progress file: `<repo_root>/Documentation/System-Implementation-Progress.md`
- Queue commit script: `<repo_root>/Documentation/scripts/queue-commit.ps1`
- Queue consistency checker: `<repo_root>/Documentation/scripts/check-queue-consistency.ps1`
- Task status file: `<repo_root>/Documentation/scripts/task-status.json`
- Local run log: `<repo_root>/Documentation/logs/auto-worker.log`
- Coverage index: `<repo_root>/Documentation/research/module-analysis/COVERAGE_INDEX.md`

## Task Header Contract (Required)
- Header format: `**T-123 [SCOPE][INTENT] <title>**`
- `SCOPE`: `LEAF | NONLEAF | ARCH`
- `INTENT`: `DEV | DOC`

## Step 0 - Environment Gate (must pass)
1. Shell probe is available.
2. `IN PROGRESS` is clean or recoverable by status rules.
3. `git stash list` is empty.
4. `.git/index.lock` is not present.
5. Queue consistency check passes (`CONSISTENCY_OK`), with at most one safe auto-fix attempt.

## Step 1 - Intake
1. Read issue register; block execution when unresolved P0 exists.
2. Select exactly one task from `TODO` by priority/dependency order.
3. If a task is selected:
   - Move selected task to `IN PROGRESS` immediately.
   - Build execution context from queue tags and body fields.
4. If `TODO` is empty:
   - Build a Compare execution context: `ScopeType=ARCH`, `IntentType=DOC`, `Mode=COMPARE`.
   - Continue to Step2 with compare context.

## Step 2 - Dispatch and Execute
### Dispatch Matrix
- `[LEAF][DEV]` -> `executor.agent.md`
- `[LEAF][DOC]` -> `principal-engineer-module-analysis` skill
- `[NONLEAF][DEV|DOC]` -> `architect.agent.md` (Decomposition Mode)
- `[ARCH][DEV|DOC]` -> `architect.agent.md` (Decomposition Mode)
- `Mode=COMPARE` (from Step1 TODO-empty) -> `architect.agent.md` (Compare Mode)

### Required Step2 Result Package
- `TaskId` (or `ARCH-COMPARE-<YYYYMMDD>` in compare mode)
- `ScopeType` (`LEAF|NONLEAF|ARCH`)
- `IntentType` (`DEV|DOC`)
- `Result` (`done|blocked`)
- `ChangedFiles`
- `QueueChanges`
- `Artifacts` (optional keys: `ResearchReport`, `DocReport`)
- `Notes`
- `TestEvidence` (required for DEV done tasks; optional for DOC)

### Additional Rules
1. If decomposition generates child tasks, prefer merged medium-granularity LEAF tasks.
2. Every generated task must include:
   - `Goal`
   - `In Scope`
   - `Out of Scope`
   - `Deliverables`
   - `Acceptance`
   - `Dependencies`
3. Compare mode gap rule:
   - Gap exists when a module appears in `Source` but has no index row, or index row is `missing|todo` with invalid report path.
   - Gap task type is always `[LEAF][DOC]`.
4. Compare mode no-gap rule:
   - Ensure one daily review task exists: `**T-xxx [ARCH][DOC] Daily Code-Doc Compare Review (YYYY-MM-DD)**`.
   - Same calendar day can have at most one such task across `TODO`, `IN PROGRESS`, and `DONE`.
5. For LEAF+DOC tasks, Mermaid strict validation is mandatory before `Result=done`.
6. `Result=done` always returns to Step3. `Result=blocked` jumps to Step4.

## Step 3 - Finalize
1. Consume Step2 result package in workflow context.
2. Update progress doc.
3. Apply queue/status changes from Step2 result:
   - Standard task done: close `IN PROGRESS`, append to `DONE (Pending Review)`.
   - Decomposition done: keep parent artifacts and append generated child tasks.
   - Compare done:
     - If `QueueChanges` has new tasks, append tasks to `TODO` and continue loop.
     - If no new tasks, allow Step5 stop when today's review task already exists or was handled.
4. Append status record into `task-status.json` without overwriting existing keys.
5. Run `queue-commit.ps1` with explicit file list only.
6. Append one structured log line to `auto-worker.log` with `scope=<...> intent=<...> result=<...>`.
7. Send notification (if configured).

## Step 4 - BLOCKED Handling
1. Distinguish technical blocker vs implementation blocker.
2. Retry only once for technical blocker.
3. On failure: clear `IN PROGRESS`, append blocker reason to `BLOCKED`, write log, notify, then continue next TODO.
4. Stop run after 3 consecutive blocked tasks.

## Step 5 - Stop Conditions
- `TODO` empty and latest Compare Mode run returned no new tasks and today's review task already exists or was handled.
- Environment gate cannot pass.
- Manual stop/pause requested.

## Write Rules
- Worker may modify:
  - `IN PROGRESS`
  - selected item removal from `TODO`
  - append to `DONE (Pending Review)`
  - append to `task-status.json`
  - append to `auto-worker.log`
  - append/update `Documentation/research/module-analysis/COVERAGE_INDEX.md`
- Worker must not reorder unrelated TODO items.
- Worker must not overwrite existing task-status keys.
- One task corresponds to one commit.
