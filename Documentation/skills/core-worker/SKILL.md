---
name: core-worker
description: Single entry skill for XiaoxiamiEngine task handling with dual-axis task tags. Use workflow.md as the main execution entry, dispatch by [ScopeType][IntentType], and trigger architect compare automatically when TODO is empty.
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
2. In `workflow.md` Step2, choose role mode by dual-axis tags:
   - `[LEAF][DEV]` -> execute `executor.agent.md`.
   - `[LEAF][DOC]` -> execute `principal-engineer-module-analysis`.
   - `[NONLEAF][DEV|DOC]` -> execute `architect.agent.md` (Decomposition Mode).
   - `[ARCH][DEV|DOC]` -> execute `architect.agent.md` (Decomposition Mode).
3. If `TODO` is empty, trigger `architect.agent.md` in Compare Mode.
4. After role mode execution ends, return to `workflow.md` Step3 Finalize.

## Dual-Axis Tag Syntax (Required)
- `**T-123 [LEAF][DEV] <title>**`
- `**T-124 [LEAF][DOC] <title>**`
- `**T-125 [NONLEAF][DEV] <title>**`
- `**T-126 [ARCH][DOC] <title>**`

Tag semantics:
- Scope axis (first tag): `LEAF | NONLEAF | ARCH`.
- Intent axis (second tag): `DEV | DOC`.
- New tasks must include both tags.

## Conflict and Failure Handling
- If scope tag is uncertain, default to `NONLEAF`.
- If intent tag is missing/invalid, return `BLOCKED` and request queue normalization.
- If required queue/script context is missing, return `BLOCKED` with a minimal missing-context list.
- Do not run architect and executor flows in parallel for the same task.

## Output Expectations
Step2 output from any role mode must return to workflow with:
- `TaskId`
- `ScopeType` (`LEAF`/`NONLEAF`/`ARCH`)
- `IntentType` (`DEV`/`DOC`)
- `Result` (`done`/`blocked`)
- `ChangedFiles`
- `QueueChanges`
- `Artifacts` (optional keys: `ResearchReport`, `DocReport`)
- `Notes`
- `TestEvidence` (for DEV tasks; optional for DOC tasks)

For decomposition or compare output, prefer merged LEAF tasks (not over-splitting), and every generated task description must include `Goal/In Scope/Out of Scope/Deliverables/Acceptance/Dependencies`.

Final queue/status/commit completion is done in workflow Step3.
