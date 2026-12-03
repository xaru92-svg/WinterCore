@echo off
setlocal
if "%PluginSdkDir%"=="" set PluginSdkDir=C:\plugin-sdk
if not exist "%PluginSdkDir%\plugin_sa\game_sa\CWorld.h" (
  echo ERROR: Plugin-SDK GTA SA headers not found at "%PluginSdkDir%"
  echo Clone DK22Pac/plugin-sdk into that folder.
  exit /b 1
)
where msbuild >nul 2>nul || (echo ERROR: MSBuild not found. Install Visual Studio C++ workload.& exit /b 1)

if not exist "%PluginSdkDir%\output\lib\Plugin.lib" (
  echo Building Plugin-SDK GTA SA library...
  if not exist "%PluginSdkDir%\tools\generate\Visual Studio.bat" (
    echo ERROR: Plugin-SDK Visual Studio generator not found.
    exit /b 1
  )
  set PLUGIN_SDK_DIR=%PluginSdkDir%
  pushd "%PluginSdkDir%"
  call tools\generate\Visual Studio.bat
  if errorlevel 1 (popd& exit /b 1)
  msbuild plugin.slnx /m /p:Configuration=Release /p:Platform="Mixed Platforms" /target:Plugin_SA /verbosity:minimal
  if errorlevel 1 (popd& exit /b 1)
  popd
)
msbuild WinterCore.sln /m /p:Configuration=Release /p:Platform=Win32 /p:PluginSdkDir="%PluginSdkDir%"
if errorlevel 1 exit /b 1
if not exist "bin\Release\WinterCore.asi" (
  echo ERROR: Build finished without the expected ASI output.
  exit /b 1
)
echo Build output: bin\Release\WinterCore.asi
