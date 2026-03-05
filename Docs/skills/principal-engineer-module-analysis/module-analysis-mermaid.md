# Unreal Renderer 一帧渲染管线模块分析（UE 5.7）

## Module Summary
- Scope: 以 `Source/Runtime/Renderer/Private` 为核心，覆盖一帧主视口渲染主链路，并纳入直接调用方 `Source/Runtime/Engine/Private/GameViewportClient.cpp` 与 `Source/Runtime/Engine/Private/GameEngine.cpp`；不展开每个具体渲染 pass 的 shader 细节（见 Risks / Unknowns）。
- Goal: 还原 `GameThread -> RenderThread -> RDG` 的一帧渲染控制流、关键状态交接点与生命周期收尾点，形成可用于排障/扩展的模块地图。
- Entry points:
  - `UGameViewportClient::Draw -> GetRendererModule().BeginRenderingViewFamily(...)`（E04）
  - `FRendererModule::BeginRenderingViewFamilies(...)`（E06）
  - `UGameEngine::Tick -> GetRendererModule().PostRenderAllViewports()`（E05, E20）
- Key collaborators: `FRendererModule`, `FSceneRenderBuilder`, `FSceneRenderProcessor`, `FSceneRenderer`/`FDeferredShadingSceneRenderer`/`FMobileSceneRenderer`, `FRDGBuilder`, `FScene`, `UWorld`。

## Decomposition (Submodules/Responsibilities)
| Submodule | Responsibility | Inputs | Outputs | Dependencies |
|---|---|---|---|---|
| Engine Frame Driver | 在主视口 draw 与帧末 tick 阶段驱动渲染入口与帧尾收口（E04, E05） | `SceneCanvas`, `FSceneViewFamily`, 引擎帧 tick | 触发一帧场景渲染与帧后处理 | `UGameViewportClient`, `UGameEngine`, `IRendererModule` |
| Renderer Module Facade (`FRendererModule`) | 统一管理模块生命周期、GT 侧准备、RT 命令下发与帧尾全局更新（E01, E02, E03, E06, E20） | ViewFamily 列表、Canvas、World/Scene | Scene render batch、RT 命令队列、帧计数推进 | `RendererInterface`, `FSceneRenderBuilder`, `ENQUEUE_RENDER_COMMAND` |
| GT Pre-Render Preparation | 在真正渲染前完成 `SendAllEndOfFrameUpdates`、`Canvas->Flush_GameThread`、`FrameNumber/FrameCounter` 与流送视点同步（E07） | `UWorld`, `FCanvas`, `IStreamingManager`, `ViewFamilies` | 渲染前一致化状态 | `UWorld`, `FSceneViewFamily`, `FScene` |
| Scene Renderer Construction | 先更新 deferred scene captures，再按 shading path 创建 linked renderers，并串联视图扩展钩子（E08, E09, E10, E11） | `ViewFamilies`, `HitProxyConsumer`, `Scene` | `TArray<FSceneRenderer*>` 链（Head/Next） | `SceneCaptureUpdateDeferredCapturesInternal`, `FSceneRenderProcessor` |
| Batch Orchestration (`FSceneRenderBuilder`/`FSceneRenderProcessor`) | 维护 render op 队列，校验 show-flag 兼容性，构建一次性 `FSceneRenderUpdateInputs`，并在每个 renderer 上执行 RDG（E12, E13） | Renderers、commands、show flags | 已执行 RDG graph、清理任务 | `FRDGBuilder`, `FSceneRenderUpdateInputs`, `FSceneRenderer` |
| Render Dispatch Bridge | `RenderViewFamily_RenderThread` 在 RT 上做 hit-proxy / normal render 分发并处理跨 GPU fence 刷新（E14） | `FRDGBuilder`, `FSceneRenderer*` | 每个 view family 的渲染执行结果 | `FSceneRenderer::Render`, `RenderHitProxies`, `FlushCrossGPUFences` |
| Shading Path Executors | Deferred 与 Mobile 两条实现都遵循 `OnRenderBegin -> pass graph -> OnRenderFinish` 合同（E15, E16, E17） | `GraphBuilder`, `SceneUpdateInputs`, View/Scene 状态 | 完整场景颜色/深度/后处理结果 | `FDeferredShadingSceneRenderer`, `FMobileSceneRenderer`, scene extensions |
| Per-Frame Cleanup | 场景级清理与视图状态回写（PrevFrame），并在 processor cleanup 阶段处理异步任务同步与资源池回收（E18, E19） | `SceneRenderers`, `RHICmdList` | 下一帧可复用的干净状态 | `CleanupViewFamilies_RenderThread`, `FSceneRenderProcessor::Cleanup` |
| Frame-End Global Update | 全部视口结束后推进 `GFrameNumber` 并更新 RT 侧资源状态（E20） | 帧末 tick | 帧序号推进、RT 资源状态推进 | `PostRenderAllViewports`, ray tracing / Nanite managers |

## Key Types and Members
| Type | Role | Important Members | Key Methods | Notes |
|---|---|---|---|---|
| `FRendererModule` | 模块门面与 GT 编排器 | `AllocatedScenes`, `StopRenderingThreadDelegate` | `StartupModule`, `BeginRenderingViewFamilies`, `PostRenderAllViewports`, `PerFrameCleanupIfSkipRenderer`, `ShutdownModule` | 一帧渲染入口与模块生命周期都经过此类（E02, E03, E06, E20, E21） |
| `FSceneRenderBuilder` | 批次构建器（GT 侧） | `Scene`, `Processor`, `PersistentState` | `CreateLinkedSceneRenderers`, `AddRenderer`, `AddRenderCommand`, `Execute`, `FlushIfIncompatible` | 将“多个 renderer + 命令”组装为一个批事务；析构时检查是否执行完（E09, E12, E13） |
| `FSceneRenderProcessor` | RT 执行器（op 队列解释器） | `Renderers`, `ActiveRenderers`, `ActiveViewFamilies`, `ActiveViews`, `Ops`, `RenderState_bSceneUpdateConsumed` | `CreateSceneRenderers`, `AddRenderer`, `Execute`, `Cleanup` | 在 `Execute` 中逐项 `ENQUEUE_RENDER_COMMAND`，并封装每次 renderer 的 `FRDGBuilder` 生命周期（E10, E13, E19） |
| `FSceneRenderer` | 抽象场景渲染器基类 | `ViewFamily`, `Views`, `AllViews`, `Link.Head/Next`, `GPUSceneDynamicContext`, `FXSystem` | `Render`(virtual), `OnRenderBegin`, `OnRenderFinish`, `PreallocateCrossGPUFences`, `FlushCrossGPUFences` | 统一视图状态、scene update、可见性任务与渲染前后钩子（E11, E14, E17） |
| `FDeferredShadingSceneRenderer` | Deferred 路径执行器 | 继承 `FSceneRenderer` | `Render` | 在 `Render` 内调用 `OnRenderBegin` 与 `OnRenderFinish` 包裹主 pass 图（E15） |
| `FMobileSceneRenderer` | Mobile 路径执行器 | 继承 `FSceneRenderer` | `Render` | 与 Deferred 保持同样生命周期壳层，但内部 pass 组织不同（E16） |
| `FSceneRenderUpdateInputs` | 跨 renderer 的共享一次性输入包 | `Scene`, `FXSystem`, `Renderers`, `ViewFamilies`, `Views`, `CommonShowFlags` | `HasAnyShowFlags`, `ForEachView` | 仅在首个活跃 renderer 生成并消费，避免重复 scene update（E13） |

## Internal Flow
1. Startup / initialization:
   - Fact: `FRendererModule` 通过 `IMPLEMENT_MODULE` 注册，`StartupModule` 初始化 `FVirtualTextureSystem`、`FMaterialCacheTagProvider`、RayTracing 管理器，并注册 stop-render-thread 清理委托（E01, E02）。
   - Fact: `ShutdownModule` 对应地注销委托并关闭 VT/MaterialCache/Lumen 与相关 RT 资源（E03）。
   - Inference: 模块启动/关闭逻辑与一帧路径解耦，保证“帧内逻辑可热循环，模块逻辑只在生命周期边界执行”。
2. Runtime / steady-state:
   - Fact: 主视口渲染由 `UGameViewportClient::Draw` 调用 `BeginRenderingViewFamily` 进入 Renderer（E04）。
   - Fact: `BeginRenderingViewFamilies` 强制所有 `ViewFamilies` 共享同一 `FScene`，并在 GT 先做 `SendAllEndOfFrameUpdates` 与 `Canvas->Flush_GameThread`，再写入 `FrameNumber` / `FrameCounter` / streaming origins（E06, E07）。
   - Fact: 若存在 scene，会先执行 `SceneCaptureUpdateDeferredCapturesInternal`，随后 `CreateLinkedSceneRenderers`，并进行 debug view/planar reflection/cross-GPU 预处理（E08, E09）。
   - Fact: `FSceneRenderProcessor::CreateSceneRenderers` 按 `GetFeatureLevelShadingPath` 选择 `FDeferredShadingSceneRenderer` 或 `FMobileSceneRenderer`，并调用 `BeginRenderViewFamily` / `PostCreateSceneRenderer` 扩展点（E10）。
   - Fact: Builder 侧通过 `AddRenderer` + `Execute` 进入 RT；Processor 在每个 render op 内构建 `FRDGBuilder`，首个 active renderer 生成 `FSceneRenderUpdateInputs`，调用回调后 `GraphBuilder.Execute()` 并做 per-renderer cleanup（E12, E13）。
   - Fact: `RenderViewFamily_RenderThread` 负责 hit-proxy 与正常渲染分发，最终调用派生 renderer 的 `Render`（E14）。Deferred/Mobile 两条路径都以 `OnRenderBegin` 起手并以 `OnRenderFinish` 收尾；`OnRenderBegin` 内包含 `Scene->Update` 与可见性任务启动（E15, E16, E17）。
   - Fact: `CleanupViewFamilies_RenderThread` 完成 `Extension->EndFrame`、ray tracing end-frame、`PrevFrameViewInfo` 回写等场景级收尾；Processor 的 `Cleanup` 还会处理异步任务等待与缓冲池回收（E18, E19）。
   - Fact: 帧末由 `PostRenderAllViewports` 推进 `GFrameNumber`，并做 ray tracing / streaming 资源状态更新（E20）。
   - Inference: 一帧是“GT 批次装配 + RT/RDG 执行 + 双层清理（per-renderer + per-scene）”的两段式流水。
3. Shutdown / teardown:
   - Fact: 引擎停止渲染线程前，通过已注册委托触发 `FRDGBuilder::WaitForAsyncDeleteTask` 与 `FSceneRenderBuilder::WaitForAsyncDeleteTask`，避免异步删除任务悬挂（E02）。
   - Fact: 模块关闭时执行系统级 shutdown（VT/MaterialCache/Lumen/RayTracing），回收全局资源（E03）。
4. Error / fallback paths:
   - Fact: 若主视口不允许渲染（或 world rendering 被禁用），`GameViewportClient` 调用 `PerFrameCleanupIfSkipRenderer`，在 RT 强制 flush RHI/pipeline 资源（E21）。
   - Fact: `AddRenderer` 对 show-flag 兼容性做断言；`FlushIfIncompatible` 会在批次间主动执行一次 `Execute` 以维持批次一致性（E12, E09）。
   - Fact: Builder 析构时若存在未提交 renderer 或未 `Execute`，会触发 check，防止半提交状态泄漏（E13 相关实现约束）。

## Mermaid - Dependency Flowchart
```mermaid
flowchart LR
    A[UGameViewportClient::Draw] --> B[FRendererModule::BeginRenderingViewFamily]
    B --> C[FRendererModule::BeginRenderingViewFamilies]
    C --> D[World::SendAllEndOfFrameUpdates]
    C --> E[Canvas::Flush_GameThread]
    C --> F[FSceneRenderBuilder]
    F --> G[SceneCaptureUpdateDeferredCapturesInternal]
    F --> H[CreateLinkedSceneRenderers]
    H --> I[FSceneRenderProcessor::CreateSceneRenderers]
    I --> J[FDeferredShadingSceneRenderer / FMobileSceneRenderer]
    F --> K[AddRenderer(RenderViewFamily_RenderThread)]
    K --> L[FSceneRenderProcessor::Execute]
    L --> M[ENQUEUE_RENDER_COMMAND(SceneRenderBuilder_Render)]
    M --> N[RenderViewFamily_RenderThread]
    N --> O[FSceneRenderer::Render or RenderHitProxies]
    O --> P[FSceneRenderer::OnRenderBegin]
    P --> Q[FSceneRenderer::OnRenderFinish]
    Q --> R[FSceneRenderProcessor::Cleanup]
    R --> S[CleanupViewFamilies_RenderThread]
    T[UGameEngine::Tick] --> U[FRendererModule::PostRenderAllViewports]
```

## Mermaid - Class Diagram
```mermaid
classDiagram
    class UGameViewportClient {
        +Draw(...)
    }

    class FRendererModule {
        -AllocatedScenes
        -StopRenderingThreadDelegate
        +StartupModule()
        +BeginRenderingViewFamilies(Canvas, ViewFamilies)
        +PostRenderAllViewports()
        +PerFrameCleanupIfSkipRenderer()
        +ShutdownModule()
    }

    class FSceneRenderBuilder {
        -Scene
        -Processor
        -PersistentState
        +CreateLinkedSceneRenderers(ViewFamilies, HitProxyConsumer)
        +AddRenderer(Renderer, Name, Function)
        +AddRenderCommand(Function)
        +Execute()
        +FlushIfIncompatible(EngineShowFlags)
    }

    class FSceneRenderProcessor {
        -Renderers
        -ActiveRenderers
        -ActiveViewFamilies
        -ActiveViews
        -Ops
        -RenderState_bSceneUpdateConsumed
        +CreateSceneRenderers(ViewFamilies, HitProxyConsumer, bAllowSplitScreenDebug)
        +AddRenderer(Renderer, Name, Function)
        +Execute()
        +Cleanup(RHICmdList, Renderer)
    }

    class FSceneRenderer {
        +ViewFamily
        +Views
        +AllViews
        +Link_Head
        +Link_Next
        +GPUSceneDynamicContext
        +Render(GraphBuilder, SceneUpdateInputs)
        +OnRenderBegin(GraphBuilder, SceneUpdateInputs)
        +OnRenderFinish(GraphBuilder, ViewFamilyTexture)
    }

    class FDeferredShadingSceneRenderer {
        +Render(GraphBuilder, SceneUpdateInputs)
    }

    class FMobileSceneRenderer {
        +Render(GraphBuilder, SceneUpdateInputs)
    }

    class FSceneRenderUpdateInputs {
        +Scene
        +FXSystem
        +Renderers
        +ViewFamilies
        +Views
        +CommonShowFlags
    }

    class FRDGBuilder

    UGameViewportClient --> FRendererModule : calls
    FRendererModule --> FSceneRenderBuilder : orchestrates
    FSceneRenderBuilder *-- FSceneRenderProcessor : owns
    FSceneRenderProcessor --> FSceneRenderer : creates/manages
    FSceneRenderProcessor --> FSceneRenderUpdateInputs : builds once
    FSceneRenderer <|-- FDeferredShadingSceneRenderer
    FSceneRenderer <|-- FMobileSceneRenderer
    FSceneRenderer --> FRDGBuilder : records passes
```

## Mermaid - Sequence Diagram
```mermaid
sequenceDiagram
    participant GT
    participant RM
    participant SB
    participant SP
    participant SR
    participant PT
    participant RDG
    participant GE

    Note over GT,RDG: GT=GameThread driver RM=FRendererModule SB=FSceneRenderBuilder SP=FSceneRenderProcessor SR=FSceneRenderer PT=PathRenderer RDG=FRDGBuilder

    GT->>RM: BeginRenderingViewFamily(SceneCanvas, ViewFamily)
    RM->>RM: BeginRenderingViewFamilies(ViewFamilies)
    RM->>RM: World::SendAllEndOfFrameUpdates()
    RM->>RM: FlushCanvasAndSetFrameNumber

    RM->>SB: CreateLinkedSceneRenderers(ViewFamilies, HitProxyConsumer)
    SB->>SP: CreateSceneRenderers(...)
    SP->>SR: new Deferred or Mobile renderer

    RM->>SB: AddRenderer(RenderViewFamily_RenderThread)
    RM->>SB: AddRenderCommand(CleanupViewFamilies_RenderThread)
    RM->>SB: Execute()

    SB->>SP: Execute() and enqueue render commands
    loop each renderer
        SP->>SR: RenderViewFamily_RenderThread(GraphBuilder,...)
        SR->>PT: Render(GraphBuilder, SceneUpdateInputs)
        PT->>SR: OnRenderBegin(...)
        PT->>RDG: Build and execute pass graph
        PT->>SR: OnRenderFinish(...)
        SP->>SP: Cleanup(RHICmdList, Renderer)
    end

    SP->>RM: CleanupViewFamilies_RenderThread(...)
    GE->>RM: PostRenderAllViewports()
    RM->>RM: ++GFrameNumber
```

## Evidence Table
| ID | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|
| E01 | Renderer 模块由 `FRendererModule` 实现并注册为 `Renderer` 模块。 | `Source/Runtime/Renderer/Private/Renderer.cpp:60` | `IMPLEMENT_MODULE(FRendererModule, Renderer)` | 模块加载入口直接绑定 `FRendererModule`。 |
| E02 | 启动阶段初始化 VT/MaterialCache/RayTracing，并注册停止渲染线程时的异步删除等待。 | `Source/Runtime/Renderer/Private/Renderer.cpp:79` | `FRendererModule::StartupModule` | 关键调用见 `:88`, `:89`, `:92`, `:97-103`。 |
| E03 | 关闭阶段执行与启动相反的全局释放路径。 | `Source/Runtime/Renderer/Private/Renderer.cpp:135` | `FRendererModule::ShutdownModule` | 包含 `UnregisterStopRenderingThreadDelegate`、`FVirtualTextureSystem::Shutdown`、`Lumen::Shutdown`。 |
| E04 | 一帧主视口渲染入口来自 `UGameViewportClient::Draw`。 | `Source/Runtime/Engine/Private/GameViewportClient.cpp:1971` | `GetRendererModule().BeginRenderingViewFamily` | GT 在可渲染分支调用 renderer 入口。 |
| E05 | 帧末由 `UGameEngine::Tick` 触发 `PostRenderAllViewports`。 | `Source/Runtime/Engine/Private/GameEngine.cpp:2039` | `GetRendererModule().PostRenderAllViewports` | “all scenes/viewports done” 后执行帧尾逻辑。 |
| E06 | `BeginRenderingViewFamilies` 要求所有 view family 属于同一 scene。 | `Source/Runtime/Renderer/Private/SceneRendering.cpp:5046` | `check(ViewFamily->Scene == ViewFamilies[0]->Scene)` | 与接口注释“same FScene”约束一致。 |
| E07 | GT 渲染前先做 world end-of-frame update、canvas flush 与 frame number 写入。 | `Source/Runtime/Renderer/Private/SceneRendering.cpp:5060` | `World->SendAllEndOfFrameUpdates` | 同函数内还包含 `Canvas->Flush_GameThread`(`:5094`)、`Scene->IncrementFrameNumber`(`:5101`) 与 `ViewFamily->FrameNumber` 写入(`:5105`, `:5113`)。 |
| E08 | deferred scene capture 会在主 scene renderer 创建前先更新。 | `Source/Runtime/Renderer/Private/SceneRendering.cpp:5173` | `SceneCaptureUpdateDeferredCapturesInternal` | `SceneCaptureInternal.h:12` 注释明确其由 `BeginRenderingViewFamilies` 调用。 |
| E09 | 主链路通过 builder 创建 linked renderers，并附加 debug/reflection/cross-GPU 预处理。 | `Source/Runtime/Renderer/Private/SceneRendering.cpp:5176` | `CreateLinkedSceneRenderers` | 同区段调用 `SetupDebugViewModes`(`:5177`)、`UpdatePlanarReflectionContents`(`:5190`)、`PreallocateCrossGPUFences`(`:5195`)。 |
| E10 | renderer 实例类型由 shading path 决定，并触发 view extension 前后钩子。 | `Source/Runtime/Renderer/Private/SceneRenderBuilder.cpp:496` | `FSceneRenderProcessor::CreateSceneRenderers` | `BeginRenderViewFamily`(`:508`) -> `new FDeferredShadingSceneRenderer`(`:513`) / `new FMobileSceneRenderer`(`:518`) -> `PostCreateSceneRenderer`(`:523`)。 |
| E11 | 同一批 renderer 被串为链表并共享缓存的 FXSystem 指针。 | `Source/Runtime/Renderer/Private/SceneRenderBuilder.cpp:538` | `Renderer->Link.Head` | 同区段设置 `Renderer->FXSystem`(`:539`) 与 `Link.Next`(`:544`)。 |
| E12 | `AddRenderer` 会校验 show-flag 兼容性并维护 active renderer/view 集合。 | `Source/Runtime/Renderer/Private/SceneRenderBuilder.cpp:568` | `checkf(IsCompatible(...))` | `ActiveRenderers` 与 `ActiveViewFamilies` 填充见 `:597-598`。 |
| E13 | `Execute` 在首个 active renderer 构建 `FSceneRenderUpdateInputs`，调用 render 回调并执行 `GraphBuilder`。 | `Source/Runtime/Renderer/Private/SceneRenderBuilder.cpp:856` | `SceneUpdateInputs.Emplace` | 回调调用 `RenderNode.Function`(`:891`)、消费标记 `bSceneUpdateConsumed`(`:896`)、`GraphBuilder.Execute`(`:915`)。 |
| E14 | RT 分发桥根据 show flag 在 `RenderHitProxies` 与 `Render` 间切换。 | `Source/Runtime/Renderer/Private/SceneRendering.cpp:4895` | `RenderViewFamily_RenderThread` | `Renderer->Render` 在 `:4909`，随后 `FlushCrossGPUFences` 在 `:4912`。 |
| E15 | Deferred 渲染器在 `Render` 中显式调用 `OnRenderBegin`/`OnRenderFinish`。 | `Source/Runtime/Renderer/Private/DeferredShadingRenderer.cpp:1736` | `FDeferredShadingSceneRenderer::Render` | `OnRenderBegin`(`:1790`)，`OnRenderFinish`(`:4000`)。 |
| E16 | Mobile 渲染器也遵循相同 begin/finish 生命周期壳层。 | `Source/Runtime/Renderer/Private/MobileShadingRenderer.cpp:1027` | `FMobileSceneRenderer::Render` | `OnRenderBegin`(`:1035`)，`OnRenderFinish`(`:1630`)。 |
| E17 | `OnRenderBegin` 负责 scene update 与可见性任务发起，是正式 pass 前的关键准备点。 | `Source/Runtime/Renderer/Private/SceneRendering.cpp:3913` | `FSceneRenderer::OnRenderBegin` | `LaunchVisibilityTasks` 在 `:4058`，`Scene->Update` 在 `:4073`。 |
| E18 | Scene-level cleanup 会执行扩展 EndFrame、RT scene end-frame 与 prev frame 状态回写。 | `Source/Runtime/Renderer/Private/SceneRendering.cpp:4915` | `CleanupViewFamilies_RenderThread` | 包含 `Extension->EndFrame`(`:4952`)、`RayTracingScene.EndFrame`(`:4957`)、`PrevFrameViewInfo` 回写(`:4980`)。 |
| E19 | Processor cleanup 在删除前等待异步 uniform 任务并回收动态缓冲。 | `Source/Runtime/Renderer/Private/SceneRenderBuilder.cpp:719` | `FSceneRenderProcessor::Cleanup` | `FUniformExpressionCacheAsyncUpdateScope::WaitForTask`(`:724`)、`GlobalDynamicBuffer::GarbageCollect`(`:754`)。 |
| E20 | 帧末 `PostRenderAllViewports` 推进全局帧号并更新 RT 侧状态。 | `Source/Runtime/Renderer/Private/SceneRendering.cpp:5228` | `FRendererModule::PostRenderAllViewports` | `++GFrameNumber`(`:5232`)，RT 更新包括 `GRayTracingGeometryManager->Tick`(`:5246`)。 |
| E21 | 跳过 scene renderer 时仍执行 per-frame 清理，避免资源堆积。 | `Source/Runtime/Renderer/Private/SceneRendering.cpp:5251` | `FRendererModule::PerFrameCleanupIfSkipRenderer` | 在 `:5259-5260` 做 RHI flush 与 pipeline cache flush；调用点见 `GameViewportClient.cpp:1975`。 |

## Risks / Unknowns
- Risk: `FDeferredShadingSceneRenderer::Render` 与 `FMobileSceneRenderer::Render` 内部 pass 数量极多，且强依赖 `EngineShowFlags`、平台宏（如 `RHI_RAYTRACING`）；本报告只追踪调度骨架，不逐个展开 pass 实现。
- Risk: 清理模式受 `GetSceneRenderCleanUpMode()` 动态影响（async/immediate），在不同平台与配置下行为时序不同。
- Unknown: 非主视口入口（如 editor viewport、thumbnail、scene capture 独立路径）与主链路共享程度在本次未全量比对。
- Assumption: “一帧渲染管线模块”按主游戏视口路径定义，即 `UGameViewportClient::Draw -> BeginRenderingViewFamily -> PostRenderAllViewports`。
- Assumption: 分析基于当前 `UE_5.7` 源码快照与默认渲染线程模型；若项目定制改动了 Renderer 模块，结论需按同一证据方法复核。
