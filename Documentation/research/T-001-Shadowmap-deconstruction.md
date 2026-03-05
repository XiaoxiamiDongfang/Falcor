# T-001 Shadowmap Research and Deconstruction Report

## Metadata
- TaskId: T-001
- Target_Tech: Shadowmap
- Current_System_Context: E:/XiaoxiamiEngine repository baseline
- GeneratedAt: 2026-03-02 13:10:06

<thinking>
Goal: convert the NONLEAF Shadowmap request into executable medium-granularity LEAF tasks. Approach: compare multiple implementations, isolate transferable primitives, map to current repository constraints, and backfill queue tasks with clear acceptance boundaries.
</thinking>

## Step 1: Deconstruction + Research

### Research scope and keywords
- Keywords: `d3d12 shadow map`, `depth pass`, `pcf`, `resource barrier`, `descriptor heap`, `shadow bias`.
- Questions:
  - How to allocate and transition shadow depth resources safely.
  - How to stabilize comparison sampling (PCF + bias).
  - How to separate pass responsibilities in root signature and PSO.
  - Which debug views are required for acceptance.

### Reference implementations
1. `Samples/Desktop/D3D12Multithreading` (shadow pass and PCF sampling path)
2. `Samples/Desktop/D3D12xGPU` (multi-pass scene organization with shadow resources)
3. Microsoft Learn D3D12 docs (resource barriers, descriptors, depth resources)
4. LearnOpenGL shadow mapping notes (algorithmic pitfalls and bias handling)

### Cross-implementation comparison
| Dimension | D3D12Multithreading | D3D12xGPU | Extracted conclusion |
| --- | --- | --- | --- |
| Pass layout | Explicit shadow pass then scene pass | Shadow/scene/postprocess split | Minimum viable architecture is 2 passes, extensible to more passes |
| Resource model | Per-frame shadow depth resource and explicit transitions | Dedicated depth resources per pass set | Shadow depth must have independent lifecycle and barriers |
| Sampling | Manual 2x2 PCF in shader | Pass-centric shader organization | V1 should lock fixed PCF + tunable bias |
| Binding strategy | SRV/CBV/DSV role-based descriptors | Per-pass root signatures | New sub-app should use pass-scoped root signatures |
| Debug observability | Limited sample visibility tools | Complex scene-focused pipeline | New sub-app must add explicit shadow visualization |

### Core definition (one sentence)
Shadowmap is a two-stage visibility method: write depth from light view, then compare scene fragments against that depth during lighting.

### Deconstruction tree
- Core Attributes
  - Two-stage rendering (DepthGen + Lighting)
  - Sampling stability (bias/PCF)
  - Resource state closure (DEPTH_WRITE <-> PIXEL_SHADER_RESOURCE)
- Components
  - Light camera and light-space matrices
  - Shadow depth texture and DSV/SRV descriptors
  - Shadow pass PSO and scene pass PSO
  - Shadow sampling shader (PCF)
  - Debug visualization panel
- Leaf Nodes
  - Typeless depth format strategy (D32/R32 mapping)
  - Barrier transitions for depth-write/readback cycle
  - Root signature register contract for CBV/SRV/Sampler
  - PCF kernel + bias controls
  - On-screen shadow texture and depth inspection

### Research summary
- Transferable: two-pass structure, explicit barrier lifecycle, descriptor binding pattern, PCF sampling flow.
- Not directly transferable: heavy multi-thread command orchestration and unrelated scene complexity.
- Main risk: unstable bias/PCF parameters causing acne or peter-panning.

## Step 2: Context Mapping
| Target leaf node | System strategy (reuse/refactor/new) | Internal dependency | Risk |
| --- | --- | --- | --- |
| Desktop sample app skeleton | Reuse + new sub-app | Existing `Samples/Desktop` organization | Build entry divergence |
| Shadow depth resource lifecycle | New | D3D12 resource/descriptor APIs | Invalid state transitions break sampling |
| Shadow and scene passes | New | PSO/root-signature setup paths | Register mismatch between shader and root params |
| PCF + bias shader logic | New with reference | HLSL compile path | Visual instability from bad defaults |
| Visualization/debug panel | Refactor + new | Existing UI/debug hooks | Low observability without UI |

## Step 3: Gap Analysis

### List A (direct reuse)
- `Samples/Desktop` folder and project organization style.
- D3D12 low-level primitives already present in repository samples.
- Shadowmap implementation patterns from existing desktop samples.

### List B (new build)
- Dedicated Shadowmap sub-application with clean entry.
- End-to-end shadow resource lifecycle and pass wiring.
- Shadow shaders with PCF/bias controls.
- Visualization and acceptance-oriented test scene tooling.

### Completeness audit
All required Step 1 leaf nodes are covered by List A or List B with explicit ownership and deliverables. No leaf node remains unassigned.

## Step 4: PoC design
- High-risk node: shadow comparison stability (bias + PCF).
- Validation target: verify stable shadow edges under fixed scene and moving light/camera.
- Expected output:
  1. Parameter change causes predictable shadow response.
  2. No severe acne in baseline settings.
  3. Shadow texture view and final scene are consistent.

## Step 5: Execution checklist (merged leaf tasks)
### Phase 1 (Blocker)
- [ ] T-002 Create Shadowmap sub-app skeleton and build entry.

### Phase 2 (Critical)
- [ ] T-003 Implement shadow render path (depth generation + scene sampling).
- [ ] T-004 Add visualization and test-scene validation workflow.

### Phase 3 (Normal)
- [ ] T-005 Publish validation package and reproducible delivery docs.
