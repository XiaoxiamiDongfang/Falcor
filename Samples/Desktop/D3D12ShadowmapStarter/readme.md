# D3D12ShadowmapStarter

## Purpose
This sub-application is a standalone Shadowmap validation app in `Samples/Desktop`.
It now includes shadow rendering, debug visualization, and parameter tuning controls.

## Current Scope (T-004)
- Shadow depth pass + scene lighting pass with shadow sampling.
- Real-time visualization modes:
  - Lit
  - ShadowFactor grayscale
  - ShadowDepth grayscale
- Shadowmap texture preview in the top-right viewport corner.
- Runtime parameter tuning via keyboard.
- Optional scene parameter import from `shadow_scene.txt`.

## Build
- Open `src/D3D12ShadowmapStarter.sln`
- Build `ShadowmapStarter` with `Debug|x64`
- Run executable from `src/ShadowmapStarter/bin/x64/Debug/`

## Runtime Controls (Debug Panel via Window Title)
- `F1`: Cycle view mode (`Lit -> ShadowFactor -> ShadowDepth`)
- `P`: Toggle shadow contribution on/off
- `V`: Toggle top-right shadowmap preview on/off
- `O` / `L`: Decrease / increase shadow bias
- `I` / `K`: Increase / decrease shadow strength
- `J` / `M`: Decrease / increase PCF radius
- `R` / `T`: Decrease / increase depth visualization minimum
- `F` / `G`: Decrease / increase depth visualization maximum
- `C`: Reload `shadow_scene.txt`

## Scene Import
`src/ShadowmapStarter/shadow_scene.txt` is copied to output at build time and loaded at startup.
You can edit it to configure:
- camera position and target
- light direction
- ambient color
- material base color
- shadow parameters (bias, strength, pcf radius, on/off)
- depth visualization range and preview toggle
