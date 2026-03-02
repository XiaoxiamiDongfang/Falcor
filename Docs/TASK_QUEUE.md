# TASK QUEUE

## IN PROGRESS
- (none)
## TODO
- [ ] **T-004 [LEAF] Implement visualization and test scene for Shadowmap validation**
  - Goal: Provide observable debug views and a repeatable test scene.
  - In Scope: Shadowmap texture preview, depth range visualization, shadow toggle/parameter panel, scene import.
  - Out of Scope: Full editor system unrelated to shadow debugging.
  - Deliverables: Debug UI/views, scene setup, operator notes.
  - Acceptance: User can inspect shadow texture and tune parameters with immediate visual response.
  - Dependencies: T-003 render path.

- [ ] **T-005 [LEAF] Final validation package and delivery docs for Shadowmap**
  - Goal: Freeze reproducible acceptance evidence and delivery notes.
  - In Scope: Parameter baseline, screenshots/captures, known limitations, reproduction procedure.
  - Out of Scope: New feature development.
  - Deliverables: Validation docs linked to `Docs/research/T-001-Shadowmap-deconstruction.md`.
  - Acceptance: Another developer can reproduce shadow results with the provided instructions.
  - Dependencies: T-004 visualization and scene validation.
## DONE (Pending Review)
- [x] **T-001 [ARCH] Shadowmap sub-application architecture and full visualization test scene decomposition**
- [x] **T-002 [LEAF] Create Shadowmap sub-application skeleton and build entry**
- [x] **T-003 [LEAF] Implement Shadowmap render path (Depth Pass + Shadow Test + Lighting)**

## REVIEWED
- (none)

## BLOCKED
- (none)
