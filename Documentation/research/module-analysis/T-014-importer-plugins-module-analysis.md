# T-014 Importer Plugins Cluster Module Analysis

## Module Summary
- Scope: `Source/plugins/importers/{AssimpImporter,MitsubaImporter,PBRTImporter,PythonImporter,USDImporter}`，以及其公共入口 `SceneBuilder::import()` -> `Importer::create()`。
- Goal: 用统一 `SceneBuilder` 契约吸收五类格式解析链；本报告以 `R1..R5` 五个主入口为根，避免遗漏。
- Dominant chain: `SceneBuilder::import` 分发到具体 Importer，再由各 importer 把格式特有语义落到 `SceneBuilder` 的 node/mesh/light/camera/material API。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    SB0[SceneBuilder import/importFromMemory] --> SB1[Importer create by extension]

    SB1 --> R1[R1 AssimpImporter importScene]
    SB1 --> R2[R2 MitsubaImporter importScene]
    SB1 --> R3[R3 PBRTImporter importScene]
    SB1 --> R4[R4 PythonImporter importScene]
    SB1 --> R5[R5 USDImporter importScene]

    R1 --> A1[importInternal]
    A1 --> A2[Assimp ReadFile or ReadFileFromMemory]
    A2 --> A3[validateScene createMaterials sceneGraph meshes cameras lights]

    R2 --> M1[XML load_file]
    M1 --> M2[parseXML]
    M2 --> M3[buildScene]

    R3 --> P1[pbrt parseFile]
    P1 --> P2[BasicSceneBuilder command capture]
    P2 --> P3[pbrt buildScene]

    R4 --> Y1[readFile plus recursion guard]
    Y1 --> Y2[importInternal plus ScopedImport]
    Y2 --> Y3[Scripting runScript or runScriptFromFile]

    R5 --> U1[UsdStage Open plus setMetadata]
    U1 --> U2[traversePrims]
    U2 --> U3[ImporterContext finalize]

    A3 --> OUT[SceneBuilder unified scene state]
    M3 --> OUT
    P3 --> OUT
    Y3 --> OUT
    U3 --> OUT
```

- `SB0->SB1` 是统一入口节点；`R1..R5` 是五个并列 root。
- `A3/M3/P3/Y3/U3` 都汇聚到同一个 `OUT`，说明 importer 差异被收敛在“前半段解析”，后半段都写入 `SceneBuilder`。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    SB[SceneBuilder goal unify scene graph solve runtime consumption]

    R1[R1 AssimpImporter goal multi-format import solve source heterogeneity]
    AImp[Assimp Importer goal decode asset files solve parser/preprocess cost]
    AData[ImporterData helpers goal normalize materials meshes nodes solve schema mismatch]
    R1 -->|call| AImp
    R1 -->|data| AData
    AData -->|call| SB

    R2[R2 MitsubaImporter goal xml scene import solve Mitsuba semantic mapping]
    MXml[pugi xml plus parseXML goal typed instance graph solve nested xml parsing]
    MBld[Mitsuba buildScene goal emit mesh light camera solve XML to SceneBuilder bridge]
    R2 -->|call| MXml
    MXml -->|data| MBld
    MBld -->|call| SB

    R3[R3 PBRTImporter goal pbrt v4 import solve command-stream reconstruction]
    PPar[ParserTarget plus parseFile goal tokenize commands solve text scene DSL parsing]
    PBld[pbrt buildScene goal material light geometry realization solve delayed assembly]
    R3 -->|call| PPar
    PPar -->|data| PBld
    PBld -->|call| SB

    R4[R4 PythonImporter goal script-defined scene import solve dynamic scene authoring]
    YScp[ScopedImport goal scoped resolver and recursion guard solve nested import safety]
    YRun[Scripting Context goal execute pyscene script solve runtime extensibility]
    R4 -->|ownership| YScp
    R4 -->|call| YRun
    YScp -->|event| SB
    YRun -->|data| SB

    R5[R5 USDImporter goal USD stage import solve rich prim ecosystem mapping]
    UCtx[ImporterContext goal stage traversal/cache/finalize solve USD to Falcor conversion]
    UMat[PreviewSurfaceConverter plus ConvertedMaterialCache goal stable material conversion solve dedup and sync]
    R5 -->|call| UCtx
    UCtx -->|sync| UMat
    UCtx -->|call| SB
```

- `sync` 只在 `R5` 分支出现，表示 USD 材质转换存在并发缓存协同。
- `ownership/event` 出现在 `R4`，表示 Python 分支通过 RAII 管理 resolver 和全局 sceneBuilder 生命周期。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0[Problem one engine must import heterogeneous scene formats into one runtime schema]
    C0[Constraint extension dispatch absolute path checks and importer-specific failure semantics]
    P0 --> C0

    C0 --> S1[R1 strategy Assimp preprocess and canonicalization pipeline]
    C0 --> S2[R2 strategy XML parse to typed objects then buildScene]
    C0 --> S3[R3 strategy command parser to BasicScene then staged buildScene]
    C0 --> S4[R4 strategy script execution with recursion guard and scoped resolver]
    C0 --> S5[R5 strategy stage traversal plus finalize and material conversion cache]

    S1 --> O1[Output mesh material camera light nodes added via SceneBuilder]
    S2 --> O1
    S3 --> O1
    S4 --> O2[Output dynamic script extensibility with explicit import errors]
    S5 --> O3[Output large USD scene handling with deferred finalize and cache sync]

    O1 --> Z[Unified scene is consumable by Falcor runtime and render graph]
    O2 --> Z
    O3 --> Z
```

- `S1..S5` 分别覆盖 `R1..R5`，并都回到统一运行时输出 `Z`。
- `O2/O3` 表示 Python 与 USD 的特殊收益：动态扩展与大场景并发转换稳定性。

## Key Types and Members (Main-focused)
| RootId | Type / Symbol | Role | Main Members / Methods | Diagram Ref |
|---|---|---|---|---|
| R1 | `AssimpImporter` | 多格式静态资产入口 | `importScene()`, `importSceneFromMemory()`, `importInternal()` | CallFlow:R1->A1 |
| R1 | `ImporterData` | Assimp 到 SceneBuilder 的中间承载 | `pScene`, `builder`, material/mesh/node helper calls | Interaction:R1->AData |
| R2 | `MitsubaImporter` | XML 场景入口 | `importScene()`, `parseXML()`, `buildScene()` | CallFlow:R2->M3 |
| R2 | `Mitsuba::BuilderContext` | Mitsuba 实例图到 SceneBuilder 的桥 | `instances`, `builder`, shape/sensor/emitter 构建 | Interaction:MXml->MBld |
| R3 | `PBRTImporter` | PBRT v4 入口 | `importScene()`, `pbrt::parseFile()`, `pbrt::buildScene()` | CallFlow:R3->P3 |
| R3 | `pbrt::BasicSceneBuilder` | ParserTarget 实现，收集命令流 | `onShape()`, `onMaterial()` 等 command handlers | Interaction:R3->PPar |
| R4 | `PythonImporter` | 脚本场景入口 | `importScene()`, `importInternal()` | CallFlow:R4->Y3 |
| R4 | `ScopedImport` | RAII 生命周期守卫 | ctor/dtor, `pushAssetResolver()`, `setActivePythonSceneBuilder()` | Interaction:R4->YScp |
| R5 | `USDImporter` | USD stage 入口 | `importScene()`, `traversePrims()` | CallFlow:R5->U3 |
| R5 | `ImporterContext` | USD 转换编排核心 | `resolveMaterial()`, `finalize()`, mesh/curve/light/camera adders | Interaction:R5->UCtx |
| R5 | `PreviewSurfaceConverter` + `ConvertedMaterialCache` | USD 材质转换与并发去重 | `convert()`, `get()/add()` cache sync | Interaction:UCtx->UMat |

## Evidence Table
| ID | RootId | Trace Level | Diagram Ref | Claim | Evidence Path | Symbol | Evidence Note |
|---|---|---|---|---|---|---|---|
| E01 | R1 | root | CallFlow:SB1->R1 | Assimp 通过统一分发链被选择并执行。 | `Source/Falcor/Scene/SceneBuilder.cpp:286`; `Source/Falcor/Scene/SceneBuilder.cpp:288`; `Source/plugins/importers/AssimpImporter/AssimpImporter.cpp:1200` | `Importer::create`, `AssimpImporter::importScene` | 扩展名分发后进入 R1。 |
| E02 | R1 | mid | Interaction:R1->AData | Assimp 分支在 `importInternal` 内完成验证+材质+图+网格+相机+灯光流水线。 | `Source/plugins/importers/AssimpImporter/AssimpImporter.cpp:1109`; `Source/plugins/importers/AssimpImporter/AssimpImporter.cpp:1171`; `Source/plugins/importers/AssimpImporter/AssimpImporter.cpp:1174`; `Source/plugins/importers/AssimpImporter/AssimpImporter.cpp:1177`; `Source/plugins/importers/AssimpImporter/AssimpImporter.cpp:1184`; `Source/plugins/importers/AssimpImporter/AssimpImporter.cpp:1187` | `importInternal` | R1 的核心编排链。 |
| E03 | R1 | leaf | ProblemFlow:S1->O1 | Assimp 对路径和读取失败有显式错误语义。 | `Source/plugins/importers/AssimpImporter/AssimpImporter.cpp:1141`; `Source/plugins/importers/AssimpImporter/AssimpImporter.cpp:1150` | `ImporterError` | 保证失败可诊断。 |
| E04 | R2 | root | CallFlow:SB1->R2 | Mitsuba importer 是独立 root，入口在 `importScene`。 | `Source/plugins/importers/MitsubaImporter/MitsubaImporter.cpp:796`; `Source/Falcor/Scene/SceneBuilder.cpp:288` | `MitsubaImporter::importScene` | 与 R1 并列的多 root 结构。 |
| E05 | R2 | mid | Interaction:R2->MBld | Mitsuba 先 `parseXML` 再 `buildScene`，后者落地 camera/light/mesh。 | `Source/plugins/importers/MitsubaImporter/MitsubaImporter.cpp:818`; `Source/plugins/importers/MitsubaImporter/MitsubaImporter.cpp:821`; `Source/plugins/importers/MitsubaImporter/MitsubaImporter.cpp:747`; `Source/plugins/importers/MitsubaImporter/MitsubaImporter.cpp:767`; `Source/plugins/importers/MitsubaImporter/MitsubaImporter.cpp:781` | `parseXML`, `buildScene` | XML 语义与 SceneBuilder 写入分层。 |
| E06 | R2 | leaf | ProblemFlow:S2->O1 | Mitsuba 入口在路径和 XML 解析失败处立即报错。 | `Source/plugins/importers/MitsubaImporter/MitsubaImporter.cpp:803`; `Source/plugins/importers/MitsubaImporter/MitsubaImporter.cpp:810` | `ImporterError` | 失败点清晰且早失败。 |
| E07 | R3 | root | CallFlow:SB1->R3 | PBRT importer 走 parseFile->buildScene 两阶段主链。 | `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1914`; `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1928`; `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1933`; `Source/plugins/importers/PBRTImporter/Parser.cpp:879` | `PBRTImporter::importScene`, `parseFile`, `buildScene` | 命令流先收集再构建。 |
| E08 | R3 | mid | Interaction:R3->PBld | `buildScene` 负责 camera/light/mesh/curve/instance 的统一写入。 | `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1821`; `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1830`; `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1852`; `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1868`; `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1902` | `pbrt::buildScene` | 与 R2 的 buildScene 思路一致但输入语法不同。 |
| E09 | R3 | leaf | ProblemFlow:S3->O1 | PBRT 也执行绝对路径校验，并把 RuntimeError 翻译成 ImporterError。 | `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1921`; `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1937`; `Source/plugins/importers/PBRTImporter/PBRTImporter.cpp:1939` | `ImporterError` | 统一错误外观，便于上层处理。 |
| E10 | R4 | root | CallFlow:SB1->R4 | Python importer 根入口为 `PythonImporter::importScene`。 | `Source/plugins/importers/PythonImporter/PythonImporter.cpp:124`; `Source/Falcor/Scene/SceneBuilder.cpp:288` | `PythonImporter::importScene` | 与其他 importer 同一调度位点。 |
| E11 | R4 | mid | Interaction:R4->YScp | `ScopedImport` 在 ctor/dtor 内管理 resolver 与全局 sceneBuilder 生命周期。 | `Source/plugins/importers/PythonImporter/PythonImporter.cpp:75`; `Source/plugins/importers/PythonImporter/PythonImporter.cpp:83`; `Source/plugins/importers/PythonImporter/PythonImporter.cpp:98`; `Source/plugins/importers/PythonImporter/PythonImporter.cpp:104` | `ScopedImport` | 通过 ownership/event 维持嵌套导入正确性。 |
| E12 | R4 | leaf | ProblemFlow:S4->O2 | Python 分支显式处理递归导入、旧 header、脚本执行异常。 | `Source/plugins/importers/PythonImporter/PythonImporter.cpp:133`; `Source/plugins/importers/PythonImporter/PythonImporter.cpp:162`; `Source/plugins/importers/PythonImporter/PythonImporter.cpp:182` | `isRecursiveImport`, `parseLegacyHeader` | 动态扩展路径带来的风险被前置约束。 |
| E13 | R5 | root | CallFlow:SB1->R5 | USD root 链是 `importScene -> UsdStage::Open -> traversePrims -> finalize`。 | `Source/plugins/importers/USDImporter/USDImporter.cpp:316`; `Source/plugins/importers/USDImporter/USDImporter.cpp:334`; `Source/plugins/importers/USDImporter/USDImporter.cpp:406`; `Source/plugins/importers/USDImporter/USDImporter.cpp:413` | `USDImporter::importScene` | 先收集 prim，再 finalize 输出。 |
| E14 | R5 | mid | Interaction:R5->UMat | USD 在 mesh/curve 材质解析中调用 `resolveMaterial`，并通过 converter+cache 做并发去重。 | `Source/plugins/importers/USDImporter/ImporterContext.cpp:799`; `Source/plugins/importers/USDImporter/ImporterContext.cpp:1805`; `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:471`; `Source/Modules/USDUtils/ConvertedMaterialCache.h:86`; `Source/Modules/USDUtils/ConvertedMaterialCache.h:157` | `ImporterContext::resolveMaterial`, `PreviewSurfaceConverter::convert`, `ConvertedMaterialCache::get/add` | R5 的关键差异在同步缓存语义。 |
| E15 | R5 | leaf | ProblemFlow:S5->O3 | USD 提供 `dropPrim` 过滤、unsupported warning、stage open failure 早返回。 | `Source/plugins/importers/USDImporter/USDImporter.cpp:63`; `Source/plugins/importers/USDImporter/USDImporter.cpp:215`; `Source/plugins/importers/USDImporter/USDImporter.cpp:337` | `checkPrim`, `ImporterError` | 大场景导入可控性和可诊断性更强。 |

## Risks / Unknowns
- Risk: `R4` 使用全局 `setActivePythonSceneBuilder()` 与全局导入栈，线程并发场景下仍可能出现竞争（见 `PythonImporter.cpp:60`, `PythonImporter.cpp:88`）。
- Risk: `R5` 的材质转换依赖缓存与条件变量，若未来 converter 异常路径破坏 `add()` 配对，会导致等待链卡住。
- Unknown: `R1`/`R2`/`R3` 对超大场景的并行化策略不在 importer 文件内直接体现，需要结合线程任务系统进一步核查。
