# T-018 RenderPasses Scene Debug and Inspection Cluster Module Analysis

## Module Summary
- Scope: `Source/RenderPasses/{GBuffer, SceneDebugger, PixelInspectorPass, DebugPasses, TestPasses}`，聚焦可观测性链路（scene debug、pixel inspect、compare、RT test、PyTorch interop）。
- Goal: 按 `R1..R6` 主入口解构每条“输入 -> 执行 -> 回退/校验 -> 输出”链，覆盖运行期调试与诊断关键点。
- Dominant chain: `RenderGraph frame dispatch` 分发到 `R1..R5`，而 `R6` 通过脚本入口驱动 CUDA 互操作校验链。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    FG[RenderGraph frame dispatch]

    FG --> R1[R1 GBufferRT execute main path]
    R1 --> G11[GBufferBase execute updates dictionary flags]
    G11 --> G12[find connected outputs and update frameDim]
    G12 --> G13{scene exists}
    G13 -->|no| G14[clear gbuffer channels and return]
    G13 -->|yes| G15[recreatePrograms on scene updates]
    G15 --> G16[executeRaytrace or executeCompute backend]
    G16 --> G17[frameCount increment]

    FG --> G18[GBufferRaster execute sibling path]
    G18 --> G19[clear depth and channels]
    G19 --> G20{scene exists}
    G20 -->|no| G21[return with cleared buffers]
    G20 -->|yes| G22[depth pass then gbuffer pass rasterize]

    FG --> R2[R2 SceneDebugger execute]
    R2 --> S21[validate vbuffer and scene presence]
    S21 --> S22[bind scene and debugger params]
    S22 --> S23[PixelDebug prepare and compute execute]
    S23 --> S24[copy pixel staging and signal fence]

    FG --> R3[R3 PixelInspectorPass execute]
    R3 --> P31[scan available input channels]
    P31 --> P32{scene exists}
    P32 -->|no| P33[return without dispatch]
    P32 -->|yes| P34[create program vars and bind scene]
    P34 --> P35[dispatch 1x1 inspector compute]

    FG --> R4[R4 SplitScreenPass execute]
    R4 --> D41[set divider constants and arrow texture]
    D41 --> D42[ComparisonPass compose left right inputs]
    D42 --> D43[optional text labels and UI state]

    FG --> R5[R5 TestRtProgram execute]
    R5 --> T51[clear output and validate scene]
    T51 --> T52{scene exists}
    T52 -->|no| T53[return with black output]
    T52 -->|yes| T54[sceneChanged on update flags]
    T54 --> T55[raytrace with RtProgramVars]

    FG --> R6[R6 TestPyTorchPass script entry]
    R6 --> Y61[generateData writeBuffer compute]
    Y61 --> Y62[copy to CUDA shared buffer and wait]
    R6 --> Y63[verifyData validate tensor and stride]
    Y63 --> Y64[readBuffer compute count and compare]
```

- `R1` 同时覆盖 `GBufferRT` 主链与 `GBufferRaster` 同簇分支，节点 `G18..G22` 说明了 raster 路径的并行可用性。
- `R6` 不走 render-graph `execute()`，而是脚本 API 入口驱动 `generateData/verifyData`，因此在 `FG` 外属于工具型叶子链。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    REG[PluginRegistry goal expose pass classes solve graph script construction]
    RD[RenderData goal provide per frame textures solve IO wiring]
    SC[Scene goal provide geometry and camera updates solve shader binding context]

    R1[R1 GBufferRT goal produce gbuffer outputs solve geometry shading capture]
    R2[R2 SceneDebugger goal visualize scene internals solve ray tracing debug probe]
    R3[R3 PixelInspectorPass goal inspect selected pixel solve per channel diagnosis]
    R4[R4 SplitScreenPass goal compare two images solve before after inspection]
    R5[R5 TestRtProgram goal validate RT program bindings solve custom primitive test]
    R6[R6 TestPyTorchPass goal exchange tensors with CUDA solve ML interop verification]

    GBK[Program and ComputePass or RtProgram goal run gbuffer kernels solve backend selection]
    DICT[RenderData dictionary goal broadcast refresh flags solve downstream sync]
    PDBG[PixelDebug goal decode selected pixel solve interactive introspection]
    DBGCP[ComputePass goal run debugger shader solve probe output generation]
    INSPCP[Program and ProgramVars goal execute inspector shader solve pixel extraction]
    PICK[Mouse selection state goal pick pixel solve deterministic inspection target]
    COMP[ComparisonPass base goal compose dual inputs solve visual diff]
    DIV[Divider state goal handle drag and split solve interactive viewport]
    RTSBT[RtBindingTable and RtProgramVars goal map hit groups solve RT execution correctness]
    CUDABUF[InteropBuffer goal bridge Falcor and PyTorch solve tensor data exchange]
    GSYNC[GPU sync calls goal order CUDA and Falcor work solve async hazards]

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

    SC -->|data| R1
    SC -->|data| R2
    SC -->|data| R3
    SC -->|data| R5

    R1 -->|call| GBK
    R1 -->|data| DICT

    R2 -->|ownership| PDBG
    R2 -->|call| DBGCP

    R3 -->|call| INSPCP
    R3 -->|event| PICK

    R4 -->|call| COMP
    R4 -->|event| DIV

    R5 -->|call| RTSBT

    R6 -->|call| CUDABUF
    R6 -->|sync| GSYNC
```

- `R2` 与 `R3` 都依赖交互事件，但 `R2` 偏向场景探针 (`PDBG`)，`R3` 偏向像素坐标采样 (`PICK`)。
- `R6` 的关键不是图资源，而是 `CUDABUF + GSYNC` 的跨运行时一致性。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem cluster must provide reliable scene observability and inspection without breaking frame execution]

    P0 --> PS1[R1 strategy dual gbuffer backend with scene guards and refresh flags]
    PS1 --> O1[R1 output stable gbuffer textures with clear fallback]

    P0 --> PS2[R2 strategy debugger compute plus pixel staging and fence sync]
    PS2 --> O2[R2 output probe image and selectable pixel metadata]

    P0 --> PS3[R3 strategy dynamic input validity and selected pixel dispatch]
    PS3 --> O3[R3 output deterministic per channel pixel diagnostics]

    P0 --> PS4[R4 strategy interactive divider and comparison composition]
    PS4 --> O4[R4 output human readable side by side debug view]

    P0 --> PS5[R5 strategy scene driven RT pipeline rebuild on update flags]
    PS5 --> O5[R5 output RT validation image and custom primitive checks]

    P0 --> PS6[R6 strategy CUDA interop generation and verification with explicit sync]
    PS6 --> O6[R6 output pass or fail tensor integrity evidence]

    O1 --> Z[Result observability cluster keeps render pass diagnostics executable and debuggable]
    O2 --> Z
    O3 --> Z
    O4 --> Z
    O5 --> Z
    O6 --> Z
```

- `PS1..PS6` 与 `R1..R6` 一一对应，保证每个主入口都有“问题 -> 策略 -> 输出”闭环。
- `O1/O3/O5` 处理渲染链正确性，`O2/O4/O6` 强化调试可读性与校验可验证性。

## Key Types and Members (Main-focused)
| RootId | Type / Symbol | Role | Main Members / Methods | Diagram Ref |
|---|---|---|---|---|
| R1 | `GBufferRT` | GBuffer RT 主执行入口 | `execute()`, `executeRaytrace()`, `executeCompute()`, `recreatePrograms()` | CallFlow:R1->G16 |
| R1 | `GBufferBase` | GBuffer 公共状态与刷新标记 | `execute()`, `setScene()`, `mOptionsChanged`, `mUpdateFlags` | Interaction:R1->DICT |
| R2 | `SceneDebugger` | 场景探针与可视化主入口 | `execute()`, `setScene()`, `renderUI()`, `onMouseEvent()` | CallFlow:R2->S24 |
| R2 | `PixelDebug` | 像素级调试辅助 | `beginFrame()`, `prepareProgram()`, `endFrame()` | Interaction:R2->PDBG |
| R3 | `PixelInspectorPass` | 像素通道采样入口 | `execute()`, `setScene()`, `recreatePrograms()`, `onMouseEvent()` | CallFlow:R3->P35 |
| R4 | `SplitScreenPass` | 交互式对比入口 | `execute()`, `onMouseEvent()`, `renderUI()` | CallFlow:R4->D43 |
| R4 | `ComparisonPass` | 双输入合成基类 | `execute()`, `renderUI()`, `mSplitLoc`, `mShowLabels` | Interaction:R4->COMP |
| R5 | `TestRtProgram` | RT 程序绑定测试入口 | `execute()`, `setScene()`, `sceneChanged()` | CallFlow:R5->T55 |
| R6 | `TestPyTorchPass` | CUDA Tensor 互操作测试入口 | `generateData()`, `verifyData()`, `mpWritePass`, `mpReadPass` | CallFlow:R6->Y64 |

## Evidence Table
| ID | RootId | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|---|
| E01 | R1 | root | CallFlow:R1->G16 | `GBufferRT::execute()` 先做输出检查与 scene guard，再选择 raytrace 或 compute backend。 | `Source/RenderPasses/GBuffer/GBuffer/GBufferRT.cpp:95`; `Source/RenderPasses/GBuffer/GBuffer/GBufferRT.cpp:113`; `Source/RenderPasses/GBuffer/GBuffer/GBufferRT.cpp:122`; `Source/RenderPasses/GBuffer/GBuffer/GBufferRT.cpp:152` | `GBufferRT::execute` | 对应 `G11..G16` 主链。 |
| E02 | R1 | mid | Interaction:R1->DICT | `GBufferBase::execute()` 将 refresh flag 与 shading-normal 标记写入 dictionary 供后续 pass 使用。 | `Source/RenderPasses/GBuffer/GBufferBase.cpp:161`; `Source/RenderPasses/GBuffer/GBufferBase.cpp:167`; `Source/RenderPasses/GBuffer/GBufferBase.cpp:174` | `GBufferBase::execute` | 解释 `R1 -> DICT` 数据边。 |
| E03 | R1 | leaf | ProblemFlow:PS1->O1 | raster 同簇路径会先清理深度/通道，scene 为空直接返回，scene 有效时执行 depth+gbuffer rasterize。 | `Source/RenderPasses/GBuffer/GBuffer/GBufferRaster.cpp:133`; `Source/RenderPasses/GBuffer/GBuffer/GBufferRaster.cpp:143`; `Source/RenderPasses/GBuffer/GBuffer/GBufferRaster.cpp:157`; `Source/RenderPasses/GBuffer/GBuffer/GBufferRaster.cpp:194`; `Source/RenderPasses/GBuffer/GBuffer/GBufferRaster.cpp:237` | `GBufferRaster::execute` | 证明 `O1` 的 clear fallback + 正常渲染都存在。 |
| E04 | R2 | root | CallFlow:R2->S24 | `SceneDebugger::execute()` 绑定 scene/debug 参数后执行 compute，并复制 pixel 数据到 staging。 | `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:229`; `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:259`; `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:268`; `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:270` | `SceneDebugger::execute` | 覆盖 `S22..S24`。 |
| E05 | R2 | mid | Interaction:R2->PDBG | `SceneDebugger` 构造时创建 `PixelDebug`，执行期调用 `beginFrame/prepareProgram/endFrame` 管理探针生命周期。 | `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:135`; `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:264`; `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:265`; `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:277` | `mpPixelDebug` | 对应 `R2 -> PDBG` ownership+call。 |
| E06 | R2 | leaf | ProblemFlow:PS2->O2 | scene 为空会清空输出并返回，同时左键事件更新 `selectedPixel` 支持可选像素调试。 | `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:241`; `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:243`; `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:541`; `Source/RenderPasses/SceneDebugger/SceneDebugger.cpp:546` | scene guard and `onMouseEvent` | 覆盖无场景回退与交互探针。 |
| E07 | R3 | root | CallFlow:R3->P35 | `PixelInspectorPass::execute()` 在 scene 可用时构建 program/vars 并进行 1x1 dispatch。 | `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:76`; `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:94`; `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:111`; `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:161` | `PixelInspectorPass::execute` | 对应 `P31..P35`。 |
| E08 | R3 | mid | Interaction:R3->INSPCP | `setScene()` 会触发 `recreatePrograms()` 清空 program/vars/buffer，确保 inspector 与 scene 定义同步。 | `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:507`; `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:511`; `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:514`; `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:518` | `setScene`, `recreatePrograms` | 对应 `R3 -> INSPCP` 生命周期重建。 |
| E09 | R3 | leaf | ProblemFlow:PS3->O3 | inspector 在无 scene 时直接返回，并通过鼠标移动/点击维护持续与锁定采样坐标。 | `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:83`; `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:521`; `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:523`; `Source/RenderPasses/PixelInspectorPass/PixelInspectorPass.cpp:527` | `onMouseEvent` | 解释 deterministic 采样目标。 |
| E10 | R4 | root | CallFlow:R4->D43 | `SplitScreenPass::execute()` 注入 divider 参数后复用 `ComparisonPass::execute()` 完成双输入合成。 | `Source/RenderPasses/DebugPasses/SplitScreenPass/SplitScreenPass.cpp:82`; `Source/RenderPasses/DebugPasses/SplitScreenPass/SplitScreenPass.cpp:85`; `Source/RenderPasses/DebugPasses/SplitScreenPass/SplitScreenPass.cpp:90`; `Source/RenderPasses/DebugPasses/ComparisonPass.cpp:94`; `Source/RenderPasses/DebugPasses/ComparisonPass.cpp:113` | `SplitScreenPass::execute`, `ComparisonPass::execute` | 对应 `D41..D43`。 |
| E11 | R4 | mid | Interaction:R4->DIV | `onMouseEvent()` 管理 divider 抓取、拖拽和双击复位，形成交互式 diff 控件。 | `Source/RenderPasses/DebugPasses/SplitScreenPass/SplitScreenPass.cpp:93`; `Source/RenderPasses/DebugPasses/SplitScreenPass/SplitScreenPass.cpp:105`; `Source/RenderPasses/DebugPasses/SplitScreenPass/SplitScreenPass.cpp:124`; `Source/RenderPasses/DebugPasses/SplitScreenPass/SplitScreenPass.cpp:131` | `SplitScreenPass::onMouseEvent` | 对应 `R4 -> DIV` event 语义。 |
| E12 | R4 | leaf | ProblemFlow:PS4->O4 | DebugPasses 插件一次注册多种调试 pass，`ComparisonPass` 对 `mSplitLoc < 0` 采用默认 0.5 中线回退。 | `Source/RenderPasses/DebugPasses/DebugPasses.cpp:33`; `Source/RenderPasses/DebugPasses/DebugPasses.cpp:35`; `Source/RenderPasses/DebugPasses/ComparisonPass.cpp:101`; `Source/RenderPasses/DebugPasses/ComparisonPass.cpp:103` | `registerPlugin`, `ComparisonPass::execute` | 覆盖调试入口暴露与默认行为。 |
| E13 | R5 | root | CallFlow:R5->T55 | `TestRtProgram::execute()` 会清理输出、按 scene update 重建 RT 程序并调用 `raytrace`。 | `Source/RenderPasses/TestPasses/TestRtProgram.cpp:217`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:222`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:228`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:231`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:238` | `TestRtProgram::execute` | 对应 `T51..T55`。 |
| E14 | R5 | mid | Interaction:R5->RTSBT | `sceneChanged()` 创建 `RtBindingTable`、配置 hit/miss/raygen，再创建 `Program` 与 `RtProgramVars`。 | `Source/RenderPasses/TestPasses/TestRtProgram.cpp:102`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:116`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:205`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:213`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:214` | `sceneChanged` | 证明 RT 绑定链构建逻辑。 |
| E15 | R5 | leaf | ProblemFlow:PS5->O5 | `setScene()` 重置 program/vars；execute 无 scene 时直接返回，避免无效 RT 调用。 | `Source/RenderPasses/TestPasses/TestRtProgram.cpp:80`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:84`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:224`; `Source/RenderPasses/TestPasses/TestRtProgram.cpp:225` | `setScene`, no-scene guard | 覆盖稳定性回退点。 |
| E16 | R6 | root | CallFlow:R6->Y64 | `generateData()` 写入 compute 后拷贝到共享 CUDA buffer，`verifyData()` 再读回并计数校验。 | `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:85`; `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:121`; `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:124`; `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:217`; `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:229` | `generateData`, `verifyData` | 对应 `Y61..Y64` 双向链。 |
| E17 | R6 | mid | Interaction:R6->GSYNC | interop 链显式调用 `waitForFalcor()` 与 `waitForCuda()` 和 `submit(true)` 保证跨 API 同步。 | `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:127`; `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:205`; `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:223` | `waitForFalcor`, `waitForCuda`, `submit` | 对应 `R6 -> GSYNC` sync 语义。 |
| E18 | R6 | leaf | ProblemFlow:PS6->O6 | 构造函数要求 CUDA 初始化成功，且在无 CUDA 分支会直接抛错，形成硬门禁。 | `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:61`; `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:62`; `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:140`; `Source/RenderPasses/TestPasses/TestPyTorchPass.cpp:237` | `initCudaDevice`, `FALCOR_THROW` | 明确 interop 能力前置条件。 |

## Risks / Unknowns
- Risk: `R6` 依赖 `FALCOR_HAS_CUDA`，在无 CUDA 环境会直接不可用，任务链只能做结构分析不能做运行验证。
- Risk: `R2/R3` 的鼠标事件依赖外层应用输入分发，若 host 未透传事件会导致调试像素选择失效。
- Unknown: `R1` 在具体 render graph 中选择 RT 还是 raster 由脚本/graph 接线决定，本报告仅覆盖代码内可见执行契约。
