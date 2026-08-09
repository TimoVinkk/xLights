@echo off
setlocal
if not defined XLIGHTS_ARTIFACT_DIR (
  set "XLIGHTS_ARTIFACT_DIR=%~dp0..\..\artifacts\xLights_Exe\xLights\x64\Release"
)
set "EXE=%XLIGHTS_ARTIFACT_DIR%\xLights.exe"
if not exist "%EXE%" (
  echo xLights.exe not found at:
  echo   %EXE%
  echo.
  echo Download Effect Blocks Windows CI artifact, extract, then set XLIGHTS_ARTIFACT_DIR.
  exit /b 1
)
echo Launching %EXE%
start "" "%EXE%" %*
exit /b 0
