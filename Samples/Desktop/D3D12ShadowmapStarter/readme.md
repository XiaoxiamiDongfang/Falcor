# D3D12ShadowmapStarter

## Purpose
This sub-application is a standalone starter app for the Shadowmap task chain.
It follows the `Samples/Desktop` structure and provides a clean build entry.

## Current Scope (T-002)
- New sample folder and standalone solution
- Base Win32 + D3D12 render loop skeleton (copied from HelloWindow baseline)
- Ready for next task to integrate Shadowmap passes and shaders

## Build
- Open `src/D3D12ShadowmapStarter.sln`
- Build `ShadowmapStarter` with `Debug|x64`
- Run executable from `src/ShadowmapStarter/bin/x64/Debug/`

## Notes
- This task only establishes app skeleton and build entry.
- Shadowmap pipeline/shaders and visualization will be added in later tasks.
