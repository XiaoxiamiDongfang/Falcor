# T-007 Falcor Core Runtime and Platform Module Analysis

## Module Summary
- Scope: `Source/Falcor/Core` runtime/platform path, focus on `SampleApp`, `Testbed`, `Window` callback loop and frame lifecycle.
- Main roots: `R1=SampleApp::run` and `R2=Testbed::run`; both are retained as independent main entry/main class groups.
- Dominant problem: Keep frame loop, OS event dispatch, resize/present, and shutdown lifecycle consistent across app mode and testbed mode.

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    R1E[R1 Entry SampleApp run] --> R1I[R1 SampleApp runInternal]
    R1I --> R1L[R1 onLoad]
    R1I --> R1W{Window exists}
    R1W -->|yes| R1ML[R1 Window msgLoop]
    R1W -->|no| R1HL[R1 headless loop handleRenderFrame]
    R1ML --> R1HF[R1 callback handleRenderFrame]
    R1HF --> R1RF[R1 SampleApp renderFrame]
    R1HL --> R1RF
    R1RF --> R1FR[R1 onFrameRender]
    R1RF --> R1UI[R1 renderUI]
    R1RF --> R1P[R1 swapchain present]
    R1RF --> R1EF[R1 device endFrame]
    R1EF --> R1S{should terminate}
    R1S -->|yes| R1SD[R1 shutdown and onShutdown]
    R1S -->|no| R1ML

    R2E[R2 Entry Testbed run] --> R2L[R2 while loop]
    R2L --> R2F[R2 Testbed frame]
    R2F --> R2PE[R2 poll events]
    R2F --> R2C[R2 renderGraph compile]
    R2F --> R2SU[R2 scene update]
    R2F --> R2EX[R2 renderGraph execute]
    R2F --> R2UI[R2 renderUI]
    R2F --> R2P[R2 swapchain present]
    R2F --> R2EF[R2 device endFrame]
    R2EF --> R2X{should close or interrupt}
    R2X -->|no| R2L
    R2X -->|yes| R2SD[R2 internalShutdown]
```

- `R1RF -> R1FR -> R1UI -> R1P` 是 SampleApp 主帧关键链。
- `R2F -> R2C -> R2SU -> R2EX` 是 Testbed 的图执行主链。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    R1A[R1 SampleApp goal app runtime loop solve frame lifecycle] -->|ownership| D1[Device goal GPU context solve frame command submission]
    R1A -->|ownership| W1[Window goal OS loop solve input and resize dispatch]
    R1A -->|ownership| S1[Swapchain goal present queue solve backbuffer presentation]
    R1A -->|ownership| F1[Fbo goal target buffer solve render output staging]
    R1A -->|call| G1[Gui goal debug controls solve runtime inspectability]
    R1A -->|call| P1[PluginManager goal plugin lifecycle solve extension loading]
    W1 -->|event| R1A
    D1 -->|sync| S1
    D1 -->|data| F1

    R2A[R2 Testbed goal graph driven runtime solve rapid graph iteration] -->|ownership| D2[Device goal GPU context solve graph execution backend]
    R2A -->|ownership| W2[Window goal event polling solve interactive control]
    R2A -->|ownership| S2[Swapchain goal present queue solve output display]
    R2A -->|ownership| RG2[RenderGraph goal pass orchestration solve compile execute scheduling]
    R2A -->|ownership| SC2[Scene goal world state solve update and input response]
    R2A -->|call| G2[Gui goal testbed panels solve graph scene profiler UI]
    W2 -->|event| R2A
    R2A -->|data| RG2
    SC2 -->|data| RG2
    D2 -->|sync| S2
```

- 交互边语义使用 `call/data/ownership/event/sync`，并把每个关键参与者的 `goal/solve` 写在节点标签中。
- `R1` 和 `R2` 都通过 `Window` 事件回调驱动帧循环，但 `R2` 明确把 RenderGraph 作为中枢交互对象。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem runtime must keep deterministic frame loop with OS events resize and present]

    P0 --> R1P1[R1 strategy callback loop via Window msgLoop]
    R1P1 --> R1P2[R1 decision split window loop and headless loop]
    R1P2 --> R1P3[R1 decision centralize per frame in renderFrame]
    R1P3 --> R1P4[R1 outcome stable onFrameRender UI present endFrame chain]

    P0 --> R2P1[R2 strategy explicit frame orchestration in Testbed frame]
    R2P1 --> R2P2[R2 decision compile update execute before present]
    R2P2 --> R2P3[R2 decision integrate scene update flags into graph]
    R2P3 --> R2P4[R2 outcome graph driven interactive runtime and clean interruption]

    R1P4 --> C1[Common output predictable shutdown path via window close or interrupt]
    R2P4 --> C1
```

- `P0 -> R1*` 解释 SampleApp 如何把窗口事件与帧生命周期统一。
- `P0 -> R2*` 解释 Testbed 如何把 graph compile/update/execute 链作为主要解法。

## Key Types and Members (Main-focused)
| Type | RootId | Role | Important Members | Key Methods | Notes |
|---|---|---|---|---|---|
| `SampleApp` | R1 | 应用运行时主类 | `mpDevice`, `mpWindow`, `mpSwapchain`, `mpTargetFBO`, `mClock`, `mShouldTerminate` | `run()`, `runInternal()`, `renderFrame()`, `handleWindowSizeChange()`, `shutdown()` | 通过 `Window::ICallbacks` 接口接入消息循环。 |
| `Window` | R1/R2 | OS 事件和回调分发 | `mpCallbacks`, `mpGLFWWindow`, `mDesc` | `msgLoop()`, `pollForEvents()`, `resize()`, `shutdown()` | `msgLoop()` 每帧回调 `handleRenderFrame()`。 |
| `Swapchain` | R1/R2 | 显示输出提交 | (in owner) `mpSwapchain` | `acquireNextImage()`, `present()` | 在 `Device` submit 后 present。 |
| `Testbed` | R2 | 图驱动运行时主类 | `mpRenderGraph`, `mpScene`, `mpDevice`, `mpWindow`, `mShouldInterrupt`, `mShouldClose` | `run()`, `frame()`, `internalInit()`, `internalShutdown()` | 把 graph compile/update/execute 固化到 `frame()`。 |
| `RenderGraph` | R2 | 帧图编排与执行 | (in owner) `mpRenderGraph` | `compile()`, `execute()`, `onSceneUpdates()`, `setScene()` | 与 `Scene` 双向协同（update flags + scene binding）。 |
| `Scene` | R2 | 场景状态更新与输入响应 | (in owner) `mpScene` | `update()`, `onKeyEvent()`, `onMouseEvent()`, `renderUI()` | 更新结果驱动 RenderGraph scene update 分支。 |

## Evidence Table
| ID | RootId | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|
| E01 | R1 | CallFlow:R1E->R1I | `SampleApp::run()` 进入 `runInternal()` 并返回 `mReturnCode`。 | `Source/Falcor/Core/SampleApp.cpp:160` | `SampleApp::run` | 主入口定义。 |
| E02 | R1 | CallFlow:R1I->R1L | `runInternal()` 先调用 `onLoad()` 再进入循环。 | `Source/Falcor/Core/SampleApp.cpp:281` | `SampleApp::runInternal` | 生命周期起点。 |
| E03 | R1 | CallFlow:R1W->R1ML | 有窗口时调用 `Window::msgLoop()`。 | `Source/Falcor/Core/SampleApp.cpp:293` | `mpWindow->msgLoop` | 窗口模式分支。 |
| E04 | R1 | CallFlow:R1HF->R1RF | `handleRenderFrame()` 直接转发到 `renderFrame()`。 | `Source/Falcor/Core/SampleApp.cpp:181` | `SampleApp::handleRenderFrame` | 帧入口收敛。 |
| E05 | R1 | Interaction:R1A->W1 | `SampleApp` 实现 `Window::ICallbacks`，由 `Window` 回调驱动。 | `Source/Falcor/Core/SampleApp.h:79` | `class SampleApp : public Window::ICallbacks` | 交互契约。 |
| E06 | R1 | Interaction:W1->R1A | `Window::msgLoop()` 循环调用 `mpCallbacks->handleRenderFrame()`。 | `Source/Falcor/Core/Window.cpp:513` | `Window::msgLoop` | 事件->帧回调边。 |
| E07 | R1 | CallFlow:R1RF->R1FR | `renderFrame()` 调用 `onFrameRender()` 输出主渲染。 | `Source/Falcor/Core/SampleApp.cpp:462` | `SampleApp::renderFrame` | 用户渲染回调。 |
| E08 | R1 | CallFlow:R1P->R1EF | `renderFrame()` 内完成 `present()` 后 `endFrame()`。 | `Source/Falcor/Core/SampleApp.cpp:526` | `mpSwapchain->present` / `mpDevice->endFrame` | 提交-显示链路。 |
| E09 | R1 | ProblemFlow:P0->R1P4 | 终止由 `shutdown()` 设置 `mShouldTerminate` 并触发 `Window::shutdown()`。 | `Source/Falcor/Core/SampleApp.cpp:587` | `SampleApp::shutdown` | 生命周期收口。 |
| E10 | R2 | CallFlow:R2E->R2L | `Testbed::run()` 在关闭或中断前持续循环 `frame()`。 | `Source/Falcor/Core/Testbed.cpp:54` | `Testbed::run` | 主入口定义。 |
| E11 | R2 | CallFlow:R2F->R2C | `frame()` 中先执行 `mpRenderGraph->compile()`。 | `Source/Falcor/Core/Testbed.cpp:72` | `Testbed::frame` | 图编译阶段。 |
| E12 | R2 | CallFlow:R2SU->R2EX | scene update flags 非空时驱动 `onSceneUpdates()`，随后 `execute()`。 | `Source/Falcor/Core/Testbed.cpp:97` | `mpRenderGraph->onSceneUpdates` / `execute` | 场景-图协同。 |
| E13 | R2 | Interaction:R2A->RG2 | `setRenderGraph()` 里同时 `onResize()` 与 `setScene()` 绑定 graph 上下文。 | `Source/Falcor/Core/Testbed.cpp:193` | `Testbed::setRenderGraph` | graph 绑定语义。 |
| E14 | R2 | Interaction:R2A->SC2 | `loadScene()` / `loadSceneFromString()` 后都把 scene 注入 graph。 | `Source/Falcor/Core/Testbed.cpp:155` | `Testbed::loadScene` | scene 与 graph 的数据边。 |
| E15 | R2 | CallFlow:R2P->R2EF | `frame()` 中 `present()` 后执行 `endFrame()`。 | `Source/Falcor/Core/Testbed.cpp:136` | `mpSwapchain->present` / `mpDevice->endFrame` | 提交-显示链路。 |
| E16 | R2 | ProblemFlow:P0->R2P4 | `internalInit()`/`internalShutdown()` 分别负责 runtime 资源建立与清理。 | `Source/Falcor/Core/Testbed.cpp:291` | `Testbed::internalInit` / `internalShutdown` | 解法闭环。 |

## Risks / Unknowns
- Risk: `SampleApp` 与 `Testbed` 都覆盖 runtime loop，后续改动若只修一侧会导致行为漂移（CallFlow:R1* vs R2*）。
- Risk: `Window::msgLoop()` 是回调驱动，若 callback 长时间阻塞会影响事件处理节奏（Interaction:W1->R1A）。
- Unknown: 该任务排除了 `Core/API`，因此 `Device/Swapchain` 内部同步细节（队列/屏障实现）未在本报告展开。
- Assumption: `T-007` 以 runtime/platform orchestration 为主，`Pass` 子目录仅作为背景，不作为主入口根。