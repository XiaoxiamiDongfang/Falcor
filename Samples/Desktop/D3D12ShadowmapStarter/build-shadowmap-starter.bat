@echo off
setlocal
set "SLN=%~dp0src\D3D12ShadowmapStarter.sln"

if not exist "%SLN%" (
  echo [ERROR] Solution not found: %SLN%
  exit /b 1
)

set "MSBUILD="
for %%p in (
  "%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
  "%ProgramFiles%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
) do (
  if exist %%~p set "MSBUILD=%%~p"
)

if "%MSBUILD%"=="" (
  echo [ERROR] MSBuild not found. Please install Visual Studio 2022 Build Tools.
  exit /b 2
)

"%MSBUILD%" "%SLN%" /t:Build /p:Configuration=Debug;Platform=x64
if errorlevel 1 (
  echo [ERROR] Build failed.
  exit /b 3
)

echo [OK] Build completed.
endlocal
