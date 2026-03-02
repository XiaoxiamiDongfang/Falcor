# T-005 Shadowmap Validation Package

## Scope
This package freezes validation inputs and operator steps for `Samples/Desktop/D3D12ShadowmapStarter`.
It is the delivery artifact for queue task `T-005 [LEAF]` and references:
- `Docs/research/T-001-Shadowmap-deconstruction.md`
- `Samples/Desktop/D3D12ShadowmapStarter/src/ShadowmapStarter/shadow_scene.txt`

## Baseline Parameters
The baseline uses `shadow_scene.txt` values:
- camera_pos = `2.5 2.0 -4.0`
- camera_target = `0.0 0.3 0.0`
- light_dir = `-0.6 -1.0 -0.4`
- ambient_color = `0.20 0.20 0.23`
- material_base_color = `0.80 0.77 0.70`
- shadow_bias = `0.0015`
- shadow_strength = `1.0`
- pcf_radius = `1`
- shadow_enabled = `true`
- preview_enabled = `true`
- depth_min = `0.20`
- depth_max = `1.00`

## Runtime Controls
- `F1` cycle view mode: Lit -> ShadowFactor -> ShadowDepth
- `P` toggle shadow on/off
- `V` toggle top-right shadow preview
- `O/L` bias -/+
- `I/K` shadow strength +/−
- `J/M` PCF radius −/+
- `R/T` depth min −/+
- `F/G` depth max −/+
- `C` reload `shadow_scene.txt`

## Reproduction Procedure
1. Install Visual Studio 2022 Build Tools (MSBuild + C++ workload).
2. Build: `Samples/Desktop/D3D12ShadowmapStarter/build-shadowmap-starter.bat`.
3. Run executable from `Samples/Desktop/D3D12ShadowmapStarter/src/ShadowmapStarter/bin/x64/Debug/`.
4. Confirm startup title shows mode + current parameters.
5. Capture required evidence listed in `Docs/reviews/shadowmap/captures/capture-manifest.md`.
6. Validate acceptance:
   - Shadow edges react to light movement and parameter edits.
   - ShadowFactor and ShadowDepth modes are consistent with Lit mode.
   - Preview can be toggled and depth range controls alter grayscale mapping.

## Known Limitations
- Current automation environment (this run) does not have MSBuild, so local binary execution/capture was not possible here.
- Capture generation must be performed on a machine with Visual Studio toolchain.
- Validation package includes capture checklist and exact runtime steps to ensure reproducibility.

## Operator Checklist
- [ ] Build succeeds in `Debug|x64`.
- [ ] All required captures are generated and stored under `Docs/reviews/shadowmap/captures/`.
- [ ] `shadow_scene.txt` baseline remains unchanged for validation run.
- [ ] Any deviations are documented in `Known Limitations` before handoff.
