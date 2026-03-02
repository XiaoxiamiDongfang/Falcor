---
name: core-worker
description: Single entry skill for XiaoxiamiEngine task handling. Use workflow.md as the main execution entry. In workflow Step2, dispatch by task type: [LEAF] -> executor.agent.md, [NONLEAF]/[ARCH] -> architect.agent.md, then return to workflow Step3 finalize.
---

# Core Worker

## Purpose
Use this as the only entry skill. `workflow.md` is the canonical runbook and main entry sequence.

## Required Files (same directory)
- `workflow.md`
- `architect.agent.md`
- `executor.agent.md`

## Main Entry Contract
1. Always start from `workflow.md` Step0.
2. In `workflow.md` Step2, choose role mode by task type:
   - `[LEAF]` -> execute `executor.agent.md`.
   - `[NONLEAF]` or `[ARCH]` -> execute `architect.agent.md`.
3. After role mode execution ends, return to `workflow.md` and complete Step3 Finalize.

## Tag Syntax
- `**T-123 [LEAF] <title>**`
- `**T-124 [NONLEAF] <title>**`
- `**T-125 [ARCH] <title>**` (treated as NONLEAF)

## Conflict and Failure Handling
- If tags conflict or task type is uncertain after classification, default to NONLEAF.
- If required queue/script context is missing, return `BLOCKED` with a minimal missing-context list.
- Do not run architect and executor flows in parallel for the same task.

## Output Expectations
- Step2 output from either role mode must return to workflow with:
  - `TaskType` (`LEAF` or `NONLEAF`)
  - `Result` (`done` or `blocked`)
  - `ChangedFiles`
  - `QueueChanges`
  - `ResearchReport` (required when `TaskType=NONLEAF`)
  - `Notes/TestEvidence`
- For NONLEAF decomposition, prefer merged LEAF tasks (not over-splitting) and make each task description explicit (`Goal/In Scope/Out of Scope/Deliverables/Acceptance/Dependencies`).
- Final queue/status/commit completion is done in workflow Step3.
