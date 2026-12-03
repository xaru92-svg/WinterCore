@echo off
setlocal
if "%PluginSdkDir%"=="" set PluginSdkDir=C:\plugin-sdk
if not exist "%PluginSdkDir%\plugin_sa" (
  echo ERROR: Plugin-SDK not found at "%PluginSdkDir%"
  echo Set PluginSdkDir to your Plugin-SDK folder.
  exit /b 1
)
where msbuild >nul 2>nul || (echo ERROR: MSBuild not found. Install Visual Studio C++ workload.& exit /b 1)
msbuild WinterCore.sln /m /p:Configuration=Release /p:Platform=Win32 /p:PluginSdkDir="%PluginSdkDir%"
if errorlevel 1 exit /b 1
echo Build output: bin\Release\WinterCore.asi
