# T-022 Tools Cluster Module Analysis

## Module Summary
- Scope: `Source/Tools/{FalcorTest, ImageCompare, RenderGraphEditor}`，聚焦三个工具入口如何把测试、图像对比、图编辑反馈闭环接到 Falcor 运行时。
- Goal: 以 `R1..R3` 主根链路说明工具簇的执行路径、关键交互对象，以及各自解决的问题。
- Dominant chain: `R1` 驱动单元测试执行，`R2` 输出图像误差与阈值判定，`R3` 维护图编辑生命周期并桥接 Mogwai 预览进程。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    APP[Tools entry set]

    APP --> R1[R1 FalcorTest runMain]
    R1 --> F11[parse CLI and build RunOptions]
    F11 --> F12[list mode enumerate and filter tests]
    F11 --> F13[set diagnostics flags for test execution]
    F13 --> F14[unittest runTests]

    APP --> R2[R2 ImageCompare main]
    R2 --> I21[parse CLI and resolve metric]
    I21 --> I22[compareImages load images and validate size]
    I22 --> I23[compute error and optional heatmap]
    I23 --> I24[threshold decision and exit code]

    APP --> R3[R3 RenderGraphEditor WinMain main]
    R3 --> G31[parse CLI and build editor options]
    G31 --> G32[construct editor and run sample loop]
    G32 --> G33[onLoad load plugins and graph assets]
    G33 --> G34[onGuiRender edit graph and manage viewer]
    G32 --> G35[onFrameRender clear target and updateGraph]
```

- `R1` 的分支点在 `F11`，决定是列表型命令还是进入真实测试执行。
- `R2` 的核心链在 `I22 -> I24`，先保证输入有效再给出机器可判定的 pass/fail 退出码。
- `R3` 以 `G32` 生命周期为轴，`onLoad/onGuiRender/onFrameRender` 分别覆盖初始化、交互编辑、每帧更新。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    AP[Args parser goal normalize cli options solve deterministic startup]
    UT[UnitTest framework goal enumerate and run tests solve regression verification]
    DV[Device API goal query gpu list solve device selection]
    ER[Error diagnostics goal disable break on throw solve uninterrupted test runs]

    IMG[Image IO goal load save rgba buffers solve compare input output]
    MET[Error metric set goal compute mse rmse mae mape solve numeric diff]
    HM[Heatmap generator goal map error to color solve visual debug]

    SA[SampleApp lifecycle goal dispatch callbacks solve editor runtime loop]
    RG[RenderGraph import export goal load save graph scripts solve persistence]
    UI[RenderGraphUI goal mutate graph nodes and outputs solve interactive authoring]
    PM[Plugin and process bridge goal load passes and control Mogwai solve preview sync]

    R1[R1 FalcorTest orchestrator goal schedule test actions solve automated validation]
    R2[R2 ImageCompare orchestrator goal produce diff verdict solve baseline comparison]
    R3[R3 RenderGraphEditor orchestrator goal edit and preview graphs solve graph iteration]

    R1 -->|call| AP
    R1 -->|call| UT
    R1 -->|data| DV
    R1 -->|sync| ER

    R2 -->|call| AP
    R2 -->|call| IMG
    R2 -->|call| MET
    R2 -->|data| HM

    SA -->|event| R3
    R3 -->|call| RG
    R3 -->|call| UI
    R3 -->|sync| PM
```

- `R1` 主要和 `UT/DV/ER` 交互，目标是让测试在不同设备和调试器状态下可稳定跑完。
- `R2` 把 `IMG + MET + HM` 串成数据链，既输出数值误差也可输出诊断热图。
- `R3` 由 `SA` 事件驱动，并通过 `RG/UI/PM` 形成“编辑-导出-预览”闭环。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem tools cluster must provide reliable quality gates for engine development]

    P0 --> PS1[R1 strategy parse test commands and unify run options]
    PS1 --> O1[R1 outcome deterministic test listing and execution path]

    P0 --> PS2[R2 strategy normalize image data then compute metric threshold]
    PS2 --> O2[R2 outcome numeric verdict and optional heatmap diagnostics]

    P0 --> PS3[R3 strategy bind editor lifecycle with graph io and viewer process]
    PS3 --> O3[R3 outcome interactive graph iteration with external preview sync]

    O1 --> Z[Result tools cluster links regression tests visual diff and graph authoring]
    O2 --> Z
    O3 --> Z
```

- `PS1/PS2/PS3` 分别对应自动测试、图像对比、图形编排编辑三条工具能力线。
- 汇总节点 `Z` 表示该簇输出的是“质量闭环”：从回归验证到可视化对比再到图结构迭代。

## Key Types and Members (Main-focused)
| RootId | Type / Symbol | Role | Main Members / Methods | Diagram Ref |
|---|---|---|---|---|
| R1 | `runMain(int argc, char** argv)` | FalcorTest 主入口编排器 | `args::ArgumentParser`, `unittest::RunOptions`, `unittest::runTests()` | CallFlow:R1->F14 |
| R1 | `unittest` API set | 测试发现与执行子系统 | `enumerateTests()`, `filterTests()`, `runTests()` | Interaction:R1->UT |
| R2 | `main(int argc, char** argv)` | ImageCompare 主入口编排器 | `metricFlag`, `thresholdFlag`, `compareImages()` | CallFlow:R2->I24 |
| R2 | `Image` + `ErrorMetric` | 图像 I/O 与误差计算核心 | `Image::loadFromFile()`, `Image::saveToFile()`, `compare<MSE|RMSE|MAE|MAPE>()` | Interaction:R2->IMG |
| R3 | `RenderGraphEditor` | 图编辑器主类 | `onLoad()`, `onGuiRender()`, `onFrameRender()`, `loadGraphsFromFile()` | CallFlow:R3->G35 |
| R3 | Viewer bridge symbols | 外部预览桥接与同步 | `executeProcess()`, `terminateProcess()`, `writeUpdateScriptToFile()` | Interaction:R3->PM |

## Evidence Table
| ID | RootId | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|---|
| E01 | R1 | root | CallFlow:R1->F11 | `runMain()` 初始化完整 CLI 参数集合并解析命令行。 | `Source/Tools/FalcorTest/FalcorTest.cpp:42`; `Source/Tools/FalcorTest/FalcorTest.cpp:44`; `Source/Tools/FalcorTest/FalcorTest.cpp:66` | `runMain`, `ArgumentParser::ParseCLI` | 对应入口根节点。 |
| E02 | R1 | mid | Interaction:R1->DV | GPU 列表模式通过 `Device::getGPUs()` 查询后直接输出并返回。 | `Source/Tools/FalcorTest/FalcorTest.cpp:49`; `Source/Tools/FalcorTest/FalcorTest.cpp:105`; `Source/Tools/FalcorTest/FalcorTest.cpp:107`; `Source/Tools/FalcorTest/FalcorTest.cpp:110` | `listGPUsFlag`, `Device::getGPUs` | 体现设备选择交互。 |
| E03 | R1 | leaf | Interaction:R1->ER | 测试执行前显式清除 `BreakOnThrow` 以避免调试器中断测试链。 | `Source/Tools/FalcorTest/FalcorTest.cpp:165`; `Source/Tools/FalcorTest/FalcorTest.cpp:170` | `setErrorDiagnosticFlags` | 体现稳定执行策略。 |
| E04 | R1 | leaf | ProblemFlow:PS1->O1 | 主链最终调用 `unittest::runTests(options)` 返回执行结果。 | `Source/Tools/FalcorTest/FalcorTest.cpp:91`; `Source/Tools/FalcorTest/FalcorTest.cpp:172` | `RunOptions`, `runTests` | 对应 PS1 产出。 |
| E05 | R2 | root | CallFlow:R2->I21 | `ImageCompare` 入口解析参数并支持 `list metrics` 分支。 | `Source/Tools/ImageCompare/ImageCompare.cpp:382`; `Source/Tools/ImageCompare/ImageCompare.cpp:384`; `Source/Tools/ImageCompare/ImageCompare.cpp:398`; `Source/Tools/ImageCompare/ImageCompare.cpp:423`; `Source/Tools/ImageCompare/ImageCompare.cpp:425` | `main`, `printMetrics` | 对应 R2 启动与参数阶段。 |
| E06 | R2 | mid | Interaction:R2->IMG | `compareImages()` 使用 `loadImage` 读取两图并执行分辨率一致性校验。 | `Source/Tools/ImageCompare/ImageCompare.cpp:301`; `Source/Tools/ImageCompare/ImageCompare.cpp:314`; `Source/Tools/ImageCompare/ImageCompare.cpp:336`; `Source/Tools/ImageCompare/ImageCompare.cpp:344`; `Source/Tools/ImageCompare/ImageCompare.cpp:347` | `compareImages`, `Image::loadFromFile` | 对应 I22 与 IMG 交互。 |
| E07 | R2 | leaf | Interaction:R2->HM | 当要求热图输出时，分配 `errorMap`，调用 `generateHeatMap()` 并保存。 | `Source/Tools/ImageCompare/ImageCompare.cpp:354`; `Source/Tools/ImageCompare/ImageCompare.cpp:358`; `Source/Tools/ImageCompare/ImageCompare.cpp:360`; `Source/Tools/ImageCompare/ImageCompare.cpp:361` | `generateHeatMap`, `saveImage` | 对应 I23 与 HM 节点。 |
| E08 | R2 | leaf | ProblemFlow:PS2->O2 | 误差值先排除 `nan/inf`，再与阈值比较，主函数据此返回 0 或 1。 | `Source/Tools/ImageCompare/ImageCompare.cpp:367`; `Source/Tools/ImageCompare/ImageCompare.cpp:370`; `Source/Tools/ImageCompare/ImageCompare.cpp:444`; `Source/Tools/ImageCompare/ImageCompare.cpp:452` | `compareImages`, `main` return | 对应 PS2 结果判定。 |
| E09 | R3 | root | CallFlow:R3->G32 | `RenderGraphEditor` 入口解析 CLI，构建 `Options` 后执行 `renderGraphEditor.run()`。 | `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:528`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:539`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:571`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:579`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:580` | `WinMain/main`, `RenderGraphEditor::Options`, `run` | 对应 R3 根链。 |
| E10 | R3 | mid | Interaction:R3->RG | `onLoad()` 会加载插件并从文件导入图，或创建默认图。 | `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:78`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:84`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:86`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:89`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:96`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:435`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:449` | `onLoad`, `loadGraphsFromFile`, `createNewGraph` | 体现图 I/O 初始化。 |
| E11 | R3 | leaf | Interaction:R3->PM | GUI 分支可导出临时脚本并通过 `executeProcess()` 启动 Mogwai，析构或检测退出时终止进程。 | `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:343`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:363`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:368`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:67`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:71`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:298`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:300` | `executeProcess`, `terminateProcess`, `isProcessRunning` | 对应 PM 同步边。 |
| E12 | R3 | leaf | ProblemFlow:PS3->O3 | 每帧渲染时清屏并调用 `updateGraph()`，使编辑后的图持续落在运行循环中。 | `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:507`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:510`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:511`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:269`; `Source/Tools/RenderGraphEditor/RenderGraphEditor.cpp:271` | `onFrameRender`, `RenderGraphUI::updateGraph`, `getCurrentLog` | 对应 PS3 输出可观察行为。 |

## Risks / Unknowns
- Risk: `R1` 在 `parallel`、GPU 选择和过滤规则组合下缺少额外互斥校验，复杂参数组合可能导致结果解释歧义。
- Risk: `R2` 的热图和误差计算都在 CPU 侧执行，大图像批处理可能成为 CI 瓶颈。
- Risk: `R3` 依赖外部 Mogwai 进程与临时脚本路径，异常退出或路径权限问题会中断预览同步链。
- Unknown: `R3` 的多图并发编辑场景依赖 `mCurrentGraphIndex` 与 UI 状态切换，尚未在代码中看到显式并发保护策略。
