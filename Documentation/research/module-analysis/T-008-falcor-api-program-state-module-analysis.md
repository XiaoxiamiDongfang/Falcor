# T-008 Falcor Graphics API Program State Module Analysis

## Module Summary
- Scope: `Source/Falcor/Core/API`, `Source/Falcor/Core/Program`, `Source/Falcor/Core/State`; focus on Device bring-up, shader program versioning, and pipeline state materialization.
- Main roots: `R1=Device runtime root`, `R2=Program compilation root`, `R3=State object binding root`.
- Core problem: keep API abstraction, program recompilation, and draw/dispatch state binding consistent while reducing redundant pipeline creation.

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    R1A[R1 Device Device ctor] --> R1B[R1 setup gfx session and adapter]
    R1B --> R1C[R1 create command queue and transient heaps]
    R1C --> R1D[R1 create ProgramManager]
    R1D --> R1E[R1 create RenderContext]
    R1E --> R1F[R1 RenderContext submit bind heaps]
    R1F --> R1G[R1 Device ready]
    R1G --> R1H[R1 Device dtor submit true and release nested resources]

    R2A[R2 Program Program ctor] --> R2B[R2 register in ProgramManager reload list]
    R2B --> R2C[R2 getActiveVersion]
    R2C --> R2D{link required}
    R2D -->|yes| R2E[R2 Program link]
    R2E --> R2F[R2 ProgramManager createProgramVersion]
    R2F --> R2G[R2 ProgramVersion init and reflection]
    R2G --> R2H[R2 ProgramVersion getKernels]
    R2H --> R2I[R2 ProgramManager createProgramKernels]
    R2I --> R2J[R2 cache kernels by specialization key]

    R3A[R3 GraphicsState getGSO or ComputeState getCSO] --> R3B[R3 StateGraph walk by program and desc edges]
    R3B --> R3C{cached state object exists}
    R3C -->|no| R3D[R3 Device createGraphicsStateObject or createComputeStateObject]
    R3D --> R3E[R3 create native pipeline state]
    R3C -->|yes| R3F[R3 reuse existing state object]
    R3E --> R3G[R3 RenderContext drawCallCommon bind graphics pipeline]
    R3F --> R3G
    R3E --> R3H[R3 ComputeContext dispatch bind compute pipeline]
    R3F --> R3H
```

- `R1` 展示 API 层从设备构建到可提交命令的主链。
- `R2` 展示 Program 从描述对象到版本与 kernels 的编译链。
- `R3` 展示 State 如何通过图缓存决定复用或新建 pipeline state。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    R1[Root R1 Device runtime] -->|ownership| D1[Device goal own gfx backend solve unified API lifecycle]
    D1 -->|ownership| RC1[RenderContext goal submit command flow solve graphics queue execution]
    D1 -->|ownership| PM1[ProgramManager goal compile and reload orchestrator solve shader lifecycle]
    D1 -->|call| GFX1[GFX Device goal native API bridge solve d3d12 or vk abstraction]

    R2[Root R2 Program compile] -->|ownership| P2[Program goal hold desc defines solve versioned shader identity]
    P2 -->|call| PM2[ProgramManager goal create versions kernels solve compile and link workflow]
    PM2 -->|data| PV2[ProgramVersion goal hold reflection and kernels solve specialization cache]
    PV2 -->|data| PK2[ProgramKernels goal executable kernel package solve pipeline program binding]
    PV2 -->|data| V2[ProgramVars goal specialization args solve runtime variant selection]

    R3[Root R3 State binding] -->|ownership| GS3[GraphicsState goal aggregate draw state solve graphics pipeline keying]
    R3 -->|ownership| CS3[ComputeState goal aggregate dispatch state solve compute pipeline keying]
    GS3 -->|data| SG3[StateGraph goal edge walk reuse solve state object cache]
    CS3 -->|data| SG3
    GS3 -->|call| GSO3[GraphicsStateObject goal native graphics pipeline solve bindable draw state]
    CS3 -->|call| CSO3[ComputeStateObject goal native compute pipeline solve bindable dispatch state]
    GSO3 -->|sync| RC3[RenderContext goal bindPipelineWithRootObject solve draw encoder binding]
    CSO3 -->|sync| CC3[ComputeContext goal bindPipelineWithRootObject solve dispatch encoder binding]
```

- `ProgramVars` 在交互图中承担 specialization 参数源，直接影响 kernels 缓存键。
- `StateGraph` 是 `R3` 的复用核心，否则每次状态变化都可能触发新 pipeline 创建。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem need stable GPU abstraction plus incremental shader compilation plus low overhead state binding]

    P0 --> R1S1[R1 strategy centralize device startup in Device ctor]
    R1S1 --> R1S2[R1 decision instantiate ProgramManager and RenderContext inside Device]
    R1S2 --> R1S3[R1 decision submit once to bind descriptor heaps]
    R1S3 --> R1O[R1 outcome API layer reaches ready to submit state]

    P0 --> R2S1[R2 strategy decouple Program object from actual link time]
    R2S1 --> R2S2[R2 decision lazy link in getActiveVersion]
    R2S2 --> R2S3[R2 decision separate ProgramVersion and ProgramKernels caches]
    R2S3 --> R2O[R2 outcome recompilation and specialization stay incremental]

    P0 --> R3S1[R3 strategy build state object on demand using StateGraph]
    R3S1 --> R3S2[R3 decision walk and scan graph before creation]
    R3S2 --> R3S3[R3 decision bind state object directly in draw or dispatch hot path]
    R3S3 --> R3O[R3 outcome reduce duplicate pipeline creation and keep bind path deterministic]

    R1O --> OX[Result consistent API Program State pipeline from init to runtime binding]
    R2O --> OX
    R3O --> OX
```

- `R1` 解决“设备和命令上下文何时可用”的问题。
- `R2` 解决“编译时机和变体爆炸”的问题。
- `R3` 解决“运行时状态频繁变更导致 pipeline 重建”的问题。

## Key Types and Members (Main-focused)
| Type | RootId | Role | Important Members | Key Methods | Notes |
|---|---|---|---|---|---|
| `Device` | R1 | API runtime root | `mpProgramManager`, `mpRenderContext`, `mGfxDevice`, `mGfxCommandQueue` | `Device::Device()`, `~Device()`, `createGraphicsStateObject()`, `createComputeStateObject()` | 构建并托管 Program/Context/StateObject 工厂。 |
| `ProgramManager` | R1/R2 | 编译与重载编排 | `mGlobalDefineList`, `mLoadedPrograms` | `createProgramVersion()`, `createProgramKernels()`, `reloadAllPrograms()` | 统一管理编译会话与增量重载。 |
| `Program` | R2 | 程序版本入口 | `mDesc`, `mDefineList`, `mProgramVersions`, `mLinkRequired` | `getActiveVersion()`, `link()`, `reset()`, `addDefine()` | 惰性 link，失败时保持上次可用版本。 |
| `ProgramVersion` | R2 | 反射与 kernels 缓存容器 | `mpReflector`, `mpKernels` | `init()`, `getKernels()` | 按 specialization key 缓存 kernels。 |
| `GraphicsState` | R3 | 图形状态聚合与缓存入口 | `mpProgram`, `mDesc`, `mpGsoGraph` | `setProgram()`, `getGSO()` | 用 `StateGraph` 避免重复 GSO 创建。 |
| `ComputeState` | R3 | 计算状态聚合与缓存入口 | `mpProgram`, `mDesc`, `mpCsoGraph` | `setProgram()`, `getCSO()` | 与 `GraphicsState` 同样采用图缓存模式。 |
| `StateGraph` | R3 | 状态图缓存结构 | `mGraph`, `mCurrentNode` | `walk()`, `scanForMatchingNode()` | 通过 edge 序列定位或复用节点。 |

## Evidence Table
| ID | RootId | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|
| E01 | R1 | CallFlow:R1A | `Device::Device` 是 API/Program/State 运行时主入口。 | `Source/Falcor/Core/API/Device.cpp:425` | `Device::Device` | 构造路径起点。 |
| E02 | R1 | CallFlow:R1D | 设备构造阶段创建 `ProgramManager`。 | `Source/Falcor/Core/API/Device.cpp:656` | `mpProgramManager = std::make_unique<ProgramManager>` | Program 子系统挂接到 Device。 |
| E03 | R1 | CallFlow:R1E->R1F | 设备构造阶段创建 `RenderContext` 并立即 `submit()` 绑定堆。 | `Source/Falcor/Core/API/Device.cpp:673` | `mpRenderContext` / `submit()` | 提前建立可提交状态。 |
| E04 | R1 | ProblemFlow:R1S3->R1O | `RenderContext::submit` 会走 `ComputeContext::submit`，最终提交/信号。 | `Source/Falcor/Core/API/RenderContext.cpp:199` | `RenderContext::submit` | API 层提交语义锚点。 |
| E05 | R1 | ProblemFlow:R1O | 设备析构时 `submit(true)` 并释放嵌套资源。 | `Source/Falcor/Core/API/Device.cpp:689` | `Device::~Device` | 生命周期闭环。 |
| E06 | R2 | CallFlow:R2A->R2B | `Program` 构造时注册到 `ProgramManager` 重载列表。 | `Source/Falcor/Core/Program/Program.cpp:59` | `Program::Program` | 建立后续热重载关联。 |
| E07 | R2 | CallFlow:R2C->R2E | `getActiveVersion()` 在需要时触发 `link()`。 | `Source/Falcor/Core/Program/Program.cpp:291` | `Program::getActiveVersion` | 惰性链接决策点。 |
| E08 | R2 | CallFlow:R2E->R2F | `Program::link()` 调用 `ProgramManager::createProgramVersion()`。 | `Source/Falcor/Core/Program/Program.cpp:319` | `Program::link` | 编译和反射入口。 |
| E09 | R2 | CallFlow:R2F->R2G | `createProgramVersion()` 负责 Slang 编译与 `ProgramVersion::init()`。 | `Source/Falcor/Core/Program/ProgramManager.cpp:119` | `ProgramManager::createProgramVersion` | 版本对象初始化。 |
| E10 | R2 | CallFlow:R2H->R2I | `ProgramVersion::getKernels()` 调 `ProgramManager::createProgramKernels()` 并缓存。 | `Source/Falcor/Core/Program/ProgramVersion.cpp:191` | `ProgramVersion::getKernels` | specialization 缓存路径。 |
| E11 | R2 | Interaction:P2->PM2 | `createProgramKernels()` 执行 specialized program kernel 构建。 | `Source/Falcor/Core/Program/ProgramManager.cpp:220` | `ProgramManager::createProgramKernels` | kernels 物化入口。 |
| E12 | R3 | CallFlow:R3A->R3B | `GraphicsState::getGSO()` 先 walk/scan 图缓存，再决定创建。 | `Source/Falcor/Core/State/GraphicsState.cpp:78` | `GraphicsState::getGSO` | graphics state cache 主链。 |
| E13 | R3 | CallFlow:R3A->R3B | `ComputeState::getCSO()` 同步采用图缓存逻辑。 | `Source/Falcor/Core/State/ComputeState.cpp:46` | `ComputeState::getCSO` | compute state cache 主链。 |
| E14 | R3 | CallFlow:R3D->R3E | Device 提供 state object 工厂，分别创建 GSO/CSO。 | `Source/Falcor/Core/API/Device.cpp:914` | `createComputeStateObject` / `createGraphicsStateObject` | 创建路径统一由 Device 托管。 |
| E15 | R3 | Interaction:GS3->SG3 | `StateGraph` 提供 `walk()` 和 `scanForMatchingNode()` 复用节点。 | `Source/Falcor/Core/State/StateGraph.h:46` | `StateGraph::walk` / `scanForMatchingNode` | 降低重复构建。 |
| E16 | R3 | CallFlow:R3E->R3G | `RenderContext::drawCallCommon()` 通过 `pState->getGSO()` 绑定 pipeline。 | `Source/Falcor/Core/API/RenderContext.cpp:649` | `drawCallCommon` | draw 热路径绑定点。 |
| E17 | R3 | CallFlow:R3E->R3H | `ComputeContext::dispatch()` 通过 `pState->getCSO()` 绑定 compute pipeline。 | `Source/Falcor/Core/API/ComputeContext.cpp:42` | `ComputeContext::dispatch` | dispatch 热路径绑定点。 |
| E18 | R3 | ProblemFlow:R3S2->R3O | GSO/CSO 构造最终调用 gfx pipeline state 创建。 | `Source/Falcor/Core/API/GraphicsStateObject.cpp:418` | `createGraphicsPipelineState` / `createComputePipelineState` | 复用失败时的实际开销点。 |

## Risks / Unknowns
- Risk: `Device` 承担 API、ProgramManager、RenderContext 多重职责，构造阶段改动可能影响多个子链（R1/R2/R3 共同依赖）。
- Risk: `Program::link` 失败时依赖错误处理分支，若诊断策略变化可能影响热重载可恢复性。
- Risk: `StateGraph` 以 edge 序列为缓存路径，若状态键设计不完整会导致错误复用或缓存膨胀。
- Unknown: 本任务范围排除 Scene/Rendering，因此上层调用如何组织 `ProgramVars` specialization 策略未展开。
- Assumption: T-008 主要关注 API/Program/State 内部契约，不深入特定 RenderPass 的业务 shader 逻辑。