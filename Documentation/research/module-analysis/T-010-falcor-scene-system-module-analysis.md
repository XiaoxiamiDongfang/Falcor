# T-010 Falcor Scene System Module Analysis

## Module Summary
- Scope: `Source/Falcor/Scene`，聚焦 Scene 导入构建与每帧更新主链。
- Main roots: `R1=Scene import/build root`，`R2=Scene frame update root`。
- Core problem: 既要把多源场景数据稳定落到 GPU 资源，又要在每帧动画与输入变化下保持更新一致性。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    subgraph R1["R1 Main Entry: Scene import and build"]
        R1A["R1 Scene::create(path)"]
        R1B["R1 SceneBuilder(path ctor)"]
        R1C{"R1 cache hit"}
        R1D["R1 SceneBuilder::import or importFromMemory"]
        R1E["R1 Importer::create by extension"]
        R1F["R1 Importer::importScene"]
        R1G["R1 SceneBuilder::getScene"]
        R1H["R1 post process pipeline and global buffers"]
        R1I["R1 Scene::create(sceneData)"]
        R1J["R1 Scene::finalize"]
        R1K["R1 Scene ready"]

        R1A --> R1B
        R1B --> R1C
        R1C -->|yes| R1I
        R1C -->|no| R1D
        R1D --> R1E
        R1E --> R1F
        R1F --> R1G
        R1G --> R1H
        R1H --> R1I
        R1I --> R1J
        R1J --> R1K
    end

    subgraph R2["R2 Main Entry: Scene per frame update"]
        R2A["R2 Scene::update(renderContext,time)"]
        R2B["R2 updateGeometryTypes and updateMaterials"]
        R2C["R2 updateSceneDefines and maybe recreate SceneBlock"]
        R2D["R2 animation and camera lights grid env updates"]
        R2E["R2 updateGeometry and updateSDFGrids then submit"]
        R2F{"R2 geometry or mesh moved"}
        R2G["R2 invalidate TLAS and update instances or BLAS"]
        R2H["R2 update or rebuild LightCollection"]
        R2I["R2 emit UpdateFlags"]

        R2A --> R2B
        R2B --> R2C
        R2C --> R2D
        R2D --> R2E
        R2E --> R2F
        R2F -->|yes| R2G
        R2F -->|no| R2H
        R2G --> R2H
        R2H --> R2I
    end
```

- `R1` 先解决导入与构建，再进入 `Scene::finalize()` 做初始化顺序收敛。
- `R2` 以 `Scene::update()` 统一调度每帧变化并输出 `UpdateFlags`。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    SB["R1 SceneBuilder goal unify import pipeline, solve heterogeneous scene ingestion"]
    SCN["R2 Scene goal own runtime state, solve per frame consistency"]
    IMP["Importer goal parse many formats, solve extension specific loading"]
    AR["AssetResolver goal resolve asset paths, solve scene dependency lookup"]
    CACHE["SceneCache goal reuse cooked data, solve cold start overhead"]
    MS["MaterialSystem goal manage materials and shader params, solve material binding"]
    AN["AnimationController goal drive animated transforms, solve time based updates"]
    CAM["CameraController goal process input camera motion, solve interactive navigation"]
    LC["LightCollection goal manage emissive lights, solve emissive update cost"]
    GV["GridVolume and Grid goal hold volume state, solve volumetric data sync"]

    SB -->|call| AR
    SB -->|call| IMP
    SB -->|call| CACHE
    SB -->|ownership| MS
    SB -->|call| SCN

    IMP -->|data| SB
    CACHE -->|data| SB

    SCN -->|ownership| MS
    SCN -->|ownership| AN
    SCN -->|ownership| CAM
    SCN -->|call| LC
    SCN -->|call| GV

    AN -->|sync| SCN
    CAM -->|event| SCN
    LC -->|data| SCN
    GV -->|data| SCN
```

- 图中边语义仅使用 `call|data|ownership|event|sync`，对齐 skill 交互规则。
- `R1` 侧重 SceneBuilder 与导入组件协作，`R2` 侧重 Scene 对运行态对象的拥有与调度。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0["Main problem keep scene data correct from import to per frame runtime updates"]

    P0 --> R1P["R1 problem format diversity and cache reuse during scene creation"]
    R1P --> R1S1["R1 strategy extension based Importer selection and AssetResolver path mapping"]
    R1S1 --> R1S2["R1 strategy builder post process pipeline and buffer creation before Scene create"]
    R1S2 --> R1S3["R1 strategy finalize with fixed init order for materials geometry lights and camera"]
    R1S3 --> R1O["R1 outcome stable initial Scene resources and defines"]

    P0 --> R2P["R2 problem animation input material and light changes can invalidate runtime state"]
    R2P --> R2S1["R2 strategy central Scene::update aggregates subsystem updates into UpdateFlags"]
    R2S1 --> R2S2["R2 strategy recreate SceneBlock when scene defines change"]
    R2S2 --> R2S3["R2 strategy incremental geometry and BLAS TLAS and LightCollection refresh"]
    R2S3 --> R2O["R2 outcome deterministic per frame updates with synchronized GPU resources"]

    R1O --> OUT["Result Scene module provides build time stability and runtime coherence"]
    R2O --> OUT
```

- `R1` 解决“如何把导入数据稳定变成可用 Scene”。
- `R2` 解决“如何在每帧变化中保持 GPU 与加速结构一致”。

## Key Types and Members (Main-focused)
| Type | RootId | Role | Main Members | Key Methods |
|---|---|---|---|---|
| `SceneBuilder` | R1 | 导入与构建编排器 | `mSceneData`, `mAssetResolver`, `mWriteSceneCache`, `mpMaterialTextureLoader` | `import()`, `importFromMemory()`, `getScene()` |
| `Scene` | R1/R2 | 运行时场景所有者 | `mSceneDefines`, `mPrevSceneDefines`, `mUpdates`, `mpSceneBlock` | `create()`, `finalize()`, `update()` |
| `MaterialSystem` | R1/R2 | 材质资源与参数管理 | `mpMaterials`(owned by `Scene`) | `update()`, `bindShaderData()` |
| `AnimationController` | R2 | 动画时间驱动与矩阵变更源 | `mpAnimationController` | `animate()`, `isMatrixChanged()` |
| `LightCollection` | R2 | 发光几何光源集合 | `mpLightCollection` | `create()`, `update()`, `bindShaderData()` |
| `CameraController` | R2 | 摄像机输入控制 | `mpCamCtrl`, `mCameraControlsEnabled` | `onMouseEvent()`, `setCameraSpeed()`, `setCameraBounds()` |

## Evidence Table
| ID | RootId | Diagram Ref | Type | Claim | Evidence |
|---|---|---|---|---|---|
| E01 | R1 | CallFlow:R1A->R1B | call | `Scene::create(path)` 直接走 `SceneBuilder(...).getScene()`。 | `Source/Falcor/Scene/Scene.cpp:272`, `Source/Falcor/Scene/Scene.cpp:274` |
| E02 | R1 | CallFlow:R1B->R1C | call | `SceneBuilder(path ctor)` 先解析路径并尝试 SceneCache。 | `Source/Falcor/Scene/SceneBuilder.cpp:215`, `Source/Falcor/Scene/SceneBuilder.cpp:233` |
| E03 | R1 | CallFlow:R1D->R1F | call | `import()` 通过扩展名创建 importer 并调用 `importScene()`。 | `Source/Falcor/Scene/SceneBuilder.cpp:286`, `Source/Falcor/Scene/SceneBuilder.cpp:288` |
| E04 | R1 | CallFlow:R1G->R1I | call | `getScene()` 执行 post-process 和 buffer 构建后调用 `Scene::create(sceneData)`。 | `Source/Falcor/Scene/SceneBuilder.cpp:354`, `Source/Falcor/Scene/SceneBuilder.cpp:365`, `Source/Falcor/Scene/SceneBuilder.cpp:402` |
| E05 | R1 | Interaction:SB->IMP | interaction | `Importer::create()` 由插件信息与扩展名匹配具体导入器。 | `Source/Falcor/Scene/Importer.cpp:33`, `Source/Falcor/Scene/Importer.cpp:35` |
| E06 | R1 | ProblemFlow:R1S2 | problem | 空 mesh 场景会注入 dummy mesh，保证构建链不断裂。 | `Source/Falcor/Scene/SceneBuilder.cpp:335`, `Source/Falcor/Scene/SceneBuilder.cpp:339`, `Source/Falcor/Scene/SceneBuilder.cpp:344` |
| E07 | R1 | ProblemFlow:R1S3 | problem | `finalize()` 固定初始化顺序，最后校验 `SceneDefines` 不应变化。 | `Source/Falcor/Scene/Scene.cpp:1230`, `Source/Falcor/Scene/Scene.cpp:1253`, `Source/Falcor/Scene/Scene.cpp:1285` |
| E08 | R2 | CallFlow:R2A->R2E | call | `Scene::update()` 串行执行材质/动画/光照/体积/几何/SDF 更新并 `submit()`。 | `Source/Falcor/Scene/Scene.cpp:1840`, `Source/Falcor/Scene/Scene.cpp:1890`, `Source/Falcor/Scene/Scene.cpp:1896` |
| E09 | R2 | CallFlow:R2F->R2G | call | 几何或网格变化会触发 TLAS 失效与 BLAS 更新路径。 | `Source/Falcor/Scene/Scene.cpp:1898`, `Source/Falcor/Scene/Scene.cpp:1900`, `Source/Falcor/Scene/Scene.cpp:1911` |
| E10 | R2 | Interaction:SCN->LC | interaction | `getLightCollection()` 懒加载 `LightCollection` 并绑定 scene block。 | `Source/Falcor/Scene/Scene.cpp:352`, `Source/Falcor/Scene/Scene.cpp:358`, `Source/Falcor/Scene/Scene.cpp:359` |
| E11 | R2 | Interaction:SCN->CAM | interaction | 鼠标输入经 `CameraController`，命中后会关闭当前相机动画。 | `Source/Falcor/Scene/Scene.cpp:3935`, `Source/Falcor/Scene/Scene.cpp:3940`, `Source/Falcor/Scene/Scene.cpp:3943` |
| E12 | R2 | Interaction:SCN->MS | interaction | `updateMaterials()` 调 `MaterialSystem::update()`，并可回写到 scene block。 | `Source/Falcor/Scene/Scene.cpp:1750`, `Source/Falcor/Scene/Scene.cpp:1754`, `Source/Falcor/Scene/Scene.cpp:1764` |
| E13 | R2 | ProblemFlow:R2S2 | problem | Scene defines 变化会置空 `mpSceneBlock` 并重建 parameter block。 | `Source/Falcor/Scene/Scene.cpp:1851`, `Source/Falcor/Scene/Scene.cpp:1855`, `Source/Falcor/Scene/Scene.cpp:1863` |
| E14 | R2 | ProblemFlow:R2S1 | problem | 每帧更新完成后发射 `mUpdateFlagsSignal` 并返回 `mUpdates`。 | `Source/Falcor/Scene/Scene.cpp:1953`, `Source/Falcor/Scene/Scene.cpp:1954` |

## Risks / Unknowns
- Risk: `Source/Falcor/Scene` 范围很大，本报告只覆盖主入口主类链条，未展开所有 SDF 子实现细节。
- Risk: `LightCollection` 在 emissive 变化时重建，极端场景可能带来帧级抖动成本。
- Unknown: `updateSDFGrids()` 与具体 SDF implementation 的性能分支未在本任务中做微观 profiling。
