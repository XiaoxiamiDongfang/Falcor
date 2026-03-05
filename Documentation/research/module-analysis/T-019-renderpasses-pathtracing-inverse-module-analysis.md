# T-019 RenderPasses Path Tracing and Inverse Cluster Module Analysis

## Module Summary
- Scope: `Source/RenderPasses/{MinimalPathTracer, PathTracer, WhittedRayTracer, WARDiffPathTracer, RTXDIPass, ModulateIllumination, BSDFViewer, BSDFOptimizer, ErrorMeasurePass, SDFEditor, RenderPassTemplate}`，聚焦路径追踪与反演链路的执行契约。
- Goal: 建立 `R1..R6` 主根调用链，覆盖 forward path tracing、inverse differentiation、direct illumination、BSDF 优化、误差度量和交互编辑。
- Dominant chain: `R1 PathTracer` 与 `R2 WARDiffPathTracer` 为主计算核，`R4/R5/R6` 提供采样增强、材质反演与诊断闭环。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    FG[RenderGraph and script dispatch]

    FG --> R1[R1 PathTracer execute]
    R1 --> P11[beginFrame validate frame and channels]
    P11 --> P12[prepareMaterials and prepareLighting]
    P12 --> P13[prepareRTXDI and beginFrame]
    P13 --> P14[generatePaths compute]
    P14 --> P15[tracePass raytrace]
    P15 --> P16[resolvePass and endFrame]

    FG --> R2[R2 WARDiffPathTracer execute]
    R2 --> W21[beginFrame clear outputs and validate IO]
    W21 --> W22[updatePrograms]
    W22 --> W23[prepareResources]
    W23 --> W24[prepareDiffPathTracer block]
    W24 --> W25[tracePass with gradients]
    W25 --> W26[endFrame]

    FG --> R3[R3 Classic ray tracer cluster]
    R3 --> C31[Whitted execute with scene guard]
    C31 --> C32[Whitted prepareVars and raytrace]
    R3 --> C33[Minimal execute and light collection]
    C33 --> C34[Minimal prepareVars and raytrace]

    FG --> R4[R4 RTXDIPass execute]
    R4 --> D41[scene guard and option refresh]
    D41 --> D42[prepareSurfaceData compute]
    D42 --> D43[RTXDI update]
    D43 --> D44[finalShading compute and endFrame]

    FG --> R5[R5 BSDF tools execute]
    R5 --> B51[BSDFOptimizer optional optimizer pass]
    B51 --> B52[step update material params]
    B52 --> B53[executeViewerPass output]
    R5 --> B54[BSDFViewer execute and pixel debug readback]

    FG --> R6[R6 Diagnostics and editor cluster]
    R6 --> U61[ErrorMeasure execute diff and reduction]
    R6 --> U62[ModulateIllumination execute channel composition]
    R6 --> U63[SDFEditor execute GUI overlay and picking sync]
    R6 --> U64[RenderPassTemplate execute stub]
```

- `R1/R2` 形成 forward + inverse 主干，`P15` 与 `W25` 都以 `Scene::raytrace` 收口。
- `R6` 不是单一 pass，而是诊断型链路聚合，重点在可视化与验证，不在主渲染采样策略。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    REG[PluginRegistry]
    RD[RenderData and dictionary]
    SC[Scene and camera]
    RTX[RTXDI module]
    SG[SceneGradients]
    PD[PixelDebug]
    PR[ParallelReduction]
    UI[GUI and input events]

    R1[R1 PathTracer]
    R2[R2 WARDiffPathTracer]
    R3[R3 Classic ray tracers]
    R4[R4 RTXDIPass]
    R5[R5 BSDF tools]
    R6[R6 Diagnostics editor]

    REG -->|event| R1
    REG -->|event| R2
    REG -->|event| R3
    REG -->|event| R4
    REG -->|event| R5
    REG -->|event| R6

    RD -->|data| R1
    RD -->|data| R2
    RD -->|data| R3
    RD -->|data| R4
    RD -->|data| R5
    RD -->|data| R6

    SC -->|data| R1
    SC -->|data| R2
    SC -->|data| R3
    SC -->|data| R4
    SC -->|data| R5
    SC -->|data| R6

    R1 -->|call| RTX
    R4 -->|ownership| RTX

    R2 -->|ownership| SG
    R5 -->|call| SG

    R1 -->|call| PD
    R2 -->|call| PD
    R5 -->|call| PD

    R6 -->|call| PR
    UI -->|event| R6
    UI -->|event| R5
```

- `R4` 对 `RTX` 是 owner 关系，`R1` 对 `RTX` 是调用关系，体现“独立 RTXDIPass 与 PathTracer 内嵌 RTXDI”的双入口。
- `R2/R5` 共享 `SceneGradients`，前者生产梯度，后者聚合并更新材质参数。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem cluster must keep forward quality inverse optimization and debug observability consistent]

    P0 --> PS1[R1 strategy tiled path generation plus multi pass trace and resolve]
    PS1 --> O1[R1 output stable path traced color guide and NRD data]

    P0 --> PS2[R2 strategy differentiable trace with gradient blocks and debug hooks]
    PS2 --> O2[R2 output inverse gradients and debug buffers]

    P0 --> PS3[R3 strategy lightweight ray tracing baselines with explicit scene guards]
    PS3 --> O3[R3 output deterministic baseline lighting for regression]

    P0 --> PS4[R4 strategy standalone RTXDI direct illumination pipeline]
    PS4 --> O4[R4 output direct illumination channels with surface prep and final shading]

    P0 --> PS5[R5 strategy optimize material params and visualize convergence]
    PS5 --> O5[R5 output optimizer driven BSDF fitting and viewer diagnostics]

    P0 --> PS6[R6 strategy compose illumination measure error and interactive editing]
    PS6 --> O6[R6 output debug overlays error metrics and template extension point]

    O1 --> Z[Result path tracing inverse and diagnostic tasks remain executable and analyzable]
    O2 --> Z
    O3 --> Z
    O4 --> Z
    O5 --> Z
    O6 --> Z
```

- `PS1..PS6` 与 `R1..R6` 一一对应，避免把反演与工具链路混入宏观描述。
- `O6` 明确把 `RenderPassTemplate` 归入扩展落点，而不是当前算法主路径。

## Key Types and Members (Main-focused)
| RootId | Type / Symbol | Role | Main Members / Methods | Diagram Ref |
|---|---|---|---|---|
| R1 | `PathTracer` | 主路径追踪编排入口 | `execute()`, `beginFrame()`, `prepareResources()`, `tracePass()`, `resolvePass()` | CallFlow:R1->P16 |
| R1 | `PathTracer::TracePass` | RT 子阶段执行器 | `prepareProgram()`, `pProgram`, `pBindingTable`, `pVars` | Interaction:R1->SC |
| R2 | `WARDiffPathTracer` | 可微路径追踪入口 | `execute()`, `beginFrame()`, `prepareDiffPathTracer()`, `tracePass()` | CallFlow:R2->W26 |
| R2 | `ParameterBlock gDiffPTData` | 反演参数与梯度数据块 | `mpDiffPTBlock`, `bindShaderData()` | Interaction:R2->SG |
| R3 | `WhittedRayTracer` | 经典 Whitted 基线路径 | `execute()`, `setScene()`, `prepareVars()` | CallFlow:R3->C32 |
| R3 | `MinimalPathTracer` | 最小路径追踪基线 | `execute()`, `setScene()`, `prepareVars()` | CallFlow:R3->C34 |
| R4 | `RTXDIPass` | 独立 RTXDI Pass 编排器 | `execute()`, `prepareSurfaceData()`, `finalShading()`, `setScene()` | CallFlow:R4->D44 |
| R5 | `BSDFOptimizer` | 材质参数优化主入口 | `executeOptimizerPass()`, `step()`, `executeViewerPass()`, `execute()` | CallFlow:R5->B53 |
| R5 | `BSDFViewer` | BSDF 可视化与像素调试入口 | `execute()`, `setScene()`, `onMouseEvent()` | CallFlow:R5->B54 |
| R6 | `ErrorMeasurePass` | 误差测度与统计入口 | `execute()`, `runDifferencePass()`, `runReductionPasses()` | CallFlow:R6->U61 |
| R6 | `ModulateIllumination` | 通道调制组合器 | `execute()`, `reflect()`, option flags for channel validity | CallFlow:R6->U62 |
| R6 | `SDFEditor` | 交互式 SDF 编辑器 | `setScene()`, `execute()`, `onKeyEvent()`, `onMouseEvent()` | CallFlow:R6->U63 |
| R6 | `RenderPassTemplate` | 扩展模板骨架 | `reflect()`, `execute()` | CallFlow:R6->U64 |

## Evidence Table
| ID | RootId | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|---|
| E01 | R1 | root | CallFlow:R1->P16 | `PathTracer::execute()` 固定按 `beginFrame -> updatePrograms -> prepareResources -> preparePathTracer -> generatePaths -> tracePass -> resolvePass -> endFrame` 执行。 | `Source/RenderPasses/PathTracer/PathTracer.cpp:447`; `Source/RenderPasses/PathTracer/PathTracer.cpp:449`; `Source/RenderPasses/PathTracer/PathTracer.cpp:455`; `Source/RenderPasses/PathTracer/PathTracer.cpp:462`; `Source/RenderPasses/PathTracer/PathTracer.cpp:473`; `Source/RenderPasses/PathTracer/PathTracer.cpp:484`; `Source/RenderPasses/PathTracer/PathTracer.cpp:486` | `PathTracer::execute` | 覆盖 R1 主调用链。 |
| E02 | R1 | mid | Interaction:R1->RTX | R1 在 `prepareRTXDI()` 中按开关创建/销毁 RTXDI，并在帧内调用 `beginFrame/update`。 | `Source/RenderPasses/PathTracer/PathTracer.cpp:1050`; `Source/RenderPasses/PathTracer/PathTracer.cpp:1054`; `Source/RenderPasses/PathTracer/PathTracer.cpp:1064`; `Source/RenderPasses/PathTracer/PathTracer.cpp:1183`; `Source/RenderPasses/PathTracer/PathTracer.cpp:1184`; `Source/RenderPasses/PathTracer/PathTracer.cpp:468` | `prepareRTXDI`, `mpRTXDI` | 对应 R1 与 RTXDI 的调用语义。 |
| E03 | R1 | leaf | ProblemFlow:PS1->O1 | `beginFrame()` 对分辨率不一致会禁用 pass，并在无 scene 或禁用时清空输出后提前返回。 | `Source/RenderPasses/PathTracer/PathTracer.cpp:1142`; `Source/RenderPasses/PathTracer/PathTracer.cpp:1155`; `Source/RenderPasses/PathTracer/PathTracer.cpp:1159`; `Source/RenderPasses/PathTracer/PathTracer.cpp:1161`; `Source/RenderPasses/PathTracer/PathTracer.cpp:1173` | `PathTracer::beginFrame` | 证明 R1 的失败防护分支。 |
| E04 | R2 | root | CallFlow:R2->W26 | `WARDiffPathTracer::execute()` 按 `beginFrame -> updatePrograms -> prepareResources -> prepareDiffPathTracer -> tracePass -> endFrame` 串行执行。 | `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:221`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:223`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:227`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:230`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:234`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:238`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:240` | `WARDiffPathTracer::execute` | 覆盖 R2 主链。 |
| E05 | R2 | mid | Interaction:R2->SG | R2 在 trace pass 里绑定 `gDiffPTData`、`gSceneGradients` 并最终 `raytrace`。 | `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:413`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:418`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:623`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:628`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:645` | `prepareDiffPathTracer`, `tracePass` | 对应 R2 梯度交互链。 |
| E06 | R2 | leaf | ProblemFlow:PS2->O2 | `beginFrame()` 会先清空输出并校验 I/O 尺寸，不满足时禁用并返回。 | `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:518`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:522`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:537`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:554`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:558`; `Source/RenderPasses/WARDiffPathTracer/WARDiffPathTracer.cpp:571` | `WARDiffPathTracer::beginFrame` | R2 具备显式容错路径。 |
| E07 | R3 | root | CallFlow:R3->C32 | `WhittedRayTracer::execute()` 在 scene 有效时准备 vars、绑定 I/O 并发起 `raytrace`。 | `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:128`; `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:140`; `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:167`; `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:190`; `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:196` | `WhittedRayTracer::execute` | R3 子链之一。 |
| E08 | R3 | mid | Interaction:R3->SC | `WhittedRayTracer::setScene()` 重建 RT program 和 binding table（raygen/miss/hit groups）。 | `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:256`; `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:260`; `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:275`; `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:284`; `Source/RenderPasses/WhittedRayTracer/WhittedRayTracer.cpp:294` | `WhittedRayTracer::setScene` | 对应 R3 与 Scene 绑定关系。 |
| E09 | R3 | leaf | ProblemFlow:PS3->O3 | `MinimalPathTracer` 在无 scene 时清空输出并返回，有 scene 时拉取 emissive lights 后执行 raytrace。 | `Source/RenderPasses/MinimalPathTracer/MinimalPathTracer.cpp:121`; `Source/RenderPasses/MinimalPathTracer/MinimalPathTracer.cpp:128`; `Source/RenderPasses/MinimalPathTracer/MinimalPathTracer.cpp:140`; `Source/RenderPasses/MinimalPathTracer/MinimalPathTracer.cpp:142`; `Source/RenderPasses/MinimalPathTracer/MinimalPathTracer.cpp:196` | `MinimalPathTracer::execute` | 覆盖 R3 另一子链及 fallback。 |
| E10 | R4 | root | CallFlow:R4->D44 | `RTXDIPass::execute()` 统一执行 `prepareSurfaceData -> RTXDI update -> finalShading -> endFrame`。 | `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:98`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:133`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:135`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:137`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:139`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:141` | `RTXDIPass::execute` | 覆盖 R4 主链。 |
| E11 | R4 | mid | Interaction:R4->RTX | R4 两个 compute stage 都绑定 scene + RTXDI 数据并 dispatch 到 `mFrameDim`。 | `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:196`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:220`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:221`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:227`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:261`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:262`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:277` | `prepareSurfaceData`, `finalShading` | 对应 R4 的 ownership+call。 |
| E12 | R4 | leaf | ProblemFlow:PS4->O4 | R4 在无 scene 时清空输出；scene 更新触发 `recreatePrograms()`；`setScene()` 重新创建 `RTXDI`。 | `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:100`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:103`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:108`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:111`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:144`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:149`; `Source/RenderPasses/RTXDIPass/RTXDIPass.cpp:158` | `setScene`, `recreatePrograms` | 明确 R4 的回退和重建语义。 |
| E13 | R5 | root | CallFlow:R5->B53 | `BSDFOptimizer::execute()` 在开启优化时执行 optimizer + step，然后统一执行 viewer pass 输出。 | `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:257`; `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:264`; `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:266`; `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:267`; `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:281`; `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:283` | `BSDFOptimizer::execute` | 覆盖 R5 主链。 |
| E14 | R5 | mid | Interaction:R5->PD | `BSDFViewer::execute()` 在执行前后驱动 `PixelDebug`，并使用 staging+fence 做像素读回同步。 | `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:223`; `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:224`; `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:227`; `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:231`; `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:233`; `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:237`; `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:532`; `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:539` | `BSDFViewer::execute`, `onMouseEvent` | 对应 R5 调试交互链。 |
| E15 | R5 | leaf | ProblemFlow:PS5->O5 | `BSDFViewer` 无 scene/material 会清空输出；`BSDFOptimizer` 也在无 scene 下短路，保证安全退化。 | `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:173`; `Source/RenderPasses/BSDFViewer/BSDFViewer.cpp:175`; `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:215`; `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:216`; `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:243`; `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:245` | scene guards | 覆盖 R5 fallback。 |
| E16 | R6 | root | CallFlow:R6->U61 | `ErrorMeasurePass::execute()` 缺 reference 时直接拷贝 source；有 reference 时运行差分与归约并选择输出。 | `Source/RenderPasses/ErrorMeasurePass/ErrorMeasurePass.cpp:131`; `Source/RenderPasses/ErrorMeasurePass/ErrorMeasurePass.cpp:155`; `Source/RenderPasses/ErrorMeasurePass/ErrorMeasurePass.cpp:159`; `Source/RenderPasses/ErrorMeasurePass/ErrorMeasurePass.cpp:163`; `Source/RenderPasses/ErrorMeasurePass/ErrorMeasurePass.cpp:164`; `Source/RenderPasses/ErrorMeasurePass/ErrorMeasurePass.cpp:175`; `Source/RenderPasses/ErrorMeasurePass/ErrorMeasurePass.cpp:181` | `ErrorMeasurePass::execute` | 覆盖 R6 测度主链。 |
| E17 | R6 | mid | Interaction:R6->UI | `SDFEditor` 在 execute 中执行 GUI pass 与 picking readback，同时通过键鼠事件驱动编辑状态。 | `Source/RenderPasses/SDFEditor/SDFEditor.cpp:1210`; `Source/RenderPasses/SDFEditor/SDFEditor.cpp:1239`; `Source/RenderPasses/SDFEditor/SDFEditor.cpp:1246`; `Source/RenderPasses/SDFEditor/SDFEditor.cpp:1249`; `Source/RenderPasses/SDFEditor/SDFEditor.cpp:1251`; `Source/RenderPasses/SDFEditor/SDFEditor.cpp:1394`; `Source/RenderPasses/SDFEditor/SDFEditor.cpp:1413`; `Source/RenderPasses/SDFEditor/SDFEditor.cpp:1611`; `Source/RenderPasses/SDFEditor/SDFEditor.cpp:1647` | `SDFEditor::execute`, `onKeyEvent`, `onMouseEvent` | 对应 R6 交互编辑链。 |
| E18 | R6 | leaf | ProblemFlow:PS6->O6 | `ModulateIllumination` 按输入有效性动态关断通道并做尺寸检查；`RenderPassTemplate` 提供无资源约束的空模板执行骨架。 | `Source/RenderPasses/ModulateIllumination/ModulateIllumination.cpp:151`; `Source/RenderPasses/ModulateIllumination/ModulateIllumination.cpp:158`; `Source/RenderPasses/ModulateIllumination/ModulateIllumination.cpp:186`; `Source/RenderPasses/ModulateIllumination/ModulateIllumination.cpp:201`; `Source/RenderPasses/ModulateIllumination/ModulateIllumination.cpp:218`; `Source/RenderPasses/RenderPassTemplate/RenderPassTemplate.cpp:42`; `Source/RenderPasses/RenderPassTemplate/RenderPassTemplate.cpp:51`; `Source/RenderPasses/RenderPassTemplate/RenderPassTemplate.cpp:55` | `ModulateIllumination::execute`, `RenderPassTemplate::execute` | 覆盖 R6 的稳定降级与扩展锚点。 |

## Risks / Unknowns
- Risk: `R1/R2` 都有 I/O 尺寸门禁，Graph 接线变化时会直接禁用或清空输出，容易被误判为算法失败。
- Risk: `R5` 优化流程依赖 `SceneGradients` 读回与 Adam 步进，若材质参数尺度不匹配，收敛速度和稳定性会波动。
- Unknown: `R6` 里的 `RenderPassTemplate` 是空模板，真实扩展策略取决于后续具体实现，不在当前代码中可验证。
