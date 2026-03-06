# T-006 Falcor 全量模块架构盘点与 LEAF 分解报告

## Metadata
- TaskId: T-006
- TaskType: ARCH / NONLEAF
- Target: `E:/XiaoxiamiEngine` (Falcor-based tree)
- Scope: `Source/*`
- GeneratedAt: 2026-03-05

<thinking>
目标是把当前 Falcor 代码树做成可执行队列，而不是只做静态目录清单。
因此先用 CMake/目录双证据确认模块边界，再用“同依赖+同验收路径”把 46 个叶子模块合并为 16 个可执行 LEAF 分析任务，避免任务碎片化。
</thinking>

## 1) 盘点方法与证据

### Evidence Sources
1. `CMakeLists.txt` 顶层 `add_subdirectory(Source/...)`。
2. `Source/RenderPasses/CMakeLists.txt` 的 pass 列表。
3. `Source/*` 目录结构（含 `plugins/importers`、`Samples`、`Tools`）。

### Baseline Module Counts
- Falcor: 1
- Modules: 1
- Mogwai: 1
- plugins/importers: 5
- RenderPasses: 29
- Samples: 6
- Tools: 3
- **Total: 46**

## 2) 架构分层（L0 -> L1 -> L2）

```mermaid
flowchart TD
    L0A[Engine Core Domain]
    L0B[Plugin & Pass Domain]
    L0C[App & Tool Domain]

    L0A --> C1[Falcor Core Runtime Cluster]
    L0A --> C2[Falcor API/Program/State Cluster]
    L0A --> C3[RenderGraph Infra Cluster]
    L0A --> C4[Scene System Cluster]
    L0A --> C5[Rendering System Cluster]
    L0A --> C6[DiffRendering Cluster]
    L0A --> C7[USDUtils Module Cluster]

    L0B --> C8[Importer Plugins Cluster]
    L0B --> C9[RenderPass Utility/Composition Cluster]
    L0B --> C10[RenderPass Denoise/Upscale Cluster]
    L0B --> C11[RenderPass Scene/Debug Cluster]
    L0B --> C12[RenderPass PathTracing/Inverse Cluster]

    L0C --> C13[Mogwai Orchestration Cluster]
    L0C --> C14[Samples Foundation Cluster]
    L0C --> C15[Samples Advanced/Template Cluster]
    L0C --> C16[Tools Cluster]
```

## 3) 执行簇映射与分解原则

### 分解原则
1. 同一执行链路与依赖契约的模块合并为一个 LEAF。
2. 每个 LEAF 必须能“一次分析循环 + 一次文档交付”完成。
3. 每个 LEAF 仅交付分析文档，不做引擎代码改动。
4. 每个 LEAF 均通过 `principal-engineer-module-analysis` 产出标准化报告。

### Cluster-to-Module Mapping
| Cluster ID | Cluster Name | Covered Modules | Count | Reason |
|---|---|---|---:|---|
| C1 | Falcor Core Runtime | `Source/Falcor/Core` (exclude API/Program/State sub-stack) | 1 | 生命周期与平台耦合强 |
| C2 | Falcor API/Program/State | `Source/Falcor/Core/API`, `Core/Program`, `Core/State` | 1 | 图形设备抽象与着色程序契约 |
| C3 | RenderGraph Infra | `Source/Falcor/RenderGraph`, framework-level `Source/Falcor/RenderPasses` | 1 | 图执行框架层 |
| C4 | Scene System | `Source/Falcor/Scene` | 1 | 场景数据与空间/材质/灯光组织 |
| C5 | Rendering System | `Source/Falcor/Rendering` | 1 | 采样、光照、材质运行时 |
| C6 | DiffRendering | `Source/Falcor/DiffRendering` | 1 | 反向渲染链路独立 |
| C7 | USDUtils | `Source/Modules/USDUtils` | 1 | 模块域独立且依赖 Scene/USD |
| C8 | Importer Plugins | `Assimp/Mitsuba/PBRT/Python/USD Importer` | 5 | 统一 importer 插件契约 |
| C9 | RenderPass Utility/Composition | `AccumulatePass, BlitPass, ImageLoader, OverlaySamplePass, Utils, SimplePostFX, ToneMapper, TAA` | 8 | 通用后处理与组合链 |
| C10 | RenderPass Denoise/Upscale | `DLSSPass, NRDPass, SVGFPass, FLIPPass` | 4 | 去噪/超分算子族 |
| C11 | RenderPass Scene/Debug | `GBuffer, SceneDebugger, PixelInspectorPass, DebugPasses, TestPasses` | 5 | 场景可观测与调试链 |
| C12 | RenderPass PathTracing/Inverse | `MinimalPathTracer, PathTracer, WhittedRayTracer, WARDiffPathTracer, RTXDIPass, ModulateIllumination, BSDFViewer, BSDFOptimizer, ErrorMeasurePass, SDFEditor, RenderPassTemplate` | 11 | 路径追踪与反向渲染主链 |
| C13 | Mogwai Orchestration | `Source/Mogwai` | 1 | App 编排与插件装配入口 |
| C14 | Samples Foundation | `HelloDXR, MultiSampling, Visualization2D` | 3 | 基础演示链 |
| C15 | Samples Advanced/Template | `CudaInterop, ShaderToy, SampleAppTemplate` | 3 | 进阶与模板链 |
| C16 | Tools | `FalcorTest, ImageCompare, RenderGraphEditor` | 3 | 工具与验证体系 |

## 4) 差异与风险

### 差异
- 当前 queue/worker 规范原本绑定 `Docs` 路径，而仓库现为 `Documentation`。
- workflow 依赖脚本在当前仓库缺失，导致 Step0 无法闭环。
- 分析技能默认输出路径仍指向旧目录，需要统一到 `Documentation/research/module-analysis/`。

### 风险
1. **流程风险**：若不修复 workflow 路径与脚本，后续 LEAF 无法稳定执行。
2. **覆盖风险**：RenderPasses 数量多，过细拆分会导致 queue 失控。
3. **质量风险**：若不强制 `principal-engineer-module-analysis` 与 Mermaid 校验，报告质量不一致。

## 5) 结论
- 模块盘点结论稳定：`Source` 全量 46 模块。
- 建议采用 16 个 LEAF 分析任务覆盖全部模块，保持中等粒度。
- 后续执行门禁：
  - 报告必须落盘到 `Documentation/research/module-analysis/`
  - 每个报告必须通过 `validate_mermaid_blocks.py --strict --min-flowcharts 4 --require-classdiagram --require-sequence`
