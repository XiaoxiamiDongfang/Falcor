# System Implementation Progress

- Initialized workflow baseline.
- 2026-03-02 13:10:06 | T-001 done | Completed Shadowmap NONLEAF decomposition, created `Docs/research/T-001-Shadowmap-deconstruction.md`, and backfilled merged LEAF tasks T-002..T-005.
- 2026-03-02 13:16:55 | T-002 done | Created `Samples/Desktop/D3D12ShadowmapStarter` skeleton app (solution/project/readme/build script) using `Samples/Desktop` structure.
- 2026-03-02 13:28:03 | T-003 done | Added shadow depth pass + scene shadow sampling pipeline to Samples/Desktop/D3D12ShadowmapStarter, including shaders.hlsl, PCF sampling, and moving light baseline. Build not validated locally because MSBuild is unavailable.
- 2026-03-02 13:45:13 | T-004 done | Added Shadowmap debug visualization workflow (mode switch, preview, depth-range view, runtime tuning keys), scene config import (shadow_scene.txt), and operator notes in sample readme. Local build remains unverified due missing MSBuild.
- 2026-03-02 14:06:50 | T-005 done | Published validation package at Docs/reviews/shadowmap (baseline params, reproduction steps, capture manifest, known limitations). Build evidence: MSBuild missing in current automation environment.
