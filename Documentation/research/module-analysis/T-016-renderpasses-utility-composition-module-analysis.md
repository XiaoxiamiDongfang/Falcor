# T-016 RenderPasses Utility and Composition Cluster Module Analysis

## Module Summary
- Scope: `AccumulatePass, BlitPass, ImageLoader, OverlaySamplePass, Utils(Composite/CrossFade/GaussianBlur), SimplePostFX, ToneMapper, TAA`。
- Goal: 解释该簇如何在 RenderGraph 中完成“资源输入归一化 -> 时间/曝光/后处理 -> 输出稳定化”，并明确 fallback 分支。
- Dominant chain entry: 三个主根为 `R1=AccumulatePass::execute`、`R2=ToneMapper::execute`、`R3=TAA::execute`；其余 pass 作为供给或组合节点。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    F0[Frame graph dispatch active utility passes]

    F0 --> U0[ImageLoader or BlitPass or Utils or SimplePostFX]

    F0 --> R3[R3 TAA execute]
    R3 --> T1[allocatePrevColor]
    T1 --> T2[FullScreenPass execute taa]
    T2 --> T3[blit colorOut to prevColor]

    F0 --> R2[R2 ToneMapper execute]
    R2 --> M1[optional luminance pass plus mip chain]
    R2 --> M2[optional recreate tone map program]
    M1 --> M3[tone map fullscreen pass]
    M2 --> M3

    F0 --> R1[R1 AccumulatePass execute]
    R1 --> A1[auto reset with refresh flags and scene updates]
    R1 --> A2[io guard and fallback branch]
    A1 --> A3[accumulate dispatch and history buffers]
    A2 --> A4[blit or clear when unsupported]

    U0 --> R3
    R3 --> R2
    R2 --> R1
    R1 --> O0[OverlaySamplePass optional overlay and output]
```

- `U0` 表示该簇中“源/组合”pass 的入口集合，它们向 `R3/R2/R1` 提供已对齐资源。
- `R1/R2/R3` 是稳定输出链的三个核心根；`A2/A4` 显式展示 fallback 行为。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    R1[R1 AccumulatePass goal temporal stabilize solve noisy frame accumulation]
    R2[R2 ToneMapper goal luminance and tone mapping solve HDR to display mapping]
    R3[R3 TAA goal temporal anti alias solve frame jitter and flicker]

    RD[RenderData and Dictionary goal provide resources and refresh flags solve per frame coordination]
    SCN[Scene updates goal notify camera or scene changes solve stale history reset]
    HIST[History buffers goal keep temporal state solve continuity across frames]

    UIMG[ImageLoader goal load static texture source solve graph input bootstrap]
    UBLT[BlitPass goal copy and resample solve format or size bridge]
    UPOST[SimplePostFX goal bloom and lens composition solve stylized post effects]
    UUTIL[Utils Composite CrossFade GaussianBlur goal blend and blur utilities solve utility composition]
    UOVR[OverlaySamplePass goal overlay primitives solve debug visualization]

    RD -->|event| R1
    RD -->|data| R2
    RD -->|data| R3
    SCN -->|event| R1
    SCN -->|data| R2
    R1 -->|ownership| HIST
    R3 -->|ownership| HIST

    UIMG -->|data| R3
    UBLT -->|data| R2
    UPOST -->|data| R2
    UUTIL -->|data| R1

    R3 -->|data| R2
    R2 -->|data| R1
    R1 -->|call| UOVR
```

- `event` 边集中在 `R1`，因为累积历史最依赖刷新标志和场景更新触发 reset。
- `ownership` 边集中在 `R1/R3`，对应 accumulation 与 TAA 历史纹理状态。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem utility composition cluster must keep io compatible and temporally stable under changing frame inputs]

    P0 --> S1[R1 strategy reset aware accumulation plus guarded fallback]
    P0 --> S2[R2 strategy optional auto exposure and tone map program defines]
    P0 --> S3[R3 strategy previous frame history reprojection with motion vectors]
    P0 --> S4[Support strategy source and utility passes normalize inputs]

    S1 --> O1[Output stable accumulation or safe blit clear fallback]
    S2 --> O2[Output mapped display ready texture with exposure control]
    S3 --> O3[Output temporally filtered color and persistent history]
    S4 --> O4[Output composited and resampled intermediates for downstream roots]

    O4 --> O3
    O3 --> O2
    O2 --> O1
    O1 --> Z[Result explicit io and fallback behavior across utility composition chain]
```

- `S1/S2/S3` 一一对应 `R1/R2/R3`；`S4` 表示非根 pass 对主链的输入保障作用。
- `O4->O3->O2->O1` 展示从输入归一化到最终稳定输出的逻辑闭环。

## Key Types and Members (Main-focused)
| RootId | Type / Symbol | Role | Main Members / Methods | Diagram Ref |
|---|---|---|---|---|
| R1 | `AccumulatePass` | 时间累积与收敛主控 | `execute()`, `accumulate()`, `prepareAccumulation()`, `reset()` | CallFlow:R1->A3 |
| R1 | `RenderPassRefreshFlags` + scene update query | 累积重置触发器 | `renderData.getDictionary()`, `mpScene->getUpdates()` | Interaction:RD->R1 |
| R2 | `ToneMapper` | HDR->LDR 映射与曝光控制 | `execute()`, `createLuminanceFbo()`, `createToneMapPass()`, `setScene()` | CallFlow:R2->M3 |
| R2 | `FullScreenPass` (`mpLuminancePass`, `mpToneMapPass`) | 亮度统计与映射执行器 | `execute()`, define-based recompile | Interaction:R2->RD |
| R3 | `TAA` | TAA 复用历史与重投影 | `execute()`, `allocatePrevColor()` | CallFlow:R3->T3 |
| R3 | `mpPrevColor` | TAA 历史状态纹理 | recreated on size/format change | Interaction:R3->HIST |
| R2 | `SimplePostFX` | 后期特效与金字塔流程 | `execute()`, `preparePostFX()`, downsample/upsample/post passes | Interaction:UPOST->R2 |
| R2 | `BlitPass` + `ImageLoader` | 输入装载与拷贝桥接 | `execute()`, `loadImage()`, fallback clear/blit | Interaction:UIMG->R3 |
| R1 | `Utils::{Composite,CrossFade,GaussianBlur}` | 组合/混合/模糊辅助 | `Composite::execute()`, `CrossFade::execute()`, `GaussianBlur::execute()` | Interaction:UUTIL->R1 |
| R1 | `OverlaySamplePass` | 覆盖层可视化 | `execute()`, `renderOverlayUI()` | Interaction:R1->UOVR |

## Evidence Table
| ID | RootId | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|---|
| E01 | R1 | root | CallFlow:R1->A1 | `AccumulatePass` 会读取 refresh flags 与 scene updates 自动触发 reset。 | `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:127`; `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:133`; `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:143` | `AccumulatePass::execute` | 满足时间累积根入口与事件驱动重置。 |
| E02 | R1 | leaf | ProblemFlow:S1->O1 | `AccumulatePass` 在不支持 I/O 配置时走显式 fallback：blit 或 clear。 | `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:195`; `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:207`; `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:215`; `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:216` | `logError`, `blit`, `clearUAV` | fallback 行为可验证且输出可预测。 |
| E03 | R1 | mid | CallFlow:R1->A3 | `AccumulatePass` 通过 compute program + dispatch 执行累积。 | `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:220`; `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:246`; `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:291` | `accumulate`, `Program::createCompute`, `dispatch` | 累积主链在 GPU compute 路径完成。 |
| E04 | R1 | mid | Interaction:R1->HIST | 累积历史缓冲按模式分配并在 reset 时清零。 | `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:380`; `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:410`; `Source/RenderPasses/AccumulatePass/AccumulatePass.cpp:415` | `prepareAccumulation` | 体现 R1 对 history ownership。 |
| E05 | R2 | root | CallFlow:R2->M3 | `ToneMapper::execute` 先可选亮度 pass，再执行 tone map pass。 | `Source/RenderPasses/ToneMapper/ToneMapper.cpp:212`; `Source/RenderPasses/ToneMapper/ToneMapper.cpp:236`; `Source/RenderPasses/ToneMapper/ToneMapper.cpp:271` | `ToneMapper::execute` | R2 主链覆盖曝光与映射两阶段。 |
| E06 | R2 | mid | ProblemFlow:S2->O2 | Tone mapping 程序通过 defines 控制 auto exposure 与 clamp 行为。 | `Source/RenderPasses/ToneMapper/ToneMapper.cpp:518`; `Source/RenderPasses/ToneMapper/ToneMapper.cpp:523`; `Source/RenderPasses/ToneMapper/ToneMapper.cpp:525` | `createToneMapPass` | 参数变化触发程序重建，保持行为一致。 |
| E07 | R2 | leaf | Interaction:SCN->R2 | `ToneMapper::setScene` 会读取 scene metadata 更新曝光参数。 | `Source/RenderPasses/ToneMapper/ToneMapper.cpp:392` | `ToneMapper::setScene` | scene 数据直接影响 R2 输出映射。 |
| E08 | R3 | root | CallFlow:R3->T3 | `TAA::execute` 流程为分配 history -> fullscreen pass -> 写回 history。 | `Source/RenderPasses/TAA/TAA.cpp:96`; `Source/RenderPasses/TAA/TAA.cpp:101`; `Source/RenderPasses/TAA/TAA.cpp:118`; `Source/RenderPasses/TAA/TAA.cpp:119` | `TAA::execute`, `allocatePrevColor` | 时间抗锯齿闭环明确。 |
| E09 | R3 | mid | Interaction:RD->R3 | TAA 反射契约要求 motion vectors + current color 输入并输出 anti-aliased color。 | `Source/RenderPasses/TAA/TAA.cpp:87` | `TAA::reflect` | R3 的数据依赖在接口层明确。 |
| E10 | R3 | leaf | ProblemFlow:S3->O3 | TAA 在分辨率/格式变化时重建 `mpPrevColor` 保持历史正确性。 | `Source/RenderPasses/TAA/TAA.cpp:122` | `TAA::allocatePrevColor` | history 与当前帧维度一致性由代码保证。 |
| E11 | R2 | mid | Interaction:UIMG->R3 | `ImageLoader` 在无纹理时 clear 输出，有纹理时按 mip/slice blit，并通过 resolver 解析路径。 | `Source/RenderPasses/ImageLoader/ImageLoader.cpp:109`; `Source/RenderPasses/ImageLoader/ImageLoader.cpp:116`; `Source/RenderPasses/ImageLoader/ImageLoader.cpp:118`; `Source/RenderPasses/ImageLoader/ImageLoader.cpp:124`; `Source/RenderPasses/ImageLoader/ImageLoader.cpp:190` | `ImageLoader::execute`, `loadImage` | 输入供给链可回退到黑帧，避免未定义输出。 |
| E12 | R2 | mid | ProblemFlow:S4->O4 | `SimplePostFX` 支持 identity fast-path，也支持 downsample/upsample/post 三段组合。 | `Source/RenderPasses/SimplePostFX/SimplePostFX.cpp:175`; `Source/RenderPasses/SimplePostFX/SimplePostFX.cpp:191`; `Source/RenderPasses/SimplePostFX/SimplePostFX.cpp:205`; `Source/RenderPasses/SimplePostFX/SimplePostFX.cpp:225`; `Source/RenderPasses/SimplePostFX/SimplePostFX.cpp:257`; `Source/RenderPasses/SimplePostFX/SimplePostFX.cpp:287` | `SimplePostFX::execute` | 在不开启效果时直接拷贝，开启时走组合管线。 |
| E13 | R1 | leaf | ProblemFlow:S4->O4 | `BlitPass` 缺输入/输出会发 warning，不 silent fail。 | `Source/RenderPasses/BlitPass/BlitPass.cpp:89`; `Source/RenderPasses/BlitPass/BlitPass.cpp:100` | `BlitPass::execute` | I/O 异常显式可观测。 |
| E14 | R1 | mid | Interaction:UUTIL->R1 | Utils 插件注册并提供 Composite/CrossFade/GaussianBlur 三类组合 pass。 | `Source/RenderPasses/Utils/Utils.cpp:34`; `Source/RenderPasses/Utils/Utils.cpp:36`; `Source/RenderPasses/Utils/Utils.cpp:38`; `Source/RenderPasses/Utils/CrossFade/CrossFade.cpp:100`; `Source/RenderPasses/Utils/Composite/Composite.cpp:96`; `Source/RenderPasses/Utils/GaussianBlur/GaussianBlur.cpp:130` | `registerPlugin`, `execute` | 支撑 R1 所在组合簇的数据整形与过渡。 |

## Risks / Unknowns
- Risk: 多个 pass 通过 `requestRecompile()` 触发图重编译（如 `ImageLoader/SimplePostFX/ToneMapper`），交互频繁时可能引发帧抖动。
- Risk: 多处 fallback 使用 `blit` 或 `clear`，稳定但可能掩盖上游配置错误并降低画质。
- Unknown: `TAA -> ToneMapper -> Accumulate` 的具体拓扑顺序取决于实际 graph 脚本连接，本报告仅刻画该簇常见逻辑链与契约行为。
