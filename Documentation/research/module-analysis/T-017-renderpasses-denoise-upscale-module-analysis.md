# T-017 RenderPasses Denoise and Upscale Cluster Module Analysis

## Module Summary
- Scope: `Source/RenderPasses/{DLSSPass, NRDPass, SVGFPass, FLIPPass}`，聚焦每个 pass 的输入输出契约、主执行链和 fallback 分支。
- Goal: 构建四个主根 `R1..R4` 的可比链路：去噪（SVGF/NRD）、上采样（DLSS）、质量评估（FLIP）。
- Dominant chain: 输入资源进入 `R2/R3` 去噪，再进入 `R1` 上采样，`R4` 作为误差评估旁路输出指标与可视化。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    IN0[RenderGraph frame inputs]

    IN0 --> R3[R3 SVGFPass execute]
    R3 --> S31[computeLinearZAndNormal]
    S31 --> S32[computeReprojection]
    S32 --> S33[computeFilteredMoments]
    S33 --> S34[computeAtrousDecomposition]
    S34 --> S35[filtered output or direct blit fallback]

    IN0 --> R2[R2 NRDPass execute]
    R2 --> N21[compile reinit when needed]
    N21 --> N22[executeInternal pack radiance and method settings]
    N22 --> N23[GetComputeDispatches and per dispatch execute]
    N23 --> N24[submit command list]
    R2 --> N25[disabled path blit or clear fallback]

    IN0 --> R1[R1 DLSSPass executeInternal]
    R1 --> D11[disabled or no scene then direct blit]
    R1 --> D12[recreate initializeDLSS and optional requestRecompile]
    D12 --> D13[evaluateDLSS]
    D13 --> D14[optional internal buffer blit to pass output]

    IN0 --> R4[R4 FLIPPass execute]
    R4 --> F41[validate resources and update programs]
    F41 --> F42[optional compute luminance and exposure parameters]
    F42 --> F43[compute FLIP error and exposure maps]
    F43 --> F44[optional pooled metrics via parallel reduction]
```

- `R2/R3` 都有“启用主路径 + 停用 fallback”双分支，保证图连接错误时仍有确定输出。
- `R4` 不参与实时上采样闭环，定位是误差评估与度量输出。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    RD[RenderData resources goal provide per frame textures solve pass wiring]
    SC[Scene and Camera goal provide jitter and matrices solve temporal context]

    R1[R1 DLSSPass goal upscale with NGX solve low resolution reconstruction]
    NGX[NGXWrapper goal query and evaluate DLSS solve vendor upscaler integration]

    R2[R2 NRDPass goal denoise with NRD dispatch solve ray noise suppression]
    NRD[NRD SDK pipelines goal schedule compute dispatch solve method specific denoising]

    R3[R3 SVGFPass goal temporal variance guided filter solve stochastic noise]
    SFBO[SVGF history FBOs goal hold reprojection moments history solve temporal reuse]

    R4[R4 FLIPPass goal perceptual difference map solve quality evaluation]
    PR[ParallelReduction goal pooled min max mean solve aggregate quality metrics]

    RD -->|data| R1
    RD -->|data| R2
    RD -->|data| R3
    RD -->|data| R4

    SC -->|data| R1
    SC -->|data| R2
    R3 -->|ownership| SFBO

    R1 -->|call| NGX
    R2 -->|call| NRD
    R4 -->|call| PR

    R3 -->|data| R1
    R2 -->|data| R1
    R1 -->|event| R4
```

- `R1` 通过 `NGXWrapper` 解耦厂商接口，保持 RenderPass 级别接口稳定。
- `R3` 的历史 FBO ownership 是 temporal 质量的核心状态依赖。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem denoise and upscale pipeline must stabilize noisy frames while keeping robust fallback]

    P0 --> S1[R3 strategy temporal reprojection plus atrous iterations for stable denoise]
    P0 --> S2[R2 strategy NRD method dispatch with pack and resource mapping]
    P0 --> S3[R1 strategy NGX based upscaling with dynamic resolution and scene jitter]
    P0 --> S4[R4 strategy FLIP perceptual map and pooled metrics for quality validation]

    S1 --> O1[Output temporally filtered image or direct color fallback]
    S2 --> O2[Output filtered radiance or motion outputs with disabled fallback]
    S3 --> O3[Output upscaled color with internal buffer fallback and recompile guard]
    S4 --> O4[Output error map exposure map and optional mean min max statistics]

    O1 --> Z[Result explicit denoise upscale quality loop with deterministic fallback behavior]
    O2 --> Z
    O3 --> Z
    O4 --> Z
```

- `S1..S4` 与 `R1..R4` 一一对应，保证四个主入口都在“问题-解法-结果”链中闭环。
- `Z` 强调该簇的目标不是单一画质提升，而是“可执行 + 可回退 + 可度量”。

## Key Types and Members (Main-focused)
| RootId | Type / Symbol | Role | Main Members / Methods | Diagram Ref |
|---|---|---|---|---|
| R1 | `DLSSPass` | DLSS 上采样主入口 | `reflect()`, `executeInternal()`, `initializeDLSS()`, `setScene()` | CallFlow:R1->D14 |
| R1 | `NGXWrapper` | Vendor DLSS 适配层 | `queryOptimalSettings()`, `initializeDLSS()`, `evaluateDLSS()` | Interaction:R1->NGX |
| R2 | `NRDPass` | NRD 去噪主入口 | `reflect()`, `compile()`, `execute()`, `executeInternal()`, `dispatch()` | CallFlow:R2->N24 |
| R2 | `nrd::DispatchDesc` path | NRD compute 调度链 | `GetComputeDispatches()`, per-dispatch resource mapping | Interaction:R2->NRD |
| R3 | `SVGFPass` | SVGF 时域去噪主入口 | `execute()`, `computeReprojection()`, `computeFilteredMoments()`, `computeAtrousDecomposition()` | CallFlow:R3->S35 |
| R3 | SVGF history FBO set | 历史状态缓存 | `mpCurReprojFbo`, `mpPrevReprojFbo`, `mpFilteredPastFbo`, ping-pong buffers | Interaction:R3->SFBO |
| R4 | `FLIPPass` | 质量误差评估主入口 | `execute()`, `computeExposureParameters()`, `updatePrograms()` | CallFlow:R4->F44 |
| R4 | `ParallelReduction` | 池化统计助手 | `execute<Type::Sum>`, `execute<Type::MinMax>` | Interaction:R4->PR |

## Evidence Table
| ID | RootId | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|---|
| E01 | R1 | root | CallFlow:R1->D14 | DLSS 入口链为 `execute -> executeInternal`，并通过反射声明 color/depth/mvec 到输出。 | `Source/RenderPasses/DLSSPass/DLSSPass.cpp:99`; `Source/RenderPasses/DLSSPass/DLSSPass.cpp:120`; `Source/RenderPasses/DLSSPass/DLSSPass.cpp:206` | `DLSSPass::reflect`, `DLSSPass::executeInternal` | R1 主链与 I/O 契约齐备。 |
| E02 | R1 | mid | Interaction:R1->NGX | R1 在输入尺寸变化或重建时执行 `initializeDLSS`，并可能触发 `requestRecompile`。 | `Source/RenderPasses/DLSSPass/DLSSPass.cpp:168`; `Source/RenderPasses/DLSSPass/DLSSPass.cpp:234`; `Source/RenderPasses/DLSSPass/DLSSPass.cpp:240` | `initializeDLSS`, `requestRecompile` | 分辨率协商与图尺寸更新有显式门禁。 |
| E03 | R1 | leaf | ProblemFlow:S3->O3 | R1 停用或无 scene 直接 blit，启用时做输入校验+NGX evaluate，必要时二次 blit。 | `Source/RenderPasses/DLSSPass/DLSSPass.cpp:216`; `Source/RenderPasses/DLSSPass/DLSSPass.cpp:218`; `Source/RenderPasses/DLSSPass/DLSSPass.cpp:249`; `Source/RenderPasses/DLSSPass/DLSSPass.cpp:276`; `Source/RenderPasses/DLSSPass/DLSSPass.cpp:291` | `evaluateDLSS`, fallback blit | 覆盖主路径和 fallback。 |
| E04 | R2 | root | CallFlow:R2->N24 | NRD 在 `compile` 时计算屏幕尺寸并 `reinit`，`execute` 选择主链或停用分支。 | `Source/RenderPasses/NRDPass/NRDPass.cpp:422`; `Source/RenderPasses/NRDPass/NRDPass.cpp:427`; `Source/RenderPasses/NRDPass/NRDPass.cpp:431`; `Source/RenderPasses/NRDPass/NRDPass.cpp:441` | `NRDPass::compile`, `NRDPass::execute` | R2 生命周期入口明确。 |
| E05 | R2 | mid | Interaction:R2->NRD | `executeInternal` 中设置 NRD method 后调用 `GetComputeDispatches` 并逐 dispatch 执行。 | `Source/RenderPasses/NRDPass/NRDPass.cpp:1003`; `Source/RenderPasses/NRDPass/NRDPass.cpp:1103`; `Source/RenderPasses/NRDPass/NRDPass.cpp:1117` | `GetComputeDispatches`, `dispatch` | R2 核心是 NRD SDK 调度驱动。 |
| E06 | R2 | leaf | ProblemFlow:S2->O2 | R2 在 disabled 分支按 method 执行 blit 或 clear fallback。 | `Source/RenderPasses/NRDPass/NRDPass.cpp:447`; `Source/RenderPasses/NRDPass/NRDPass.cpp:451`; `Source/RenderPasses/NRDPass/NRDPass.cpp:467`; `Source/RenderPasses/NRDPass/NRDPass.cpp:480`; `Source/RenderPasses/NRDPass/NRDPass.cpp:484` | fallback blit/clear | 去噪失效时仍输出可预测结果。 |
| E07 | R3 | root | CallFlow:R3->S35 | SVGF 反射声明完整输入和历史 internal buffers，并在 compile 分配 FBO。 | `Source/RenderPasses/SVGFPass/SVGFPass.cpp:139`; `Source/RenderPasses/SVGFPass/SVGFPass.cpp:167`; `Source/RenderPasses/SVGFPass/SVGFPass.cpp:169` | `SVGFPass::reflect`, `allocateFbos` | R3 的时域状态模型在接口层可见。 |
| E08 | R3 | mid | Interaction:R3->SFBO | SVGF 主链按 `LinearZ+Normal -> Reprojection -> Moments -> Atrous` 执行，并写回 history。 | `Source/RenderPasses/SVGFPass/SVGFPass.cpp:201`; `Source/RenderPasses/SVGFPass/SVGFPass.cpp:208`; `Source/RenderPasses/SVGFPass/SVGFPass.cpp:221`; `Source/RenderPasses/SVGFPass/SVGFPass.cpp:227`; `Source/RenderPasses/SVGFPass/SVGFPass.cpp:240`; `Source/RenderPasses/SVGFPass/SVGFPass.cpp:241` | `compute*` chain, history swap | 明确 temporal 复用闭环。 |
| E09 | R3 | leaf | ProblemFlow:S1->O1 | R3 在过滤关闭时直接 blit 输入颜色到输出。 | `Source/RenderPasses/SVGFPass/SVGFPass.cpp:197`; `Source/RenderPasses/SVGFPass/SVGFPass.cpp:245` | `mFilterEnabled` fallback | 保证禁用去噪时的最小可用输出。 |
| E10 | R4 | root | CallFlow:R4->F44 | FLIP 反射定义 test/reference 输入与 error/exposure 输出，并由 `execute` 驱动。 | `Source/RenderPasses/FLIPPass/FLIPPass.cpp:157`; `Source/RenderPasses/FLIPPass/FLIPPass.cpp:262` | `FLIPPass::reflect`, `FLIPPass::execute` | R4 接口可直接用于回归度量图。 |
| E11 | R4 | mid | Interaction:R4->PR | R4 支持 HDR 自动曝光参数求解与 pooled 指标统计。 | `Source/RenderPasses/FLIPPass/FLIPPass.cpp:339`; `Source/RenderPasses/FLIPPass/FLIPPass.cpp:348`; `Source/RenderPasses/FLIPPass/FLIPPass.cpp:355`; `Source/RenderPasses/FLIPPass/FLIPPass.cpp:369`; `Source/RenderPasses/FLIPPass/FLIPPass.cpp:370` | `computeExposureParameters`, `ParallelReduction` | 质量评估从像素图扩展到聚合指标。 |
| E12 | R4 | leaf | ProblemFlow:S4->O4 | R4 缺失资源时直接 warning 返回，主路径计算后输出 display 贴图。 | `Source/RenderPasses/FLIPPass/FLIPPass.cpp:279`; `Source/RenderPasses/FLIPPass/FLIPPass.cpp:359`; `Source/RenderPasses/FLIPPass/FLIPPass.cpp:362`; `Source/RenderPasses/FLIPPass/FLIPPass.cpp:363` | resource guard, display blit | 错误场景和正常输出都可观察。 |

## Risks / Unknowns
- Risk: `NRDPass` 依赖 D3D12 专有资源路径与显式 descriptor/root-signature 管理，跨后端可移植性较弱。
- Risk: `DLSSPass` 的 fixed-size recompile 会引入一帧延迟（代码注释已说明），动态分辨率频繁变化时可能抖动。
- Unknown: `SVGF/NRD/DLSS` 在同一 RenderGraph 的实际连接顺序由脚本决定，本报告描述的是契约层与通用执行链。
