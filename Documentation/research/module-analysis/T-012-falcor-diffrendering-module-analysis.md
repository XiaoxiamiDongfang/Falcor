# T-012 Falcor DiffRendering Module Analysis

## Module Summary
- Scope: `Source/Falcor/DiffRendering`, centered on `SceneGradients` and gradient write/aggregate chain.
- Main roots: `R1=SceneGradients initialization`, `R2=shader-side gradient accumulation`, `R3=gradient aggregation and readback`.
- Core problem: collect sparse per-pixel differentiable gradients on GPU, then reduce them into stable parameter gradients for optimization/debug.

## Mermaid - Main Entry/Main Class Call Flow
```mermaid
flowchart TD
    subgraph R1["R1 Main Entry: SceneGradients initialization"]
        R1A["R1 SceneGradients::create or ctor"]
        R1B["R1 fill mGradInfos from GradConfig list"]
        R1C["R1 createParameterBlock"]
        R1D["R1 reflect gSceneGradients block from SceneGradients.slang"]
        R1E["R1 allocate mpTmpGrads and mpGrads buffers"]
        R1F["R1 bind gradDim hashSize tmpGrads into parameter block"]
        R1G["R1 create aggregate compute pass mainHashGrid or mainDirect"]

        R1A --> R1B --> R1C --> R1D --> R1E --> R1F --> R1G
    end

    subgraph R2["R2 Main Entry: shader gradient accumulation"]
        R2A["R2 render pass binds gSceneGradients block"]
        R2B["R2 differentiable wrappers compute grad offset and hash index"]
        R2C["R2 GradientIOWrapper bwd path calls atomicAddGrad"]
        R2D["R2 DiffSceneIO bwd path writes mesh or material grads"]
        R2E["R2 per pixel gradients stay in tmpGrads hash buckets"]

        R2A --> R2B --> R2C --> R2D --> R2E
    end

    subgraph R3["R3 Main Entry: aggregate and consume"]
        R3A["R3 clearGrads or clearAllGrads"]
        R3B["R3 aggregateGrads or aggregateAllGrads"]
        R3C["R3 bind gAggregator gradDim hashSize tmpGrads grads"]
        R3D["R3 run AggregateGradients compute kernel"]
        R3E["R3 output reduced grads buffer"]
        R3F["R3 optimizer reads grads and updates parameters"]

        R3A --> R3B --> R3C --> R3D --> R3E --> R3F
    end
```

- `R1` builds the resource contract once and decides aggregation mode.
- `R2` performs gradient writes in shader backward derivatives through hashed temporary storage.
- `R3` converts temporary hashed gradients into compact final gradients for consumers.

## Mermaid - Main Class Interaction Map
```mermaid
flowchart LR
    SG["SceneGradients goal own gradient buffers and contracts solve gradient storage lifecycle"]
    GIO["GradientIOWrapper goal route autodiff outputs solve where to accumulate grads"]
    DSIO["DiffSceneIO goal map scene differential signals solve mesh normal tangent position writes"]
    AGG["AggregateGradients kernel goal reduce tmp hash buckets solve final parameter gradient output"]
    PASS["WARDiffPathTracer or BSDFOptimizer goal drive differentiable passes solve execution orchestration"]
    SCN["Scene and Material shaders goal provide differentiable sources solve parameter and geometry context"]
    OUT["Optimizer and debug readers goal consume grads buffer solve parameter update and analysis"]

    PASS -->|call| SG
    PASS -->|call| SCN
    PASS -->|data| GIO
    PASS -->|data| DSIO

    GIO -->|call| SG
    DSIO -->|call| SG
    SCN -->|data| GIO
    SCN -->|data| DSIO

    SG -->|call| AGG
    AGG -->|data| SG
    SG -->|data| OUT
    OUT -->|sync| PASS
```

- The center is `SceneGradients`; shader writers (`GIO`, `DSIO`) only touch temporary buffers, and aggregation finalizes outputs.
- Runtime passes (`PASS`) are integration owners that bind and schedule this module but do not replace its storage logic.

## Mermaid - Problem-Solution Flow
```mermaid
flowchart TD
    P0["Main problem differentiable rendering gradients are sparse noisy and concurrent across pixels"]

    P0 --> R1P["R1 problem needs a stable GPU memory contract for multiple gradient types"]
    R1P --> R1S1["R1 strategy declare GradientType and GradConfig with dim and hash size"]
    R1S1 --> R1S2["R1 strategy build reflected parameter block and allocate per type buffers"]
    R1S2 --> R1S3["R1 strategy choose aggregate kernel variant by GradientAggregateMode"]
    R1S3 --> R1O["R1 outcome reusable gradient storage and binding interface"]

    P0 --> R2P["R2 problem backward derivatives from materials and geometry collide across threads"]
    R2P --> R2S1["R2 strategy use GradientIOWrapper custom backward derivatives to capture outputs"]
    R2S1 --> R2S2["R2 strategy hash pixel ids into tmp buckets before reduction"]
    R2S2 --> R2S3["R2 strategy gate writes by gradient mode and selected optimization mesh"]
    R2S3 --> R2O["R2 outcome concurrent-safe temporary gradient accumulation"]

    P0 --> R3P["R3 problem temporary hashed gradients must become compact optimization vectors"]
    R3P --> R3S1["R3 strategy clear buffers before each differentiable pass window"]
    R3S1 --> R3S2["R3 strategy aggregate tmp buckets with direct copy or hash-grid reduction"]
    R3S2 --> R3S3["R3 strategy expose grads buffer to optimizers and test tools"]
    R3S3 --> R3O["R3 outcome deterministic final gradients for parameter updates"]

    R1O --> OUT["Result DiffRendering module forms a complete gradient capture to reduction pipeline"]
    R2O --> OUT
    R3O --> OUT
```

- `R1` solves contract setup, `R2` solves gradient write concurrency, `R3` solves reduction and consumption.
- The three roots together form the module-level differentiable data path.

## Key Types and Members (Main-focused)
| Type | RootId | Role | Main Members | Key Methods |
|---|---|---|---|---|
| `SceneGradients` | R1/R3 | host-side gradient buffer owner and aggregator | `mGradInfos`, `mAggregateMode`, `mpSceneGradientsBlock`, `mpTmpGrads[]`, `mpGrads[]`, `mpAggregatePass` | `createParameterBlock()`, `clearGrads()`, `aggregateGrads()`, `bindShaderData()` |
| `GradientIOWrapper` | R2 | shader derivative routing helper | `gradType`, `baseOffset`, `hashIndex` | `bwd_d_getFloat()`, `bwd_d_getFloats()` |
| `DiffSceneIO` | R2 | geometry-side differential IO wrapper | gradient-mode checks and per-vertex write loops | `bwd_loadVertexPositionsW()`, `bwd_loadVertexNormalsW()`, `bwd_loadVertexTangentsW()` |
| `GradientsAggregator` | R3 | reduction kernel contract | `gradDim`, `hashSize`, `tmpGrads`, `grads` | `aggregateDirect()`, `aggregateHashGrid()` |
| `SceneGradientInfo` | R2 | gradient control metadata | `flag`, `pixel`, `pixelID` | `SceneGradientFlag::make()` and gradient mode gates |
| `BSDFOptimizer` / `WARDiffPathTracer` integration points | R2/R3 | runtime orchestrators | `mpSceneGradients` | `bindShaderData()`, `clearGrads()`, `aggregateGrads()`, `getGradsBuffer()` |

## Evidence Table
| ID | RootId | Diagram Ref | Type | Claim | Evidence |
|---|---|---|---|---|---|
| E01 | R1 | CallFlow:R1A->R1C | call | `SceneGradients` ctor initializes `mGradInfos` and immediately calls `createParameterBlock()`. | `Source/Falcor/DiffRendering/SceneGradients.cpp:45`, `Source/Falcor/DiffRendering/SceneGradients.cpp:46`, `Source/Falcor/DiffRendering/SceneGradients.cpp:54` |
| E02 | R1 | CallFlow:R1D | call | `createParameterBlock()` reflects parameter block `gSceneGradients` via a helper compute pass with `SCENE_GRADIENTS_BLOCK`. | `Source/Falcor/DiffRendering/SceneGradients.cpp:69`, `Source/Falcor/DiffRendering/SceneGradients.cpp:70`, `Source/Falcor/DiffRendering/SceneGradients.cpp:71` |
| E03 | R1 | CallFlow:R1E->R1F | interaction | Active gradient types allocate `mpGrads` and `mpTmpGrads`; block stores `gradDim/hashSize/tmpGrads`. | `Source/Falcor/DiffRendering/SceneGradients.cpp:80`, `Source/Falcor/DiffRendering/SceneGradients.cpp:83`, `Source/Falcor/DiffRendering/SceneGradients.cpp:98`, `Source/Falcor/DiffRendering/SceneGradients.cpp:100` |
| E04 | R1 | ProblemFlow:R1S3 | problem | Aggregation mode picks compute entry `mainDirect` or `mainHashGrid` at initialization. | `Source/Falcor/DiffRendering/SceneGradients.cpp:58`, `Source/Falcor/DiffRendering/SceneGradients.cpp:61`, `Source/Falcor/DiffRendering/SceneGradients.cpp:63` |
| E05 | R2 | CallFlow:R2B->R2C | call | `GradientIOWrapper` backward derivative writes gradients through `gSceneGradients.atomicAddGrad`. | `Source/Falcor/DiffRendering/GradientIOWrapper.slang:69`, `Source/Falcor/DiffRendering/GradientIOWrapper.slang:72` |
| E06 | R2 | Interaction:GIO->SG | interaction | Vector backward derivative loops each component and atomically accumulates into scene gradients. | `Source/Falcor/DiffRendering/GradientIOWrapper.slang:100`, `Source/Falcor/DiffRendering/GradientIOWrapper.slang:105` |
| E07 | R2 | CallFlow:R2D | call | `DiffSceneIO` backward position path hashes `pixelID` and writes mesh-position gradient components to scene gradients. | `Source/Falcor/DiffRendering/DiffSceneIO.slang:112`, `Source/Falcor/DiffRendering/DiffSceneIO.slang:113`, `Source/Falcor/DiffRendering/DiffSceneIO.slang:119` |
| E08 | R2 | Interaction:DSIO->SG | interaction | Normal and tangent backward paths use the same hashed accumulation pattern with different gradient types. | `Source/Falcor/DiffRendering/DiffSceneIO.slang:185`, `Source/Falcor/DiffRendering/DiffSceneIO.slang:191`, `Source/Falcor/DiffRendering/DiffSceneIO.slang:248`, `Source/Falcor/DiffRendering/DiffSceneIO.slang:254` |
| E09 | R2 | ProblemFlow:R2S3 | problem | Backward scene writes are gated by gradient mode and selected optimization mesh ID. | `Source/Falcor/DiffRendering/DiffSceneIO.slang:109`, `Source/Falcor/DiffRendering/DiffSceneIO.slang:181`, `Source/Falcor/DiffRendering/DiffSceneIO.slang:244` |
| E10 | R3 | CallFlow:R3A | call | `clearGrads()` zeros both temporary and final gradient UAV buffers for the target type. | `Source/Falcor/DiffRendering/SceneGradients.cpp:109`, `Source/Falcor/DiffRendering/SceneGradients.cpp:110` |
| E11 | R3 | CallFlow:R3B->R3D | call | `aggregateGrads()` binds `gAggregator` and dispatches compute over `(gradDim, hashSize, 1)`. | `Source/Falcor/DiffRendering/SceneGradients.cpp:122`, `Source/Falcor/DiffRendering/SceneGradients.cpp:124`, `Source/Falcor/DiffRendering/SceneGradients.cpp:129` |
| E12 | R3 | Interaction:AGG->SG | interaction | Hash-grid kernel performs `InterlockedAddF32` into final grads; direct kernel stores one hash entry directly. | `Source/Falcor/DiffRendering/AggregateGradients.cs.slang:47`, `Source/Falcor/DiffRendering/AggregateGradients.cs.slang:57` |
| E13 | R3 | ProblemFlow:R3S2 | problem | Aggregate mode controls effective `hashSize`: direct mode forces `1`, hash mode uses configured hash size. | `Source/Falcor/DiffRendering/SceneGradients.cpp:119` |
| E14 | R3 | ProblemFlow:R3S3 | problem | `BSDFOptimizer` shows the full consume chain: clear, bind, execute, aggregate, then read `getGradsBuffer()`. | `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:218`, `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:222`, `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:227`, `Source/RenderPasses/BSDFOptimizer/BSDFOptimizer.cpp:232` |

## Risks / Unknowns
- Risk: Hash-grid accumulation may introduce collision noise when `hashSize` is too small for active differentiable pixels.
- Risk: `aggregateGrads()` always reduces full configured dimensions, so very large gradient vectors may become a hotspot.
- Unknown: This task does not benchmark convergence quality differences between `Direct` and `HashGrid` modes in full scenes.
