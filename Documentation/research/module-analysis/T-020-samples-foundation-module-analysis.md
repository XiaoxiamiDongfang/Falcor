# T-020 Samples Foundation Cluster Module Analysis

## Module Summary
- Scope: `Source/Samples/{HelloDXR, MultiSampling, Visualization2D}`，聚焦基础样例的生命周期入口、每帧执行链和交互分支。
- Goal: 统一抽象三个 root（`R1..R3`）的“初始化 -> 帧渲染 -> 交互/回退”模式，明确它们如何复用 `SampleApp` 骨架。
- Dominant chain: `SampleApp::run()` 驱动 `onLoad/onFrameRender`，`R1` 走 raster/RT 双分支，`R2` 走 MSAA resolve 分支，`R3` 走 full-screen 2D 可视化分支。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    APP[SampleApp run loop]

    APP --> R1[R1 HelloDXR main sample]
    R1 --> H11[onLoad feature check and loadScene]
    H11 --> H12[onFrameRender update scene]
    H12 --> H13{mRayTrace}
    H13 -->|yes| H14[renderRT setPerFrameVars raytrace blit]
    H13 -->|no| H15[renderRaster scene rasterize]
    H14 --> H16[render fps text]
    H15 --> H16

    APP --> R2[R2 MultiSampling main sample]
    R2 --> M21[onLoad create raster pass vertices and vao]
    M21 --> M22[create msaa fbo and resolve texture]
    M22 --> M23[onFrameRender draw triangles]
    M23 --> M24{frame parity}
    M24 -->|even| M25[resolve msaa then blit]
    M24 -->|odd| M26[direct msaa texture blit]

    APP --> R3[R3 Visualization2D main sample]
    R3 --> V31[onLoad createRenderPass]
    V31 --> V32[onFrameRender update uniforms]
    V32 --> V33{scene mode}
    V33 -->|marker| V34[execute marker fullscreen pass]
    V33 -->|voxel| V35[set voxel flags then execute pass]
    R3 --> V36[onGuiRender mode switch recreate pass]
    R3 --> V37[onMouseEvent drag updates mouse position]
```

- 三个 root 都通过 `onFrameRender` 执行主功能，但 `R1`/`R2` 有显式输出路径分支，`R3` 的分支在 shader 与 GUI 模式切换。
- `R2` 的偶/奇帧分支是样例刻意设计，用于并排观察 resolve 与直接采样行为差异。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    SA[SampleApp lifecycle goal drive app callbacks solve startup and frame orchestration]
    RC[RenderContext goal execute clear draw resolve blit solve gpu command submission]
    GUI[Gui and input goal modify runtime toggles solve interactive control]
    CLK[GlobalClock goal provide time solve animation and shader time uniforms]

    R1[R1 HelloDXR goal compare raster and ray tracing solve baseline rendering path]
    R2[R2 MultiSampling goal demonstrate msaa resolve behavior solve sampling comparison]
    R3[R3 Visualization2D goal visualize 2d shader patterns solve interactive debug display]

    SC[Scene and Camera goal provide geometry and view state solve world rendering]
    RP[RasterPass and Vao goal execute raster draw solve triangle and scene raster path]
    RTP[Program and RtProgramVars goal hold rt pipeline solve ray tracing dispatch]
    MSAA[MSAA Fbo and textures goal store multisample color solve resolve and direct blit branches]
    FSP[FullScreenPass goal execute pixel shader to target solve visualization output]

    SA -->|call| R1
    SA -->|call| R2
    SA -->|call| R3

    RC -->|sync| R1
    RC -->|sync| R2
    RC -->|sync| R3

    R1 -->|ownership| SC
    R1 -->|call| RP
    R1 -->|call| RTP
    R1 -->|data| CLK
    R1 -->|event| GUI

    R2 -->|ownership| RP
    R2 -->|ownership| MSAA
    R2 -->|call| RC

    R3 -->|ownership| FSP
    R3 -->|data| CLK
    R3 -->|event| GUI
```

- `R1` 交互最复杂，同时持有 scene/camera、raster pass、RT program 三套资源。
- `R3` 的核心是 `FSP + GUI` 组合，交互事件直接影响 shader 常量输入而不是场景结构。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem foundation samples must expose clear reusable startup and frame patterns]

    P0 --> PS1[R1 strategy load scene once then switch raster or rt per frame]
    PS1 --> O1[R1 output scene image with toggleable ray tracing and dof parameters]

    P0 --> PS2[R2 strategy render to msaa target then alternate resolve versus direct blit]
    PS2 --> O2[R2 output visual comparison of resolved and direct multisample paths]

    P0 --> PS3[R3 strategy fullscreen shader pass driven by gui mode and mouse input]
    PS3 --> O3[R3 output interactive 2d visualization with marker and voxel normals modes]

    O1 --> Z[Result shared sample skeleton with explicit branch points for future feature demos]
    O2 --> Z
    O3 --> Z
```

- `PS1/PS2/PS3` 分别对应三个样例的最小可复用模式，便于后续样例扩展时选取模板。
- `Z` 表示该簇价值在于“可比较的执行骨架”，而不是单一渲染算法复杂度。

## Key Types and Members (Main-focused)
| RootId | Type / Symbol | Role | Main Members / Methods | Diagram Ref |
|---|---|---|---|---|
| R1 | `HelloDXR` | 基础 DXR 样例主类 | `onLoad()`, `onFrameRender()`, `loadScene()`, `renderRT()`, `renderRaster()` | CallFlow:R1->H16 |
| R1 | `Scene` + `Camera` | 场景状态与视图参数来源 | `update()`, `raytrace()`, `rasterize()`, `setAspectRatio()` | Interaction:R1->SC |
| R1 | `Program` + `RtProgramVars` | RT pipeline 与绑定表容器 | `Program::create()`, `RtProgramVars::create()` | Interaction:R1->RTP |
| R2 | `MultiSampling` | MSAA 样例主类 | `onLoad()`, `onFrameRender()`, `mFrame` | CallFlow:R2->M26 |
| R2 | `Fbo` + MSAA texture | 多采样缓存与 resolve 源 | `createTexture2DMS()`, `resolveResource()`, `blit()` | Interaction:R2->MSAA |
| R2 | `RasterPass` + `Vao` | 三角扇绘制执行器 | `RasterPass::create()`, `draw()` | Interaction:R2->RP |
| R3 | `Visualization2D` | 2D 可视化样例主类 | `onFrameRender()`, `onGuiRender()`, `createRenderPass()`, `onMouseEvent()` | CallFlow:R3->V37 |
| R3 | `FullScreenPass` | 像素着色可视化执行器 | `FullScreenPass::create()`, `execute()` | Interaction:R3->FSP |
| R3 | `VoxelNormalsGUI` | 模式参数集合 | `showNormalField`, `showBoxes`, `showBoxDiagonals` | ProblemFlow:PS3->O3 |

## Evidence Table
| ID | RootId | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|---|
| E01 | R1 | root | CallFlow:R1->H16 | `HelloDXR` 初始化时先做 raytracing capability 检查，再加载默认场景。 | `Source/Samples/HelloDXR/HelloDXR.cpp:41`; `Source/Samples/HelloDXR/HelloDXR.cpp:43`; `Source/Samples/HelloDXR/HelloDXR.cpp:45`; `Source/Samples/HelloDXR/HelloDXR.cpp:48` | `onLoad`, `loadScene` | 对应 `H11`。 |
| E02 | R1 | mid | Interaction:R1->SC | 每帧先 `Scene::update()` 检查更新标记，出现 geometry/recompile 直接抛错阻断。 | `Source/Samples/HelloDXR/HelloDXR.cpp:74`; `Source/Samples/HelloDXR/HelloDXR.cpp:75`; `Source/Samples/HelloDXR/HelloDXR.cpp:76`; `Source/Samples/HelloDXR/HelloDXR.cpp:77`; `Source/Samples/HelloDXR/HelloDXR.cpp:78` | `onFrameRender` | 保证样例简化前提不被破坏。 |
| E03 | R1 | leaf | ProblemFlow:PS1->O1 | R1 按 `mRayTrace` 在 `renderRT` 与 `renderRaster` 间切换，RT 分支会 `raytrace + blit`。 | `Source/Samples/HelloDXR/HelloDXR.cpp:80`; `Source/Samples/HelloDXR/HelloDXR.cpp:81`; `Source/Samples/HelloDXR/HelloDXR.cpp:83`; `Source/Samples/HelloDXR/HelloDXR.cpp:211`; `Source/Samples/HelloDXR/HelloDXR.cpp:216`; `Source/Samples/HelloDXR/HelloDXR.cpp:219`; `Source/Samples/HelloDXR/HelloDXR.cpp:220` | `renderRT`, `renderRaster` | 覆盖主路径和分支输出。 |
| E04 | R1 | leaf | Interaction:R1->RTP | `loadScene()` 同时构建 raster program 与 RT program/sbt/vars，绑定 scene shader modules 与 defines。 | `Source/Samples/HelloDXR/HelloDXR.cpp:149`; `Source/Samples/HelloDXR/HelloDXR.cpp:154`; `Source/Samples/HelloDXR/HelloDXR.cpp:167`; `Source/Samples/HelloDXR/HelloDXR.cpp:177`; `Source/Samples/HelloDXR/HelloDXR.cpp:186`; `Source/Samples/HelloDXR/HelloDXR.cpp:187` | `Program::create`, `RtBindingTable::create`, `RtProgramVars::create` | 证明 R1 资源建链。 |
| E05 | R2 | root | CallFlow:R2->M22 | `MultiSampling::onLoad()` 构建 raster pass、三角扇顶点与 VAO、MSAA FBO 与 resolved texture。 | `Source/Samples/MultiSampling/MultiSampling.cpp:42`; `Source/Samples/MultiSampling/MultiSampling.cpp:45`; `Source/Samples/MultiSampling/MultiSampling.cpp:48`; `Source/Samples/MultiSampling/MultiSampling.cpp:68`; `Source/Samples/MultiSampling/MultiSampling.cpp:72`; `Source/Samples/MultiSampling/MultiSampling.cpp:77` | `onLoad`, `createTexture2DMS` | 对应 `M21/M22`。 |
| E06 | R2 | mid | Interaction:R2->RP | 每帧在离屏 FBO 上设置状态后调用 `draw()` 渲染固定三角数量。 | `Source/Samples/MultiSampling/MultiSampling.cpp:80`; `Source/Samples/MultiSampling/MultiSampling.cpp:84`; `Source/Samples/MultiSampling/MultiSampling.cpp:85`; `Source/Samples/MultiSampling/MultiSampling.cpp:86` | `onFrameRender`, `draw` | 对应 R2 raster 执行交互。 |
| E07 | R2 | leaf | ProblemFlow:PS2->O2 | R2 用 `mFrame % 2` 交替选择 `resolve+blit` 与 `direct blit`，形成可比较分支。 | `Source/Samples/MultiSampling/MultiSampling.cpp:88`; `Source/Samples/MultiSampling/MultiSampling.cpp:91`; `Source/Samples/MultiSampling/MultiSampling.cpp:92`; `Source/Samples/MultiSampling/MultiSampling.cpp:97` | frame parity branch | 直接对应 `M24->M25/M26`。 |
| E08 | R2 | leaf | Interaction:R2->MSAA | 离屏目标使用 8x MSAA 纹理并附着到 FBO color target。 | `Source/Samples/MultiSampling/MultiSampling.cpp:35`; `Source/Samples/MultiSampling/MultiSampling.cpp:71`; `Source/Samples/MultiSampling/MultiSampling.cpp:72`; `Source/Samples/MultiSampling/MultiSampling.cpp:75` | `kSampleCount`, `createTexture2DMS`, `attachColorTarget` | 解释 R2 的采样语义。 |
| E09 | R3 | root | CallFlow:R3->V35 | `Visualization2D` 初始化仅创建 `FullScreenPass`，每帧写入分辨率/时间/鼠标常量后执行 pass。 | `Source/Samples/Visualization2D/Visualization2D.cpp:47`; `Source/Samples/Visualization2D/Visualization2D.cpp:49`; `Source/Samples/Visualization2D/Visualization2D.cpp:52`; `Source/Samples/Visualization2D/Visualization2D.cpp:57`; `Source/Samples/Visualization2D/Visualization2D.cpp:58`; `Source/Samples/Visualization2D/Visualization2D.cpp:77` | `onLoad`, `onFrameRender`, `mpMainPass->execute` | 覆盖 R3 主路径。 |
| E10 | R3 | mid | Interaction:R3->FSP | GUI 切换 scene mode 时会调用 `createRenderPass()`，在 marker/voxel shader 之间切换 `FullScreenPass`。 | `Source/Samples/Visualization2D/Visualization2D.cpp:83`; `Source/Samples/Visualization2D/Visualization2D.cpp:84`; `Source/Samples/Visualization2D/Visualization2D.cpp:86`; `Source/Samples/Visualization2D/Visualization2D.cpp:149`; `Source/Samples/Visualization2D/Visualization2D.cpp:154`; `Source/Samples/Visualization2D/Visualization2D.cpp:157` | `onGuiRender`, `createRenderPass` | 对应 R3 与 pass 的 ownership 重建。 |
| E11 | R3 | leaf | ProblemFlow:PS3->O3 | VoxelNormals 模式下会将多个 GUI 开关写入常量缓冲，驱动 shader 内调试可视化。 | `Source/Samples/Visualization2D/Visualization2D.cpp:65`; `Source/Samples/Visualization2D/Visualization2D.cpp:66`; `Source/Samples/Visualization2D/Visualization2D.cpp:67`; `Source/Samples/Visualization2D/Visualization2D.cpp:68`; `Source/Samples/Visualization2D/Visualization2D.cpp:69`; `Source/Samples/Visualization2D/Visualization2D.cpp:70` | `VoxelNormalsCB` fields | 证明 R3 的模式参数输出链。 |
| E12 | R3 | leaf | Interaction:R3->GUI | 鼠标左键拖动时才更新 `mMousePosition`，输入直接映射到 shader 交互参数。 | `Source/Samples/Visualization2D/Visualization2D.cpp:123`; `Source/Samples/Visualization2D/Visualization2D.cpp:130`; `Source/Samples/Visualization2D/Visualization2D.cpp:132`; `Source/Samples/Visualization2D/Visualization2D.cpp:137`; `Source/Samples/Visualization2D/Visualization2D.cpp:139`; `Source/Samples/Visualization2D/Visualization2D.cpp:146` | `onMouseEvent` | 对应 `V37` 交互分支。 |

## Risks / Unknowns
- Risk: `R1`/`R2` 样例都含“简化假设”门禁（不支持某些 scene 动态变化或特定配置），直接迁移到复杂场景时会触发异常或禁用路径。
- Risk: `R2` 的偶/奇帧分支依赖帧号，外部抓帧若只取单帧可能误解为稳定渲染差异。
- Unknown: `R3` 的 shader 视觉效果主要在 `.slang` 中定义，本报告只覆盖 C++ 调度与交互链，不展开像素公式细节。
