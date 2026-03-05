# T-013 USDUtils Module Analysis

## Module Summary
- Scope: `Source/Modules/USDUtils`，聚焦 USD -> Falcor 导入链中的材质转换、网格细分与缓存去重。
- Main roots: `R1=PreviewSurfaceConverter::convert`，`R2=tessellate`，`R3=ConvertedMaterialCache`。
- Core problem: 在 USDImporter 并发导入场景时，既要保证转换结果正确，又要减少重复创建与格式不匹配带来的开销。

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    subgraph R1["R1 Main Entry: UsdPreviewSurface material conversion"]
        R1A["R1 ImporterContext::resolveMaterial"]
        R1B["R1 PreviewSurfaceConverter::convert"]
        R1C["R1 validate surface shader is UsdPreviewSurface"]
        R1D["R1 cache get by shader"]
        R1E["R1 createSpec from shader graph"]
        R1F["R1 cache get by spec"]
        R1G["R1 load textures and build derived textures"]
        R1H["R1 create StandardMaterial and set params"]
        R1I["R1 cache add shader+spec -> material"]
        R1J["R1 return material to importer"]

        R1A --> R1B --> R1C --> R1D
        R1D -->|miss| R1E --> R1F
        R1F -->|miss| R1G --> R1H --> R1I --> R1J
        R1D -->|hit| R1J
        R1F -->|hit| R1I --> R1J
    end

    subgraph R2["R2 Main Entry: USD mesh tessellation"]
        R2A["R2 USDImporter convertMeshGeomData"]
        R2B["R2 build UsdMeshData from USD attributes"]
        R2C["R2 call tessellate(usdMesh,baseMesh,level,coarseFaces)"]
        R2D{"R2 no subdivision or level zero"}
        R2E["R2 triangulate fast path"]
        R2F["R2 OpenSubdiv path build and evaluate patches"]
        R2G["R2 meshIndexer assemble indices positions normals uvs"]
        R2H["R2 return tessellated UsdMeshData"]

        R2A --> R2B --> R2C --> R2D
        R2D -->|yes| R2E --> R2H
        R2D -->|no| R2F --> R2G --> R2H
    end

    subgraph R3["R3 Main Entry: conversion cache synchronization"]
        R3A["R3 ConvertedMaterialCache::get(shader)"]
        R3B["R3 insert nullptr as in-progress marker on first thread"]
        R3C["R3 other threads wait on condition variable"]
        R3D["R3 ConvertedMaterialCache::get(spec)"]
        R3E["R3 ConvertedMaterialCache::add(shader,spec,material)"]
        R3F["R3 notify waiters and return shared material"]

        R3A --> R3B
        R3A --> R3C
        R3D --> R3C
        R3B --> R3E --> R3F
        R3C --> R3F
    end
```

- `R1` 是导入时材质主链，解决 `UsdPreviewSurface` 到 `StandardMaterial` 的映射。
- `R2` 是导入时几何主链，解决多边形与细分曲面的三角化输出。
- `R3` 是并发保护主链，避免重复转换与线程竞争。

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    IC["ImporterContext goal orchestrate USD import solve scene build integration"]
    PSC["PreviewSurfaceConverter goal convert UsdPreviewSurface solve material compatibility"]
    CMC["ConvertedMaterialCache goal deduplicate conversions solve concurrent reuse"]
    CI["ConvertedInput goal parse USD texture input solve typed value extraction"]
    MAT["StandardMaterial goal hold Falcor material params solve runtime shading inputs"]
    TES["Tessellation goal convert USD mesh to triangles solve geometry compatibility"]
    UDS["USD helpers and scene1 utils goal normalize USD attributes solve importer utility gaps"]
    SB["SceneBuilder goal consume converted data solve scene assembly"]

    IC -->|call| PSC
    IC -->|call| TES
    IC -->|call| UDS
    IC -->|ownership| SB

    PSC -->|call| CMC
    PSC -->|call| CI
    PSC -->|data| MAT
    PSC -->|call| UDS

    TES -->|call| UDS
    TES -->|data| IC
    MAT -->|data| SB
    CMC -->|sync| PSC
```

- 交互中心是 `ImporterContext`，它把 USDUtils 的两个核心能力接入 Scene 导入：材质转换和网格细分。
- `CMC` 与 `PSC` 形成并发协作子系统，保障同材质多线程导入时一致复用。

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0["Main problem USD assets contain heterogeneous material and mesh descriptions under concurrent import"]

    P0 --> R1P["R1 problem UsdPreviewSurface inputs are diverse and not 1:1 with Falcor material model"]
    R1P --> R1S1["R1 strategy traverse shader graph and build StandardMaterialSpec"]
    R1S1 --> R1S2["R1 strategy generate helper textures for opacity or ORM packing via compute passes"]
    R1S2 --> R1S3["R1 strategy apply fallback and transform rules then emit StandardMaterial"]
    R1S3 --> R1O["R1 outcome deterministic USD material conversion"]

    P0 --> R2P["R2 problem mesh topology may require triangulation or subdivision before SceneBuilder consumption"]
    R2P --> R2S1["R2 strategy choose fast triangulate path when no refinement is needed"]
    R2S1 --> R2S2["R2 strategy use OpenSubdiv pipeline for catmullClark loop bilinear schemes"]
    R2S2 --> R2S3["R2 strategy return triangle-only UsdMeshData with coarse face mapping"]
    R2S3 --> R2O["R2 outcome importer-ready geometric buffers"]

    P0 --> R3P["R3 problem parallel material conversion can duplicate work or race"]
    R3P --> R3S1["R3 strategy reserve cache slots with nullptr to mark in-progress"]
    R3S1 --> R3S2["R3 strategy block waiters with condition variables until add completes"]
    R3S2 --> R3S3["R3 strategy store by-prim and by-spec entries then notify all waiters"]
    R3S3 --> R3O["R3 outcome thread-safe deduplicated conversion results"]

    R1O --> OUT["Result USDUtils bridges USDImporter and SceneBuilder with stable conversion and synchronization"]
    R2O --> OUT
    R3O --> OUT
```

- `R1` 解决材质语义映射问题。
- `R2` 解决几何可消费性问题。
- `R3` 解决并发一致性问题。

## Key Types and Members (Main-focused)
| Type | RootId | Role | Main Members | Key Methods |
|---|---|---|---|---|
| `PreviewSurfaceConverter` | R1 | `UsdPreviewSurface` -> `StandardMaterial` 转换器 | `mpSpecTransPass`, `mpPackAlphaPass`, `mpSpecularPass`, `mMaterialCache`, `mMutex` | `convert()`, `createSpec()`, `loadTexture()`, `createSpecularTexture()` |
| `ConvertedMaterialCache<T,S,H>` | R1/R3 | 并发去重缓存 | `mPrimMaterialCache`, `mSpecMaterialCache`, `mCacheMutex`, `mPrimCacheUpdated`, `mSpecCacheUpdated` | `get(shader)`, `get(spec)`, `add()` |
| `StandardMaterialSpec` | R1/R3 | 材质规格键值对象 | `baseColor`, `normal`, `metallic`, `roughness`, `opacity`, `ior`, `texTransform` | `operator==`, `StandardMaterialSpecHash::operator()` |
| `UsdMeshData` / `MeshTopology` | R2 | USD 几何中间表示 | `topology.faceCounts`, `topology.faceIndices`, `points`, `normals`, `uvs` | `getTriangleIndices()` |
| `tessellate()` helpers | R2 | 三角化与细分执行逻辑 | scheme and interpolation selection plus index assembly | `triangulate()`, `tessellate()`, `getVertexBoundaryInterpolation()` |
| `USD helper utilities` | R1/R2 | 统一 attribute/source 读取与日志桥接 | helper templates and diagnostic delegate | `getAttribute()`, `getSourceInput()`, `DiagDelegate` methods |

## Evidence Table
| ID | RootId | Diagram Ref | Type | Claim | Evidence |
|---|---|---|---|---|---|
| E01 | R1 | CallFlow:R1A->R1B | call | `ImporterContext` 在 `resolveMaterial()` 中调用 `PreviewSurfaceConverter::convert()`。 | `Source/plugins/importers/USDImporter/ImporterContext.cpp:1798`, `Source/plugins/importers/USDImporter/ImporterContext.cpp:1805` |
| E02 | R1 | CallFlow:R1B->R1C | call | `convert()` 先检查 surface shader 是否存在且 `infoId` 为 `UsdPreviewSurface`。 | `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:473`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:482`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:483` |
| E03 | R1 | CallFlow:R1D->R1F | interaction | `convert()` 先按 shader 缓存查询，再按 spec 缓存查询，实现双层复用。 | `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:493`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:504`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:507` |
| E04 | R1 | CallFlow:R1E | call | `createSpec()` 遍历 `UsdPreviewSurface` 输入并通过 `ConvertedInput` 转换颜色/浮点/纹理。 | `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:305`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:327`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:337`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:383` |
| E05 | R1 | ProblemFlow:R1S2 | problem | 当 roughness/metallic 或 opacity 纹理存在时，会执行 compute pass 生成派生纹理。 | `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:533`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:536`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:553`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:569` |
| E06 | R2 | CallFlow:R2A->R2C | call | USDImporter 构建 `baseMesh` 后调用 `tessellate()` 获取可导入几何。 | `Source/plugins/importers/USDImporter/ImporterContext.cpp:247`, `Source/plugins/importers/USDImporter/ImporterContext.cpp:348` |
| E07 | R2 | CallFlow:R2D | call | `tessellate()` 在 `scheme==none` 或 `level==0` 时走 `triangulate()` 快路径。 | `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:341`, `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:343` |
| E08 | R2 | CallFlow:R2F | call | `tessellate()` 对 `catmullClark/loop/bilinear` 选择不同 OpenSubdiv scheme，并处理非法情况回退。 | `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:355`, `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:359`, `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:372`, `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:383` |
| E09 | R2 | ProblemFlow:R2S3 | problem | 细分路径最终输出三角拓扑、法线和 UV，并记录 `coarseFaceIndices`。 | `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:460`, `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:553`, `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:560`, `Source/Modules/USDUtils/Tessellator/Tessellation.cpp:566` |
| E10 | R3 | CallFlow:R3A->R3C | call | `get(shader)` 在首次 miss 时插入 `nullptr` 占位，其他线程遇到占位会 `wait()`。 | `Source/Modules/USDUtils/ConvertedMaterialCache.h:97`, `Source/Modules/USDUtils/ConvertedMaterialCache.h:100`, `Source/Modules/USDUtils/ConvertedMaterialCache.h:115`, `Source/Modules/USDUtils/ConvertedMaterialCache.h:116` |
| E11 | R3 | CallFlow:R3D | interaction | `get(spec)` 使用同样的 in-progress 语义与条件变量等待机制。 | `Source/Modules/USDUtils/ConvertedMaterialCache.h:129`, `Source/Modules/USDUtils/ConvertedMaterialCache.h:135`, `Source/Modules/USDUtils/ConvertedMaterialCache.h:149`, `Source/Modules/USDUtils/ConvertedMaterialCache.h:150` |
| E12 | R3 | ProblemFlow:R3S3 | problem | `add()` 同时写回 by-prim 与 by-spec 缓存并 `notify_all()` 唤醒等待线程。 | `Source/Modules/USDUtils/ConvertedMaterialCache.h:165`, `Source/Modules/USDUtils/ConvertedMaterialCache.h:171`, `Source/Modules/USDUtils/ConvertedMaterialCache.h:173`, `Source/Modules/USDUtils/ConvertedMaterialCache.h:174` |
| E13 | R1 | Interaction:PSC->CMC | interaction | `PreviewSurfaceConverter` 内部持有 `ConvertedMaterialCache` 并且 `convert()` 使用它完成缓存命中与写回。 | `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.h:101`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:493`, `Source/Modules/USDUtils/PreviewSurfaceConverter/PreviewSurfaceConverter.cpp:663` |
| E14 | R1 | ProblemFlow:R1S1 | problem | `getSourceInput()` 优先返回 asset 类型 source input，用于材质节点上游追踪。 | `Source/Modules/USDUtils/USDUtils.h:214`, `Source/Modules/USDUtils/USDUtils.h:238`, `Source/Modules/USDUtils/USDUtils.h:244` |

## Risks / Unknowns
- Risk: `ConvertedMaterialCache` 依赖“占位后必定 add”假设，若中间异常未写回会导致等待线程长期阻塞。
- Risk: `triangulate()` 使用扇形三角化，非凸多边形在某些资产中可能出现几何失真。
- Unknown: 本任务未覆盖 `USDImporter` 的非材质导入分支（如骨骼/动画）与 USDUtils 的所有辅助类型映射细节。
