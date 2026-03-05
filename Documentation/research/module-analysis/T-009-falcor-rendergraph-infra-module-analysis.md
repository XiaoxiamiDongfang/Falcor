# T-009 Falcor RenderGraph Infrastructure Module Analysis

## Module Summary
- Scope: `Source/Falcor/RenderGraph` 主流程，覆盖 compile/execute/resource cache 与 pass 调度基础设施。
- Main roots: `R1=RenderGraph::compile`，`R2=RenderGraph::execute`。
- Core problem: 在图结构频繁变化下，既要保证执行顺序和资源生命周期正确，又要保持每帧执行链稳定。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    R1A[R1 entry RenderGraph compile] --> R1B{mRecompile}
    R1B -->|false| R1C[R1 reuse existing exe]
    R1B -->|true| R1D[R1 call RenderGraphCompiler compile]
    R1D --> R1E[R1 resolveExecutionOrder]
    R1E --> R1F[R1 compilePasses]
    R1F --> R1G[R1 insertAutoPasses and optional re-order]
    R1G --> R1H[R1 validateGraph]
    R1H --> R1I[R1 allocateResources via ResourceCache]
    R1I --> R1J[R1 build RenderGraphExe execution list]
    R1J --> R1K[R1 restoreCompilationChanges]
    R1K --> R1L[R1 set mRecompile false]

    R2A[R2 entry RenderGraph execute] --> R2B[R2 call compile first]
    R2B --> R2C[R2 build RenderGraphExe Context]
    R2C --> R2D[R2 RenderGraphExe execute]
    R2D --> R2E[R2 for each pass create RenderData]
    R2E --> R2F[R2 pass execute]
    R2F --> R2G[R2 frame graph execution complete]
```

- `R1` 是图编译与资源准备主链。
- `R2` 是运行时执行主链，显式依赖 `R1` 编译成功。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    RG1[R1 RenderGraph goal manage graph mutations solve compile invalidation] -->|call| C1[RenderGraphCompiler goal build executable plan solve order and validation]
    RG1 -->|ownership| G1[DirectedGraph goal represent pass dependencies solve DAG constraints]
    RG1 -->|call| RP1[RenderPass goal provide reflect compile execute solve pass contract]
    C1 -->|data| RC1[ResourceCache goal map fields to resources solve lifetime and aliasing]
    C1 -->|call| RE1[RenderGraphExe goal hold execution list solve runtime pass dispatch]
    RC1 -->|ownership| RDATA1[RenderData goal pass local resource view solve name scoped access]

    RG2[R2 RenderGraph runtime goal execute compiled graph solve deterministic frame dispatch] -->|call| RE2[RenderGraphExe goal iterate passes solve runtime execution]
    RE2 -->|call| RP2[RenderPass goal execute pass logic solve per-pass work]
    RE2 -->|data| RDATA2[RenderData goal expose resources and dictionary solve pass IO lookup]
    RG2 -->|data| IN2[ExternalInput goal inject external resource solve runtime graph input binding]
    IN2 -->|call| RC2[ResourceCache goal hold external resources solve input override]
```

- `R1` 侧重编译期：`RenderGraph -> Compiler -> ResourceCache -> Exe`。
- `R2` 侧重运行期：`RenderGraph -> Exe -> Pass`，并支持 `setInput` 动态外部输入。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem graph changes and dynamic resources can break order or resource correctness]

    P0 --> R1S1[R1 strategy compile before use]
    R1S1 --> R1S2[R1 decision derive execution list by output reachability and topological sort]
    R1S2 --> R1S3[R1 decision validate required inputs and graph outputs]
    R1S3 --> R1S4[R1 decision register field alias and lifetime then allocate resources]
    R1S4 --> R1O[R1 outcome executable graph plan with resource map]

    P0 --> R2S1[R2 strategy always call compile in execute path]
    R2S1 --> R2S2[R2 decision iterate execution list and build RenderData per pass]
    R2S2 --> R2S3[R2 decision support runtime external input updates through ResourceCache]
    R2S3 --> R2O[R2 outcome deterministic per-frame execution with dynamic inputs]

    R1O --> OX[Result stable RenderGraph infrastructure for compile execute resource lifecycle]
    R2O --> OX
```

- `R1` 解决“编译正确性和资源生命周期”问题。
- `R2` 解决“每帧执行稳定性与动态输入”问题。

## Key Types and Members (Main-focused)
| Type | RootId | Role | Important Members | Key Methods | Notes |
|---|---|---|---|---|---|
| `RenderGraph` | R1/R2 | 图编排入口 | `mpGraph`, `mNodeData`, `mEdgeData`, `mOutputs`, `mRecompile`, `mpExe` | `compile()`, `execute()`, `addPass()`, `addEdge()`, `markOutput()`, `setInput()`, `onResize()` | 既管理图结构，又管理编译失效与运行时入口。 |
| `RenderGraphCompiler` | R1 | 编译器主类 | `mExecutionList`, `mCompilationChanges`, `mDependencies` | `compile()`, `resolveExecutionOrder()`, `compilePasses()`, `insertAutoPasses()`, `validateGraph()`, `allocateResources()` | 负责从图到可执行计划的转换。 |
| `RenderGraphExe` | R2 | 运行时执行容器 | `mExecutionList`, `mpResourceCache` | `execute()`, `insertPass()`, `setInput()`, `getResource()` | 编译产物，专注运行时调度。 |
| `ResourceCache` | R1/R2 | 资源注册与分配 | `mNameToIndex`, `mResourceData`, `mExternalResources` | `registerField()`, `allocateResources()`, `registerExternalResource()`, `getResource()` | 统一处理字段别名、生命周期和外部输入。 |
| `RenderPass` / `RenderData` | R1/R2 | Pass 契约与执行输入 | (via call) pass reflection + scoped resource view | `reflect()`, `compile()`, `execute()` / `RenderData::getResource()` | `RenderData` 将全局资源映射成 pass 作用域访问。 |

## Evidence Table
| ID | RootId | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|
| E01 | R1 | CallFlow:R1A->R1D | `RenderGraph::compile()` 在 `mRecompile` 为真时调用 `RenderGraphCompiler::compile()`。 | `Source/Falcor/RenderGraph/RenderGraph.cpp:424` | `RenderGraph::compile` | 编译入口。 |
| E02 | R1 | CallFlow:R1D->R1K | `RenderGraphCompiler::compile()` 顺序执行 resolve/compile/insert/validate/allocate 并恢复编译时变更。 | `Source/Falcor/RenderGraph/RenderGraphCompiler.cpp:49` | `RenderGraphCompiler::compile` | 编译主流程封装。 |
| E03 | R1 | CallFlow:R1E | `resolveExecutionOrder()` 基于 outputs 与拓扑排序构建执行列表。 | `Source/Falcor/RenderGraph/RenderGraphCompiler.cpp:122` | `resolveExecutionOrder` | 执行顺序确定。 |
| E04 | R1 | CallFlow:R1H | `validateGraph()` 检查必需输入满足与至少一个 graph output。 | `Source/Falcor/RenderGraph/RenderGraphCompiler.cpp:81` | `validateGraph` | 编译正确性守卫。 |
| E05 | R1 | Interaction:C1->RC1 | `allocateResources()` 调 `ResourceCache::registerField()` + `allocateResources()` 完成字段到资源映射。 | `Source/Falcor/RenderGraph/RenderGraphCompiler.cpp:264` | `allocateResources` | 编译期资源绑定。 |
| E06 | R1 | ProblemFlow:R1S1 | `markOutput()` 与 `onResize()` 都会设置 `mRecompile=true`，保证图变更后重编译。 | `Source/Falcor/RenderGraph/RenderGraph.cpp:548` | `markOutput` / `onResize` | 失效策略。 |
| E07 | R2 | CallFlow:R2A->R2D | `RenderGraph::execute()` 先 `compile()`，然后 `mpExe->execute()`。 | `Source/Falcor/RenderGraph/RenderGraph.cpp:443` | `RenderGraph::execute` | 运行时入口。 |
| E08 | R2 | CallFlow:R2D->R2F | `RenderGraphExe::execute()` 遍历执行列表，为每个 pass 构造 `RenderData` 后调用 `pass->execute()`。 | `Source/Falcor/RenderGraph/RenderGraphExe.cpp:33` | `RenderGraphExe::execute` | 每帧执行链。 |
| E09 | R2 | Interaction:RE2->RDATA2 | `RenderData` 通过 `passName.field` 规则从 `ResourceCache` 提供 pass 资源视图。 | `Source/Falcor/RenderGraph/RenderPass.cpp:32` | `RenderData::getResource` | 运行时资源读取契约。 |
| E10 | R2 | Interaction:IN2->RC2 | `RenderGraph::setInput()` 在已有 exe 时会调用 `mpExe->setInput()`，最终走 `ResourceCache::registerExternalResource()`。 | `Source/Falcor/RenderGraph/RenderGraph.cpp:526` | `setInput` / `RenderGraphExe::setInput` | 外部输入动态更新链。 |
| E11 | R2 | ProblemFlow:R2S1 | `execute()` 中 compile 失败会抛错中止，避免执行未编译图。 | `Source/Falcor/RenderGraph/RenderGraph.cpp:443` | `compile(pRenderContext, log)` | 运行前一致性检查。 |
| E12 | R2 | ProblemFlow:R2S3 | `ResourceCache::registerExternalResource()` 支持外部资源覆盖与移除，服务运行期输入切换。 | `Source/Falcor/RenderGraph/ResourceCache.cpp:65` | `registerExternalResource` | 动态输入问题解法。 |

## Risks / Unknowns
- Risk: `insertAutoPasses()` 会在编译期临时改图并回滚，若新增 pass 逻辑不完善可能引入难排查的编译差异。
- Risk: `validateGraph()` 仅在编译期拦截输入缺失；运行期外部输入失配仍可能导致 pass 内部行为异常。
- Unknown: 本任务未展开具体 `Source/RenderPasses/*` 业务 pass 的 `reflect/compile/execute` 细节，只覆盖基础设施层契约。
- Assumption: T-009 重点是 RenderGraph 基础设施而非具体渲染算法，因此报告聚焦 compile/execute/resource lifecycle。