# Unreal Niagara 模块分析（Leaf-to-Root，UE 5.7）

## Module Summary
- Scope: `Plugins/FX/Niagara/Source/Niagara`（运行时 Niagara 主模块）为主，补充直接调用方 `Source/Runtime/Engine/Private/LevelTick.cpp` 与渲染协作点 `Source/Runtime/Renderer/Private/DeferredShadingRenderer.cpp` / `MobileShadingRenderer.cpp`。
- Goal: 按“叶子节点向上”重建 Niagara 一帧仿真与渲染驱动链路，先固化依赖流，再落到关键类型成员与交互时序。
- Entry points:
  - 模块生命周期：`INiagaraModule::StartupModule()` / `ShutdownModule()`。
  - 世界驱动：`FWorldDelegates` 回调到 `FNiagaraWorldManager::Tick*`。
  - FX 驱动：`UWorld::Tick -> FXSystem->Tick` 进入 `FNiagaraGpuComputeDispatch::Tick`。
  - 组件单独路径：`UNiagaraComponent::TickComponent`（solo 模式）。
- Key collaborators: `FNiagaraWorldManager`, `FNiagaraSystemSimulation`, `FNiagaraGpuComputeDispatch`, `UNiagaraComponent`, `FFXSystemInterface`, `FRDGBuilder`。

## Mermaid - Dependency Flowchart
```mermaid
flowchart LR
    L1[Tick_Concurrent]
    L2[Spawn_GameThread]
    L3[ExecuteTicks]

    M1[Tick_GameThread_Internal]
    M2[ExecuteSimulations]
    M3[FNiagaraWorldManager Tick]
    M4[PostRenderOpaque]
    M5[FNiagaraGpuComputeDispatch Tick]

    R1[FNiagaraWorldManager OnStartup]
    R2[INiagaraModule StartupModule]
    R3[UWorld Tick FXSystem]

    D1[(SystemSimulations map)]
    D2[(DispatchListPerStage)]

    L1 --> M1
    L2 --> M2
    L3 --> M4

    M1 --> M2
    M2 --> M3
    M3 --> R1
    R1 --> R2

    M4 --> M5
    M5 --> R3
    R3 --> R2

    M2 --> D1
    M4 --> D2
```

## Decomposition (Submodules/Responsibilities)
| Submodule | Responsibility | Inputs | Outputs | Dependencies |
|---|---|---|---|---|
| Module Facade (`INiagaraModule`) | 启停 Niagara 运行时、注册世界委托与 GPU FX 系统、协调全局 DataChannel 刷新 | Engine delegates, module load/unload events | World manager lifecycle, FX system registration, frame callbacks | `FWorldDelegates`, `FFXSystemInterface`, `FNiagaraWorldManager` |
| World Orchestrator (`FNiagaraWorldManager`) | 每世界维护 Niagara 仿真集合并拆分 pre/sim/post tick 阶段 | World tick callbacks, tick group, delta time | 对每个 system simulation 的调度与收口等待 | `SystemSimulations`, `FNiagaraSystemSimulation`, `FNiagaraDataChannelManager` |
| System Simulation Core (`FNiagaraSystemSimulation`) | 对同一 `UNiagaraSystem` 的实例集合执行 GT/CNC 两阶段更新与生成 | Tick delta, pending/running instances, completion events | 主数据集更新、实例 finalize、异步事件同步 | `FNiagaraSystemInstance`, task graph events, `FNiagaraWorldManager` |
| GPU Dispatch Backend (`FNiagaraGpuComputeDispatch`) | 分阶段（PreInitViews/PostInitViews/PostOpaque）批处理 GPU ticks 与 RDG dispatch | FXSystem tick, scene/view data, proxy pending ticks | GPU dispatch groups 执行、readback、跨帧 flush 控制 | `FRDGBuilder`, `ProxiesPerStage`, `DispatchListPerStage` |
| Component Solo Path (`UNiagaraComponent`) | 在 solo 模式直接驱动单组件实例 tick/seek/simcache | Component tick, age mode, desired age | 手动 tick、multi-tick、simcache tick | `SystemInstanceController`, `FNiagaraWorldManager` |
| Renderer Hand-off | 在渲染器 pre/post 阶段调用 FXSystem，使 Niagara GPU 阶段与场景渲染同步 | `FXSystem->PreRender`, scene views | Niagara GPU pre/post 阶段执行机会 | Renderer (`DeferredShadingRenderer`, `MobileShadingRenderer`) |

## Key Types and Members
| Type | Role | Important Members | Key Methods | Notes |
|---|---|---|---|---|
| `INiagaraModule` | 模块根编排器 | `EngineGlobalSpawnCountScale`, `EngineGlobalSystemCountScale`, `bDataChannelRefreshRequested` | `StartupModule`, `OnWorldTickStart`, `RefreshDataChannels`, `ShutdownModule` | 在 `StartupModule` 同时注册世界委托与 `FNiagaraGpuComputeDispatch` 自定义 FXSystem。 |
| `FNiagaraWorldManager` | 世界级仿真调度器 | `WorldManagers`, `TickFunctions`, `SystemSimulations`, `SimulationsWithPostActorWork`, `SimulationsWithEndOfFrameWait`, `DataChannelManager` | `OnStartup`, `Tick`, `ExecuteSimulations`, `PostActorTick`, `PreSendAllEndOfFrameUpdates` | 核心状态均按 world 维度隔离，承担异步任务收口。 |
| `FNiagaraSystemSimulation` | 系统实例批处理执行器 | `DispatchInterface`, `ConcurrentTickGraphEvent`, `AllWorkCompleteGraphEvent` | `Tick_GameThread`, `Tick_GameThread_Internal`, `Tick_Concurrent`, `Spawn_GameThread`, `WaitForInstancesTickComplete` | 采用 GT 前半 + 并发后半的两阶段模型，支持 tick group 迁移与异步 finalize。 |
| `FNiagaraGpuComputeDispatch` | Niagara GPU 调度后端 | `ProxiesPerStage`, `DispatchListPerStage`, `SimulationsToSort`, `FramesBeforeTickFlush` | `Tick`, `ProcessPendingTicksFlush`, `PreInitViews`, `PostInitViews`, `PostRenderOpaque`, `ExecuteTicks` | 分 stage 批处理 GPU tick，避免 per-instance 渲染线程开销。 |
| `UNiagaraComponent` | 组件级控制入口 | `SystemInstanceController`, `SimCache`, `AgeUpdateMode` | `TickComponent`, `ActivateInternal`, `AdvanceSimulation` | 仅在 `IsSolo()==true` 时由组件 tick 主动推进；batched 由 world manager 托管。 |

## Mermaid - Class Diagram
```mermaid
classDiagram
    class INiagaraModule {
        +StartupModule()
        +OnWorldTickStart(World, TickType, DeltaSeconds)
        +RefreshDataChannels()
        +ShutdownRenderingResources()
        +ShutdownModule()
        -bDataChannelRefreshRequested
    }

    class FNiagaraWorldManager {
        +OnStartup()
        +Tick(TickPass, TickGroup, DeltaSeconds, Event)
        +ExecuteSimulations(TickPass, TickGroup, DeltaSeconds, Event)
        +PostActorTick(DeltaSeconds)
        +PreSendAllEndOfFrameUpdates()
        -WorldManagers
        -SystemSimulations
        -SimulationsWithPostActorWork
        -DataChannelManager
    }

    class FNiagaraSystemSimulation {
        +Tick_GameThread(DeltaSeconds, Event)
        +Tick_GameThread_Internal(DeltaSeconds, Event)
        +Tick_Concurrent(Context)
        +Spawn_GameThread(DeltaSeconds, bPostActorTick)
        +WaitForInstancesTickComplete(bEnsureComplete)
        -DispatchInterface
        -ConcurrentTickGraphEvent
        -AllWorkCompleteGraphEvent
    }

    class FNiagaraGpuComputeDispatch {
        +Tick(World, DeltaTime)
        +PreInitViews(GraphBuilder, bAllowGPUParticleUpdate, ViewFamilies, CurrentFamily)
        +PostInitViews(GraphBuilder, Views, bAllowGPUParticleUpdate)
        +PostRenderOpaque(GraphBuilder, Views, SceneUniformBuffer, bAllowGPUParticleUpdate)
        +ExecuteTicks(GraphBuilder, Views, TickStage)
        -ProxiesPerStage
        -DispatchListPerStage
    }

    class UNiagaraComponent {
        +TickComponent(DeltaSeconds, TickType, ThisTickFunction)
        +ActivateInternal(bReset, bIsScalabilityCull)
        +AdvanceSimulation(TickCount, TickDeltaSeconds)
        -SystemInstanceController
    }

    INiagaraModule --> FNiagaraWorldManager : startup and shutdown
    FNiagaraWorldManager --> FNiagaraSystemSimulation : schedules
    FNiagaraSystemSimulation --> FNiagaraGpuComputeDispatch : uses dispatch interface
    INiagaraModule --> FNiagaraGpuComputeDispatch : registers custom FXSystem
    UNiagaraComponent --> FNiagaraSystemSimulation : solo tick path
```

## Internal Flow
1. Startup / initialization:
   - Fact: `INiagaraModule::StartupModule` 初始化类型系统后调用 `FNiagaraWorldManager::OnStartup`，并注册 Niagara 自定义 `FFXSystemInterface`，构造体为 `FNiagaraGpuComputeDispatch`。
   - Fact: `FNiagaraWorldManager::OnStartup` 挂接 `OnWorldTickStart/End`、`OnWorldPreActorTick`、`OnWorldPostActorTick`、GC 前后等委托，建立 world 生命周期入口。
   - Inference: Niagara 采用“模块启动时完成委托与后端注入”的集中初始化策略，避免运行期动态探测成本。
2. Runtime / steady-state:
   - Fact: 每帧世界 tick 中，Engine 先执行 `FXSystem->Tick`，Niagara GPU 后端在 `FNiagaraGpuComputeDispatch::Tick` 将 flush/pump 命令排入 RT。
   - Fact: 世界委托路径下，`FNiagaraWorldManager::Tick` 分三段执行：`ExecutePreTickWork` -> `ExecuteSimulations` -> `ExecutePostTickWork`。
   - Fact: `ExecuteSimulations` 遍历当前 tick group 的 `SystemSimulations`，逐个调用 `FNiagaraSystemSimulation::Tick_GameThread`。
   - Fact: `Tick_GameThread` 落到 `Tick_GameThread_Internal` 后，会根据条件选择异步/同步并最终进入 `Tick_Concurrent` 处理实例并 finalize。
   - Fact: 后 actor 阶段 `PostActorTick` 与 EOF 前 `PreSendAllEndOfFrameUpdates` 会调用 `WaitForInstancesTickComplete` / `Spawn_GameThread`，用于补齐跨 tick-group 异步尾部。
   - Fact: GPU 路径中 `PreInitViews`、`PostInitViews`、`PostRenderOpaque` 三阶段都可驱动 `ExecuteTicks`，并在 post 阶段收口 readback 与 dispatch 释放。
3. Shutdown / teardown:
   - Fact: `ShutdownModule` 先 `FNiagaraWorldManager::OnShutdown` 移除 world/GC 委托，再 `ShutdownRenderingResources` 注销 `FNiagaraGpuComputeDispatch::Name`。
   - Fact: `FNiagaraGpuComputeDispatch::OnMarkPendingKill` 会回调 world manager 清理 compute dispatch 引用，防止 RT 删除期间悬挂引用。
4. Error / fallback paths:
   - Fact: `FNiagaraWorldManager::Get` 对未初始化 world 返回 `nullptr` 并记录 warning，调用方必须容错。
   - Fact: `FNiagaraGpuComputeDispatch::ProcessPendingTicksFlush` 在 tick 堆积时按模式执行“处理/丢弃/不处理”，避免长期失焦场景下恢复时卡顿。
   - Assumption: 本次聚焦 runtime Niagara（不展开 editor-only 编译路径与 baseline 工具链实现细节）。

## Mermaid - Sequence Diagram
```mermaid
sequenceDiagram
    participant ENG
    participant MOD
    participant WMAN
    participant WSIM
    participant SSIM
    participant GDISP
    participant RDG

    Note over ENG,RDG: ENG Engine MOD NiagaraModule WMAN WorldManager WSIM WorldSimulationDispatch SSIM SystemSimulation GDISP GpuDispatch

    ENG->>MOD: StartupModule
    MOD->>WMAN: OnStartup register world delegates
    MOD->>MOD: RegisterCustomFXSystem FNiagaraGpuComputeDispatch

    loop Each frame
        ENG->>WMAN: TickWorldStart and TickWorld
        WMAN->>WSIM: Tick
        WSIM->>WSIM: ExecuteSimulations
        WSIM->>SSIM: Tick_GameThread
        SSIM->>SSIM: Tick_GameThread_Internal
        SSIM->>SSIM: Tick_Concurrent
        WMAN->>SSIM: Spawn_GameThread when post actor work exists
    end

    ENG->>GDISP: UWorld Tick calls FXSystem Tick
    GDISP->>RDG: PreInitViews
    RDG->>GDISP: ExecuteTicks stage PreInitViews
    GDISP->>RDG: PostInitViews
    RDG->>GDISP: ExecuteTicks stage PostInitViews
    GDISP->>RDG: PostRenderOpaque
    RDG->>GDISP: ExecuteTicks stage PostOpaqueRender

    ENG->>MOD: ShutdownModule
    MOD->>WMAN: OnShutdown remove delegates
    MOD->>MOD: UnregisterCustomFXSystem
```

## Evidence Table
| ID | Trace Level | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|
| N01 | root | Niagara runtime 模块由 `INiagaraModule` 实现并注册。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraModule.cpp:54` | `IMPLEMENT_MODULE(INiagaraModule, Niagara)` | 模块根入口。 |
| N02 | root | `StartupModule` 是运行时初始化主入口，并调用 world manager 启动。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraModule.cpp:315` | `INiagaraModule::StartupModule` | `FNiagaraWorldManager::OnStartup()` 在 `:346` 被调用。 |
| N03 | root | 模块在启动时注册自定义 FXSystem，实例类型是 `FNiagaraGpuComputeDispatch`。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraModule.cpp:501` | `FFXSystemInterface::RegisterCustomFXSystem` | 注册名使用 `FNiagaraGpuComputeDispatch::Name`（`:502`），构造 lambda 在 `:505`。 |
| N04 | root | 模块绑定 world/begin-frame/GC 等委托作为长期驱动钩子。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraModule.cpp:523` | `FWorldDelegates::OnWorldTickStart.AddRaw` | 同区段含 `OnBeginFrame` 与 `PostGarbageCollect`（`:527-528`）。 |
| N05 | mid | 世界 tick 起点回调会触发 DataChannel 刷新链。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraModule.cpp:585` | `INiagaraModule::OnWorldTickStart` | `RefreshDataChannels()` 在 `:591` 调用，刷新实现入口在 `:601`。 |
| N06 | root | `FNiagaraWorldManager::OnStartup` 注册 world tick 与 pre/post actor 回调。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraWorldManager.cpp:499` | `FNiagaraWorldManager::OnStartup` | `OnWorldPostActorTick` 绑定 `TickWorld` 在 `:509`。 |
| N07 | mid | world 回调 `TickWorld` 将控制流转发到 `PostActorTick`。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraWorldManager.cpp:1228` | `FNiagaraWorldManager::TickWorld` | `WorldMan->PostActorTick(DeltaSeconds)` 在 `:1232`。 |
| N08 | mid | `FNiagaraWorldManager::Tick` 统一执行 pre/sim/post 三段。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraWorldManager.cpp:1571` | `FNiagaraWorldManager::Tick` | `ExecuteSimulations` 在 `:1603` 附近，`ExecutePostTickWork` 在 `:1617`。 |
| N09 | mid | `ExecuteSimulations` 逐 simulation 调用 `Sim->Tick_GameThread`。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraWorldManager.cpp:1738` | `FNiagaraWorldManager::ExecuteSimulations` | 核心调用位于 `:1754`。 |
| N10 | leaf | `FNiagaraSystemSimulation::Tick_GameThread` 负责固定/非固定步长分发。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraSystemSimulation.cpp:1099` | `Tick_GameThread` | 调到 `Tick_GameThread_Internal`（`:1125`, `:1139`）。 |
| N11 | leaf | `Tick_GameThread_Internal` 在进入本轮前执行 `WaitForInstancesTickComplete`。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraSystemSimulation.cpp:1187` | `Tick_GameThread_Internal` | 等待调用在 `:1208`。 |
| N12 | leaf | 系统并发执行核心在 `Tick_Concurrent`。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraSystemSimulation.cpp:1848` | `Tick_Concurrent` | 该函数执行 instance 参数更新、spawn/update 与 finalize 批次。 |
| N13 | leaf | spawn 叶子逻辑在 `Spawn_GameThread`，且被 post actor 路径触发。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraSystemSimulation.cpp:1449` | `Spawn_GameThread` | `PostActorTick` 触发调用见 `NiagaraWorldManager.cpp:1410`。 |
| N14 | leaf | EOF 前等待叶子：`PreSendAllEndOfFrameUpdates` 会 wait in-flight sim。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraWorldManager.cpp:1499` | `PreSendAllEndOfFrameUpdates` | 对每个 simulation 调 `WaitForInstancesTickComplete`（`:1507`, `:1518`）。 |
| N15 | mid | Engine 世界 tick 会调用 `FXSystem->Tick`，这是 Niagara GPU 后端入口。 | `Source/Runtime/Engine/Private/LevelTick.cpp:1922` | `FXSystem->Tick(this, DeltaSeconds)` | Niagara 通过自定义 FXSystem 接入该统一入口。 |
| N16 | mid | `FNiagaraGpuComputeDispatch::Tick` 在 GT 排队 RT flush/pump。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraGpuComputeDispatch.cpp:343` | `FNiagaraGpuComputeDispatch::Tick` | `ENQUEUE_RENDER_COMMAND(NiagaraPumpBatcher)` 中调用 `ProcessPendingTicksFlush`。 |
| N17 | leaf | GPU 阶段叶子 `ExecuteTicks` 在三阶段回调中被调用。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraGpuComputeDispatch.cpp:1095` | `ExecuteTicks` | 在 `PreInitViews`(`:2048`)、`PostInitViews`(`:2096`)、`PostRenderOpaque`(`:2168`)执行。 |
| N18 | root | 关闭阶段先 world manager shutdown，再注销 Niagara 自定义 FXSystem。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraModule.cpp:648` | `INiagaraModule::ShutdownModule` | `FNiagaraWorldManager::OnShutdown` 在 `:654`，unregister 在 `:645`。 |
| N19 | leaf | Dispatch 后端关键状态按 tick stage 分桶。 | `Plugins/FX/Niagara/Source/Niagara/Private/NiagaraGpuComputeDispatch.h:255` | `ProxiesPerStage` | `DispatchListPerStage` 位于 `:259`，体现 stage-based 批处理。 |
| N20 | mid | World manager 维护 tick-group/tick-pass 双维 simulation 索引。 | `Plugins/FX/Niagara/Source/Niagara/Public/NiagaraWorldManager.h:420` | `SystemSimulations[...]` | `SimulationsWithPostActorWork` 在 `:422`，EOF wait 队列在 `:424`。 |

## Risks / Unknowns
- Risk: Niagara 运行时存在多条路径（batched world manager / solo component / sim cache / GPU flush mode），单一时序图无法覆盖所有分支组合。
- Risk: GPU 路径行为受 `bAllowGPUParticleUpdate`、`AllowGPUParticles`、tick flush cvars 与平台能力强影响，时序可能在项目配置中显著变化。
- Unknown: `NiagaraEditor`、异步编译、Perf Baseline 等 editor-only 分支未在本报告深挖。
- Unknown: `FNiagaraGpuComputeDispatch::ProcessPendingTicksFlush` 的模式切换（0/1/2）在实际项目中的策略值未静态确认。
- Assumption: 本分析以 runtime Niagara 主模块（`Source/Niagara`）为边界，NiagaraShader/NiagaraVertexFactories 仅按协作者处理。
