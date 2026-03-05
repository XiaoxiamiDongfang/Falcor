# T-021 Samples Advanced and Template Cluster Module Analysis

## Module Summary
- Scope: `Source/Samples/{CudaInterop, ShaderToy, SampleAppTemplate}`，聚焦高级扩展样例（CUDA 互操作、ShaderToy）与模板样例（SampleAppTemplate）的执行骨架。
- Goal: 建立 `R1..R3` 主根链路，明确它们如何在 `SampleApp` 生命周期上叠加不同复杂度的扩展点。
- Dominant chain: `R1` 把 Falcor 纹理映射到 CUDA surface 并每帧执行 kernel，`R2` 以 full-screen pass 驱动 shader 动画，`R3` 保留最小模板钩子用于二次开发。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    APP[SampleApp run loop]

    APP --> R1[R1 CudaInterop main]
    R1 --> C11[onLoad initCudaDevice]
    C11 --> C12[create shared input and output textures]
    C12 --> C13[mapTextureToSurface cache input and output surface]
    C13 --> C14[onFrameRender launchCopySurface kernel]
    C14 --> C15[blit CUDA output texture to target]

    APP --> R2[R2 ShaderToy main]
    R2 --> S21[onLoad create states and sampler]
    S21 --> S22[create FullScreenPass with Toy shader]
    S22 --> S23[onResize update aspect ratio]
    S23 --> S24[onFrameRender write iResolution and iGlobalTime]
    S24 --> S25[execute fullscreen pass]

    APP --> R3[R3 SampleAppTemplate main]
    R3 --> T31[onLoad and onResize hooks]
    T31 --> T32[onFrameRender clear target]
    R3 --> T33[onGuiRender show template ui and message box]
    R3 --> T34[input and hot reload hooks return default]
```

- 三个 root 共用 `SampleApp` 生命周期，但 `R1` 在 GPU 互操作链上引入额外的 CUDA 资源映射阶段。
- `R3` 明确展示“最小可运行模板”路径，便于后续功能按钩子增量填充。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    SA[SampleApp lifecycle goal drive callbacks solve startup frame and input orchestration]
    RC[RenderContext goal clear and blit solve frame submission]
    GUI[Gui and msgBox goal provide user interaction solve template feedback]
    CLK[GlobalClock goal provide time solve animated shader inputs]

    R1[R1 CudaInterop goal bridge Falcor textures and CUDA solve gpu interop sample]
    R2[R2 ShaderToy goal run fullscreen shader demo solve procedural visualization]
    R3[R3 SampleAppTemplate goal provide extension skeleton solve project bootstrap]

    DEV[Device and Texture goal allocate shared resources solve cross api data ownership]
    CUDA[CUDA runtime and surface objects goal execute kernel copy solve interop transfer]
    FS[FullScreenPass goal execute toy shader solve pixel output]
    ST[Raster and depth blend states goal hold shader toy pipeline defaults solve deterministic pass state]
    TMP[Template hooks goal expose onLoad onFrame onGui onInput onHotReload solve extension seam]

    SA -->|call| R1
    SA -->|call| R2
    SA -->|call| R3

    RC -->|sync| R1
    RC -->|sync| R2
    RC -->|sync| R3

    R1 -->|ownership| DEV
    R1 -->|call| CUDA

    R2 -->|ownership| ST
    R2 -->|call| FS
    R2 -->|data| CLK

    R3 -->|ownership| TMP
    R3 -->|event| GUI
```

- `R1` 的关键交互是 `DEV -> CUDA` 的 ownership 与调用边，强调资源必须以 shared flag 创建。
- `R2` 的状态对象 (`ST`) 大多是一次性初始化，运行时核心调用集中在 `FS` 和时钟数据。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem advanced samples must demonstrate extension patterns beyond basic frame clear]

    P0 --> PS1[R1 strategy initialize cuda map shared textures and execute surface copy kernel]
    PS1 --> O1[R1 output interoperable texture path validated by per frame blit]

    P0 --> PS2[R2 strategy bind fullscreen shader with runtime uniforms and execute per frame]
    PS2 --> O2[R2 output time driven shader toy visualization]

    P0 --> PS3[R3 strategy keep complete lifecycle hooks with minimal default behavior]
    PS3 --> O3[R3 output reusable template baseline for new sample development]

    O1 --> Z[Result advanced and template samples define clear upgrade ladder from skeleton to interop]
    O2 --> Z
    O3 --> Z
```

- `PS1/PS2/PS3` 分别对应 interop、shader-demo、template 三类扩展方向。
- `Z` 表示该簇输出的是“升级路径”：从模板钩子到高复杂度 GPU 互操作。

## Key Types and Members (Main-focused)
| RootId | Type / Symbol | Role | Main Members / Methods | Diagram Ref |
|---|---|---|---|---|
| R1 | `CudaInterop` | CUDA 互操作样例主类 | `onLoad()`, `onFrameRender()`, `mInputSurf`, `mOutputSurf`, `mpInputTex`, `mpOutputTex` | CallFlow:R1->C15 |
| R1 | `launchCopySurface` + `copySurface` | CUDA kernel 调度与叶子执行 | `launchCopySurface()`, `copySurface<T>()` | Interaction:R1->CUDA |
| R2 | `ShaderToy` | Full-screen shader 演示主类 | `onLoad()`, `onResize()`, `onFrameRender()`, `mpMainPass` | CallFlow:R2->S25 |
| R2 | `FullScreenPass` | 像素着色执行器 | `FullScreenPass::create()`, `execute()` | Interaction:R2->FS |
| R3 | `SampleAppTemplate` | 项目模板样例主类 | `onLoad()`, `onFrameRender()`, `onGuiRender()`, `onHotReload()` | CallFlow:R3->T34 |
| R3 | Template callback set | 模板扩展挂点集合 | `onShutdown()`, `onKeyEvent()`, `onMouseEvent()` | Interaction:R3->TMP |

## Evidence Table
| ID | RootId | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|---|
| E01 | R1 | root | CallFlow:R1->C13 | `CudaInterop::onLoad()` 先初始化 CUDA，然后创建 shared 输入/输出纹理并映射到 surface。 | `Source/Samples/CudaInterop/CudaInterop.cpp:44`; `Source/Samples/CudaInterop/CudaInterop.cpp:47`; `Source/Samples/CudaInterop/CudaInterop.cpp:51`; `Source/Samples/CudaInterop/CudaInterop.cpp:59`; `Source/Samples/CudaInterop/CudaInterop.cpp:68`; `Source/Samples/CudaInterop/CudaInterop.cpp:72` | `onLoad`, `mapTextureToSurface` | 对应 C11-C13。 |
| E02 | R1 | mid | Interaction:R1->DEV | 纹理使用 `ResourceBindFlags::Shared` 创建，作为跨 API 互操作的所有权前提。 | `Source/Samples/CudaInterop/CudaInterop.cpp:52`; `Source/Samples/CudaInterop/CudaInterop.cpp:60` | `Texture::createFromFile`, `createTexture2D` | 证明 R1 与设备资源 ownership。 |
| E03 | R1 | leaf | CallFlow:R1->C15 | 每帧执行 `launchCopySurface()` 后将 CUDA 输出纹理 blit 到目标 FBO。 | `Source/Samples/CudaInterop/CudaInterop.cpp:77`; `Source/Samples/CudaInterop/CudaInterop.cpp:83`; `Source/Samples/CudaInterop/CudaInterop.cpp:85`; `Source/Samples/CudaInterop/CudaInterop.cpp:86` | `onFrameRender` | 对应 C14-C15。 |
| E04 | R1 | leaf | ProblemFlow:PS1->O1 | CUDA 叶子 kernel 按 thread 坐标读取 input surface 并写回 output surface。 | `Source/Samples/CudaInterop/CopySurface.cu:33`; `Source/Samples/CudaInterop/CopySurface.cu:35`; `Source/Samples/CudaInterop/CopySurface.cu:40`; `Source/Samples/CudaInterop/CopySurface.cu:41`; `Source/Samples/CudaInterop/CopySurface.cu:46`; `Source/Samples/CudaInterop/CopySurface.cu:50` | `copySurface`, `launchCopySurface` | 给出 interop 计算叶节点证据。 |
| E05 | R2 | root | CallFlow:R2->S22 | `ShaderToy::onLoad()` 创建 raster/depth/blend/sampler 状态并加载 `FullScreenPass`。 | `Source/Samples/ShaderToy/ShaderToy.cpp:36`; `Source/Samples/ShaderToy/ShaderToy.cpp:40`; `Source/Samples/ShaderToy/ShaderToy.cpp:45`; `Source/Samples/ShaderToy/ShaderToy.cpp:49`; `Source/Samples/ShaderToy/ShaderToy.cpp:54`; `Source/Samples/ShaderToy/ShaderToy.cpp:57` | `onLoad`, `FullScreenPass::create` | 对应 S21-S22。 |
| E06 | R2 | mid | Interaction:R2->ST | `ShaderToy` 持有 `RasterizerState/DepthStencilState/BlendState/Sampler` 与 `FullScreenPass` 成员。 | `Source/Samples/ShaderToy/ShaderToy.h:46`; `Source/Samples/ShaderToy/ShaderToy.h:48`; `Source/Samples/ShaderToy/ShaderToy.h:49`; `Source/Samples/ShaderToy/ShaderToy.h:50`; `Source/Samples/ShaderToy/ShaderToy.h:51` | class members | 证明 R2 状态所有权集合。 |
| E07 | R2 | leaf | CallFlow:R2->S25 | `onFrameRender()` 每帧写入 `iResolution/iGlobalTime` 到常量缓冲并执行 full-screen pass。 | `Source/Samples/ShaderToy/ShaderToy.cpp:65`; `Source/Samples/ShaderToy/ShaderToy.cpp:70`; `Source/Samples/ShaderToy/ShaderToy.cpp:71`; `Source/Samples/ShaderToy/ShaderToy.cpp:72`; `Source/Samples/ShaderToy/ShaderToy.cpp:75` | `onFrameRender`, `mpMainPass->execute` | 对应 S24-S25。 |
| E08 | R2 | leaf | ProblemFlow:PS2->O2 | `onResize()` 更新 `mAspectRatio`，为 shader 动画/视口比例提供运行时参数。 | `Source/Samples/ShaderToy/ShaderToy.cpp:60`; `Source/Samples/ShaderToy/ShaderToy.cpp:62` | `onResize` | 说明时变可视化参数来源。 |
| E09 | R3 | root | CallFlow:R3->T34 | `SampleAppTemplate` 提供完整生命周期回调接口（load/shutdown/resize/frame/gui/input/hotreload）。 | `Source/Samples/SampleAppTemplate/SampleAppTemplate.h:40`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.h:41`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.h:42`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.h:43`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.h:44`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.h:45`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.h:46`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.h:47` | virtual overrides | 对应 T31-T34。 |
| E10 | R3 | mid | Interaction:R3->GUI | `onGuiRender()` 构建窗口、调用 `renderGlobalUI()` 并在按钮点击时弹 `msgBox`。 | `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:68`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:70`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:71`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:73`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:75` | `onGuiRender` | 体现模板与 GUI 交互边。 |
| E11 | R3 | leaf | CallFlow:R3->T32 | `onFrameRender()` 的默认行为是清屏，为模板最小可运行输出提供基线。 | `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:62`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:64`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:65` | `onFrameRender` | 对应 T32。 |
| E12 | R3 | leaf | ProblemFlow:PS3->O3 | `onKeyEvent/onMouseEvent` 默认返回 false 且 `onHotReload` 为空，实现“可扩展但不强制逻辑”的模板策略。 | `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:79`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:81`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:84`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:86`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:89`; `Source/Samples/SampleAppTemplate/SampleAppTemplate.cpp:91` | input hooks and hot reload hook | 证明模板默认回退行为。 |

## Risks / Unknowns
- Risk: `R1` 强依赖 CUDA 可用性和 shared 资源映射，缺失 CUDA 或映射失败会在加载阶段直接中断。
- Risk: `R2` 目前只展示单一 full-screen shader；复杂场景下需补充多 pass/资源管理，否则扩展会很快受限。
- Unknown: `R3` 当前是空实现模板，真正扩展边界取决于后续项目填充逻辑，代码内暂无功能性约束。
