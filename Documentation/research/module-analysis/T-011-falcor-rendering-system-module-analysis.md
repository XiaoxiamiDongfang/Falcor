# T-011 Falcor Rendering System Module Analysis

## Module Summary
- Scope: `Source/Falcor/Rendering`，聚焦 Lights/Materials/RTXDI 的运行链路。
- Main roots: `R1=RTXDI frame sampling root`，`R2=BSDF integration root`，`R3=Emissive BVH sampling root`。
- Core problem: 在动态光照与材质变化下，保持采样数据、材质积分结果与 GPU 绑定一致。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    subgraph R1["R1 Main Entry: RTXDI frame sampling"]
        R1A["R1 RTXDI::beginFrame"]
        R1B["R1 consume Scene UpdateFlags"]
        R1C["R1 ensure ILightCollection and frame resources"]
        R1D["R1 RTXDI::update"]
        R1E["R1 updateLights and updateEnvLight"]
        R1F["R1 setRTXDIFrameParameters and presampleLights"]
        R1G{"R1 mode"}
        R1H["R1 generateCandidates only"]
        R1I["R1 + visibility + spatialResampling"]
        R1J["R1 + visibility + temporalResampling"]
        R1K["R1 + visibility + spatiotemporalResampling"]
        R1L["R1 store output reservoir id"]

        R1A --> R1B --> R1C --> R1D --> R1E --> R1F --> R1G
        R1G -->|NoResampling| R1H --> R1L
        R1G -->|Spatial| R1I --> R1L
        R1G -->|Temporal| R1J --> R1L
        R1G -->|Spatiotemporal| R1K --> R1L
    end

    subgraph R2["R2 Main Entry: BSDF integration"]
        R2A["R2 BSDFIntegrator::integrateIsotropic"]
        R2B["R2 validate material id and input angles"]
        R2C["R2 upload cos theta buffer"]
        R2D["R2 allocate intermediate and final buffers"]
        R2E["R2 integrationPass bind material id and Scene data"]
        R2F["R2 finalPass reduce to final results"]
        R2G["R2 copy readback buffer and submit"]
        R2H["R2 map staging buffer to CPU output"]

        R2A --> R2B --> R2C --> R2D --> R2E --> R2F --> R2G --> R2H
    end

    subgraph R3["R3 Main Entry: Emissive BVH sampler update"]
        R3A["R3 LightBVHSampler::update"]
        R3B{"R3 light collection changed"}
        R3C["R3 setLightCollection and create LightBVH"]
        R3D["R3 inspect collection update flags"]
        R3E{"R3 rebuild or refit"}
        R3F["R3 LightBVHBuilder::build"]
        R3G["R3 LightBVH::refit"]
        R3H["R3 sampler changed and bindShaderData ready"]

        R3A --> R3B
        R3B -->|yes| R3C --> R3D
        R3B -->|no| R3D
        R3D --> R3E
        R3E -->|rebuild| R3F --> R3H
        R3E -->|refit| R3G --> R3H
    end
```

- `R1` 覆盖每帧光照候选生成与重采样流程。
- `R2` 覆盖材质积分从参数输入到 CPU 结果读回流程。
- `R3` 覆盖发光几何采样结构的重建/重拟合流程。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    R1N["R1 RTXDI goal frame level light candidate orchestration solve dynamic light reuse"]
    R2N["R2 BSDFIntegrator goal material response integration solve material lookup to numeric result"]
    R3N["R3 LightBVHSampler goal emissive triangle sampling acceleration solve scalable emissive selection"]

    SCN["Scene and IScene goal provide camera lights materials states solve runtime source-of-truth"]
    LCOL["ILightCollection goal expose emissive triangles and updates solve emissive data feed"]
    LBUILDER["LightBVHBuilder goal build hierarchical light tree solve rebuild path"]
    LBVH["LightBVH goal hold nodes and refit kernels solve incremental update path"]
    CPASS["ComputePass goal execute GPU kernels solve data transform and resampling"]
    PSTATS["PixelStats goal ray statistics instrumentation solve runtime observability"]
    GVS["GridVolumeSampler goal volume sampling policy defines solve heterogeneous volume modes"]

    R1N -->|call| SCN
    R1N -->|call| CPASS
    R1N -->|data| LCOL
    R1N -->|sync| PSTATS

    R2N -->|call| SCN
    R2N -->|call| CPASS
    R2N -->|data| SCN

    R3N -->|call| LCOL
    R3N -->|call| LBUILDER
    R3N -->|ownership| LBVH
    LBVH -->|data| CPASS

    R1N -->|data| GVS
```

- `R1` 通过 Scene/LightCollection 拉取实时状态，再把数据送入多阶段 ComputePass。
- `R2` 将 `materialID + Scene shader data` 映射到积分结果，形成材质参数可追踪链。
- `R3` 在 `layout/matrix` 变化时在 `build/refit` 之间切换，控制重建成本。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0["Main problem keep lighting and material sampling coherent under dynamic scene changes"]

    P0 --> R1P["R1 problem frame to frame light and env changes invalidate sampling state"]
    R1P --> R1S1["R1 strategy map Scene UpdateFlags to RTXDI internal flags in beginFrame"]
    R1S1 --> R1S2["R1 strategy refresh light buffers and PDFs before candidate generation"]
    R1S2 --> R1S3["R1 strategy mode based resampling and reservoir ping pong"]
    R1S3 --> R1O["R1 outcome stable per frame light candidate reuse path"]

    P0 --> R2P["R2 problem material response must be integrated with scene consistent shader context"]
    R2P --> R2S1["R2 strategy create integration and final compute passes from Scene defines and modules"]
    R2S1 --> R2S2["R2 strategy bind material id plus Scene data then execute two stage reduction"]
    R2S2 --> R2S3["R2 strategy copy and submit then map readback buffer for deterministic output"]
    R2S3 --> R2O["R2 outcome traceable material parameter to result pipeline"]

    P0 --> R3P["R3 problem emissive geometry updates can invalidate importance structure"]
    R3P --> R3S1["R3 strategy listen to LightCollection update flags and mark rebuild or refit"]
    R3S1 --> R3S2["R3 strategy choose build for layout change and refit for matrix change"]
    R3S2 --> R3S3["R3 strategy bind BVH buffers into shader variables after update"]
    R3S3 --> R3O["R3 outcome scalable emissive sampling with controlled update cost"]

    R1O --> OUT["Result Rendering subsystem keeps light/material sampling chain consistent and debuggable"]
    R2O --> OUT
    R3O --> OUT
```

- `R1/R2/R3` 都从同一问题出发，但分别解决光照重采样、材质积分、发光几何采样结构更新。
- 三条链最终收敛到“可复用、可追踪、可调试”的渲染采样执行面。

## Key Types and Members (Main-focused)
| Type | RootId | Role | Main Members | Key Methods |
|---|---|---|---|---|
| `RTXDI` | R1 | 每帧光照候选与重采样编排 | `mpScene`, `mUpdateFlags`, `mLights`, `mFlags`, `mpLightInfoBuffer`, `mpUpdateLightsPass` | `beginFrame()`, `update()`, `updateLights()`, `updateEnvLight()` |
| `BSDFIntegrator` | R2 | 材质响应数值积分器 | `mpScene`, `mpIntegrationPass`, `mpFinalPass`, `mpCosThetaBuffer`, `mpFinalResultBuffer` | `integrateIsotropic()`, `integrationPass()`, `finalPass()` |
| `LightBVHSampler` | R3 | 发光三角形 BVH 采样器 | `mOptions`, `mpBVHBuilder`, `mpBVH`, `mNeedsRebuild`, `mLightCollectionUpdateFlags` | `update()`, `bindShaderData()`, `setOptions()` |
| `LightBVH` | R3 | 发光层次结构数据容器 | `mpBVHNodesBuffer`, `mpTriangleIndicesBuffer`, `mpNodeIndicesBuffer`, `mIsValid` | `refit()`, `finalize()`, `bindShaderData()` |
| `PixelStats` | R1 | 运行态采样统计与观测 | `mpComputeRayCount`, `mpParallelReduction`, `mpReductionResult`, `mStats` | `beginFrame()`, `endFrame()`, `prepareProgram()` |
| `GridVolumeSampler` | R1 | 体积采样策略开关容器 | `mpScene`, `mOptions` | `getDefines()`, `renderUI()`, `bindShaderData()` |

## Evidence Table
| ID | RootId | Diagram Ref | Type | Claim | Evidence |
|---|---|---|---|---|---|
| E01 | R1 | CallFlow:R1A->R1C | call | `RTXDI::beginFrame()` 先根据 `Scene::UpdateFlags` 置位内部标记，并确保 light collection 存在。 | `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:169`, `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:174`, `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:181` |
| E02 | R1 | Interaction:R1N->SCN | interaction | `RTXDI` 构造时连接 scene update signal，把场景变化累积到 `mUpdateFlags`。 | `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:95` |
| E03 | R1 | ProblemFlow:R1S1 | problem | `beginFrame()` 将 light/env/render setting 变化映射为 `update*` 标记，驱动后续刷新。 | `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:210`, `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:220` |
| E04 | R1 | CallFlow:R1D->R1L | call | `RTXDI::update()` 顺序执行 `updateLights/updateEnvLight/presample`，再按 mode 选择重采样路径。 | `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:249`, `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:255`, `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:267` |
| E05 | R1 | Interaction:R1N->CPASS | interaction | `updateLights()` 将 light buffers 和 scene 数据绑定到 `mpUpdateLightsPass` 并执行 compute。 | `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:470`, `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:483`, `Source/Falcor/Rendering/RTXDI/RTXDI.cpp:484` |
| E06 | R2 | CallFlow:R2A->R2D | call | `integrateIsotropic()` 校验 `materialID/cosThetas` 后上传角度并分配中间与最终结果 buffer。 | `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:87`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:90`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:100`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:110` |
| E07 | R2 | Interaction:R2N->SCN | interaction | `BSDFIntegrator` 构造时从 `Scene` 拉取 shader modules/type conformances/scene defines 创建 compute passes。 | `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:57`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:59`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:60`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:64` |
| E08 | R2 | ProblemFlow:R2S2 | problem | `integrationPass()` 将 `materialID`、`cosThetas` 和 `gScene` 一起绑定，保证材质参数来源可追踪。 | `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:149`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:150`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:153` |
| E09 | R2 | CallFlow:R2F->R2H | call | 两阶段 pass 后复制到 staging buffer，并 `submit(true)` 等待 GPU 完成再 map 读回。 | `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:123`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:126`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:129`, `Source/Falcor/Rendering/Materials/BSDFIntegrator.cpp:132` |
| E10 | R3 | CallFlow:R3A->R3E | call | `LightBVHSampler::update()` 根据 light collection 更新标记决定 rebuild 或 refit。 | `Source/Falcor/Rendering/Lights/LightBVHSampler.cpp:36`, `Source/Falcor/Rendering/Lights/LightBVHSampler.cpp:51`, `Source/Falcor/Rendering/Lights/LightBVHSampler.cpp:63`, `Source/Falcor/Rendering/Lights/LightBVHSampler.cpp:69` |
| E11 | R3 | Interaction:R3N->LCOL | interaction | `EmissiveLightSampler::setLightCollection()` 订阅 `ILightCollection` 的 update signal 并累积 flags。 | `Source/Falcor/Rendering/Lights/EmissiveLightSampler.cpp:41`, `Source/Falcor/Rendering/Lights/EmissiveLightSampler.cpp:51` |
| E12 | R3 | ProblemFlow:R3S2 | problem | `LightBVHBuilder::build()` 在 layout 变化时重建并调用 `bvh.finalize()`，完成结构收敛。 | `Source/Falcor/Rendering/Lights/LightBVHBuilder.cpp:228`, `Source/Falcor/Rendering/Lights/LightBVHBuilder.cpp:302`, `Source/Falcor/Rendering/Lights/LightBVHBuilder.cpp:308` |
| E13 | R3 | ProblemFlow:R3S3 | problem | `LightBVH::refit()` 绑定 lights 与 BVH buffers 后分别执行 leaf/internal update kernels。 | `Source/Falcor/Rendering/Lights/LightBVH.cpp:49`, `Source/Falcor/Rendering/Lights/LightBVH.cpp:58`, `Source/Falcor/Rendering/Lights/LightBVH.cpp:67`, `Source/Falcor/Rendering/Lights/LightBVH.cpp:85` |
| E14 | R1 | Interaction:R1N->PSTATS | interaction | `PixelStats` 提供 begin/end frame 与 program define 绑定，用于采样链路观测。 | `Source/Falcor/Rendering/Utils/PixelStats.cpp:65`, `Source/Falcor/Rendering/Utils/PixelStats.cpp:110`, `Source/Falcor/Rendering/Utils/PixelStats.cpp:138` |

## Risks / Unknowns
- Risk: `RTXDI` 在大量状态变更时会触发多级 buffer/texture 重新分配，峰值帧可能抖动。
- Risk: `BSDFIntegrator` 依赖 GPU readback（`submit(true)`），大批量查询会放大同步成本。
- Unknown: 本任务未展开 `Rendering/Materials/*.slang` 的所有 BRDF 具体公式，仅覆盖参数链和执行链。
