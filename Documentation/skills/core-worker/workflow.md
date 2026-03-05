# Workflow (Base Skeleton)

This file defines the global workflow constraints shared by all role modes.
Default repo root for this project is `E:/XiaoxiamiEngine`.

## Main Entry Rule
This file is the main execution entry. Run in order: Step0 -> Step1 -> Step2 -> Step3.
If Step2 returns `blocked`, switch to Step4.

## Required Inputs
- Queue file: `<repo_root>/Docs/TASK_QUEUE.md`
- Issue register: `<repo_root>/Docs/issues.md` (or project equivalent)
- Progress file: `<repo_root>/Docs/System-Implementation-Progress.md`
- Queue commit script: `<repo_root>/scripts/queue-commit.ps1`
- Queue consistency checker: `<repo_root>/scripts/check-queue-consistency.ps1`
- Task status file: `<repo_root>/scripts/task-status.json`
- Local run log: `<repo_root>/logs/auto-worker.log`

## Step 0 - Environment Gate (must pass before any task)
1. Shell probe is available.
2. `IN PROGRESS` is clean or recoverable by status rules.
3. `git stash list` is empty.
4. `.git/index.lock` is not present.
5. Queue consistency check passes (`CONSISTENCY_OK`), with at most one safe auto-fix attempt.

## Step 1 - Intake
1. Read issues register and block execution if unresolved P0 exists.
2. Select exactly one task from `TODO` by priority/dependency order.
3. Move selected task to `IN PROGRESS` immediately.

## Step 2 - Dispatch and Execute by Task Type
1. Determine task type from tag first:
   - `[LEAF]` -> task type is `LEAF`.
   - `[NONLEAF]` or `[ARCH]` -> task type is `NONLEAF`.
2. If no tag, auto-classify:
   - Cross-module, cross-layer, or decomposition-first scope -> `NONLEAF`.
   - Single-module and one-iteration deliverable -> `LEAF`.
3. Dispatch role mode:
   - `LEAF` -> execute `executor.agent.md`.
   - `NONLEAF` -> execute `architect.agent.md`.
4. Step2 must return a structured result package:
   - `TaskId`
   - `TaskType` (`LEAF`/`NONLEAF`)
   - `Result` (`done`/`blocked`)
   - `ChangedFiles` (can be doc-only for NONLEAF)
   - `QueueChanges` (new subtasks, status transition, or none)
   - `ResearchReport` (required for NONLEAF, path to deconstruction research md)
   - `Notes` and `TestEvidence` (if applicable)
5. If `TaskType=NONLEAF` and `QueueChanges` contains child LEAF tasks:
   - Prefer merged, medium-granularity LEAF tasks instead of over-splitting.
   - Merge similar leaf nodes under same module/dependency/acceptance path.
   - Each merged task description must include: `Goal`, `In Scope`, `Out of Scope`, `Deliverables`, `Acceptance`, `Dependencies`.
6. When Step2 result is `done`, always return control to Step3 Finalize.
7. When Step2 result is `blocked`, jump to Step4 BLOCKED Handling.

## Step 3 - Finalize
1. Consume Step2 result package and finalize in workflow context (not inside role file).
2. Update progress doc.
3. Apply queue/status updates from Step2 result:
   - `LEAF done`: complete standard task closure.
   - `NONLEAF done`: keep decomposition artifacts and child tasks, ensure `ResearchReport` exists, then close parent as finished decomposition task.
4. Append task completion to `task-status.json` (no overwrite of existing keys).
5. Clear `IN PROGRESS` and append one unique entry to `DONE (Pending Review)`.
6. Run `queue-commit.ps1` with explicit file list only.
7. Append one line to local log.
8. Send notification (if configured).

## Step 4 - BLOCKED Handling
1. Distinguish technical blocker vs implementation blocker.
2. Retry only once for technical blocker.
3. On failure, clear `IN PROGRESS`, append blocker reason to `BLOCKED`, write log, notify, then continue next TODO.
4. Stop run after 3 consecutive blocked tasks.

## Step 5 - Stop Conditions
- Queue TODO is empty.
- Environment gate cannot pass.
- Manual stop/pause requested.

## Write Rules
- Worker can modify: `IN PROGRESS`, selected item removal from `TODO`, append to `DONE`, append to `task-status.json`, append to `auto-worker.log`.
- Worker must not reorder unrelated TODO items.
- Worker must not overwrite existing task-status keys.
- One task corresponds to one commit.
