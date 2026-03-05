# Capture Manifest (T-005)

Store capture outputs in this folder with the exact names below:

1. `shadow_lit_baseline.png`
   - Mode: Lit
   - Settings: baseline `shadow_scene.txt`

2. `shadow_factor_baseline.png`
   - Mode: ShadowFactor (`F1` once from Lit)
   - Settings: baseline `shadow_scene.txt`

3. `shadow_depth_baseline.png`
   - Mode: ShadowDepth (`F1` twice from Lit)
   - Settings: baseline `shadow_scene.txt`

4. `shadow_bias_plus.png`
   - Mode: Lit
   - Action: press `L` 3 times from baseline

5. `shadow_pcf_radius_plus.png`
   - Mode: Lit
   - Action: press `M` 2 times from baseline

6. `shadow_preview_off.png`
   - Mode: Lit
   - Action: press `V` once (preview disabled)

## Status
- Current automation run: capture generation pending (MSBuild unavailable in this environment).
- Required operator action: generate the six captures on a build-capable machine and keep filenames unchanged.
