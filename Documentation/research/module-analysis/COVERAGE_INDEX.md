# COVERAGE INDEX

Baseline: Falcor Source decomposition from `T-006` (46 modules, 16 execution clusters).

| Cluster/Module | Baseline Path | Doc TaskId | Report Path | Status | Last Audit Date | Notes |
|---|---|---|---|---|---|---|
| Falcor Core Runtime & Platform | `Source/Falcor/Core` (exclude API/Program/State) | T-007 | `Documentation/research/module-analysis/T-007-falcor-core-runtime-platform-module-analysis.md` | done | 2026-03-05 | Report completed and Mermaid strict validation passed. |
| Falcor Graphics API / Program / State | `Source/Falcor/Core/API`, `Source/Falcor/Core/Program`, `Source/Falcor/Core/State` | T-008 | `Documentation/research/module-analysis/T-008-falcor-api-program-state-module-analysis.md` | done | 2026-03-05 | Main-first three-core-flow analysis completed with root coverage. |
| Falcor RenderGraph Infrastructure | `Source/Falcor/RenderGraph`, framework-level `Source/Falcor/RenderPasses` | T-009 | `Documentation/research/module-analysis/T-009-falcor-rendergraph-infra-module-analysis.md` | todo | 2026-03-05 | Compile/execute/resource orchestration chains. |
| Falcor Scene System | `Source/Falcor/Scene` | T-010 | `Documentation/research/module-analysis/T-010-falcor-scene-system-module-analysis.md` | todo | 2026-03-05 | CPU-to-GPU scene data chains. |
| Falcor Rendering Subsystem | `Source/Falcor/Rendering` | T-011 | `Documentation/research/module-analysis/T-011-falcor-rendering-system-module-analysis.md` | todo | 2026-03-05 | Material and lighting runtime chains. |
| Falcor DiffRendering Subsystem | `Source/Falcor/DiffRendering` | T-012 | `Documentation/research/module-analysis/T-012-falcor-diffrendering-module-analysis.md` | todo | 2026-03-05 | Differentiable/inverse path linkage. |
| Modules/USDUtils | `Source/Modules/USDUtils` | T-013 | `Documentation/research/module-analysis/T-013-usdutils-module-analysis.md` | todo | 2026-03-05 | Scene/importer USD utilities. |
| Importer Plugins Cluster | `Source/plugins/importers/*` | T-014 | `Documentation/research/module-analysis/T-014-importer-plugins-module-analysis.md` | todo | 2026-03-05 | Unified importer contract and divergence. |
| Mogwai Orchestration | `Source/Mogwai` | T-015 | `Documentation/research/module-analysis/T-015-mogwai-orchestration-module-analysis.md` | todo | 2026-03-05 | App-level orchestration flow. |
| RenderPasses Utility/Composition Cluster | `Source/RenderPasses/{AccumulatePass,BlitPass,ImageLoader,OverlaySamplePass,Utils,SimplePostFX,ToneMapper,TAA}` | T-016 | `Documentation/research/module-analysis/T-016-renderpasses-utility-composition-module-analysis.md` | todo | 2026-03-05 | Utility and composition resource flow. |
| RenderPasses Denoise/Upscale Cluster | `Source/RenderPasses/{DLSSPass,NRDPass,SVGFPass,FLIPPass}` | T-017 | `Documentation/research/module-analysis/T-017-renderpasses-denoise-upscale-module-analysis.md` | todo | 2026-03-05 | Denoise/upscale IO and fallback chains. |
| RenderPasses Scene/Debug/Inspection Cluster | `Source/RenderPasses/{GBuffer,SceneDebugger,PixelInspectorPass,DebugPasses,TestPasses}` | T-018 | `Documentation/research/module-analysis/T-018-renderpasses-scene-debug-module-analysis.md` | todo | 2026-03-05 | Observability and debug chain coverage. |
| RenderPasses PathTracing/Inverse Cluster | `Source/RenderPasses/{MinimalPathTracer,PathTracer,WhittedRayTracer,WARDiffPathTracer,RTXDIPass,ModulateIllumination,BSDFViewer,BSDFOptimizer,ErrorMeasurePass,SDFEditor,RenderPassTemplate}` | T-019 | `Documentation/research/module-analysis/T-019-renderpasses-pathtracing-inverse-module-analysis.md` | todo | 2026-03-05 | Forward + inverse rendering chain coverage. |
| Samples Foundation Cluster | `Source/Samples/{HelloDXR,MultiSampling,Visualization2D}` | T-020 | `Documentation/research/module-analysis/T-020-samples-foundation-module-analysis.md` | todo | 2026-03-05 | Shared sample skeleton flow. |
| Samples Advanced/Template Cluster | `Source/Samples/{CudaInterop,ShaderToy,SampleAppTemplate}` | T-021 | `Documentation/research/module-analysis/T-021-samples-advanced-template-module-analysis.md` | todo | 2026-03-05 | Template extension and advanced paths. |
| Tools Cluster | `Source/Tools/{FalcorTest,ImageCompare,RenderGraphEditor}` | T-022 | `Documentation/research/module-analysis/T-022-tools-cluster-module-analysis.md` | todo | 2026-03-05 | Tool-engine boundary and risks. |
