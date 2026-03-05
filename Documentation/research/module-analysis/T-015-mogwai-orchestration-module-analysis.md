# T-015 Mogwai Orchestration Module Analysis

## Module Summary
- Scope: `Source/Mogwai`，重点覆盖 `main/runMain` 启动、`Renderer::onFrameRender()` 帧循环、`loadScript/loadScene` 配置注入链。
- Goal: 解释 Mogwai 如何把 CLI、脚本、场景与 RenderGraph 执行统一到同一 `Renderer` 编排器。
- Dominant chain entry: `main -> runMain -> Renderer::run -> onLoad/onFrameRender`，并由 `R3` 动态配置链增量修改运行图。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    R1[R1 startup root main and runMain]
    R2[R2 frame root Renderer onFrameRender]
    R3[R3 mutation root loadScript and loadScene]

    R1 --> A1[runMain parse args and build config options]
    A1 --> A2[construct Renderer]
    A2 --> A3[renderer run enters SampleApp loop]
    A3 --> A4[Renderer onLoad]
    A4 --> A5[load plugins and register script bindings]
    A4 --> A6[optional loadScript or loadScene from CLI]

    R2 --> B1[onFrameRender pull deferred script]
    B1 --> B2[applyEditorChanges and compile active graph]
    B2 --> B3[beginFrame extensions]
    B3 --> B4[scene update and accumulate sceneUpdates]
    B4 --> B5[executeActiveGraph]
    B5 --> B6[pGraph execute and blit main output]
    B6 --> B7[endFrame extensions]

    R3 --> C1[loadScriptDeferred set mScriptPath]
    C1 --> B1
    R3 --> C2[loadScript runScriptFromFile]
    C2 --> C3[python calls m addGraph or m loadScene]
    C3 --> C4[addGraph initGraph setScene]
    C3 --> C5[loadScene via SceneBuilder then setScene]
    C4 --> B2
    C5 --> B4
```

- `R1` 负责一次性启动装配，`R2` 负责持续帧调度，`R3` 负责运行期改图/换场景。
- `R3 -> B1/B2/B4` 表明配置链不是独立流程，而是注入到下一帧执行周期。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    REN[Renderer goal unify app lifecycle and render orchestration solve multi-source control]
    APP[SampleApp loop goal drive callbacks solve frame scheduling]
    RG[RenderGraph goal compile execute outputs solve pass orchestration]
    SCN[Scene and SceneBuilder goal import update scene solve asset integration]
    SCR[Scripting and ScriptBindings goal expose runtime controls solve live reconfiguration]
    EXT[Extension set goal per-frame tools and UI solve observability capture]
    DATA[AppData goal remember recent files solve operator continuity]

    REN -->|ownership| APP
    APP -->|call| REN
    REN -->|call| RG
    REN -->|call| SCN
    REN -->|call| SCR
    REN -->|call| EXT
    REN -->|data| DATA

    SCR -->|event| REN
    SCR -->|call| RG
    SCR -->|call| SCN
    SCN -->|data| RG
    EXT -->|event| RG
    EXT -->|event| REN
```

- `SCR -> REN` 是脚本驱动入口，允许在运行时调用 `m.addGraph()`/`m.loadScene()` 修改主流程。
- `EXT` 只通过回调事件接入，不直接接管主循环，保证 `Renderer` 为唯一编排中心。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem Mogwai must support interactive rendergraph iteration while keeping frame loop stable]
    K0[Constraint one startup CLI and runtime script must share one orchestration core]
    K1[Constraint two graph scene and extension updates must not miss frame sync]
    P0 --> K0
    P0 --> K1

    K0 --> S1[R1 solution centralize bootstrap in runMain and onLoad]
    K0 --> S3[R3 solution expose renderer APIs to python and defer script load]
    K1 --> S2[R2 solution fixed frame pipeline compile update execute blit]
    K1 --> S4[solution accumulate sceneUpdates then deliver to active graph]

    S1 --> O1[Output deterministic startup and plugin binding lifecycle]
    S2 --> O2[Output predictable per-frame execution path]
    S3 --> O3[Output hot graph and scene mutation without restart]
    S4 --> O4[Output no lost scene update signals across graph switches]

    O1 --> Z[Result one orchestrator controls startup runtime and mutation]
    O2 --> Z
    O3 --> Z
    O4 --> Z
```

- `S1/S2/S3` 对应 `R1/R2/R3` 三个根，保证“启动-执行-变更”三条链都闭环到统一 `Renderer`。
- `S4` 是稳定性关键：通过 `sceneUpdates` 累加避免图切换时丢失更新事件。

## Key Types and Members (Main-focused)
| RootId | Type / Symbol | Role | Main Members / Methods | Diagram Ref |
|---|---|---|---|---|
| R1 | `main`, `runMain` | 启动入口与 CLI 装配 | `runMain()`, `Renderer renderer(config, options)`, `renderer.run()` | CallFlow:R1->A3 |
| R1 | `Mogwai::Renderer` | 生命周期编排核心 | `onLoad()`, `mOptions`, `mpExtensions`, `mAppData` | CallFlow:A4->A6 |
| R2 | `Renderer::onFrameRender` | 每帧主调度 | `applyEditorChanges()`, `beginFrame()`, `executeActiveGraph()`, `endFrame()` | CallFlow:R2->B7 |
| R2 | `Renderer::GraphData` | 图运行状态容器 | `pGraph`, `mainOutput`, `sceneUpdates`, `originalOutputs` | Interaction:REN->RG |
| R2 | `Renderer::executeActiveGraph` | 激活图执行器 | `onSceneUpdates()`, `getPassesDictionary()`, `execute()` | CallFlow:B5->B6 |
| R3 | `Renderer::loadScriptDeferred/loadScript` | 配置脚本注入链 | `mScriptPath`, `Scripting::runScriptFromFile()` | CallFlow:R3->C3 |
| R3 | `Renderer::loadScene` | 场景切换链 | `SceneBuilder(...).getScene()`, `setScene()`, ImporterError retry | CallFlow:C3->C5 |
| R3 | `Renderer::registerScriptBindings` | Python API 暴露面 | `renderer.def(kAddGraph...)`, `renderer.def(kLoadScene...)`, `setObject("m", this)` | Interaction:SCR->REN |

## Mermaid - Sequence Diagram (Optional)
```mermaid
sequenceDiagram
    participant MAIN
    participant RENDERER
    participant SCRIPT
    participant GRAPH
    participant SCENE

    MAIN->>RENDERER: runMain then renderer.run
    RENDERER->>RENDERER: onLoad register bindings
    RENDERER->>SCRIPT: optional loadScriptFromCLI
    loop each frame
        RENDERER->>RENDERER: onFrameRender
        RENDERER->>GRAPH: compile and executeActiveGraph
        RENDERER->>SCENE: update and gather sceneUpdates
        SCRIPT-->>RENDERER: optional addGraph or loadScene request
        RENDERER->>GRAPH: blit main output
    end
```

## Evidence Table
| ID | RootId | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|---|
| E01 | R1 | root | CallFlow:R1->A1 | 应用根入口是 `main -> runMain`。 | `Source/Mogwai/Mogwai.cpp:971`; `Source/Mogwai/Mogwai.cpp:829` | `main`, `runMain` | 启动参数解析和配置发生在 `runMain`。 |
| E02 | R1 | mid | CallFlow:A2->A4 | `runMain` 构造 `Renderer` 并调用 `renderer.run()`，随后进入 `onLoad`。 | `Source/Mogwai/Mogwai.cpp:967`; `Source/Mogwai/Mogwai.cpp:968`; `Source/Mogwai/Mogwai.cpp:101` | `Renderer`, `Renderer::onLoad` | 启动阶段进入 SampleApp 生命周期回调。 |
| E03 | R1 | mid | Interaction:REN->SCR | `onLoad` 先加载插件再注册脚本绑定。 | `Source/Mogwai/Mogwai.cpp:104`; `Source/Mogwai/Mogwai.cpp:114` | `PluginManager::loadAllPlugins`, `ScriptBindings::registerBinding` | 先装载扩展能力，再暴露脚本接口。 |
| E04 | R1 | leaf | ProblemFlow:S1->O1 | CLI 启动可直接触发初始脚本/场景加载。 | `Source/Mogwai/Mogwai.cpp:121`; `Source/Mogwai/Mogwai.cpp:125`; `Source/Mogwai/Mogwai.cpp:134` | `loadScriptDeferred`, `loadScript`, `loadScene` | 启动后即可进入可执行图状态。 |
| E05 | R2 | root | CallFlow:R2->B2 | 帧根入口是 `Renderer::onFrameRender`，包含 editor/script 增量处理与图编译。 | `Source/Mogwai/Mogwai.cpp:670`; `Source/Mogwai/Mogwai.cpp:679`; `Source/Mogwai/Mogwai.cpp:684` | `Renderer::onFrameRender` | 每帧都会尝试消化外部改动并编译激活图。 |
| E06 | R2 | mid | CallFlow:B3->B7 | 帧流程固定包含 `beginFrame` 和 `endFrame` 扩展回调。 | `Source/Mogwai/Mogwai.cpp:660`; `Source/Mogwai/Mogwai.cpp:662`; `Source/Mogwai/Mogwai.cpp:665`; `Source/Mogwai/Mogwai.cpp:667`; `Source/Mogwai/Mogwai.cpp:751` | `beginFrame`, `endFrame` | 扩展以事件方式挂接，不破坏主顺序。 |
| E07 | R2 | mid | CallFlow:B4->B5 | 场景更新后将 flags 累加到所有图，再由激活图消费。 | `Source/Mogwai/Mogwai.cpp:703`; `Source/Mogwai/Mogwai.cpp:709`; `Source/Mogwai/Mogwai.cpp:649`; `Source/Mogwai/Mogwai.cpp:651` | `mpScene->update`, `pGraph->onSceneUpdates` | 避免图切换时丢失更新。 |
| E08 | R2 | leaf | ProblemFlow:S2->O2 | `executeActiveGraph` 统一清理刷新标记并执行 graph。 | `Source/Mogwai/Mogwai.cpp:641`; `Source/Mogwai/Mogwai.cpp:656`; `Source/Mogwai/Mogwai.cpp:657`; `Source/Mogwai/Mogwai.cpp:720` | `executeActiveGraph`, `pGraph->execute`, `blit` | 主输出最终回写到目标 FBO。 |
| E09 | R3 | root | CallFlow:R3->C1 | 运行时变更入口先写入 `mScriptPath`，在下一帧触发。 | `Source/Mogwai/Mogwai.cpp:451`; `Source/Mogwai/Mogwai.cpp:453`; `Source/Mogwai/Mogwai.cpp:672`; `Source/Mogwai/Mogwai.cpp:676` | `loadScriptDeferred`, `mScriptPath` | 变更注入与帧循环解耦。 |
| E10 | R3 | mid | CallFlow:C2->C3 | 脚本加载核心是 `Scripting::runScriptFromFile(path)`。 | `Source/Mogwai/Mogwai.cpp:456`; `Source/Mogwai/Mogwai.cpp:470` | `Renderer::loadScript`, `Scripting::runScriptFromFile` | Python 配置脚本直接驱动图与场景操作。 |
| E11 | R3 | mid | Interaction:SCR->REN | `registerScriptBindings` 将 `script/loadScene/addGraph` API 绑定到 `Renderer`。 | `Source/Mogwai/MogwaiScripting.cpp:131`; `Source/Mogwai/MogwaiScripting.cpp:132`; `Source/Mogwai/MogwaiScripting.cpp:135`; `Source/Mogwai/MogwaiScripting.cpp:186` | `renderer.def(...)`, `setObject(kRendererVar, this)` | 脚本侧通过 `m` 直接调用编排接口。 |
| E12 | R3 | leaf | ProblemFlow:S3->O3 | `loadScene` 使用 `SceneBuilder` 构建并带重试错误处理。 | `Source/Mogwai/Mogwai.cpp:536`; `Source/Mogwai/Mogwai.cpp:546`; `Source/Mogwai/Mogwai.cpp:551`; `Source/Mogwai/Mogwai.cpp:556` | `Renderer::loadScene`, `SceneBuilder`, `ImporterError` | 运行期换场景失败可交互重试。 |
| E13 | R2 | mid | Interaction:REN->RG | 图初始化时将当前场景注入 graph，并维护输出/状态容器。 | `Source/Mogwai/Mogwai.cpp:416`; `Source/Mogwai/Mogwai.cpp:429`; `Source/Mogwai/Mogwai.h:149`; `Source/Mogwai/Mogwai.h:157` | `initGraph`, `GraphData` | 执行图与场景状态在 `GraphData` 中统一管理。 |

## Risks / Unknowns
- Risk: `loadScript()` 在 catch 中只恢复错误语义，不保证对 `AssetResolver::getDefaultResolver()` 的异常安全回滚（需进一步确认脚本异常后 resolver 状态）。
- Risk: `sceneUpdates` 对“所有 graph”累加是保守策略，图数量增大时可能引入额外更新成本。
- Unknown: `MogwaiSettings` 与其他扩展在复杂脚本热更场景的回调顺序依赖（`mpExtensions` 顺序）尚未做系统性验证。
