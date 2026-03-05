# TASK QUEUE

## IN PROGRESS
- (none)

## TODO
- [ ] **T-008 [LEAF][DOC] Falcor Graphics API / Program / State analysis**
  - Goal: Analyze API/Program/State contracts and call chains.
  - In Scope: `Source/Falcor/Core/API`, `Source/Falcor/Core/Program`, `Source/Falcor/Core/State`.
  - Out of Scope: Scene/Rendering business strategy.
  - Deliverables: `Documentation/research/module-analysis/T-008-falcor-api-program-state-module-analysis.md`
  - Acceptance: 4 flowcharts + class + sequence and deep evidence rules satisfied.
  - Dependencies: T-006

- [ ] **T-009 [LEAF][DOC] Falcor RenderGraph infrastructure analysis**
  - Goal: Trace RenderGraph compile/execute/resource dependency chain.
  - In Scope: `Source/Falcor/RenderGraph`, framework-level `Source/Falcor/RenderPasses`.
  - Out of Scope: Business-specific pass algorithms.
  - Deliverables: `Documentation/research/module-analysis/T-009-falcor-rendergraph-infra-module-analysis.md`
  - Acceptance: At least 2 complete leaf->mid->root chains covering compile and execute.
  - Dependencies: T-006, T-008

- [ ] **T-010 [LEAF][DOC] Falcor Scene system analysis**
  - Goal: Reconstruct Scene data organization/load/update/query logic chains.
  - In Scope: `Source/Falcor/Scene` (Animation/Camera/Material/Lights/SDF/Volume).
  - Out of Scope: RenderPass plugin composition.
  - Deliverables: `Documentation/research/module-analysis/T-010-falcor-scene-system-module-analysis.md`
  - Acceptance: Data/resource flow is traceable from CPU-side data to GPU structures.
  - Dependencies: T-006, T-008

- [ ] **T-011 [LEAF][DOC] Falcor Rendering subsystem analysis**
  - Goal: Analyze runtime logic chains for lighting/material/sampling.
  - In Scope: `Source/Falcor/Rendering` (Lights/Materials/RTXDI/Volumes/Utils).
  - Out of Scope: Mogwai UI/tool orchestration logic.
  - Deliverables: `Documentation/research/module-analysis/T-011-falcor-rendering-system-module-analysis.md`
  - Acceptance: Material parameter source and binding path are evidence-traceable.
  - Dependencies: T-006, T-008, T-010

- [ ] **T-012 [LEAF][DOC] Falcor DiffRendering subsystem analysis**
  - Goal: Extract differentiable rendering execution chains and key member relations.
  - In Scope: `Source/Falcor/DiffRendering`.
  - Out of Scope: General path tracing plugin internals.
  - Deliverables: `Documentation/research/module-analysis/T-012-falcor-diffrendering-module-analysis.md`
  - Acceptance: Gradient flow and reverse-stage critical chains are explicit.
  - Dependencies: T-006, T-011

- [ ] **T-013 [LEAF][DOC] Modules/USDUtils analysis**
  - Goal: Identify USDUtils role and dependencies in Scene/Importer systems.
  - In Scope: `Source/Modules/USDUtils`.
  - Out of Scope: Non-USD importer internals.
  - Deliverables: `Documentation/research/module-analysis/T-013-usdutils-module-analysis.md`
  - Acceptance: Interaction diagram between USDUtils and Scene/Importer is explicit.
  - Dependencies: T-006, T-010

- [ ] **T-014 [LEAF][DOC] Importer plugins cluster analysis**
  - Goal: Build unified contracts and divergence chains for importer plugins.
  - In Scope: `Source/plugins/importers/{AssimpImporter,MitsubaImporter,PBRTImporter,PythonImporter,USDImporter}`.
  - Out of Scope: Runtime render-pass algorithms.
  - Deliverables: `Documentation/research/module-analysis/T-014-importer-plugins-module-analysis.md`
  - Acceptance: Entry/conversion/failure paths for each importer are clearly separated.
  - Dependencies: T-006, T-010, T-013

- [ ] **T-015 [LEAF][DOC] Mogwai orchestration analysis**
  - Goal: Reconstruct Mogwai orchestration chains across RenderGraph/Scene/Pass.
  - In Scope: `Source/Mogwai`.
  - Out of Scope: Internal algorithm details inside single render passes.
  - Deliverables: `Documentation/research/module-analysis/T-015-mogwai-orchestration-module-analysis.md`
  - Acceptance: Sequence diagram covers app startup to main frame execution path.
  - Dependencies: T-006, T-009, T-010, T-011

- [ ] **T-016 [LEAF][DOC] RenderPasses utility/composition cluster analysis**
  - Goal: Analyze dependencies and scheduling chains for utility/composition passes.
  - In Scope: `AccumulatePass, BlitPass, ImageLoader, OverlaySamplePass, Utils, SimplePostFX, ToneMapper, TAA`.
  - Out of Scope: Path tracing and denoise-specific passes.
  - Deliverables: `Documentation/research/module-analysis/T-016-renderpasses-utility-composition-module-analysis.md`
  - Acceptance: Input/output resource and fallback paths are explicit.
  - Dependencies: T-006, T-009, T-011, T-015

- [ ] **T-017 [LEAF][DOC] RenderPasses denoise/upscale cluster analysis**
  - Goal: Analyze key logic and data paths for denoise/upscale pass family.
  - In Scope: `DLSSPass, NRDPass, SVGFPass, FLIPPass`.
  - Out of Scope: Non-denoise/upscale general passes.
  - Deliverables: `Documentation/research/module-analysis/T-017-renderpasses-denoise-upscale-module-analysis.md`
  - Acceptance: Each pass has minimal comparable input/output chain documented.
  - Dependencies: T-006, T-011, T-016

- [ ] **T-018 [LEAF][DOC] RenderPasses scene/debug/inspection cluster analysis**
  - Goal: Analyze scene debug and inspection chains (GBuffer/Debug/Inspector).
  - In Scope: `GBuffer, SceneDebugger, PixelInspectorPass, DebugPasses, TestPasses`.
  - Out of Scope: Primary path tracing rendering algorithms.
  - Deliverables: `Documentation/research/module-analysis/T-018-renderpasses-scene-debug-module-analysis.md`
  - Acceptance: Observability-related data flows and key breakpoints are covered.
  - Dependencies: T-006, T-010, T-011, T-016

- [ ] **T-019 [LEAF][DOC] RenderPasses path tracing/inverse cluster analysis**
  - Goal: Aggregate path tracing and inverse-rendering critical execution chains.
  - In Scope: `MinimalPathTracer, PathTracer, WhittedRayTracer, WARDiffPathTracer, RTXDIPass, ModulateIllumination, BSDFViewer, BSDFOptimizer, ErrorMeasurePass, SDFEditor, RenderPassTemplate`.
  - Out of Scope: UI-only tooling logic.
  - Deliverables: `Documentation/research/module-analysis/T-019-renderpasses-pathtracing-inverse-module-analysis.md`
  - Acceptance: At least 2 complete leaf->mid->root chains covering forward and inverse paths.
  - Dependencies: T-006, T-011, T-012, T-016, T-018

- [ ] **T-020 [LEAF][DOC] Samples foundation cluster analysis**
  - Goal: Analyze common startup/resource/rendering chains in foundation samples.
  - In Scope: `HelloDXR, MultiSampling, Visualization2D`.
  - Out of Scope: Advanced/template samples.
  - Deliverables: `Documentation/research/module-analysis/T-020-samples-foundation-module-analysis.md`
  - Acceptance: Unified sample skeleton chain and divergences are documented.
  - Dependencies: T-006, T-015, T-016

- [ ] **T-021 [LEAF][DOC] Samples advanced/template cluster analysis**
  - Goal: Analyze extension paths for advanced samples and templates.
  - In Scope: `CudaInterop, ShaderToy, SampleAppTemplate`.
  - Out of Scope: Foundation samples.
  - Deliverables: `Documentation/research/module-analysis/T-021-samples-advanced-template-module-analysis.md`
  - Acceptance: Template reuse boundaries and advanced extension points are explicit.
  - Dependencies: T-006, T-015, T-019

- [ ] **T-022 [LEAF][DOC] Tools cluster analysis**
  - Goal: Analyze tooling responsibilities and interaction boundaries.
  - In Scope: `FalcorTest, ImageCompare, RenderGraphEditor`.
  - Out of Scope: Core render pass algorithms.
  - Deliverables: `Documentation/research/module-analysis/T-022-tools-cluster-module-analysis.md`
  - Acceptance: Tooling integration boundaries and risk points are identified.
  - Dependencies: T-006, T-009, T-015

## DONE (Pending Review)
- [x] **T-001 [ARCH][DOC] Shadowmap sub-application architecture and full visualization test scene decomposition**
- [x] **T-002 [LEAF][DEV] Create Shadowmap sub-application skeleton and build entry**
- [x] **T-003 [LEAF][DEV] Implement Shadowmap render path (Depth Pass + Shadow Test + Lighting)**
- [x] **T-004 [LEAF][DEV] Implement visualization and test scene for Shadowmap validation**
- [x] **T-005 [LEAF][DEV] Final validation package and delivery docs for Shadowmap**
- [x] **T-006 [ARCH][DOC] Falcor full-module architecture decomposition and LEAF split**
- [x] **T-007 [LEAF][DOC] Falcor Core Runtime & Platform analysis**

## REVIEWED
- (none)

## BLOCKED
- (none)
